#include "unreal/static_mesh.h"

#include "unreal/object.h"
#include "unreal/reader.h"

#include <stdlib.h>
#include <string.h>

static int array_count(ue_reader *r, size_t elem, int32_t *n) {
    return ue_read_compact_index(r, n) && *n >= 0 && (size_t)*n * elem <= r->size - r->pos;
}

static int skip_array(ue_reader *r, size_t elem) {
    int32_t n;
    return array_count(r, elem, &n) && ue_skip(r, (size_t)n * elem);
}

void s4g_static_mesh_free(s4g_static_mesh *mesh) {
    if (!mesh)
        return;
    free(mesh->positions);
    free(mesh->normals);
    free(mesh->uvs);
    free(mesh->indices);
    free(mesh->sections);
    memset(mesh, 0, sizeof(*mesh));
}

/* Materials is an array of tagged structs, one per section. */
static void read_materials(const ue_package *pkg, const ue_props *props, s4g_static_mesh *out) {
    const ue_prop *q = ue_prop_find(props, "Materials");
    ue_reader r;
    int32_t n, i;
    if (!q)
        return;
    ue_reader_init(&r, pkg->owned_data, pkg->data_size);
    if (!ue_seek(&r, q->start) || !array_count(&r, 1, &n))
        return;
    for (i = 0; i < n && (size_t)i < out->section_count; i++) {
        ue_props m;
        if (!ue_props_read(pkg, &r, q->start + q->size, &m))
            return;
        ue_prop_ref(&m, "Material", &out->sections[i].material);
        ue_props_free(&m);
    }
}

static int load_body(const ue_package *pkg, ue_reader *r, const ue_props *props, s4g_static_mesh *out) {
    int32_t n, i, k, sets, rev;
    int version;

    if (!ue_skip(r, 41) || !ue_read_swat_header(r, NULL, &version) || !array_count(r, 14, &n))
        return 0;
    out->sections = (s4g_mesh_section *)calloc((size_t)n + 1, sizeof(*out->sections));
    if (!out->sections)
        return 0;
    out->section_count = (size_t)n;
    for (i = 0; i < n; i++) {
        s4g_mesh_section *s = &out->sections[i];
        if (!ue_skip(r, 4) || !ue_read_u16_le(r, &s->first_index) || !ue_skip(r, 4) || !ue_read_u16_le(r, &s->tri_count) ||
            !ue_skip(r, 2))
            return 0;
    }
    read_materials(pkg, props, out);

    if (!ue_skip(r, 25) || !ue_read_swat_header(r, NULL, NULL) || !array_count(r, 24, &n) || n < 3)
        return 0;
    out->vertex_count = (size_t)n;
    out->positions = (s4g_vec3 *)malloc((size_t)n * sizeof(s4g_vec3));
    out->normals = (s4g_vec3 *)malloc((size_t)n * sizeof(s4g_vec3));
    out->uvs = (float *)calloc((size_t)n * 2, sizeof(float));
    if (!out->positions || !out->normals || !out->uvs)
        return 0;
    for (i = 0; i < n; i++)
        if (!ue_read_f32_le(r, &out->positions[i].x) || !ue_read_f32_le(r, &out->positions[i].y) ||
            !ue_read_f32_le(r, &out->positions[i].z) || !ue_read_f32_le(r, &out->normals[i].x) ||
            !ue_read_f32_le(r, &out->normals[i].y) || !ue_read_f32_le(r, &out->normals[i].z))
            return 0;
    if (!ue_read_i32_le(r, &rev) || (version >= 1 && !skip_array(r, 24)))
        return 0;
    if (!skip_array(r, 4) || !ue_read_i32_le(r, &rev) || !skip_array(r, 4) || !ue_read_i32_le(r, &rev))
        return 0; /* colour and alpha streams */

    if (!array_count(r, 1, &sets))
        return 0;
    for (k = 0; k < sets; k++) {
        if (!array_count(r, 8, &n))
            return 0;
        for (i = 0; i < n; i++) {
            float u, v;
            if (!ue_read_f32_le(r, &u) || !ue_read_f32_le(r, &v))
                return 0;
            if (k == 0 && (size_t)i < out->vertex_count) {
                out->uvs[i * 2] = u;
                out->uvs[i * 2 + 1] = v;
            }
        }
        if (!ue_skip(r, 8))
            return 0;
    }

    if (!array_count(r, 2, &n) || n < 3)
        return 0;
    out->indices = (uint16_t *)malloc((size_t)n * sizeof(uint16_t));
    if (!out->indices)
        return 0;
    out->index_count = (size_t)n;
    for (i = 0; i < n; i++)
        if (!ue_read_u16_le(r, &out->indices[i]))
            return 0;
    return 1;
}

int s4g_static_mesh_load_export(const ue_package *pkg, size_t export_index, s4g_static_mesh *out) {
    ue_reader r;
    ue_props props;
    size_t end;
    int ok;

    if (!pkg || !out)
        return 0;
    memset(out, 0, sizeof(*out));
    if (!ue_object_open(pkg, export_index, &r, &end) || !ue_props_read(pkg, &r, end, &props))
        return 0;
    ok = load_body(pkg, &r, &props, out) && r.pos <= end;
    ue_props_free(&props);
    if (!ok)
        s4g_static_mesh_free(out);
    return ok;
}

int s4g_static_mesh_find(const ue_package *pkg, const char *prefer_name) {
    size_t i;
    long hit = -1;
    long named = -1;

    for (i = 0; i < pkg->export_count; i++) {
        const ue_export *e = &pkg->exports[i];
        const char *class_name;
        s4g_static_mesh tmp;

        class_name = ue_package_class_name(pkg, e->class_index);
        if (!class_name || strcmp(class_name, "StaticMesh") != 0)
            continue;
        if (e->serial_size <= 0)
            continue;
        if (!s4g_static_mesh_load_export(pkg, i, &tmp))
            continue;
        s4g_static_mesh_free(&tmp);

        if (prefer_name && ue_package_name(pkg, e->name_index) &&
            strcmp(ue_package_name(pkg, e->name_index), prefer_name) == 0)
            named = (long)i;
        if (hit < 0 || e->serial_size > pkg->exports[hit].serial_size)
            hit = (long)i;
    }
    return named >= 0 ? named : hit;
}
