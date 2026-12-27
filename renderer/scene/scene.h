#ifndef SCENE_H
#define SCENE_H

#include "unreal/package_store.h"
#include "scene/materials.h"

#include <stdint.h>

typedef struct s4g_vertex {
    float pos[3], normal[3], uv[2];
    float lm[2]; /* lightmap atlas UV, or negative to use `color` */
    uint8_t color[4];
} s4g_vertex;

typedef struct s4g_tri {
    int material;
    int two_sided;
    uint32_t v[3];
} s4g_tri;

typedef struct s4g_view {
    char label[96];
    float pos[3];
    float yaw_deg, pitch_deg;
    int kind; /* 0 = player spawn, 1 = editor camera */
    int32_t zone_ref;
} s4g_view;

typedef struct s4g_scene {
    s4g_vertex *verts;
    size_t vert_count, vert_cap;
    s4g_tri *tris;
    size_t tri_count, tri_cap;
    float *lightmap; /* RGB float atlas */
    int lightmap_w, lightmap_h;
    s4g_view *views;
    size_t view_count, view_cap;
    int has_sky;
    float sky_pos[3];
    float min[3], max[3];
    /* statistics */
    int bsp_tris, mesh_actors, prop_actors, baked_instances, failed_meshes, lights;
} s4g_scene;

int s4g_scene_build(s4g_scene *sc, s4g_package_store *store, s4g_material_set *mats, const ue_package *map, int verbose);
void s4g_scene_free(s4g_scene *sc);

#endif
