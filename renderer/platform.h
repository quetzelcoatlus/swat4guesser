#ifndef S4G_PLATFORM_H
#define S4G_PLATFORM_H

/* Everything that differs between Windows and other systems. */

#include <stdio.h>

/* Compares two strings, ignoring ASCII case. */
int s4g_stricmp(const char *a, const char *b);

void s4g_make_dir(const char *path);

/* Calls fn with the name of every entry in dir, until it returns 0. */
void s4g_each_file(const char *dir, int (*fn)(const char *name, void *user), void *user);

/* Opens a file for reading. The game's data does not keep to the case of its file names, and maps are often given with
 * backslashes, so both are also accepted where the system itself is strict. */
FILE *s4g_open_read(const char *path);

#endif
