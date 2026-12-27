#ifndef MESH_RENDERER_H
#define MESH_RENDERER_H

#include "unreal/static_mesh.h"
#include "graphics/gl_context.h"

int s4g_gl_draw_static_mesh(const s4g_gl_context *ctx, const s4g_static_mesh *mesh, float yaw_deg);

#endif
