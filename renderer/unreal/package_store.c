#include "unreal/package_store.h"
#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct slot {
    char name[96];
    ue_package *pkg; /* NULL when the package could not be loaded */
} slot;

struct s4g_package_store {
    char content[768];
    slot *slots;
    size_t count, cap;
};

s4g_package_store *s4g_package_store_create(const char *content_dir) {
    s4g_package_store *s = (s4g_package_store *)calloc(1, sizeof(*s));
    if (s)
        snprintf(s->content, sizeof(s->content), "%s", content_dir);
    return s;
}

void s4g_package_store_destroy(s4g_package_store *s) {
    size_t i;
    if (!s)
        return;
    for (i = 0; i < s->count; i++) {
        if (s->slots[i].pkg) {
            ue_package_free(s->slots[i].pkg);
            free(s->slots[i].pkg);
        }
    }
    free(s->slots);
    free(s);
}

const ue_package *s4g_package_store_get(s4g_package_store *s, const char *name) {
    static const char *const places[] = {"Textures/%s.utx", "StaticMeshes/%s.usx", "System/%s.u", "Classes/%s.u",
                                         "Animations/%s.ukx", "Maps/%s.s4m"};
    size_t i;
    slot *sl;

    if (!name || !name[0])
        return NULL;
    for (i = 0; i < s->count; i++)
        if (!s4g_stricmp(s->slots[i].name, name))
            return s->slots[i].pkg;
    if (s->count == s->cap) {
        slot *n = (slot *)realloc(s->slots, (s->cap ? s->cap * 2 : 32) * sizeof(*n));
        if (!n)
            return NULL;
        s->cap = s->cap ? s->cap * 2 : 32;
        s->slots = n;
    }
    sl = &s->slots[s->count++];
    memset(sl, 0, sizeof(*sl));
    snprintf(sl->name, sizeof(sl->name), "%s", name);
    for (i = 0; i < sizeof(places) / sizeof(places[0]); i++) {
        char rel[160], path[1024];
        FILE *f;
        snprintf(rel, sizeof(rel), places[i], name);
        snprintf(path, sizeof(path), "%s/%s", s->content, rel);
        f = s4g_open_read(path);
        if (!f)
            continue;
        fclose(f);
        sl->pkg = (ue_package *)calloc(1, sizeof(ue_package));
        if (sl->pkg && ue_package_load_file(sl->pkg, path))
            return sl->pkg;
        if (sl->pkg) {
            ue_package_free(sl->pkg);
            free(sl->pkg);
            sl->pkg = NULL;
        }
    }
    return NULL;
}

int s4g_package_store_resolve(s4g_package_store *s, const ue_package *pkg, int32_t ref, s4g_obj *out) {
    const ue_import *im;
    const ue_package *q;
    const char *want, *cls;
    int32_t outer;
    size_t i;
    long loose = -1;
    int guard = 0;

    if (!pkg || ref == 0)
        return 0;
    if (ref > 0) {
        if ((size_t)ref > pkg->export_count)
            return 0;
        out->pkg = pkg;
        out->index = (size_t)ref - 1;
        return 1;
    }
    if ((size_t)(-ref) > pkg->import_count)
        return 0;
    im = &pkg->imports[-ref - 1];
    want = ue_package_name(pkg, im->object_name_index);
    cls = ue_package_name(pkg, im->class_name_index);
    outer = im->package_index;
    if (outer == 0)
        return 0;
    while (outer < 0 && (size_t)(-outer) <= pkg->import_count && pkg->imports[-outer - 1].package_index && guard++ < 8)
        outer = pkg->imports[-outer - 1].package_index;
    q = s4g_package_store_get(s, ue_package_object_name(pkg, outer));
    if (!q)
        return 0;
    for (i = 0; i < q->export_count; i++) {
        const ue_export *e = &q->exports[i];
        const char *ec;
        if (e->serial_size <= 0 || s4g_stricmp(ue_package_name(q, e->name_index), want))
            continue;
        ec = e->class_index ? ue_package_class_name(q, e->class_index) : "Class";
        if (!s4g_stricmp(ec, cls)) {
            loose = (long)i;
            break;
        }
        if (loose < 0)
            loose = (long)i;
    }
    if (loose < 0)
        return 0;
    out->pkg = q;
    out->index = (size_t)loose;
    return 1;
}

const char *s4g_obj_class(const s4g_obj *o) {
    int32_t c = o->pkg->exports[o->index].class_index;
    return c ? ue_package_class_name(o->pkg, c) : "Class";
}

const char *s4g_obj_name(const s4g_obj *o) {
    return ue_package_name(o->pkg, o->pkg->exports[o->index].name_index);
}
