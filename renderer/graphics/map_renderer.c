#include "graphics/map_renderer.h"

#include <glad/glad.h>

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEG (3.14159265358979f / 180.f)

static const char *const VS =
    "#version 330\n"
    "layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNormal; layout(location=2) in vec2 aUv;\n"
    "layout(location=3) in vec2 aLm; layout(location=4) in vec4 aColor;\n"
    "uniform mat4 uMvp; out vec2 vUv; out vec2 vLm; out vec3 vColor; out float vZ;\n"
    "void main(){ gl_Position = uMvp * vec4(aPos,1.0); vUv=aUv; vLm=aLm; vColor=aColor.rgb; vZ=aPos.z; }\n";

static const char *const FS =
    "#version 330\n"
    "in vec2 vUv; in vec2 vLm; in vec3 vColor; in float vZ; out vec4 oColor;\n"
    "uniform sampler2D uDiffuse, uLightmap, uEmissive, uOpacity;\n"
    "uniform int uHasDiffuse, uHasEmissive, uHasOpacity, uMode; uniform float uExposure;\n"
    "uniform int uPlan; uniform float uCutZ, uFloorZ;\n"
    "void main(){\n"
    "  if (uPlan!=0 && vZ>uCutZ) discard;\n"
    "  vec4 t = uHasDiffuse!=0 ? texture(uDiffuse,vUv) : vec4(0.5,0.5,0.5,1.0);\n"
    "  float a = uHasOpacity!=0 ? texture(uOpacity,vUv).a : t.a;\n"
    "  if (uMode==1 && a<0.5) discard;\n"
    "  vec3 light = vLm.x>=0.0 ? texture(uLightmap,vLm).rgb : vColor;\n"
    "  if (uPlan!=0) light = max(light, vec3(0.0))*0.55 + 0.26;\n" /* readable even where the level is dark */
    "  vec3 c = uMode==4 ? t.rgb : t.rgb*light*uExposure;\n" /* modulate ignores lighting */
    "  if (uHasEmissive!=0) c += texture(uEmissive,vUv).rgb;\n"
    "  if (uPlan!=0) c *= 1.0 - 0.85*clamp((uFloorZ-vZ)/160.0, 0.0, 1.0);\n" /* storeys below */
    "  oColor = vec4(c, a);\n"
    "}\n";

