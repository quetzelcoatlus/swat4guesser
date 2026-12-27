#include "commands/commands.h"

#include "graphics/gl_context.h"
#include "graphics/image_file.h"

#include <GLFW/glfw3.h>

#include <stdio.h>
#include <stdlib.h>

int s4g_render_test(const s4g_options *opt) {
    s4g_gl_context gl;
    unsigned char *rgb;
    size_t nbytes;
    float t = (opt->seed % 100) / 100.f;

    if (!opt->out_path)
        return 0;

    if (!s4g_gl_init(&gl, opt->width, opt->height, 0)) {
        fprintf(stderr, "OpenGL init failed\n");
        return 0;
    }

    s4g_gl_begin_frame(&gl, 0.05f + t * 0.3f, 0.1f, 0.2f + t * 0.5f);
    glfwPollEvents();

    nbytes = (size_t)opt->width * (size_t)opt->height * 3;
    rgb = (unsigned char *)malloc(nbytes);
    if (!rgb) {
        s4g_gl_shutdown(&gl);
        return 0;
    }
    if (!s4g_gl_read_rgb(&gl, rgb, nbytes)) {
        free(rgb);
        s4g_gl_shutdown(&gl);
        return 0;
    }
    if (!s4g_write_image(opt->out_path, (int)opt->width, (int)opt->height, rgb)) {
        fprintf(stderr, "PNG write failed: %s\n", opt->out_path);
        free(rgb);
        s4g_gl_shutdown(&gl);
        return 0;
    }

    free(rgb);
    s4g_gl_shutdown(&gl);
    if (opt->verbose)
        fprintf(stderr, "Wrote %s\n", opt->out_path);
    return 1;
}
