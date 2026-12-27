#include "graphics/mesh_renderer.h"

#include <glad/glad.h>

#include <math.h>
#include <string.h>

static void perspective_matrix(float fovy_deg, float aspect, float znear, float zfar) {
    float f = 1.0f / tanf(fovy_deg * 0.0174532925f * 0.5f);
    float m[16];

    m[0] = f / aspect;
    m[1] = 0.f;
    m[2] = 0.f;
    m[3] = 0.f;
    m[4] = 0.f;
    m[5] = f;
    m[6] = 0.f;
    m[7] = 0.f;
    m[8] = 0.f;
    m[9] = 0.f;
    m[10] = (zfar + znear) / (znear - zfar);
    m[11] = -1.f;
    m[12] = 0.f;
    m[13] = 0.f;
    m[14] = (2.f * zfar * znear) / (znear - zfar);
    m[15] = 0.f;
    glLoadMatrixf(m);
}

static void mesh_bounds(const s4g_static_mesh *mesh, float *cx, float *cy, float *cz, float *radius) {
    size_t i;
    float minx, miny, minz, maxx, maxy, maxz;

    if (!mesh || mesh->vertex_count == 0)
        return;
    minx = maxx = mesh->positions[0].x;
    miny = maxy = mesh->positions[0].y;
    minz = maxz = mesh->positions[0].z;
    for (i = 1; i < mesh->vertex_count; i++) {
        const s4g_vec3 *p = &mesh->positions[i];
        if (p->x < minx) minx = p->x;
        if (p->x > maxx) maxx = p->x;
        if (p->y < miny) miny = p->y;
        if (p->y > maxy) maxy = p->y;
        if (p->z < minz) minz = p->z;
        if (p->z > maxz) maxz = p->z;
    }
    *cx = (minx + maxx) * 0.5f;
    *cy = (miny + maxy) * 0.5f;
    *cz = (minz + maxz) * 0.5f;
    *radius = fmaxf(fmaxf(maxx - minx, maxy - miny), maxz - minz) * 0.55f + 8.f;
}

int s4g_gl_draw_static_mesh(const s4g_gl_context *ctx, const s4g_static_mesh *mesh, float yaw_deg) {
    float cx, cy, cz, radius;
    float aspect;
    size_t i;

    if (!ctx || !mesh || !mesh->positions || mesh->index_count < 3)
        return 0;

    mesh_bounds(mesh, &cx, &cy, &cz, &radius);
    aspect = (float)ctx->width / (float)ctx->height;

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    perspective_matrix(45.f, aspect, 4.f, radius * 20.f);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(0.f, 0.f, -radius * 2.2f);
    glRotatef(18.f, 1.f, 0.f, 0.f);
    glRotatef(yaw_deg, 0.f, 1.f, 0.f);
    glTranslatef(-cx, -cy, -cz);

    glColor3f(0.75f, 0.78f, 0.82f);
    glBegin(GL_TRIANGLES);
    for (i = 0; i + 2 < mesh->index_count; i += 3) {
        uint16_t i0 = mesh->indices[i];
        uint16_t i1 = mesh->indices[i + 1];
        uint16_t i2 = mesh->indices[i + 2];
        const s4g_vec3 *v0;
        const s4g_vec3 *v1;
        const s4g_vec3 *v2;
        const s4g_vec3 *n = mesh->normals;

        if (i0 >= mesh->vertex_count || i1 >= mesh->vertex_count || i2 >= mesh->vertex_count)
            continue;
        v0 = &mesh->positions[i0];
        v1 = &mesh->positions[i1];
        v2 = &mesh->positions[i2];
        if (n)
            glNormal3f(n[i0].x, n[i0].y, n[i0].z);
        glVertex3f(v0->x, v0->y, v0->z);
        if (n)
            glNormal3f(n[i1].x, n[i1].y, n[i1].z);
        glVertex3f(v1->x, v1->y, v1->z);
        if (n)
            glNormal3f(n[i2].x, n[i2].y, n[i2].z);
        glVertex3f(v2->x, v2->y, v2->z);
    }
    glEnd();
    return 1;
}
