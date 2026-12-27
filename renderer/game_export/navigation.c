#include "game_export/exporter.h"

#include "unreal/object.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Where players can walk. The level's ReachSpecs are the walkable connections (radius 24, height 68) that the game's
   own path builder stored between navigation points. */

#define FLOOR_SPACING 150.f /* nav heights closer than this belong to the same storey */
#define PLAN_MARGIN 350.f
#define NO_FLOOR -1e9f

int compare_floats(const void *a, const void *b) {
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}

/* Highest solid surface under (x, y) that is below z. */
float nav_floor_below(const exporter *e, float x, float y, float z) {
    const s4g_scene *sc = e->sc;
    const s4g_material_set *mats = s4g_session_materials(e->ses);
    float best = NO_FLOOR;
    size_t i;
    for (i = 0; i < sc->tri_count; i++) {
        const float *a = sc->verts[sc->tris[i].v[0]].pos, *b = sc->verts[sc->tris[i].v[1]].pos, *c = sc->verts[sc->tris[i].v[2]].pos;
        const s4g_material *m;
        float d, u, v, h;
        if ((a[0] < x && b[0] < x && c[0] < x) || (a[0] > x && b[0] > x && c[0] > x) || (a[1] < y && b[1] < y && c[1] < y) ||
            (a[1] > y && b[1] > y && c[1] > y))
            continue;
        d = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
        if (fabsf(d) < 1e-3f)
            continue;
        u = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / d;
        v = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / d;
        if (u < 0.f || v < 0.f || u + v > 1.f)
            continue;
        h = a[2] + u * (b[2] - a[2]) + v * (c[2] - a[2]);
        if (h >= z || h <= best)
            continue;
        m = s4g_materials_at(mats, sc->tris[i].material);
        if (!m->invisible && m->blend <= S4G_BLEND_MASKED)
            best = h;
    }
    return best;
}

int nav_load_links(exporter *e) {
    const ue_package *map = s4g_session_map(e->ses);
    char *have;
    size_t i, k;
    e->export_count = map->export_count;
    e->nav = calloc(map->export_count + 1, sizeof(*e->nav));
    e->is_nav = (char *)calloc(map->export_count + 1, 1);
    have = (char *)calloc(map->export_count + 1, 1);
    e->links = (nav_link *)malloc((map->export_count + 1) * sizeof(nav_link));
    if (!e->nav || !e->is_nav || !have || !e->links) {
        free(have);
        return 0;
    }
    for (i = 0; i < map->export_count; i++) {
        ue_props p;
        int32_t end[2] = {0, 0};
        nav_link *l = &e->links[e->link_count];
        if (strcmp(ue_package_class_name(map, map->exports[i].class_index), "ReachSpec") || !ue_object_props(map, i, &p))
            continue;
        ue_prop_ref(&p, "Start", &end[0]);
        ue_prop_ref(&p, "End", &end[1]);
        ue_props_free(&p);
        for (k = 0; k < 2; k++) {
            size_t n = (size_t)end[k] - 1;
            if (end[k] <= 0 || n >= map->export_count)
                break;
            if (!have[n]) {
                have[n] = 2;
                if (ue_object_props(map, n, &p)) {
                    have[n] = !ue_actor_deleted(&p) && ue_prop_vec(&p, "Location", e->nav[n]) ? 1 : 2;
                    ue_props_free(&p);
                }
            }
            if (have[n] != 1)
                break;
        }
        if (k < 2)
            continue;
        e->is_nav[end[0] - 1] = e->is_nav[end[1] - 1] = 1;
        memcpy(l->a, e->nav[end[0] - 1], sizeof(l->a));
        memcpy(l->b, e->nav[end[1] - 1], sizeof(l->b));
        l->len = sqrtf((l->a[0] - l->b[0]) * (l->a[0] - l->b[0]) + (l->a[1] - l->b[1]) * (l->a[1] - l->b[1]));
        if (l->len < 1.f)
            continue;
        e->total_len += l->len;
        e->link_count++;
    }
    free(have);
    return e->link_count > 0;
}

/* How high the level's navigation points sit above the floor (80 in the shipped maps). */
int nav_measure_height(exporter *e) {
    float *h = (float *)malloc((e->export_count + 1) * sizeof(float));
    size_t i, n = 0;
    if (!h)
        return 0;
    for (i = 0; i < e->export_count; i++) {
        float f;
        if (e->is_nav[i] && (f = nav_floor_below(e, e->nav[i][0], e->nav[i][1], e->nav[i][2] + 10.f)) > NO_FLOOR)
            h[n++] = e->nav[i][2] - f;
    }
    if (n) {
        qsort(h, n, sizeof(float), compare_floats);
        e->nav_height = h[n / 2];
        if (e->opt->verbose)
            fprintf(stderr, "Nav point above floor: p10 %.0f median %.0f p90 %.0f (%zu)\n", h[n / 10], h[n / 2], h[n * 9 / 10], n);
    }
    free(h);
    return n > 0;
}

int nav_nearest_floor(const exporter *e, float z) {
    int i, best = 0;
    for (i = 1; i < e->floor_count; i++)
        if (fabsf(e->floors[i] - z) < fabsf(e->floors[best] - z))
            best = i;
    return best;
}

/* Storeys = the most populated nav heights that are at least FLOOR_SPACING apart. */
void nav_find_floors(exporter *e) {
    enum { BINS = 512 };
    const float bin = 32.f, base = -8192.f;
    int count[BINS] = {0}, total = 0, i, k;
    size_t n;
    for (k = 0; k < 2; k++) {
        e->min[k] = 1e9f;
        e->max[k] = -1e9f;
    }
    for (n = 0; n < e->export_count; n++) {
        if (!e->is_nav[n])
            continue;
        i = (int)((e->nav[n][2] - base) / bin + 0.5f);
        if (i >= 0 && i < BINS)
            count[i]++;
        total++;
        for (k = 0; k < 2; k++) {
            e->min[k] = fminf(e->min[k], e->nav[n][k] - PLAN_MARGIN);
            e->max[k] = fmaxf(e->max[k], e->nav[n][k] + PLAN_MARGIN);
        }
    }
    while (e->floor_count < MAX_FLOORS) {
        int best = -1;
        for (i = 0; i < BINS; i++) {
            float z = base + (float)i * bin - e->nav_height;
            for (k = 0; k < e->floor_count && fabsf(e->floors[k] - z) >= FLOOR_SPACING; k++)
                ;
            if (k == e->floor_count && count[i] && (best < 0 || count[i] > count[best]))
                best = i;
        }
        if (best < 0 || (e->floor_count && (count[best] < 5 || count[best] * 40 < total)))
            break;
        e->floors[e->floor_count++] = base + (float)best * bin - e->nav_height;
    }
    qsort(e->floors, (size_t)e->floor_count, sizeof(float), compare_floats);
    for (i = 0; i < e->floor_count; i++)
        e->floor_top[i] = e->floor_low[i] = e->floors[i];
    for (n = 0; n < e->export_count; n++)
        if (e->is_nav[n]) {
            float z = e->nav[n][2] - e->nav_height;
            i = nav_nearest_floor(e, z);
            /* a few points on stairs must not raise the cut into the next storey */
            if (fabsf(z - e->floors[i]) < 100.f) {
                e->floor_top[i] = fmaxf(e->floor_top[i], z);
                e->floor_low[i] = fminf(e->floor_low[i], z);
            }
        }
}
