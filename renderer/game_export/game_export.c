#include "game_export/game_export.h"

#include "game_export/exporter.h"
#include "graphics/image_file.h"
#include "unreal/object.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CUT_ABOVE_FLOOR 135.f
#define PLAN_MAX_PX 1600

static void stage(const exporter *e, const char *name) {
    static clock_t last;
    clock_t now = clock();
    if (e->opt->verbose)
        fprintf(stderr, "  %-10s %.1f s\n", name, (double)(now - last) / CLOCKS_PER_SEC);
    last = now;
}

static void json_string(FILE *f, const char *s) {
    fputc('"', f);
    for (; *s; s++) {
        if (*s == '"' || *s == '\\')
            fputc('\\', f);
        if ((unsigned char)*s >= 0x20)
            fputc(*s, f);
    }
    fputc('"', f);
}

static void level_title(const ue_package *map, char *out, size_t cap) {
    size_t i;
    out[0] = '\0';
    for (i = 0; i < map->export_count && !out[0]; i++) {
        ue_props p;
        const ue_prop *q;
        if (strcmp(ue_package_class_name(map, map->exports[i].class_index), "LevelInfo") || !ue_object_props(map, i, &p))
            continue;
        q = ue_prop_find(&p, "Title");
        if (q && q->type == UE_PROP_STR) {
            ue_reader r;
            int32_t n;
            ue_reader_init(&r, map->owned_data, map->data_size);
            if (ue_seek(&r, q->start) && ue_read_compact_index(&r, &n) && n > 0 && (size_t)n < cap && r.pos + (size_t)n <= map->data_size) {
                memcpy(out, r.data + r.pos, (size_t)n);
                out[n] = '\0';
            }
        }
        ue_props_free(&p);
    }
}

static int write_plans(exporter *e, FILE *json) {
    float wx = e->max[0] - e->min[0], wy = e->max[1] - e->min[1];
    float px = (float)PLAN_MAX_PX / fmaxf(wx, wy);
    int w = (int)(wy * px + 0.5f), h = (int)(wx * px + 0.5f), i, ok = 1;
    s4g_target t;
    unsigned char *rgb = (unsigned char *)malloc((size_t)w * (size_t)h * 3);
    if (!rgb || !s4g_target_init(&t, w, h, 8)) {
        free(rgb);
        return 0;
    }
    fprintf(json, "  \"bounds\": [%.1f, %.1f, %.1f, %.1f],\n  \"floors\": [", e->min[0], e->max[0], e->min[1], e->max[1]);
    for (i = 0; i < e->floor_count && ok; i++) {
        s4g_camera cam;
        char path[1024];
        float cut = e->floor_top[i] + CUT_ABOVE_FLOOR;
        memset(&cam, 0, sizeof(cam));
        if (i + 1 < e->floor_count)
            cut = fminf(cut, e->floor_low[i + 1] - 12.f);
        cam.plan = 1;
        cam.pos[0] = (e->min[0] + e->max[0]) * 0.5f;
        cam.pos[1] = (e->min[1] + e->max[1]) * 0.5f;
        cam.pos[2] = cut + 100.f;
        cam.half_x = wx * 0.5f;
        cam.half_y = wy * 0.5f;
        cam.cut_z = cut;
        cam.floor_z = e->floor_low[i] - 20.f;
        s4g_session_render(e->ses, &t, &cam, rgb, NULL);
        snprintf(path, sizeof(path), "%s/floor%d.jpg", e->opt->game_dir, i);
        ok = s4g_write_image(path, w, h, rgb);
        fprintf(json, "%s\n    {\"z\": %.1f, \"cut\": %.1f, \"image\": \"floor%d.jpg\", \"w\": %d, \"h\": %d}", i ? "," : "", e->floors[i], cut, i, w, h);
    }
    fprintf(json, "\n  ],\n");
    s4g_target_free(&t);
    free(rgb);
    return ok;
}

