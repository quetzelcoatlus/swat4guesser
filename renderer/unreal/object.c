#include "unreal/object.h"
#include "platform.h"

#include <stdlib.h>
#include <string.h>

#define RF_HAS_STACK 0x02000000u

void ue_props_free(ue_props *p) {
    if (!p)
        return;
    free(p->items);
    memset(p, 0, sizeof(*p));
}

int ue_read_swat_header(ue_reader *r, int *v1, int *v2) {
    int32_t check, a, b;
    if (!ue_read_i32_le(r, &check) || check != 3 || !ue_read_i32_le(r, &a) || !ue_read_i32_le(r, &b))
        return 0;
    if (v1)
        *v1 = a;
    if (v2)
        *v2 = b;
    return 1;
}

static int read_one_prop(const ue_package *pkg, ue_reader *r, size_t end, ue_prop *q, int *done) {
    int32_t ni, si;
    uint8_t info, b;
    uint16_t w;
    int32_t size = 0;

    memset(q, 0, sizeof(*q));
    if (!ue_read_compact_index(r, &ni) || ni < 0 || (size_t)ni >= pkg->name_count)
        return 0;
    q->name = ue_package_name(pkg, ni);
    if (!strcmp(q->name, "None")) {
        *done = 1;
        return r->pos <= end;
    }
    if (!ue_read_u8(r, &info))
        return 0;
    q->type = info & 15;
    if (q->type == 0)
        return 0;
    /* The struct name precedes the size. */
    if (q->type == UE_PROP_STRUCT) {
        if (!ue_read_compact_index(r, &si) || si < 0 || (size_t)si >= pkg->name_count)
            return 0;
        q->struct_name = ue_package_name(pkg, si);
    }
    switch ((info >> 4) & 7) {
    case 0: size = 1; break;
    case 1: size = 2; break;
    case 2: size = 4; break;
    case 3: size = 12; break;
    case 4: size = 16; break;
    case 5:
        if (!ue_read_u8(r, &b))
            return 0;
        size = b;
        break;
    case 6:
        if (!ue_read_u16_le(r, &w))
            return 0;
        size = w;
        break;
    default:
        if (!ue_read_i32_le(r, &size))
            return 0;
    }
    if (q->type == UE_PROP_BOOL) {
        q->bool_value = (info & 0x80) != 0;
        size = 0;
    } else if (info & 0x80) {
        uint8_t c[3] = {0, 0, 0};
        if (!ue_read_u8(r, &b))
            return 0;
        if (b < 128)
            q->index = b;
        else if ((b & 0xC0) == 0x80) {
            if (!ue_read_u8(r, &c[0]))
                return 0;
            q->index = ((b & 0x7F) << 8) | c[0];
        } else {
            if (!ue_read_bytes(r, c, 3))
                return 0;
            q->index = ((b & 0x3F) << 24) | (c[0] << 16) | (c[1] << 8) | c[2];
        }
    }
    if (size < 0 || r->pos + (size_t)size > end)
        return 0;
    q->start = r->pos;
    q->size = (size_t)size;
    return ue_skip(r, (size_t)size);
}

int ue_props_read(const ue_package *pkg, ue_reader *r, size_t end, ue_props *out) {
    size_t cap = 0;
    memset(out, 0, sizeof(*out));
    out->pkg = pkg;
    for (;;) {
        ue_prop q;
        int done = 0;
        if (out->count > 4096 || !read_one_prop(pkg, r, end, &q, &done)) {
            ue_props_free(out);
            return 0;
        }
        if (done)
            break;
        if (out->count == cap) {
            ue_prop *n = (ue_prop *)realloc(out->items, (cap = cap ? cap * 2 : 16) * sizeof(*n));
            if (!n) {
                ue_props_free(out);
                return 0;
            }
            out->items = n;
        }
        out->items[out->count++] = q;
    }
    out->end = r->pos;
    return 1;
}