static GLuint compile(GLenum type, const char *src) {
    GLuint s = glCreateShader(type);
    GLint ok = 0;
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        fprintf(stderr, "Shader compile failed: %s\n", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

static GLuint link_program(void) {
    GLuint v = compile(GL_VERTEX_SHADER, VS), f = compile(GL_FRAGMENT_SHADER, FS), p;
    GLint ok = 0;
    if (!v || !f)
        return 0;
    p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        fprintf(stderr, "Shader link failed\n");
        return 0;
    }
    return p;
}

/* Column-major projection * view for Unreal axes (X forward, Y right, Z up). */
static void view_projection(const float eye[3], float yaw, float pitch, float hfov, float aspect, float zn, float zf,
                            float out[16]) {
    float cy = cosf(yaw * DEG), sy = sinf(yaw * DEG), cp = cosf(pitch * DEG), sp = sinf(pitch * DEG);
    float f[3] = {cp * cy, cp * sy, sp}, r[3] = {-sy, cy, 0.f}, u[3] = {-sp * cy, -sp * sy, cp};
    float px = 1.f / tanf(hfov * DEG * 0.5f), py = px * aspect;
    float A = (zf + zn) / (zf - zn), B = 2.f * zf * zn / (zf - zn);
    float dr = -(r[0] * eye[0] + r[1] * eye[1] + r[2] * eye[2]);
    float du = -(u[0] * eye[0] + u[1] * eye[1] + u[2] * eye[2]);
    float df = -(f[0] * eye[0] + f[1] * eye[1] + f[2] * eye[2]);
    int k;
    for (k = 0; k < 3; k++) {
        out[k * 4 + 0] = px * r[k];
        out[k * 4 + 1] = py * u[k];
        out[k * 4 + 2] = A * f[k];
        out[k * 4 + 3] = f[k];
    }
    out[12] = px * dr;
    out[13] = py * du;
    out[14] = A * df - B;
    out[15] = df;
}

/* Straight down: screen right = +Y, screen up = +X, so the plan is not mirrored. */
static void plan_projection(const s4g_camera *c, float depth, float out[16]) {
    memset(out, 0, 16 * sizeof(float));
    out[1] = 1.f / c->half_x;
    out[4] = 1.f / c->half_y;
    out[10] = -2.f / depth;
    out[12] = -c->pos[1] / c->half_y;
    out[13] = -c->pos[0] / c->half_x;
    out[14] = 2.f * c->pos[2] / depth - 1.f;
    out[15] = 1.f;
}

static const s4g_material_set *g_sort_mats;

static int cmp_material(const void *pa, const void *pb) {
    const s4g_draw_tri *a = (const s4g_draw_tri *)pa, *b = (const s4g_draw_tri *)pb;
    int ma = s4g_materials_at(g_sort_mats, a->material)->blend, mb = s4g_materials_at(g_sort_mats, b->material)->blend;
    if (ma != mb)
        return ma - mb;
    if (a->material != b->material)
        return a->material - b->material;
    return a->two_sided - b->two_sided;
}

static int cmp_depth(const void *pa, const void *pb) {
    float a = ((const s4g_draw_tri *)pa)->depth, b = ((const s4g_draw_tri *)pb)->depth;
    return a < b ? 1 : a > b ? -1 : 0;
}

static void bind_tex(int unit, GLuint tex) {
    glActiveTexture(GL_TEXTURE0 + (GLenum)unit);
    glBindTexture(GL_TEXTURE_2D, tex);
}

static void set_state(const s4g_map_renderer *r, const s4g_material *m, int two_sided) {
    glUniform1i(r->u_has_d, m->diffuse != 0);
    glUniform1i(r->u_has_e, m->emissive != 0);
    glUniform1i(r->u_has_o, m->opacity != 0);
    glUniform1i(r->u_mode, (int)m->blend);
    bind_tex(0, m->diffuse);
    bind_tex(2, m->emissive);
    bind_tex(3, m->opacity);
    if (two_sided || m->two_sided)
        glDisable(GL_CULL_FACE);
    else
        glEnable(GL_CULL_FACE);
    if (m->blend <= S4G_BLEND_MASKED) {
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        return;
    }
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    if (m->blend == S4G_BLEND_ALPHA)
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    else if (m->blend == S4G_BLEND_ADD)
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_COLOR);
    else
        glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);
}

/* Solid geometry keeps its order, so only the sorted transparent tail is refreshed per pass. */
static void upload_indices(s4g_map_renderer *r, size_t from, size_t to) {
    size_t i;
    for (i = from; i < to; i++)
        memcpy(r->idx + (i - from) * 3, r->tris[i].v, sizeof(r->tris[i].v));
    if (to > from)
        glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, (GLintptr)(from * 3 * sizeof(uint32_t)), (GLsizeiptr)((to - from) * 3 * sizeof(uint32_t)), r->idx);
}

