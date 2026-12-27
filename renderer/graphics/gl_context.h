#ifndef GL_CONTEXT_H
#define GL_CONTEXT_H

#include <stddef.h>

typedef struct s4g_gl_context {
    void *window;
    unsigned width;
    unsigned height;
} s4g_gl_context;

int s4g_gl_init(s4g_gl_context *ctx, unsigned width, unsigned height, int visible);
void s4g_gl_shutdown(s4g_gl_context *ctx);
int s4g_gl_begin_frame(s4g_gl_context *ctx, float r, float g, float b);
int s4g_gl_read_rgb(const s4g_gl_context *ctx, unsigned char *rgb, size_t rgb_bytes);

#endif
