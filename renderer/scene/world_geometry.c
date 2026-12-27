#include "scene/builder.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* The level's own walls, floors and ceilings, and the lightmaps on them. */

/* PolyFlags of a surface */
enum {
    PF_INVISIBLE = 0x1, PF_FAKE_BACKDROP = 0x80, PF_TWO_SIDED = 0x100, PF_UNLIT = 0x400000,
    PF_PORTAL = 0x04000000, PF_ANTIPORTAL = 0x08000000
};

static float mask_at(const ue_shadow_mask *m, int x, int y) {
    int i, j, hit = 0, n = 0;
    for (j = y - 1; j <= y + 1; j++)
        for (i = x - 1; i <= x + 1; i++) {
            if (i < 0 || j < 0 || i >= m->w || j >= m->h)
                continue;
            n++;
            hit += (m->bits[j * m->stride + (i >> 3)] >> (i & 7)) & 1;
        }
    return n ? (float)hit / (float)n : 0.f;
}

static void composite_lightmap(builder *b, const ue_lightmap *l, float *out) {
    const ue_bsp_surf *sf = &b->world.surfs[l->surf];
    float amb[3], n[3] = {0, 0, 1};
    int i, j, k;
    scene_zone_ambient(b, l->zone >= 0 && l->zone < b->world.zone_count ? b->world.zone_actors[l->zone] : 0, amb);
    if (sf->normal >= 0 && sf->normal < b->world.vector_count)
        memcpy(n, b->world.vectors[sf->normal], sizeof(n));
    for (i = 0; i < l->w * l->h; i++)
        memcpy(out + i * 3, amb, sizeof(amb));
    for (k = 0; k < l->mask_count; k++) {
        const ue_shadow_mask *m = &l->masks[k];
        const light *L;
        int li;
        if (m->light_ref <= 0 || (size_t)m->light_ref > b->map->export_count ||
            (li = b->light_of_export[m->light_ref - 1]) < 0)
            continue;
        L = &b->lights[li];
        for (j = 0; j < m->h && m->y0 + j < l->h; j++)
            for (i = 0; i < m->w && m->x0 + i < l->w; i++) {
                float s = mask_at(m, i, j), p[3], v;
                float *px;
                int c, x = m->x0 + i, y = m->y0 + j;
                if (s <= 0.f || x < 0 || y < 0)
                    continue;
                for (c = 0; c < 3; c++)
                    p[c] = l->base[c] + l->ax[c] * ((float)x + 0.5f) + l->ay[c] * ((float)y + 0.5f);
                v = s * scene_light_at(L, p, n);
                px = out + (y * l->w + x) * 3;
                for (c = 0; c < 3; c++)
                    px[c] += L->rgb[c] * v;
            }
    }
}

typedef struct placed {
    int x, y;
} placed;

static placed *build_atlas(builder *b) {
    const ue_world *w = &b->world;
    s4g_scene *sc = b->sc;
    placed *at = (placed *)calloc((size_t)w->lightmap_count + 1, sizeof(*at));
    int i, x = 0, y = 0, shelf = 0, W = 2048;
    if (!at)
        return NULL;
    for (i = 0; i < w->lightmap_count; i++) {
        int cw = w->lightmaps[i].w + 2, ch = w->lightmaps[i].h + 2;
        if (x + cw > W) {
            x = 0;
            y += shelf;
            shelf = 0;
        }
        at[i].x = x + 1;
        at[i].y = y + 1;
        x += cw;
        if (ch > shelf)
            shelf = ch;
    }
    sc->lightmap_w = W;
    sc->lightmap_h = y + shelf + 1;
    sc->lightmap = (float *)calloc((size_t)W * (size_t)sc->lightmap_h, 3 * sizeof(float));
    if (!sc->lightmap) {
        free(at);
        return NULL;
    }
    for (i = 0; i < w->lightmap_count; i++) {
        const ue_lightmap *l = &w->lightmaps[i];
        float *tmp = (float *)malloc((size_t)l->w * (size_t)l->h * 3 * sizeof(float));
        int px, py;
        if (!tmp)
            continue;
        composite_lightmap(b, l, tmp);
        /* one texel of border so bilinear filtering never reads a neighbouring chart */
        for (py = -1; py <= l->h; py++)
            for (px = -1; px <= l->w; px++) {
                int sx = px < 0 ? 0 : px >= l->w ? l->w - 1 : px;
                int sy = py < 0 ? 0 : py >= l->h ? l->h - 1 : py;
                memcpy(sc->lightmap + ((size_t)(at[i].y + py) * W + (size_t)(at[i].x + px)) * 3, tmp + (sy * l->w + sx) * 3,
                       3 * sizeof(float));
            }
        free(tmp);
    }
    return at;
}

int scene_add_world(builder *b) {
    const ue_world *w = &b->world;
    placed *at = build_atlas(b);
    int *mat;
    int i, k;
    if (!at)
        return 0;
    mat = (int *)calloc((size_t)w->surf_count + 1, sizeof(int));
    if (!mat) {
        free(at);
        return 0;
    }
    for (i = 0; i < w->surf_count; i++)
        mat[i] = -1;
    for (i = 0; i < w->node_count; i++) {
        const ue_bsp_node *nd = &w->nodes[i];
        const ue_bsp_surf *sf = &w->surfs[nd->surf];
        const ue_lightmap *l = nd->light_map >= 0 ? &w->lightmaps[nd->light_map] : NULL;
        uint32_t idx[64];
        if (nd->num_verts < 3 || nd->num_verts > 64 ||
            (sf->flags & (PF_INVISIBLE | PF_FAKE_BACKDROP | PF_PORTAL | PF_ANTIPORTAL)))
            continue;
        if (!l && !(sf->flags & PF_UNLIT))
            continue; /* neither lit nor unlit: editor-only sheets (zone portals and the like) */
        if (mat[nd->surf] < 0)
            mat[nd->surf] = s4g_materials_get(b->mats, b->map, sf->material);
        for (k = 0; k < nd->num_verts; k++) {
            const ue_bsp_vert *q = &w->sections[nd->section].verts[nd->first_vert + k];
            s4g_vertex v;
            memset(&v, 0, sizeof(v));
            memcpy(v.pos, q->pos, sizeof(v.pos));
            memcpy(v.normal, q->normal, sizeof(v.normal));
            memcpy(v.uv, q->uv, sizeof(v.uv));
            v.lm[0] = v.lm[1] = -1.f;
            v.color[0] = v.color[1] = v.color[2] = 128;
            v.color[3] = 255;
            if (l) {
                const float *m = l->m, *p = q->pos;
                float tx = p[0] * m[0] + p[1] * m[4] + p[2] * m[8] + m[12];
                float ty = p[0] * m[1] + p[1] * m[5] + p[2] * m[9] + m[13];
                tx = fminf(fmaxf(tx, 0.f), (float)l->w);
                ty = fminf(fmaxf(ty, 0.f), (float)l->h);
                v.lm[0] = ((float)at[nd->light_map].x + tx) / (float)b->sc->lightmap_w;
                v.lm[1] = ((float)at[nd->light_map].y + ty) / (float)b->sc->lightmap_h;
            }
            idx[k] = scene_add_vertex(b, &v);
        }
        for (k = 1; k + 1 < nd->num_verts; k++) {
            scene_add_triangle(b, mat[nd->surf], (sf->flags & PF_TWO_SIDED) != 0, idx[0], idx[k], idx[k + 1]);
            b->sc->bsp_tris++;
        }
    }
    free(mat);
    free(at);
    return !b->oom;
}
