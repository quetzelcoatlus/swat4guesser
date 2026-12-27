#include "unreal/world.h"

#include "unreal/object.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Sticky-error cursor: any failed read marks the stream bad and yields zero. */
typedef struct cur {
    ue_reader r;
    size_t end;
    int bad;
} cur;

static int32_t ci(cur *c) {
    int32_t v = 0;
    if (c->bad || !ue_read_compact_index(&c->r, &v))
        c->bad = 1;
    return c->bad ? 0 : v;
}
static int32_t i32(cur *c) {
    int32_t v = 0;
    if (c->bad || !ue_read_i32_le(&c->r, &v))
        c->bad = 1;
    return c->bad ? 0 : v;
}
static float f32(cur *c) {
    float v = 0;
    if (c->bad || !ue_read_f32_le(&c->r, &v))
        c->bad = 1;
    return c->bad ? 0.f : v;
}
static int u8(cur *c) {
    uint8_t v = 0;
    if (c->bad || !ue_read_u8(&c->r, &v))
        c->bad = 1;
    return c->bad ? 0 : v;
}
static void fv(cur *c, float *v, int n) {
    int i;
    for (i = 0; i < n; i++)
        v[i] = f32(c);
}
static void skip(cur *c, size_t n) {
    if (c->bad || c->r.pos + n > c->end || !ue_skip(&c->r, n))
        c->bad = 1;
}
static void header(cur *c) {
    if (c->bad || !ue_read_swat_header(&c->r, NULL, NULL))
        c->bad = 1;
}
/* Array count, bounded by the bytes left so corrupt data cannot trigger huge allocations. */
static int32_t count(cur *c, size_t min_elem) {
    int32_t n = ci(c);
    if (c->bad || n < 0 || c->r.pos > c->end || (size_t)n * min_elem > c->end - c->r.pos) {
        c->bad = 1;
        return 0;
    }
    return n;
}
static void *alloc(cur *c, int32_t n, size_t sz) {
    void *p = calloc(n > 0 ? (size_t)n : 1, sz);
    if (!p)
        c->bad = 1;
    return p;
}

static int32_t peek_i32(const cur *c, size_t o) {
    int32_t v;
    memcpy(&v, c->r.data + o, 4);
    return v;
}

void ue_world_free(ue_world *w) {
    int32_t i;
    if (!w)
        return;
    if (w->sections)
        for (i = 0; i < w->section_count; i++)
            free(w->sections[i].verts);
    if (w->lightmaps)
        for (i = 0; i < w->lightmap_count; i++)
            free(w->lightmaps[i].masks);
    free(w->vectors);
    free(w->nodes);
    free(w->surfs);
    free(w->zone_actors);
    free(w->sections);
    free(w->lightmaps);
    memset(w, 0, sizeof(*w));
}

