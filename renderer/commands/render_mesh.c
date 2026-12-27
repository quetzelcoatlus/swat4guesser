#include "commands/commands.h"

#include "graphics/gl_context.h"
#include "graphics/image_file.h"
#include "graphics/mesh_renderer.h"
#include "unreal/content.h"

#include <GLFW/glfw3.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int s4g_render_mesh(const s4g_options *opt) {
    char path[1024];
    ue_package pkg;
    long exp_idx;
    s4g_static_mesh mesh;
    s4g_gl_context gl;
    unsigned char *rgb;
    size_t nbytes;
    float yaw;

    if (!opt->out_path) {
        fprintf(stderr, "--out is required for mesh render\n");
        return 0;
    }
    if (!opt->content_dir || !opt->map_relpath ||
        !s4g_content_load(opt->content_dir, opt->map_relpath, &pkg, path, sizeof(path))) {
        fprintf(stderr, "Failed to parse package\n");
        return 0;
    }

    exp_idx = s4g_static_mesh_find(&pkg, s4g_content_name(path));
    if (exp_idx < 0) {
        fprintf(stderr, "No loadable StaticMesh export in %s\n", path);
        ue_package_free(&pkg);
        return 0;
    }

    memset(&mesh, 0, sizeof(mesh));
    if (!s4g_static_mesh_load_export(&pkg, (size_t)exp_idx, &mesh)) {
        fprintf(stderr, "StaticMesh load failed for export #%ld\n", exp_idx);
        ue_package_free(&pkg);
        return 0;
    }
    ue_package_free(&pkg);

    if (opt->verbose)
        fprintf(stderr, "Mesh export #%ld: verts=%zu indices=%zu\n", exp_idx, mesh.vertex_count,
                mesh.index_count);

    if (!s4g_gl_init(&gl, opt->width, opt->height, 0)) {
        s4g_static_mesh_free(&mesh);
        fprintf(stderr, "OpenGL init failed\n");
        return 0;
    }

    yaw = (float)((opt->seed * 37u) % 360u);
    s4g_gl_begin_frame(&gl, 0.12f, 0.14f, 0.18f);
    if (!s4g_gl_draw_static_mesh(&gl, &mesh, yaw)) {
        s4g_static_mesh_free(&mesh);
        s4g_gl_shutdown(&gl);
        fprintf(stderr, "Mesh draw failed\n");
        return 0;
    }
    glfwPollEvents();

    nbytes = (size_t)opt->width * (size_t)opt->height * 3;
    rgb = (unsigned char *)malloc(nbytes);
    if (!rgb) {
        s4g_static_mesh_free(&mesh);
        s4g_gl_shutdown(&gl);
        return 0;
    }
    if (!s4g_gl_read_rgb(&gl, rgb, nbytes) || !s4g_write_image(opt->out_path, (int)opt->width, (int)opt->height, rgb)) {
        fprintf(stderr, "PNG export failed: %s\n", opt->out_path);
        free(rgb);
        s4g_static_mesh_free(&mesh);
        s4g_gl_shutdown(&gl);
        return 0;
    }

    free(rgb);
    s4g_static_mesh_free(&mesh);
    s4g_gl_shutdown(&gl);
    printf("Wrote %s (%zux%zu mesh)\n", opt->out_path, (size_t)opt->width, (size_t)opt->height);
    return 1;
}
