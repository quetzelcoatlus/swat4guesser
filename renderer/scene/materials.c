#include "scene/materials.h"

#include "graphics/texture.h"
#include "unreal/object.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct tex_entry {
    const ue_package *pkg;
    size_t index;
    unsigned gl;
    int masked, alpha, two_sided;
} tex_entry;

struct s4g_material_set {
    s4g_package_store *store;
    s4g_material *mats;
    int count, cap;
    tex_entry *tex;
    int tex_count, tex_cap;
    int ok, failed;
};

static const tex_entry *get_texture(s4g_material_set *m, const s4g_obj *o) {
    tex_entry *t;
    ue_props p;
    ue_reader r;
    size_t end;
    int i;
    for (i = 0; i < m->tex_count; i++)
        if (m->tex[i].pkg == o->pkg && m->tex[i].index == o->index)
            return &m->tex[i];
    if (m->tex_count == m->tex_cap) {
        tex_entry *n = (tex_entry *)realloc(m->tex, (size_t)(m->tex_cap ? m->tex_cap * 2 : 256) * sizeof(*n));
        if (!n)
            return NULL;
        m->tex_cap = m->tex_cap ? m->tex_cap * 2 : 256;
        m->tex = n;
    }
    t = &m->tex[m->tex_count++];
    memset(t, 0, sizeof(*t));
    t->pkg = o->pkg;
    t->index = o->index;
    if (ue_object_open(o->pkg, o->index, &r, &end) && ue_props_read(o->pkg, &r, end, &p)) {
        ue_prop_int(&p, "bMasked", &t->masked);
        ue_prop_int(&p, "bAlphaTexture", &t->alpha);
        ue_prop_int(&p, "bTwoSided", &t->two_sided);
        t->gl = s4g_texture_load(m->store, o, &p, &r, end);
        ue_props_free(&p);
    }
    if (t->gl)
        m->ok++;
    else {
        m->failed++;
        fprintf(stderr, "  texture not loaded: %s\n", s4g_obj_name(o));
    }
    return t;
}

/* Walk modifiers down to the texture that supplies the image. */
static const tex_entry *find_texture(s4g_material_set *m, const ue_package *pkg, int32_t ref, int depth) {
    static const char *const next[] = {"Diffuse", "Material", "Material1", "SelfIllumination", "Specular", "Material2"};
    const char *cls;
    ue_props p;
    s4g_obj o;
    size_t i;
    const tex_entry *t = NULL;
    if (depth > 8 || !s4g_package_store_resolve(m->store, pkg, ref, &o))
        return NULL;
    cls = s4g_obj_class(&o);
    if (!strcmp(cls, "Texture"))
        return get_texture(m, &o);
    if (!strcmp(cls, "Cubemap") || !strcmp(cls, "TexEnvMap") || !ue_object_props(o.pkg, o.index, &p))
        return NULL;
    for (i = 0; i < sizeof(next) / sizeof(next[0]) && !t; i++) {
        int32_t sub;
        if (ue_prop_ref(&p, next[i], &sub) && sub)
            t = find_texture(m, o.pkg, sub, depth + 1);
    }
    ue_props_free(&p);
    return t;
}