int ue_world_load(const ue_package *pkg, ue_world *w) {
    size_t ei, best = 0, o;
    int32_t best_size = 0, i, k, n;
    const char *stage = "open";
    ue_props props;
    cur c;

    memset(w, 0, sizeof(*w));
    memset(&c, 0, sizeof(c));
    for (ei = 0; ei < pkg->export_count; ei++)
        if (pkg->exports[ei].serial_size > best_size &&
            !strcmp(ue_package_class_name(pkg, pkg->exports[ei].class_index), "Model")) {
            best = ei;
            best_size = pkg->exports[ei].serial_size;
        }
    if (!best_size || !ue_object_open(pkg, best, &c.r, &c.end) || !ue_props_read(pkg, &c.r, c.end, &props))
        return 0;
    ue_props_free(&props);
    skip(&c, 41); /* bounding box + sphere */
    header(&c);

    stage = "vectors";
    n = count(&c, 12);
    w->vectors = (float(*)[3])alloc(&c, n, 12);
    for (i = 0; i < n && !c.bad; i++)
        fv(&c, w->vectors[i], 3);
    w->vector_count = n;
    n = count(&c, 12); /* points: the render sections carry their own positions */
    skip(&c, (size_t)n * 12);
    if (c.bad)
        goto fail;

    stage = "nodes";
    n = count(&c, 90);
    w->nodes = (ue_bsp_node *)alloc(&c, n, sizeof(*w->nodes));
    for (i = 0; i < n && !c.bad; i++) {
        ue_bsp_node *d = &w->nodes[i];
        header(&c);
        fv(&c, d->plane, 4);
        skip(&c, 9); /* zone mask, flags */
        ci(&c);      /* vert pool */
        d->surf = ci(&c);
        for (k = 0; k < 5; k++)
            ci(&c); /* back, front, coplanar, collision, render bound */
        skip(&c, 34); /* two spheres, zones */
        d->num_verts = u8(&c);
        skip(&c, 8); /* leaves */
        d->section = i32(&c);
        d->first_vert = i32(&c);
        d->light_map = i32(&c);
        skip(&c, 1);
    }
    w->node_count = n;
    if (c.bad)
        goto fail;

    stage = "surfs";
    n = count(&c, 40);
    w->surfs = (ue_bsp_surf *)alloc(&c, n, sizeof(*w->surfs));
    for (i = 0; i < n && !c.bad; i++) {
        ue_bsp_surf *s = &w->surfs[i];
        header(&c);
        s->material = ci(&c);
        s->flags = (uint32_t)i32(&c);
        ci(&c); /* base */
        s->normal = ci(&c);
        for (k = 0; k < 4; k++)
            ci(&c); /* texture axes, brush poly, actor */
        skip(&c, 20);
    }
    w->surf_count = n;
    if (c.bad)
        goto fail;

    stage = "verts";
    n = count(&c, 2);
    for (i = 0; i < n && !c.bad; i++) {
        ci(&c);
        ci(&c);
    }
    i32(&c); /* shared sides */

    stage = "zones";
    n = i32(&c);
    if (c.bad || n < 0 || n > 256)
        goto fail;
    w->zone_actors = (int32_t *)alloc(&c, n, sizeof(int32_t));
    for (i = 0; i < n && !c.bad; i++) {
        w->zone_actors[i] = ci(&c);
        skip(&c, 20); /* connectivity, visibility, last render time */
    }
    w->zone_count = n;
    if (c.bad)
        goto fail;

    /* Polys, bounds, hulls and leaves are not needed; sections start at the first (3,0,2) header. */
    stage = "sections";
    for (o = c.r.pos; o + 12 < c.end; o++)
        if (peek_i32(&c, o) == 3 && peek_i32(&c, o + 4) == 0 && peek_i32(&c, o + 8) == 2)
            break;
    if (o + 12 >= c.end)
        goto fail;
    /* The count precedes it as a one or two byte compact index; it must cover every node's section. */
    for (i = 0, k = -1; i < w->node_count; i++)
        if (w->nodes[i].section > k)
            k = w->nodes[i].section;
    c.r.pos = (c.r.data[o - 1] < 0x40 && c.r.data[o - 1] > k) ? o - 1 : o - 2;
    n = count(&c, 50);
    if (n <= k)
        goto fail;
    w->sections = (ue_bsp_section *)alloc(&c, n, sizeof(*w->sections));
    w->section_count = c.bad ? 0 : n;
    for (i = 0; i < n && !c.bad; i++) {
        ue_bsp_section *s = &w->sections[i];
        header(&c);
        s->vert_count = count(&c, 40);
        s->verts = (ue_bsp_vert *)alloc(&c, s->vert_count, sizeof(ue_bsp_vert));
        for (k = 0; k < s->vert_count && !c.bad; k++) {
            fv(&c, s->verts[k].pos, 3);
            fv(&c, s->verts[k].uv, 2);
            fv(&c, s->verts[k].lm, 2);
            fv(&c, s->verts[k].normal, 3);
        }
        i32(&c); /* revision */
        s->material = ci(&c);
        skip(&c, 12); /* node count, flags, lightmap texture */
        header(&c);
        ci(&c);
        skip(&c, 8);
        header(&c);
        k = count(&c, 8); /* packed tangents */
        skip(&c, (size_t)k * 8);
        i32(&c);
    }
    if (c.bad)
        goto fail;

    stage = "lightmaps";
    n = count(&c, 110);
    w->lightmaps = (ue_lightmap *)alloc(&c, n, sizeof(*w->lightmaps));
    w->lightmap_count = c.bad ? 0 : n;
    for (i = 0; i < n && !c.bad; i++) {
        ue_lightmap *l = &w->lightmaps[i];
        ci(&c); /* atlas texture */
        l->surf = ci(&c);
        l->zone = ci(&c);
        ci(&c);
        ci(&c); /* atlas offset */
        l->w = ci(&c);
        l->h = ci(&c);
        fv(&c, l->m, 16);
        fv(&c, l->base, 3);
        fv(&c, l->ax, 3);
        fv(&c, l->ay, 3);
        k = count(&c, 30);
        l->masks = (ue_shadow_mask *)alloc(&c, k, sizeof(ue_shadow_mask));
        l->mask_count = c.bad ? 0 : k;
        for (k = 0; k < l->mask_count && !c.bad; k++) {
            ue_shadow_mask *b = &l->masks[k];
            b->light_ref = ci(&c);
            b->byte_count = count(&c, 1);
            b->bits = c.r.data + c.r.pos;
            skip(&c, (size_t)b->byte_count);
            b->w = i32(&c);
            b->h = i32(&c);
            b->stride = i32(&c);
            b->x0 = i32(&c);
            b->y0 = i32(&c);
            skip(&c, 8);
            if (b->w < 0 || b->h < 0 || b->stride < 0 || (int64_t)b->stride * b->h > b->byte_count || b->w > b->stride * 8)
                c.bad = 1;
        }
        ci(&c); /* level */
        i32(&c);
        if (l->w < 1 || l->h < 1 || l->w > 1024 || l->h > 1024 || l->surf < 0 || l->surf >= w->surf_count)
            c.bad = 1;
    }
    if (c.bad)
        goto fail;

    for (i = 0; i < w->node_count; i++) {
        const ue_bsp_node *d = &w->nodes[i];
        if (d->surf < 0 || d->surf >= w->surf_count || d->section < 0 || d->section >= w->section_count || d->first_vert < 0 ||
            d->first_vert + d->num_verts > w->sections[d->section].vert_count || d->light_map >= w->lightmap_count) {
            stage = "node references";
            goto fail;
        }
    }
    return 1;

fail:
    fprintf(stderr, "World model: failed while reading %s at offset %zu\n", stage, c.r.pos);
    ue_world_free(w);
    return 0;
}
