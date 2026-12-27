#ifndef MATERIALS_H
#define MATERIALS_H

#include "unreal/package_store.h"

typedef enum s4g_blend { S4G_BLEND_OPAQUE = 0, S4G_BLEND_MASKED, S4G_BLEND_ALPHA, S4G_BLEND_ADD, S4G_BLEND_MODULATE } s4g_blend;

typedef struct s4g_material {
    const ue_package *pkg; /* identity of the source object */
    size_t index;
    char name[64];
    unsigned diffuse;  /* GL texture, 0 = missing */
    unsigned emissive; /* GL texture or 0 */
    unsigned opacity;  /* GL texture whose alpha drives blending, or 0 */
    s4g_blend blend;
    int two_sided;
    int invisible;
} s4g_material;

typedef struct s4g_material_set s4g_material_set;

/* Requires a current GL context. */
s4g_material_set *s4g_materials_create(s4g_package_store *store);
void s4g_materials_destroy(s4g_material_set *m);
/* Returns a material id; id 0 is the fallback for unresolved references. */
int s4g_materials_get(s4g_material_set *m, const ue_package *pkg, int32_t ref);
const s4g_material *s4g_materials_at(const s4g_material_set *m, int id);
void s4g_materials_stats(const s4g_material_set *m, int *textures_ok, int *textures_failed);

#endif
