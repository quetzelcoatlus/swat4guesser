#ifndef OUTPUT_PATH_H
#define OUTPUT_PATH_H

#include <stddef.h>

/* File names for pictures when --out is not given. Both create the folder. */
#define S4G_OUTPUT_DIR "renders"

int s4g_output_path(const char *basename, char *out, size_t out_cap);
/* Adds the next free number: mp-hotel-v1.png, mp-hotel-v2.png, ... */
int s4g_output_path_numbered(const char *map_relpath, char *out, size_t out_cap);

#endif