void s4g_map_renderer_draw(s4g_map_renderer *r, const s4g_scene *sc, const s4g_material_set *mats, const float eye[3], const s4g_camera *cam,
                      float aspect, float exposure) {
    float mvp[16];
    size_t i, k, end = cam->solid_only ? r->solid : r->count;
    if (cam->plan)
        plan_projection(cam, 60000.f, mvp);
    else
        view_projection(eye, cam->yaw_deg, cam->pitch_deg, cam->fov_deg, aspect, S4G_Z_NEAR, S4G_Z_FAR, mvp);
    glUseProgram(r->prog);
    glUniformMatrix4fv(r->u_mvp, 1, GL_FALSE, mvp);
    glUniform1f(r->u_exposure, exposure);
    glUniform1i(r->u_plan, cam->plan);
    glUniform1f(r->u_cut, cam->cut_z);
    glUniform1f(r->u_floor, cam->floor_z);
    bind_tex(1, r->lightmap);

    for (i = r->solid; i < end; i++) {
        float d = 0.f;
        for (k = 0; k < 3; k++) {
            float c = (sc->verts[r->tris[i].v[0]].pos[k] + sc->verts[r->tris[i].v[1]].pos[k] + sc->verts[r->tris[i].v[2]].pos[k]) / 3.f - eye[k];
            d += c * c;
        }
        r->tris[i].depth = d;
    }
    qsort(r->tris + r->solid, end - r->solid, sizeof(s4g_draw_tri), cmp_depth);

    glBindVertexArray(r->vao);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, r->ibo);
    upload_indices(r, r->solid, end);

    for (i = 0; i < end; i = k) {
        for (k = i + 1; k < end && r->tris[k].material == r->tris[i].material && r->tris[k].two_sided == r->tris[i].two_sided; k++)
            ;
        set_state(r, s4g_materials_at(mats, r->tris[i].material), r->tris[i].two_sided);
        glDrawElements(GL_TRIANGLES, (GLsizei)((k - i) * 3), GL_UNSIGNED_INT, (const void *)(i * 3 * sizeof(uint32_t)));
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

int s4g_map_renderer_init(s4g_map_renderer *r, const s4g_scene *sc, const s4g_material_set *mats) {
    size_t i;
    memset(r, 0, sizeof(*r));
    r->prog = link_program();
    r->tris = (s4g_draw_tri *)malloc((sc->tri_count + 1) * sizeof(s4g_draw_tri));
    r->idx = (uint32_t *)malloc((sc->tri_count + 1) * 3 * sizeof(uint32_t));
    if (!r->prog || !r->tris || !r->idx)
        return 0;
    for (i = 0; i < sc->tri_count; i++) {
        s4g_draw_tri *t = &r->tris[r->count];
        if (s4g_materials_at(mats, sc->tris[i].material)->invisible)
            continue;
        memcpy(t->v, sc->tris[i].v, sizeof(t->v));
        t->material = sc->tris[i].material;
        t->two_sided = sc->tris[i].two_sided;
        t->depth = 0.f;
        r->count++;
    }
    g_sort_mats = mats;
    qsort(r->tris, r->count, sizeof(s4g_draw_tri), cmp_material);
    while (r->solid < r->count && s4g_materials_at(mats, r->tris[r->solid].material)->blend <= S4G_BLEND_MASKED)
        r->solid++;

    glUseProgram(r->prog);
    glUniform1i(glGetUniformLocation(r->prog, "uDiffuse"), 0);
    glUniform1i(glGetUniformLocation(r->prog, "uLightmap"), 1);
    glUniform1i(glGetUniformLocation(r->prog, "uEmissive"), 2);
    glUniform1i(glGetUniformLocation(r->prog, "uOpacity"), 3);
    r->u_mvp = glGetUniformLocation(r->prog, "uMvp");
    r->u_has_d = glGetUniformLocation(r->prog, "uHasDiffuse");
    r->u_has_e = glGetUniformLocation(r->prog, "uHasEmissive");
    r->u_has_o = glGetUniformLocation(r->prog, "uHasOpacity");
    r->u_mode = glGetUniformLocation(r->prog, "uMode");
    r->u_exposure = glGetUniformLocation(r->prog, "uExposure");
    r->u_plan = glGetUniformLocation(r->prog, "uPlan");
    r->u_cut = glGetUniformLocation(r->prog, "uCutZ");
    r->u_floor = glGetUniformLocation(r->prog, "uFloorZ");

    glGenVertexArrays(1, &r->vao);
    glBindVertexArray(r->vao);
    glGenBuffers(1, &r->vbo);
    glGenBuffers(1, &r->ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, r->ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(r->count * 3 * sizeof(uint32_t)), NULL, GL_DYNAMIC_DRAW);
    upload_indices(r, 0, r->solid);
    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sc->vert_count * sizeof(s4g_vertex)), sc->verts, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(s4g_vertex), (void *)offsetof(s4g_vertex, pos));
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(s4g_vertex), (void *)offsetof(s4g_vertex, normal));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(s4g_vertex), (void *)offsetof(s4g_vertex, uv));
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(s4g_vertex), (void *)offsetof(s4g_vertex, lm));
    glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(s4g_vertex), (void *)offsetof(s4g_vertex, color));
    for (i = 0; i < 5; i++)
        glEnableVertexAttribArray((GLuint)i);

    glGenTextures(1, &r->lightmap);
    bind_tex(1, r->lightmap);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, sc->lightmap_w, sc->lightmap_h, 0, GL_RGB, GL_FLOAT, sc->lightmap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return 1;
}

void s4g_map_renderer_free(s4g_map_renderer *r) {
    glDeleteTextures(1, &r->lightmap);
    glDeleteBuffers(1, &r->vbo);
    glDeleteBuffers(1, &r->ibo);
    glDeleteVertexArrays(1, &r->vao);
    if (r->prog)
        glDeleteProgram(r->prog);
    free(r->tris);
    free(r->idx);
}
