#ifndef CONTENT_H
#define CONTENT_H

#include "unreal/package.h"

/* Files in the game's Content folder. A path without a known folder is taken to be in Maps. */

/* Loads a package and writes its full path to `path`. */
int s4g_content_load(const char *content_dir, const char *relpath, ue_package *pkg, char *path, size_t path_cap);

/* File name without folder and extension; valid until the next call. */
const char *s4g_content_name(const char *path);

#endif