static int write_frames(exporter *e, FILE *json) {
    int w = (int)e->opt->width, h = (int)e->opt->height, want = (int)e->opt->game_frames, n = 0, tries = 0, ok = 1;
    s4g_target t, probe;
    spot *spots = (spot *)calloc((size_t)want + 1, sizeof(spot));
    unsigned char *rgb = (unsigned char *)malloc((size_t)w * (size_t)h * 3);
    memset(&t, 0, sizeof(t));
    memset(&probe, 0, sizeof(probe));
    if (!spots || !rgb || !s4g_target_init(&t, w, h, 8) || !s4g_target_init(&probe, PROBE_W, PROBE_H, 0)) {
        free(spots);
        free(rgb);
        return 0;
    }
    fprintf(json, "  \"frames\": [");
    while (n < want && ok && tries++ < want * 20) {
        spot best, c;
        float best_d = -1.f;
        int k;
        /* best of several random candidates, measured by distance to the spots already taken */
        for (k = 0; k < 10; k++)
            if (spot_random(e, &c)) {
                float d = spot_distance(&c, spots, n);
                if (d > best_d) {
                    best_d = d;
                    best = c;
                }
            }
        if (best_d < 0.f || !spot_pick_direction(e, &probe, &best))
            continue;
        {
            s4g_camera cam;
            char path[1024];
            memset(&cam, 0, sizeof(cam));
            memcpy(cam.pos, best.eye, sizeof(cam.pos));
            cam.yaw_deg = best.yaw;
            cam.pitch_deg = best.pitch;
            cam.fov_deg = e->opt->fov_deg;
            cam.sky = 1;
            s4g_session_render(e->ses, &t, &cam, rgb, NULL);
            snprintf(path, sizeof(path), "%s/frame%02d.jpg", e->opt->game_dir, n);
            ok = s4g_write_image(path, w, h, rgb);
            fprintf(json, "%s\n    {\"image\": \"frame%02d.jpg\", \"x\": %.1f, \"y\": %.1f, \"z\": %.1f, \"floor\": %d, \"yaw\": %.1f}", n ? "," : "", n,
                    best.eye[0], best.eye[1], best.floor_z, nav_nearest_floor(e, best.floor_z), best.yaw);
            spots[n++] = best;
        }
    }
    fprintf(json, "\n  ]\n");
    printf("%s: %d frames in %d tries, %zu links, %d floors\n", e->opt->map_relpath, n, tries, e->link_count, e->floor_count);
    s4g_target_free(&t);
    s4g_target_free(&probe);
    free(spots);
    free(rgb);
    return ok && n == want;
}

int s4g_export_game(const s4g_options *opt) {
    exporter e;
    char path[1024], title[128];
    FILE *json = NULL;
    int ok = 0;
    memset(&e, 0, sizeof(e));
    e.opt = opt;
    e.rng = opt->seed * 2654435761u + 1u;
    e.ses = s4g_session_open(opt);
    if (!e.ses)
        return 0;
    e.sc = s4g_session_scene(e.ses);
    stage(&e, "load");
    if (!nav_load_links(&e) || !nav_measure_height(&e)) {
        fprintf(stderr, "No usable navigation links in %s\n", opt->map_relpath);
        goto done;
    }
    nav_find_floors(&e);
    stage(&e, "navigation");
    snprintf(path, sizeof(path), "%s/map.json", opt->game_dir);
    json = fopen(path, "wb");
    if (!json) {
        fprintf(stderr, "Cannot write %s\n", path);
        goto done;
    }
    level_title(s4g_session_map(e.ses), title, sizeof(title));
    fprintf(json, "{\n  \"title\": ");
    json_string(json, title);
    fprintf(json, ",\n");
    ok = write_plans(&e, json);
    stage(&e, "plans");
    ok = ok && write_frames(&e, json);
    stage(&e, "frames");
    fprintf(json, "}\n");
done:
    if (json)
        fclose(json);
    free(e.nav);
    free(e.is_nav);
    free(e.links);
    s4g_session_close(e.ses);
    return ok;
}