int ue_object_open(const ue_package *pkg, size_t ei, ue_reader *r, size_t *end) {
    const ue_export *e = ue_package_get_export(pkg, ei);
    int32_t t;
    if (!e || !ue_package_reader_for_export_relaxed(pkg, ei, r))
        return 0;
    if (end)
        *end = (size_t)e->serial_offset + (size_t)e->serial_size;
    if (!ue_read_swat_header(r, NULL, NULL))
        return 0;
    if (e->object_flags & RF_HAS_STACK) {
        /* second header + state frame: 37 fixed bytes, 3 refs, 5 bytes, code offset, 4 bytes */
        if (!ue_skip(r, 37) || !ue_read_compact_index(r, &t) || !ue_read_compact_index(r, &t) ||
            !ue_read_compact_index(r, &t) || !ue_skip(r, 5) || !ue_read_compact_index(r, &t) || !ue_skip(r, 4))
            return 0;
    }
    return 1;
}

int ue_object_props(const ue_package *pkg, size_t ei, ue_props *out) {
    ue_reader r;
    size_t end;
    memset(out, 0, sizeof(*out));
    return ue_object_open(pkg, ei, &r, &end) && ue_props_read(pkg, &r, end, out);
}

int ue_class_defaults(const ue_package *pkg, size_t ei, ue_props *out) {
    const ue_export *e = ue_package_get_export(pkg, ei);
    ue_reader r;
    size_t o, end;
    memset(out, 0, sizeof(*out));
    if (!e || e->serial_size < 16 || !ue_package_reader_for_export_relaxed(pkg, ei, &r))
        return 0;
    end = (size_t)e->serial_offset + (size_t)e->serial_size;
    for (o = (size_t)e->serial_offset + 12; o < end; o++) {
        r.pos = o;
        if (!ue_props_read(pkg, &r, end, out))
            continue;
        if (out->end == end && out->count)
            return 1;
        ue_props_free(out);
    }
    return 0;
}

const ue_prop *ue_prop_find(const ue_props *p, const char *name) {
    size_t i;
    for (i = 0; i < p->count; i++)
        if (!s4g_stricmp(p->items[i].name, name))
            return &p->items[i];
    return NULL;
}

static int prop_reader(const ue_props *p, const ue_prop *q, ue_reader *r) {
    ue_reader_init(r, p->pkg->owned_data, p->pkg->data_size);
    return ue_seek(r, q->start);
}

int ue_prop_float(const ue_props *p, const char *name, float *v) {
    const ue_prop *q = ue_prop_find(p, name);
    ue_reader r;
    return q && q->type == UE_PROP_FLOAT && prop_reader(p, q, &r) && ue_read_f32_le(&r, v);
}

int ue_prop_int(const ue_props *p, const char *name, int *v) {
    const ue_prop *q = ue_prop_find(p, name);
    ue_reader r;
    uint8_t b;
    int32_t i;
    if (!q || !prop_reader(p, q, &r))
        return 0;
    if (q->type == UE_PROP_BOOL) {
        *v = q->bool_value;
        return 1;
    }
    if (q->type == UE_PROP_BYTE && ue_read_u8(&r, &b)) {
        *v = b;
        return 1;
    }
    if (q->type == UE_PROP_INT && ue_read_i32_le(&r, &i)) {
        *v = i;
        return 1;
    }
    return 0;
}

int ue_prop_ref(const ue_props *p, const char *name, int32_t *v) {
    const ue_prop *q = ue_prop_find(p, name);
    ue_reader r;
    return q && (q->type == UE_PROP_OBJECT || q->type == UE_PROP_CLASS) && prop_reader(p, q, &r) &&
           ue_read_compact_index(&r, v);
}

int ue_prop_vec(const ue_props *p, const char *name, float v[3]) {
    const ue_prop *q = ue_prop_find(p, name);
    ue_reader r;
    return q && q->size == 12 && prop_reader(p, q, &r) && ue_read_f32_le(&r, &v[0]) && ue_read_f32_le(&r, &v[1]) &&
           ue_read_f32_le(&r, &v[2]);
}

int ue_prop_rot(const ue_props *p, const char *name, int32_t v[3]) {
    const ue_prop *q = ue_prop_find(p, name);
    ue_reader r;
    return q && q->size == 12 && prop_reader(p, q, &r) && ue_read_i32_le(&r, &v[0]) && ue_read_i32_le(&r, &v[1]) &&
           ue_read_i32_le(&r, &v[2]);
}

int ue_actor_deleted(const ue_props *p) {
    int v = 0;
    return ue_prop_int(p, "bDeleteMe", &v) && v;
}
