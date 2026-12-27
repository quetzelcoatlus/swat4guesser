#ifndef UE_STATIC_MESH_H
#define UE_STATIC_MESH_H

#include "unreal/package.h"

#include <stddef.h>
#include <stdint.h>

typedef struct s4g_vec3 {
    float x, y, z;
} s4g_vec3;

typedef struct s4g_mesh_section {
    uint16_t first_index, tri_count;
    int32_t material; /* object reference in the mesh's package */
} s4g_mesh_section;

typedef struct s4g_static_mesh {
    s4g_vec3 *positions;
    s4g_vec3 *normals;
    uint16_t *indices;
    size_t vertex_count;
    float *uvs;
    size_t index_count;
    s4g_mesh_section *sections;
    size_t section_count;
} s4g_static_mesh;

void s4g_static_mesh_free(s4g_static_mesh *mesh);

int s4g_static_mesh_load_export(const ue_package *pkg, size_t export_index, s4g_static_mesh *out);

/* Export index of the mesh called prefer_name (may be NULL), else of the largest one, or -1. */
int s4g_static_mesh_find(const ue_package *pkg, const char *prefer_name);

#endif
