#ifndef MAP_SESSION_H
#define MAP_SESSION_H

#include "graphics/map_renderer.h"
#include "options.h"
#include "unreal/package.h"

/* A loaded map that can be rendered any number of times. */
typedef struct s4g_session s4g_session;

typedef struct s4g_target {
    unsigned fbo_ms, fbo, rb_ms[2], rb[2];
    int w, h;
} s4g_target;

s4g_session *s4g_session_open(const s4g_options *opt);
void s4g_session_close(s4g_session *s);
const s4g_scene *s4g_session_scene(const s4g_session *s);
const s4g_material_set *s4g_session_materials(const s4g_session *s);
const ue_package *s4g_session_map(const s4g_session *s);

int s4g_target_init(s4g_target *t, int w, int h, int samples);
void s4g_target_free(s4g_target *t);

/* Writes w*h*3 bytes, bottom row first, with the display ramp applied. `depth` is optional: w*h distances
   along the view axis, 1e9 where nothing was drawn. It needs a target created with samples = 0. */
void s4g_session_render(s4g_session *s, const s4g_target *t, const s4g_camera *cam, unsigned char *rgb, float *depth);

#endif
