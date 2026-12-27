#include "graphics/gl_context.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void on_glfw_error(int code, const char *text) {
    fprintf(stderr, "GLFW error 0x%x: %s\n", (unsigned)code, text);
}

int s4g_gl_init(s4g_gl_context *ctx, unsigned width, unsigned height, int visible) {
    GLFWwindow *win;

    memset(ctx, 0, sizeof(*ctx));
    ctx->width = width;
    ctx->height = height;

    glfwSetErrorCallback(on_glfw_error);
    if (!glfwInit())
        return 0;

    glfwWindowHint(GLFW_VISIBLE, visible ? GLFW_TRUE : GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_COMPAT_PROFILE);

    win = glfwCreateWindow((int)width, (int)height, "s4g", NULL, NULL);
    if (!win) {
        glfwTerminate();
        return 0;
    }

    glfwMakeContextCurrent(win);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(win);
        glfwTerminate();
        return 0;
    }

    ctx->window = win;
    return 1;
}

void s4g_gl_shutdown(s4g_gl_context *ctx) {
    if (!ctx)
        return;
    if (ctx->window)
        glfwDestroyWindow((GLFWwindow *)ctx->window);
    ctx->window = NULL;
    glfwTerminate();
}

int s4g_gl_begin_frame(s4g_gl_context *ctx, float r, float g, float b) {
    if (!ctx || !ctx->window)
        return 0;
    glViewport(0, 0, (GLsizei)ctx->width, (GLsizei)ctx->height);
    glClearColor(r, g, b, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    return 1;
}

int s4g_gl_read_rgb(const s4g_gl_context *ctx, unsigned char *rgb, size_t rgb_bytes) {
    size_t need;
    if (!ctx || !rgb)
        return 0;
    need = (size_t)ctx->width * (size_t)ctx->height * 3;
    if (rgb_bytes < need)
        return 0;
    glReadPixels(0, 0, (GLsizei)ctx->width, (GLsizei)ctx->height, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    return 1;
}
