#include "game_export/exporter.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Choosing places to stand and directions to look. */

#define YAWS 12
#define EYE_HEIGHT 116.f /* SwatPawn defaults: CollisionHeight 68 + BaseEyeHeight 48 */

static float rnd(exporter *e) {
    e->rng ^= e->rng << 13;
    e->rng ^= e->rng >> 17;
    e->rng ^= e->rng << 5;
    return (float)(e->rng >> 8) / 16777216.f;
}

int spot_random(exporter *e, spot *s) {
    float want = rnd(e) * e->total_len, t = rnd(e), z;
    const nav_link *l = e->links;
    size_t i;
    for (i = 0; i + 1 < e->link_count && want > e->links[i].len; i++)
        want -= e->links[i].len;
    l = &e->links[i];
    s->eye[0] = l->a[0] + (l->b[0] - l->a[0]) * t;
    s->eye[1] = l->a[1] + (l->b[1] - l->a[1]) * t;
    z = l->a[2] + (l->b[2] - l->a[2]) * t;
    s->floor_z = nav_floor_below(e, s->eye[0], s->eye[1], z + 10.f);
    /* the surface has to be the one the link runs on, not a table top or a hole */
    if (fabsf(z - e->nav_height - s->floor_z) > 45.f)
        return 0;
    s->eye[2] = s->floor_z + EYE_HEIGHT;
    return 1;
}

typedef struct look {
    float yaw, pitch, score;
} look;

static int cmp_look(const void *a, const void *b) {
    float x = ((const look *)a)->score, y = ((const look *)b)->score;
    return x > y ? -1 : x < y;
}

/* Render small probes all around and keep a direction that shows more than a wall. */
int spot_pick_direction(exporter *e, const s4g_target *probe, spot *s) {
    static unsigned char rgb[PROBE_W * PROBE_H * 3];
    static float depth[PROBE_W * PROBE_H];
    look ok[YAWS];
    float start = rnd(e) * 360.f;
    int i, k, n = 0, px = PROBE_W * PROBE_H;
    for (i = 0; i < YAWS; i++) {
        s4g_camera cam;
        float sum = 0.f, sq = 0.f, sd;
        int near_px = 0, empty = 0, dark = 0;
        memset(&cam, 0, sizeof(cam));
        memcpy(cam.pos, s->eye, sizeof(cam.pos));
        cam.yaw_deg = fmodf(start + (float)i * 360.f / YAWS, 360.f);
        cam.pitch_deg = rnd(e) * 10.f - 7.f;
        cam.fov_deg = e->opt->fov_deg;
        cam.sky = 1;
        cam.solid_only = 1;
        s4g_session_render(e->ses, probe, &cam, rgb, depth);
        for (k = 0; k < px; k++) {
            float l = 0.3f * rgb[k * 3] + 0.59f * rgb[k * 3 + 1] + 0.11f * rgb[k * 3 + 2];
            sum += l;
            sq += l * l;
            dark += l <= 16.f; /* the display ramp puts black at 12 */
            near_px += depth[k] < 75.f;
            empty += depth[k] >= 1e9f;
        }
        sum /= (float)px;
        sd = sqrtf(fmaxf(sq / (float)px - sum * sum, 0.f));
        qsort(depth, (size_t)px, sizeof(float), compare_floats);
        if (near_px * 100 > px * 12 || depth[px / 2] < 230.f || dark * 100 > px * 35 || sum < 20.f || sd < 9.f ||
            empty * 100 > px * (e->sc->has_sky ? 60 : 2))
            continue;
        ok[n].yaw = cam.yaw_deg;
        ok[n].pitch = cam.pitch_deg;
        ok[n++].score = sd * sqrtf(fminf(depth[px / 2], 1200.f));
    }
    if (!n)
        return 0;
    qsort(ok, (size_t)n, sizeof(look), cmp_look);
    i = (int)(rnd(e) * (float)(n < 4 ? n : 4));
    s->yaw = ok[i].yaw;
    s->pitch = ok[i].pitch;
    return 1;
}

float spot_distance(const spot *s, const spot *all, int n) {
    float best = 1e9f;
    int i, k;
    for (i = 0; i < n; i++) {
        float d = 0.f;
        for (k = 0; k < 3; k++)
            d += (s->eye[k] - all[i].eye[k]) * (s->eye[k] - all[i].eye[k]);
        best = fminf(best, d);
    }
    return sqrtf(best);
}
