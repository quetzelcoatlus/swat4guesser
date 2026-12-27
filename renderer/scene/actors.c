#include "scene/builder.h"

#include "scene/vector.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Objects placed in the level: furniture, props and doors. */

enum { DT_STATIC_MESH = 8 }; /* EDrawType */

static mesh_entry *get_mesh(builder *b, const s4g_obj *o) {
    mesh_entry *m;
    size_t i;
    for (i = 0; i < b->mesh_count; i++)
        if (b->meshes[i].obj.pkg == o->pkg && b->meshes[i].obj.index == o->index)
            return &b->meshes[i];
    if (b->mesh_count == b->mesh_cap) {
        size_t cap = b->mesh_cap ? b->mesh_cap * 2 : 256;
        mesh_entry *n = (mesh_entry *)realloc(b->meshes, cap * sizeof(*n));
        if (!n)
            return NULL;
        b->meshes = n;
        b->mesh_cap = cap;
    }
    m = &b->meshes[b->mesh_count++];
    memset(m, 0, sizeof(*m));
    m->obj = *o;
    m->ok = !strcmp(s4g_obj_class(o), "StaticMesh") && s4g_static_mesh_load_export(o->pkg, o->index, &m->mesh);
    if (m->ok) {
        m->materials = (int *)calloc(m->mesh.section_count + 1, sizeof(int));
        for (i = 0; m->materials && i < m->mesh.section_count; i++)
            m->materials[i] = s4g_materials_get(b->mats, o->pkg, m->mesh.sections[i].material);
        m->ok = m->materials != NULL;
    } else
        fprintf(stderr, "  mesh not loaded: %s\n", s4g_obj_name(o));
    return m;
}

/* Drawing-related defaults inherited through the class chain. */
static const class_info *get_class(builder *b, int32_t class_ref) {
    class_info *c;
    s4g_obj o;
    size_t i;
    int depth, have_scale = 0, have_s3 = 0, have_dt = 0, have_hidden = 0, have_no_door = 0;
    for (i = 0; i < b->class_count; i++)
        if (b->classes[i].class_ref == class_ref)
            return &b->classes[i];
    c = (class_info *)realloc(b->classes, (b->class_count + 1) * sizeof(*c));
    if (!c)
        return NULL;
    b->classes = c;
    c = &b->classes[b->class_count++];
    memset(c, 0, sizeof(*c));
    c->class_ref = class_ref;
    c->draw_type = -1;
    c->scale = c->scale3d[0] = c->scale3d[1] = c->scale3d[2] = 1.f;
    if (!s4g_package_store_resolve(b->store, b->map, class_ref, &o))
        return c;
    for (depth = 0; depth < 16; depth++) {
        ue_props p;
        int32_t ref;
        if (ue_class_defaults(o.pkg, o.index, &p)) {
            if (!c->has_mesh && ue_prop_ref(&p, "StaticMesh", &ref) && s4g_package_store_resolve(b->store, o.pkg, ref, &c->mesh))
                c->has_mesh = 1;
            if (!c->has_leaf && ue_prop_ref(&p, "OneOfDoubleDoorsSM", &ref) && s4g_package_store_resolve(b->store, o.pkg, ref, &c->leaf))
                c->has_leaf = 1;
            if (!have_dt)
                have_dt = ue_prop_int(&p, "DrawType", &c->draw_type);
            if (!have_hidden)
                have_hidden = ue_prop_int(&p, "bHidden", &c->hidden);
            if (!have_no_door)
                have_no_door = ue_prop_int(&p, "bNoDoor", &c->no_door);
            if (!have_scale)
                have_scale = ue_prop_float(&p, "DrawScale", &c->scale);
            if (!have_s3)
                have_s3 = ue_prop_vec(&p, "DrawScale3D", c->scale3d);
            ue_props_free(&p);
        }
        if (!o.pkg->exports[o.index].super_index ||
            !s4g_package_store_resolve(b->store, o.pkg, o.pkg->exports[o.index].super_index, &o))
            break;
    }
    return c;
}

/* Baked colours: header, empty property list, header, count, RGBA per vertex. */
static const uint8_t *baked_colors(const builder *b, int32_t ref, size_t want) {
    ue_reader r;
    ue_props p;
    size_t end;
    int32_t n;
    if (ref <= 0 || !ue_object_open(b->map, (size_t)ref - 1, &r, &end) || !ue_props_read(b->map, &r, end, &p))
        return NULL;
    ue_props_free(&p);
    if (!ue_read_swat_header(&r, NULL, NULL) || !ue_read_compact_index(&r, &n) || n < 0 || (size_t)n != want ||
        r.pos + (size_t)n * 4 > end)
        return NULL;
    return r.data + r.pos;
}