static void build(s4g_material_set *m, const s4g_obj *o, s4g_material *mat) {
    const char *cls = s4g_obj_class(o);
    const tex_entry *t, *op = NULL;
    int32_t self_ref = (int32_t)o->index + 1, ref;
    ue_props p;
    int v = 0;

    t = find_texture(m, o->pkg, self_ref, 0);
    if (t) {
        mat->diffuse = t->gl;
        mat->two_sided = t->two_sided;
        mat->blend = t->masked ? S4G_BLEND_MASKED : t->alpha ? S4G_BLEND_ALPHA : S4G_BLEND_OPAQUE;
    }
    if (!strcmp(cls, "Texture") || !ue_object_props(o->pkg, o->index, &p))
        return;
    if (!strcmp(cls, "Shader")) {
        if (ue_prop_ref(&p, "Opacity", &ref) && ref && (op = find_texture(m, o->pkg, ref, 1)) != NULL) {
            mat->opacity = op->gl;
            mat->blend = op->masked ? S4G_BLEND_MASKED : S4G_BLEND_ALPHA;
        } else if (mat->blend == S4G_BLEND_ALPHA)
            mat->blend = S4G_BLEND_OPAQUE; /* alpha is a specular mask unless routed through Opacity */
        if (ue_prop_ref(&p, "SelfIllumination", &ref) && ref && (t = find_texture(m, o->pkg, ref, 1)) != NULL)
            mat->emissive = t->gl;
        ue_prop_int(&p, "TwoSided", &mat->two_sided);
        if (ue_prop_int(&p, "OutputBlending", &v)) {
            if (v == 1)
                mat->blend = S4G_BLEND_MASKED;
            else if (v == 2)
                mat->blend = S4G_BLEND_MODULATE;
            else if (v == 3 || v == 5)
                mat->blend = S4G_BLEND_ADD;
            else if (v == 4)
                mat->invisible = 1;
        }
    } else if (!strcmp(cls, "FinalBlend")) {
        ue_prop_int(&p, "TwoSided", &mat->two_sided);
        if (ue_prop_int(&p, "FrameBufferBlending", &v))
        { /* Overwrite, Modulate, AlphaBlend, AlphaModulate, Translucent, Darken, Brighten, Invisible */
            static const s4g_blend fb[] = {S4G_BLEND_OPAQUE, S4G_BLEND_MODULATE, S4G_BLEND_ALPHA, S4G_BLEND_ALPHA,
                                           S4G_BLEND_ADD,    S4G_BLEND_MODULATE, S4G_BLEND_ADD,   S4G_BLEND_OPAQUE};
            mat->blend = fb[v & 7];
            mat->invisible = v == 7;
        } else if (ue_prop_int(&p, "AlphaTest", &v) && v)
            mat->blend = S4G_BLEND_MASKED;
    }
    ue_props_free(&p);
}

static s4g_material *push(s4g_material_set *m) {
    if (m->count == m->cap) {
        s4g_material *n = (s4g_material *)realloc(m->mats, (size_t)(m->cap ? m->cap * 2 : 256) * sizeof(*n));
        if (!n)
            return NULL;
        m->cap = m->cap ? m->cap * 2 : 256;
        m->mats = n;
    }
    memset(&m->mats[m->count], 0, sizeof(m->mats[0]));
    return &m->mats[m->count++];
}

s4g_material_set *s4g_materials_create(s4g_package_store *store) {
    s4g_material_set *m = (s4g_material_set *)calloc(1, sizeof(*m));
    s4g_material *fb;
    if (!m)
        return NULL;
    m->store = store;
    fb = push(m);
    if (!fb) {
        free(m);
        return NULL;
    }
    snprintf(fb->name, sizeof(fb->name), "(none)");
    return m;
}

void s4g_materials_destroy(s4g_material_set *m) {
    int i;
    if (!m)
        return;
    for (i = 0; i < m->tex_count; i++)
        if (m->tex[i].gl)
            s4g_texture_free(m->tex[i].gl);
    free(m->tex);
    free(m->mats);
    free(m);
}

int s4g_materials_get(s4g_material_set *m, const ue_package *pkg, int32_t ref) {
    s4g_material tmp, *slot;
    s4g_obj o;
    int i;
    if (!s4g_package_store_resolve(m->store, pkg, ref, &o))
        return 0;
    for (i = 1; i < m->count; i++)
        if (m->mats[i].pkg == o.pkg && m->mats[i].index == o.index)
            return i;
    memset(&tmp, 0, sizeof(tmp));
    tmp.pkg = o.pkg;
    tmp.index = o.index;
    snprintf(tmp.name, sizeof(tmp.name), "%s", s4g_obj_name(&o));
    build(m, &o, &tmp);
    slot = push(m);
    if (!slot)
        return 0;
    *slot = tmp;
    return m->count - 1;
}

const s4g_material *s4g_materials_at(const s4g_material_set *m, int id) {
    return &m->mats[id >= 0 && id < m->count ? id : 0];
}

void s4g_materials_stats(const s4g_material_set *m, int *ok, int *failed) {
    *ok = m->ok;
    *failed = m->failed;
}
