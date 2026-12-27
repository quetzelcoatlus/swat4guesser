#ifndef COMMANDS_H
#define COMMANDS_H

#include "options.h"

/* What the program can do. Each returns 1 on success. Writing the game's data is in game_export/. */

int s4g_render_map(const s4g_options *opt);   /* one picture of a map */
int s4g_render_mesh(const s4g_options *opt);  /* one picture of a mesh */
int s4g_render_test(const s4g_options *opt);  /* a plain picture: does OpenGL work? */
int s4g_list_exports(const s4g_options *opt); /* what is inside a package */
int s4g_probe_mesh(const s4g_options *opt);   /* size of the largest mesh in a package */

#endif