int32_t scene_region_zone(const ue_package *pkg, const ue_props *p) {
    const ue_prop *q = ue_prop_find(p, "Region");
    ue_reader r;
    ue_props in;
    int32_t z = 0;
    if (!q)
        return 0;
    ue_reader_init(&r, pkg->owned_data, pkg->data_size);
    if (ue_seek(&r, q->start) && ue_props_read(pkg, &r, q->start + q->size, &in)) {
        ue_prop_ref(&in, "Zone", &z);
        ue_props_free(&in);
    }
    return z;
}

static float mesh_min_x(const s4g_static_mesh *mesh, float pivot, float scale) {
    float m = 0.f;
    size_t i;
    for (i = 0; i < mesh->vertex_count; i++)
        m = fminf(m, (mesh->positions[i].x - pivot) * scale);
    return m;
}

/* Doors that start open: swing the leaf 90 degrees about its hinge, which is at the mesh's -X edge. The game
   does this with a skeletal animation, so the exact angle is an assumption. */
static void open_door(int position, const s4g_static_mesh *mesh, const float pivot[3], const float scale[3], float loc[3],
                      int32_t rot[3]) {
    float hinge = mesh_min_x(mesh, pivot[0], scale[0]), x0[3], x1[3], y[3], z[3];
    int k;
    rot_axes(rot, x0, y, z);
    rot[1] += position == 1 ? -16384 : 16384; /* 1 = towards local -Y (left), 2 = right */
    rot_axes(rot, x1, y, z);
    for (k = 0; k < 3; k++)
        loc[k] += (x0[k] - x1[k]) * hinge;
}

