#ifndef MAP_RENDERER_H
#define MAP_RENDERER_H

#include "scene/materials.h"
#include "scene/scene.h"

/* Shaders and draw order for one scene. Uses the framebuffer that is bound. */

#define S4G_Z_NEAR 4.f
#define S4G_Z_FAR 60000.f

typedef struct s4g_camera {
    float pos[3];
    float yaw_deg, pitch_deg, fov_deg;
    int sky;
    int solid_only; /* skip blended surfaces: much faster, for probing a view */
    /* Plan view: straight down, screen up = +X, screen right = +Y. */
    int plan;
    float half_x, half_y; /* world half extents along X and Y */
    float cut_z;          /* geometry above this is removed */
    float floor_z;        /* geometry below this fades out */
} s4g_camera;

typedef struct s4g_draw_tri {
    uint32_t v[3];
    int material, two_sided;
    float depth;
} s4g_draw_tri;

typedef struct s4g_map_renderer {
    unsigned prog, vao, vbo, ibo, lightmap;
    int u_mvp, u_has_d, u_has_e, u_has_o, u_mode, u_exposure, u_plan, u_cut, u_floor;
    s4g_draw_tri *tris;
    uint32_t *idx; /* staging for index uploads */
    size_t count, solid; /* tris[0..solid) are opaque or masked */
} s4g_map_renderer;

int s4g_map_renderer_init(s4g_map_renderer *r, const s4g_scene *sc, const s4g_material_set *mats);
void s4g_map_renderer_free(s4g_map_renderer *r);
/* `eye` is separate from the camera because the sky is drawn from its own place. */
void s4g_map_renderer_draw(s4g_map_renderer *r, const s4g_scene *sc, const s4g_material_set *mats, const float eye[3],
                           const s4g_camera *cam, float aspect, float exposure);

#endif
