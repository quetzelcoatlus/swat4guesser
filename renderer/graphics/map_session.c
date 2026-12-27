#include "graphics/map_session.h"

#include "graphics/gl_context.h"
#include "unreal/content.h"

#include <glad/glad.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static GLuint make_target(int w, int h, int samples, GLuint rb[2]) {
    GLuint fbo;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenRenderbuffers(2, rb);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[0]);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[0]);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[1]);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb[1]);
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE ? fbo : 0;
}

/* The game applies its video settings as a display gamma ramp; identity at 0.5, 0.5, 1. The curve is the
   usual Unreal form and has not been checked against a real SWAT 4 screenshot. */
static void apply_display_ramp(unsigned char *rgb, size_t n, const float d[3]) {
    unsigned char lut[256];
    size_t i;
    for (i = 0; i < 256; i++) {
        float v = (powf((float)i / 255.f, 1.f / d[2]) - 0.5f) * (d[1] + 0.5f) + d[0];
        lut[i] = (unsigned char)(fminf(fmaxf(v, 0.f), 1.f) * 255.f + 0.5f);
    }
    for (i = 0; i < n; i++)
        rgb[i] = lut[rgb[i]];
}

struct s4g_session {
    ue_package map;
    s4g_package_store *store;
    s4g_material_set *mats;
    s4g_scene scene;
    s4g_gl_context gl;
    s4g_map_renderer rd;
    int have_gl, have_rd;
    float exposure, display[3];
};

s4g_session *s4g_session_open(const s4g_options *opt) {
    char path[1024];
    s4g_session *s = (s4g_session *)calloc(1, sizeof(*s));
    if (!s)
        return NULL;
    s->exposure = opt->exposure;
    memcpy(s->display, opt->display, sizeof(s->display));
    if (!s4g_content_load(opt->content_dir, opt->map_relpath, &s->map, path, sizeof(path))) {
        fprintf(stderr, "Failed to load map package\n");
        goto fail;
    }
    if (!s4g_gl_init(&s->gl, 64, 64, 0)) {
        fprintf(stderr, "OpenGL init failed\n");
        goto fail;
    }
    s->have_gl = 1;
    s->store = s4g_package_store_create(opt->content_dir);
    s->mats = s->store ? s4g_materials_create(s->store) : NULL;
    if (!s->mats || !s4g_scene_build(&s->scene, s->store, s->mats, &s->map, opt->verbose)) {
        fprintf(stderr, "Failed to build scene from %s\n", path);
        goto fail;
    }
    s->have_rd = 1;
    if (!s4g_map_renderer_init(&s->rd, &s->scene, s->mats))
        goto fail;
    return s;
fail:
    s4g_session_close(s);
    return NULL;
}

void s4g_session_close(s4g_session *s) {
    if (!s)
        return;
    if (s->have_gl) {
        if (s->have_rd)
            s4g_map_renderer_free(&s->rd);
        s4g_materials_destroy(s->mats);
        s4g_gl_shutdown(&s->gl);
    }
    s4g_scene_free(&s->scene);
    s4g_package_store_destroy(s->store);
    ue_package_free(&s->map);
    free(s);
}

const s4g_scene *s4g_session_scene(const s4g_session *s) {
    return &s->scene;
}

const s4g_material_set *s4g_session_materials(const s4g_session *s) {
    return s->mats;
}

const ue_package *s4g_session_map(const s4g_session *s) {
    return &s->map;
}

int s4g_target_init(s4g_target *t, int w, int h, int samples) {
    GLint max_samples = 0;
    memset(t, 0, sizeof(*t));
    t->w = w;
    t->h = h;
    glGetIntegerv(GL_MAX_SAMPLES, &max_samples);
    if (samples)
        t->fbo_ms = make_target(w, h, max_samples < samples ? max_samples : samples, t->rb_ms);
    t->fbo = make_target(w, h, 0, t->rb);
    if ((samples && !t->fbo_ms) || !t->fbo) {
        fprintf(stderr, "Framebuffer setup failed\n");
        s4g_target_free(t);
        return 0;
    }
    return 1;
}

void s4g_target_free(s4g_target *t) {
    if (t->fbo_ms)
        glDeleteFramebuffers(1, &t->fbo_ms);
    if (t->fbo)
        glDeleteFramebuffers(1, &t->fbo);
    glDeleteRenderbuffers(2, t->rb_ms);
    glDeleteRenderbuffers(2, t->rb);
    memset(t, 0, sizeof(*t));
}

void s4g_session_render(s4g_session *s, const s4g_target *t, const s4g_camera *cam, unsigned char *rgb, float *depth) {
    float aspect = (float)t->w / (float)t->h;
    size_t i, n = (size_t)t->w * (size_t)t->h;
    GLenum err;
    glBindFramebuffer(GL_FRAMEBUFFER, t->fbo_ms ? t->fbo_ms : t->fbo);
    glViewport(0, 0, t->w, t->h);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CW); /* Unreal space is left-handed */
    if (s->scene.has_sky && cam->sky) {
        s4g_map_renderer_draw(&s->rd, &s->scene, s->mats, s->scene.sky_pos, cam, aspect, s->exposure);
        glClear(GL_DEPTH_BUFFER_BIT);
    }
    s4g_map_renderer_draw(&s->rd, &s->scene, s->mats, cam->pos, cam, aspect, s->exposure);

    if (t->fbo_ms) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, t->fbo_ms);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, t->fbo);
        glBlitFramebuffer(0, 0, t->w, t->h, 0, 0, t->w, t->h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
    }
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, t->w, t->h, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    apply_display_ramp(rgb, n * 3, s->display);
    if (depth) {
        glReadPixels(0, 0, t->w, t->h, GL_DEPTH_COMPONENT, GL_FLOAT, depth);
        for (i = 0; i < n; i++)
            depth[i] = depth[i] >= 1.f ? 1e9f : 2.f * S4G_Z_FAR * S4G_Z_NEAR / (S4G_Z_FAR + S4G_Z_NEAR - (2.f * depth[i] - 1.f) * (S4G_Z_FAR - S4G_Z_NEAR));
    }
    err = glGetError();
    if (err != GL_NO_ERROR)
        fprintf(stderr, "Warning: OpenGL error 0x%x during render\n", err);
}
