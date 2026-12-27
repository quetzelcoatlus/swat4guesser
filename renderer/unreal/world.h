#ifndef UE_WORLD_H
#define UE_WORLD_H

#include "unreal/package.h"

/* World BSP (largest Model export), decoded sequentially from its serialised layout. */

typedef struct ue_bsp_node {
    float plane[4];
    int32_t surf, section, first_vert, light_map;
    int num_verts;
} ue_bsp_node;

typedef struct ue_bsp_surf {
    int32_t material, normal;
    uint32_t flags;
} ue_bsp_surf;

typedef struct ue_bsp_vert {
    float pos[3], uv[2], lm[2], normal[3];
} ue_bsp_vert;

typedef struct ue_bsp_section {
    ue_bsp_vert *verts;
    int32_t vert_count, material;
} ue_bsp_section;

/* One light's 1-bit shadow mask over part of a lightmap (LSB first). */
typedef struct ue_shadow_mask {
    int32_t light_ref;
    const uint8_t *bits;
    int32_t byte_count, w, h, stride, x0, y0;
} ue_shadow_mask;

typedef struct ue_lightmap {
    int32_t surf, zone, w, h;
    float m[16]; /* world to texel, row-vector convention */
    float base[3], ax[3], ay[3];
    ue_shadow_mask *masks;
    int32_t mask_count;
} ue_lightmap;

typedef struct ue_world {
    float (*vectors)[3];
    int32_t vector_count;
    ue_bsp_node *nodes;
    int32_t node_count;
    ue_bsp_surf *surfs;
    int32_t surf_count;
    int32_t *zone_actors;
    int32_t zone_count;
    ue_bsp_section *sections;
    int32_t section_count;
    ue_lightmap *lightmaps;
    int32_t lightmap_count;
} ue_world;

int ue_world_load(const ue_package *map_pkg, ue_world *out);
void ue_world_free(ue_world *w);

#endif
