#include "commands/commands.h"

#include "graphics/image_file.h"
#include "graphics/map_session.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEG (3.14159265358979f / 180.f)

static int choose_view(const s4g_options *opt, const s4g_scene *sc, s4g_view *v) {
    int kind = opt->camera_mode == S4G_CAMERA_EDITOR;
    size_t i, n = 0, want;
    memset(v, 0, sizeof(*v));
    if (opt->have_pos) {
        memcpy(v->pos, opt->pos, sizeof(v->pos));
        snprintf(v->label, sizeof(v->label), "explicit position");
        return 1;
    }
    if (opt->camera_mode == S4G_CAMERA_OVERVIEW) {
        float dx = (sc->max[0] - sc->min[0]) * 0.5f, dy = (sc->max[1] - sc->min[1]) * 0.5f;
        float dist = fminf(sqrtf(dx * dx + dy * dy) * 1.2f, 9000.f);
        v->yaw_deg = opt->overview_yaw_deg;
        v->pitch_deg = -opt->overview_pitch_deg;
        v->pos[0] = (sc->min[0] + sc->max[0]) * 0.5f - cosf(v->yaw_deg * DEG) * cosf(v->pitch_deg * DEG) * dist;
        v->pos[1] = (sc->min[1] + sc->max[1]) * 0.5f - sinf(v->yaw_deg * DEG) * cosf(v->pitch_deg * DEG) * dist;
        v->pos[2] = (sc->min[2] + sc->max[2]) * 0.5f - sinf(v->pitch_deg * DEG) * dist;
        snprintf(v->label, sizeof(v->label), "overview");
        return 1;
    }
    for (i = 0; i < sc->view_count; i++)
        n += sc->views[i].kind == kind;
    if (!n)
        return 0;
    want = opt->seed % n;
    for (i = 0; i < sc->view_count; i++)
        if (sc->views[i].kind == kind && want-- == 0) {
            *v = sc->views[i];
            return 1;
        }
    return 0;
}

int s4g_render_map(const s4g_options *opt) {
    s4g_session *s = s4g_session_open(opt);
    const s4g_scene *sc;
    s4g_target t;
    s4g_view v;
    s4g_camera cam;
    unsigned char *rgb = NULL;
    int ok = 0, w = (int)opt->width, h = (int)opt->height, tok, tfail;
    if (!s)
        return 0;
    memset(&t, 0, sizeof(t));
    memset(&cam, 0, sizeof(cam));
    sc = s4g_session_scene(s);
    if (!choose_view(opt, sc, &v)) {
        fprintf(stderr, "No camera of the requested kind in this map\n");
        goto done;
    }
    memcpy(cam.pos, v.pos, sizeof(cam.pos));
    cam.yaw_deg = v.yaw_deg + opt->look_yaw_add;
    cam.pitch_deg = v.pitch_deg + opt->look_pitch_add;
    cam.fov_deg = opt->fov_deg;
    cam.sky = opt->camera_mode != S4G_CAMERA_OVERVIEW;
    rgb = (unsigned char *)malloc((size_t)w * (size_t)h * 3);
    if (!rgb || !s4g_target_init(&t, w, h, 8))
        goto done;
    s4g_session_render(s, &t, &cam, rgb, NULL);
    ok = s4g_write_image(opt->out_path, w, h, rgb);
    if (!ok)
        fprintf(stderr, "Image export failed: %s\n", opt->out_path);
    else {
        s4g_materials_stats(s4g_session_materials(s), &tok, &tfail);
        printf("Wrote %s (%dx%d) from %s at (%.0f, %.0f, %.0f) yaw %.0f pitch %.0f\n", opt->out_path, w, h, v.label, cam.pos[0],
               cam.pos[1], cam.pos[2], cam.yaw_deg, cam.pitch_deg);
        printf("  world tris %d, mesh actors %d, props %d, baked instances %d, failed meshes %d, textures %d ok / %d failed, views %zu\n",
               sc->bsp_tris, sc->mesh_actors, sc->prop_actors, sc->baked_instances, sc->failed_meshes, tok, tfail, sc->view_count);
    }
done:
    free(rgb);
    s4g_target_free(&t);
    s4g_session_close(s);
    return ok;
}