/* side: 0 = the whole actor, -1 / 1 = one leaf of a double door. */
static void add_mesh(builder *b, size_t ei, const ue_props *p, const class_info *ci, int side) {
    float loc[3], pivot[3] = {0, 0, 0}, s3[3], x[3], y[3], z[3], scale = ci->scale;
    int32_t rot[3] = {0, 0, 0}, ref = 0;
    int hidden = ci->hidden, dt = ci->draw_type, no_door = ci->no_door, door_position = 0, k, unlit = 0;
    int skins[16] = {0};
    s4g_obj mo;
    mesh_entry *m;
    const uint8_t *baked;
    const ue_prop *sk;
    uint32_t base;
    size_t i, s;
    light const *use[64];
    int use_count = 0;
    float amb[3] = {0, 0, 0}, center[3], outer = 0.f;

    if (!ue_prop_vec(p, "Location", loc))
        return;
    if (ue_prop_ref(p, "StaticMesh", &ref)) {
        if (!s4g_package_store_resolve(b->store, b->map, ref, &mo))
            return;
    } else if (side)
        mo = ci->leaf;
    else if (ci->has_mesh)
        mo = ci->mesh;
    else
        return;
    ue_prop_int(p, "bHidden", &hidden);
    ue_prop_int(p, "DrawType", &dt);
    ue_prop_int(p, "bNoDoor", &no_door);
    if (hidden || no_door || (dt >= 0 && dt != DT_STATIC_MESH))
        return;
    if (side) {
        /* hinges go to the outer edges of the stand-in mesh that covers the whole doorway */
        m = get_mesh(b, &ci->mesh);
        outer = m && m->ok ? mesh_min_x(&m->mesh, 0.f, 1.f) : 0.f;
    }
    m = get_mesh(b, &mo);
    if (!m || !m->ok) {
        b->sc->failed_meshes++;
        return;
    }
    memcpy(s3, ci->scale3d, sizeof(s3));
    ue_prop_float(p, "DrawScale", &scale);
    ue_prop_vec(p, "DrawScale3D", s3);
    ue_prop_vec(p, "PrePivot", pivot);
    ue_prop_rot(p, "Rotation", rot);
    ue_prop_int(p, "bUnlit", &unlit);
    if (ue_prop_int(p, "InitialPosition", &door_position) && door_position) {
        float total[3] = {scale * s3[0], scale * s3[1], scale * s3[2]};
        open_door(door_position, &m->mesh, pivot, total, loc, rot);
    }
    rot_axes(rot, x, y, z);
    if (side) {
        float shift = (outer - mesh_min_x(&m->mesh, 0.f, 1.f)) * scale * s3[0] * (float)-side;
        for (k = 0; k < 3; k++)
            loc[k] += x[k] * shift;
        if (side > 0) {
            rot[1] += 32768;
            rot_axes(rot, x, y, z);
        }
    }

    sk = ue_prop_find(p, "Skins");
    if (sk && sk->type == UE_PROP_ARRAY) {
        ue_reader r;
        int32_t n, q;
        ue_reader_init(&r, b->map->owned_data, b->map->data_size);
        if (ue_seek(&r, sk->start) && ue_read_compact_index(&r, &n))
            for (k = 0; k < n && k < 16 && ue_read_compact_index(&r, &q); k++)
                if (q)
                    skins[k] = s4g_materials_get(b->mats, b->map, q);
    }

    ref = 0;
    ue_prop_ref(p, "StaticMeshInstance", &ref);
    baked = baked_colors(b, ref, m->mesh.vertex_count);
    if (baked)
        b->sc->baked_instances++;
    else if (!unlit) {
        /* Movable props have no bake: use the same light model with one shadow ray per light. */
        scene_zone_ambient(b, scene_region_zone(b->map, p), amb);
        memcpy(center, loc, sizeof(center));
        center[2] += 8.f;
        for (k = 0; k < b->light_count && use_count < 64; k++) {
            float d[3];
            int c;
            for (c = 0; c < 3; c++)
                d[c] = b->lights[k].pos[c] - center[c];
            if (dot3(d, d) < b->lights[k].radius * b->lights[k].radius && !scene_world_blocks(b, center, b->lights[k].pos))
                use[use_count++] = &b->lights[k];
        }
    }

    base = (uint32_t)b->sc->vert_count;
    for (i = 0; i < m->mesh.vertex_count; i++) {
        const s4g_vec3 *sp = &m->mesh.positions[i], *sn = &m->mesh.normals[i];
        float q[3], n[3], len;
        s4g_vertex v;
        q[0] = (sp->x - pivot[0]) * scale * s3[0];
        q[1] = (sp->y - pivot[1]) * scale * s3[1];
        q[2] = (sp->z - pivot[2]) * scale * s3[2];
        n[0] = s3[0] ? sn->x / s3[0] : sn->x;
        n[1] = s3[1] ? sn->y / s3[1] : sn->y;
        n[2] = s3[2] ? sn->z / s3[2] : sn->z;
        for (k = 0; k < 3; k++) {
            v.pos[k] = loc[k] + q[0] * x[k] + q[1] * y[k] + q[2] * z[k];
            v.normal[k] = n[0] * x[k] + n[1] * y[k] + n[2] * z[k];
        }
        len = sqrtf(dot3(v.normal, v.normal));
        for (k = 0; k < 3 && len > 0.f; k++)
            v.normal[k] /= len;
        v.uv[0] = m->mesh.uvs[i * 2];
        v.uv[1] = m->mesh.uvs[i * 2 + 1];
        v.lm[0] = v.lm[1] = -1.f;
        v.color[3] = 255;
        if (baked)
            memcpy(v.color, baked + i * 4, 3);
        else if (unlit)
            v.color[0] = v.color[1] = v.color[2] = 128;
        else {
            float c[3];
            int j;
            memcpy(c, amb, sizeof(c));
            for (j = 0; j < use_count; j++) {
                float a = scene_light_at(use[j], v.pos, v.normal);
                for (k = 0; k < 3; k++)
                    c[k] += use[j]->rgb[k] * a;
            }
            for (k = 0; k < 3; k++)
                v.color[k] = (uint8_t)(fminf(c[k], 1.f) * 255.f);
        }
        scene_add_vertex(b, &v);
    }
    for (s = 0; s < m->mesh.section_count; s++) {
        const s4g_mesh_section *sec = &m->mesh.sections[s];
        int mat = s < 16 && skins[s] ? skins[s] : m->materials[s];
        for (i = 0; i < sec->tri_count; i++) {
            size_t o = (size_t)sec->first_index + i * 3;
            if (o + 2 >= m->mesh.index_count || m->mesh.indices[o] >= m->mesh.vertex_count ||
                m->mesh.indices[o + 1] >= m->mesh.vertex_count || m->mesh.indices[o + 2] >= m->mesh.vertex_count)
                break;
            scene_add_triangle(b, mat, 0, base + m->mesh.indices[o], base + m->mesh.indices[o + 1], base + m->mesh.indices[o + 2]);
        }
    }
    if (!strcmp(ue_package_class_name(b->map, b->map->exports[ei].class_index), "StaticMeshActor"))
        b->sc->mesh_actors++;
    else
        b->sc->prop_actors++;
}

void scene_add_actor(builder *b, size_t export_index, const ue_props *p) {
    const class_info *ci = get_class(b, b->map->exports[export_index].class_index);
    class_info own;
    int32_t leaf;
    if (!ci)
        return;
    if (ue_prop_ref(p, "OneOfDoubleDoorsSM", &leaf)) { /* set on the door itself */
        own = *ci;
        own.has_leaf = s4g_package_store_resolve(b->store, b->map, leaf, &own.leaf);
        ci = &own;
    }
    if (ci->has_leaf && ci->has_mesh) {
        add_mesh(b, export_index, p, ci, -1);
        add_mesh(b, export_index, p, ci, 1);
    } else
        add_mesh(b, export_index, p, ci, 0);
}
