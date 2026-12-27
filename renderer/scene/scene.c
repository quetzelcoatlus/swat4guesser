#include "scene/scene.h"

#include "scene/builder.h"
#include "scene/vector.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t scene_add_vertex(builder *b, const s4g_vertex *v) {
    s4g_scene *s = b->sc;
    int k;
    if (s->vert_count == s->vert_cap) {
        size_t cap = s->vert_cap ? s->vert_cap * 2 : 1u << 18;
        s4g_vertex *n = (s4g_vertex *)realloc(s->verts, cap * sizeof(*n));
        if (!n) {
            b->oom = 1;
            return 0;
        }
        s->verts = n;
        s->vert_cap = cap;
    }
    for (k = 0; k < 3; k++) {
        s->min[k] = fminf(s->min[k], v->pos[k]);
        s->max[k] = fmaxf(s->max[k], v->pos[k]);
    }
    s->verts[s->vert_count] = *v;
    return (uint32_t)s->vert_count++;
}

/* Orient every triangle to agree with its vertex normals, so culling is uniform. */
void scene_add_triangle(builder *b, int material, int two_sided, uint32_t i0, uint32_t i1, uint32_t i2) {
    s4g_scene *s = b->sc;
    const s4g_vertex *p0, *p1, *p2;
    float e1[3], e2[3], n[3], m[3];
    s4g_tri *t;
    int k;
    if (b->oom)
        return;
    if (s->tri_count == s->tri_cap) {
        size_t cap = s->tri_cap ? s->tri_cap * 2 : 1u << 18;
        s4g_tri *q = (s4g_tri *)realloc(s->tris, cap * sizeof(*q));
        if (!q) {
            b->oom = 1;
            return;
        }
        s->tris = q;
        s->tri_cap = cap;
    }
    p0 = &s->verts[i0];
    p1 = &s->verts[i1];
    p2 = &s->verts[i2];
    for (k = 0; k < 3; k++) {
        e1[k] = p1->pos[k] - p0->pos[k];
        e2[k] = p2->pos[k] - p0->pos[k];
        m[k] = p0->normal[k] + p1->normal[k] + p2->normal[k];
    }
    cross3(e1, e2, n);
    t = &s->tris[s->tri_count++];
    t->material = material;
    t->two_sided = two_sided;
    t->v[0] = i0;
    t->v[1] = dot3(n, m) < 0.f ? i2 : i1;
    t->v[2] = dot3(n, m) < 0.f ? i1 : i2;
}

static void add_view(builder *b, size_t ei, const char *cls, const ue_props *p, int kind) {
    s4g_scene *s = b->sc;
    s4g_view v;
    int32_t rot[3] = {0, 0, 0};
    memset(&v, 0, sizeof(v));
    if (!ue_prop_vec(p, "Location", v.pos) || (!ue_prop_rot(p, "Rotation", rot) && kind == 1))
        return; /* editor cameras without a rotation are the orthographic viewports */
    snprintf(v.label, sizeof(v.label), "%s %s", cls, ue_package_name(b->map, b->map->exports[ei].name_index));
    v.kind = kind;
    v.pitch_deg = (float)(int16_t)rot[0] * 360.f / 65536.f;
    v.yaw_deg = (float)(int16_t)rot[1] * 360.f / 65536.f;
    v.zone_ref = scene_region_zone(b->map, p);
    if (kind == 0)
        v.pos[2] += 52.f; /* capsule centre to eye */
    if (s->view_count == s->view_cap) {
        s4g_view *n = (s4g_view *)realloc(s->views, (s->view_cap ? s->view_cap * 2 : 64) * sizeof(*n));
        if (!n)
            return;
        s->view_cap = s->view_cap ? s->view_cap * 2 : 64;
        s->views = n;
    }
    s->views[s->view_count++] = v;
}

int s4g_scene_build(s4g_scene *sc, s4g_package_store *store, s4g_material_set *mats, const ue_package *map, int verbose) {
    builder b;
    size_t i;
    int ok = 0, k;

    memset(sc, 0, sizeof(*sc));
    memset(&b, 0, sizeof(b));
    for (k = 0; k < 3; k++) {
        sc->min[k] = 1e9f;
        sc->max[k] = -1e9f;
    }
    b.sc = sc;
    b.store = store;
    b.mats = mats;
    b.map = map;
    if (!ue_world_load(map, &b.world) || !scene_load_lights(&b) || !scene_add_world(&b))
        goto done;
    if (verbose)
        fprintf(stderr, "World: %d nodes, %d surfaces, %d lightmaps, %d triangles, %d lights\n", b.world.node_count,
                b.world.surf_count, b.world.lightmap_count, sc->bsp_tris, sc->lights);

    for (i = 0; i < map->export_count && !b.oom; i++) {
        const ue_export *e = &map->exports[i];
        const char *cls;
        ue_props p;
        if (!(e->object_flags & 0x02000000u) || e->serial_size <= 0)
            continue;
        cls = ue_package_class_name(map, e->class_index);
        if (!ue_object_props(map, i, &p)) {
            if (verbose)
                fprintf(stderr, "  actor not parsed: %s %s\n", cls, ue_package_name(map, e->name_index));
            continue;
        }
        if (ue_actor_deleted(&p)) {
            ue_props_free(&p);
            continue;
        }
        if (!strcmp(cls, "SwatMPStartPoint") || !strcmp(cls, "SwatPlayerStart") || !strcmp(cls, "PlayerStart"))
            add_view(&b, i, cls, &p, 0);
        else if (!strcmp(cls, "Camera"))
            add_view(&b, i, cls, &p, 1);
        else if (!strcmp(cls, "SkyZoneInfo"))
            sc->has_sky = ue_prop_vec(&p, "Location", sc->sky_pos);
        else if (strcmp(cls, "MPSpawner")) /* game-mode objectives, not present in the default level */
            scene_add_actor(&b, i, &p);
        ue_props_free(&p);
    }
    ok = !b.oom && sc->tri_count > 0;

done:
    for (i = 0; i < b.mesh_count; i++) {
        s4g_static_mesh_free(&b.meshes[i].mesh);
        free(b.meshes[i].materials);
    }
    free(b.meshes);
    free(b.classes);
    free(b.lights);
    free(b.light_of_export);
    ue_world_free(&b.world);
    if (!ok)
        s4g_scene_free(sc);
    return ok;
}

void s4g_scene_free(s4g_scene *sc) {
    free(sc->verts);
    free(sc->tris);
    free(sc->lightmap);
    free(sc->views);
    memset(sc, 0, sizeof(*sc));
}
