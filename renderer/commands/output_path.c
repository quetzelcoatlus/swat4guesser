#include "commands/output_path.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"

static void slugify_map_name(const char *map_relpath, char *out, size_t cap) {
    const char *base = map_relpath;
    const char *slash;
    size_t i, w;

    if (!map_relpath || !out || cap < 2) {
        if (out && cap)
            out[0] = '\0';
        return;
    }
    slash = strrchr(map_relpath, '/');
    if (!slash)
        slash = strrchr(map_relpath, '\\');
    if (slash && slash[1])
        base = slash + 1;

    w = 0;
    for (i = 0; base[i] && w + 2 < cap; i++) {
        char c = base[i];
        if (c == '.')
            break;
        if (c == '_' || c == ' ') {
            out[w++] = '-';
            continue;
        }
        if (i > 0 && c >= 'A' && c <= 'Z' && base[i - 1] >= 'a' && base[i - 1] <= 'z')
            out[w++] = '-';
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
        out[w++] = c;
    }
    out[w] = '\0';
}

typedef struct version_search {
    const char *slug;
    int max;
} version_search;

static int check_version(const char *name, void *user) {
    version_search *s = (version_search *)user;
    size_t n = strlen(s->slug), len = strlen(name);
    int v;
    if (strncmp(name, s->slug, n) != 0 || strncmp(name + n, "-v", 2) != 0 || len < 4 || s4g_stricmp(name + len - 4, ".png") != 0)
        return 1;
    v = (int)strtol(name + n + 2, NULL, 10);
    if (v > s->max)
        s->max = v;
    return 1;
}

static int next_map_version(const char *slug) {
    version_search s = {slug, 0};
    s4g_each_file(S4G_OUTPUT_DIR, check_version, &s);
    return s.max + 1;
}

static void ensure_render_dir(void) {
    s4g_make_dir(S4G_OUTPUT_DIR);
}

int s4g_output_path(const char *basename, char *out, size_t out_cap) {
    int n;
    if (!basename || !out || out_cap < strlen(S4G_OUTPUT_DIR) + 8)
        return 0;
    ensure_render_dir();
    n = snprintf(out, out_cap, "%s/%s.png", S4G_OUTPUT_DIR, basename);
    return n > 0 && (size_t)n < out_cap;
}

int s4g_output_path_numbered(const char *map_relpath, char *out, size_t out_cap) {
    char slug[128];
    int ver;
    int n;

    if (!map_relpath || !out || out_cap < 32)
        return 0;
    slugify_map_name(map_relpath, slug, sizeof(slug));
    if (!slug[0])
        strcpy(slug, "map");
    ensure_render_dir();
    ver = next_map_version(slug);
    n = snprintf(out, out_cap, "%s/%s-v%d.png", S4G_OUTPUT_DIR, slug, ver);
    return n > 0 && (size_t)n < out_cap;
}
