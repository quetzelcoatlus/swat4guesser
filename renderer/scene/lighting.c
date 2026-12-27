#include "scene/builder.h"

#include "platform.h"
#include "scene/vector.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Fitted against about 100,000 vertex colours baked by the original editor: (1 - d^2) * N.L, R^2 = 0.95. */
#define LIGHT_SCALE 0.72f
#define AMBIENT_SCALE 0.78f

static void hsv_to_rgb(int hue, int sat, float val, float o[3]) {
    float f = (float)(hue & 255) / 256.f * 6.f, w = (float)sat / 255.f;
    float c[3];
    int k;
    c[0] = fabsf(f - 3.f) - 1.f;
    c[1] = 2.f - fabsf(f - 2.f);
    c[2] = 2.f - fabsf(f - 4.f);
    for (k = 0; k < 3; k++) {
        c[k] = fminf(1.f, fmaxf(0.f, c[k]));
        o[k] = (c[k] * (1.f - w) + w) * val; /* saturation 255 = white */
    }
}

static int ends_with_i(const char *s, const char *tail) {
    size_t a = strlen(s), c = strlen(tail);
    return a >= c && !s4g_stricmp(s + a - c, tail);
}

int scene_load_lights(builder *b) {
    size_t i;
    b->light_of_export = (int *)malloc((b->map->export_count + 1) * sizeof(int));
    b->lights = (light *)calloc(b->map->export_count + 1, sizeof(light));
    if (!b->light_of_export || !b->lights)
        return 0;
    for (i = 0; i < b->map->export_count; i++) {
        ue_props p;
        light *l;
        float bright = 64.f, rad = 64.f, y[3], z[3];
        int hue = 0, sat = 255, eff = 0, cone = 128;
        int32_t rot[3] = {0, 0, 0};
        b->light_of_export[i] = -1;
        if (!ends_with_i(ue_package_class_name(b->map, b->map->exports[i].class_index), "Light") ||
            !ue_object_props(b->map, i, &p))
            continue;
        l = &b->lights[b->light_count];
        if (!ue_actor_deleted(&p) && ue_prop_vec(&p, "Location", l->pos)) {
            ue_prop_float(&p, "LightBrightness", &bright);
            ue_prop_float(&p, "LightRadius", &rad);
            ue_prop_int(&p, "LightHue", &hue);
            ue_prop_int(&p, "LightSaturation", &sat);
            ue_prop_int(&p, "LightEffect", &eff);
            ue_prop_int(&p, "LightCone", &cone);
            ue_prop_rot(&p, "Rotation", rot);
            hsv_to_rgb(hue, sat, bright / 255.f * LIGHT_SCALE, l->rgb);
            rot_axes(rot, l->dir, y, z);
            l->radius = 25.f * (rad + 1.f);
            l->spot = eff == 2;
            l->cone = 1.f - (float)cone / 256.f;
            b->light_of_export[i] = b->light_count++;
        }
        ue_props_free(&p);
    }
    b->sc->lights = b->light_count;
    return 1;
}

float scene_light_at(const light *l, const float p[3], const float n[3]) {
    float d[3], len, nl, a;
    int k;
    for (k = 0; k < 3; k++)
        d[k] = l->pos[k] - p[k];
    len = sqrtf(dot3(d, d));
    if (len >= l->radius || len < 1e-3f)
        return 0.f;
    nl = dot3(d, n) / len;
    if (nl <= 0.f)
        return 0.f;
    a = len / l->radius;
    nl *= 1.f - a * a;
    if (l->spot) {
        float c = -dot3(d, l->dir) / len;
        if (c <= l->cone)
            return 0.f;
        c = (c - l->cone) / (1.f - l->cone + 1e-4f);
        nl *= c * c;
    }
    return nl;
}

void scene_zone_ambient(builder *b, int32_t zone_ref, float o[3]) {
    ue_props p;
    float bright = 0.f;
    int hue = 0, sat = 255, v = 0;
    o[0] = o[1] = o[2] = 0.f;
    if (zone_ref <= 0 || (size_t)zone_ref > b->map->export_count || !ue_object_props(b->map, (size_t)zone_ref - 1, &p))
        return;
    if (ue_prop_int(&p, "AmbientBrightness", &v))
        bright = (float)v;
    ue_prop_int(&p, "AmbientHue", &hue);
    ue_prop_int(&p, "AmbientSaturation", &sat);
    ue_props_free(&p);
    hsv_to_rgb(hue, sat, bright / 255.f * AMBIENT_SCALE, o);
}

/* Does the segment a-b cross any lit world polygon? */
int scene_world_blocks(const builder *b, const float a[3], const float t[3]) {
    const ue_world *w = &b->world;
    int i, k, c;
    for (i = 0; i < w->node_count; i++) {
        const ue_bsp_node *nd = &w->nodes[i];
        const ue_bsp_vert *v;
        float da, db, f, p[3];
        int inside = 1, sign = 0;
        if (nd->light_map < 0)
            continue;
        da = dot3(nd->plane, a) - nd->plane[3];
        db = dot3(nd->plane, t) - nd->plane[3];
        if (da * db >= 0.f || fabsf(da) < 2.f || fabsf(db) < 2.f)
            continue;
        f = da / (da - db);
        for (c = 0; c < 3; c++)
            p[c] = a[c] + (t[c] - a[c]) * f;
        v = &w->sections[nd->section].verts[nd->first_vert];
        for (k = 0; k < nd->num_verts && inside; k++) {
            const float *p0 = v[k].pos, *p1 = v[(k + 1) % nd->num_verts].pos;
            float e[3], q[3], x[3], d;
            for (c = 0; c < 3; c++) {
                e[c] = p1[c] - p0[c];
                q[c] = p[c] - p0[c];
            }
            cross3(e, q, x);
            d = dot3(x, nd->plane);
            if (fabsf(d) < 1e-3f)
                continue;
            if (!sign)
                sign = d > 0.f ? 1 : -1;
            else if ((d > 0.f ? 1 : -1) != sign)
                inside = 0;
        }
        if (inside)
            return 1;
    }
    return 0;
}
