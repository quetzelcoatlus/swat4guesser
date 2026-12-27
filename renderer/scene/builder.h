#ifndef SCENE_BUILDER_H
#define SCENE_BUILDER_H

/* Shared by the files that build a scene. Not for use outside scene/. */

#include "scene/scene.h"
#include "unreal/object.h"
#include "unreal/static_mesh.h"
#include "unreal/world.h"

typedef struct light {
    float pos[3], dir[3], rgb[3], radius, cone;
    int spot;
} light;

typedef struct class_info {
    int32_t class_ref;
    int has_mesh, has_leaf, draw_type, hidden, no_door;
    s4g_obj mesh, leaf; /* leaf: one half of a double door, drawn instead of `mesh` */
    float scale, scale3d[3];
} class_info;

typedef struct mesh_entry {
    s4g_obj obj;
    s4g_static_mesh mesh;
    int ok;
    int *materials;
} mesh_entry;

typedef struct builder {
    s4g_scene *sc;
    s4g_package_store *store;
    s4g_material_set *mats;
    const ue_package *map;
    ue_world world;
    light *lights;
    int light_count;
    int *light_of_export;
    class_info *classes;
    size_t class_count;
    mesh_entry *meshes;
    size_t mesh_count, mesh_cap;
    int oom;
} builder;

/* scene.c */
uint32_t scene_add_vertex(builder *b, const s4g_vertex *v);
void scene_add_triangle(builder *b, int material, int two_sided, uint32_t i0, uint32_t i1, uint32_t i2);

/* lighting.c */
int scene_load_lights(builder *b);
/* Share of a light that reaches point p with normal n, without shadows. */
float scene_light_at(const light *l, const float p[3], const float n[3]);
void scene_zone_ambient(builder *b, int32_t zone_ref, float o[3]);
int scene_world_blocks(const builder *b, const float a[3], const float t[3]);

/* world_geometry.c */
int scene_add_world(builder *b);

/* actors.c */
void scene_add_actor(builder *b, size_t export_index, const ue_props *p);
int32_t scene_region_zone(const ue_package *pkg, const ue_props *p);

#endif
