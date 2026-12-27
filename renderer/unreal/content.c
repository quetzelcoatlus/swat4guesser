#include "unreal/content.h"

#include <stdio.h>
#include <string.h>

static int join2(const char *a, const char *b, char *out, size_t cap) {
    size_t la = strlen(a);
    size_t lb = strlen(b);
    int need_slash = (la > 0 && a[la - 1] != '/' && a[la - 1] != '\\');
    size_t need = la + lb + (need_slash ? 1 : 0) + 1;
    if (need > cap)
        return 0;
    snprintf(out, cap, "%s%s%s", a, need_slash ? "/" : "", b);
    return 1;
}

static int under_content_tree(const char *rel) {
    static const char *prefixes[] = {"Maps/", "maps/", "Maps\\", "maps\\",     "System/", "system/",
                                     "System\\", "system\\", "StaticMeshes/", "StaticMeshes\\",
                                     "Textures/", "Textures\\"};
    size_t i;
    for (i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); i++) {
        size_t n = strlen(prefixes[i]);
        if (strncmp(rel, prefixes[i], n) == 0)
            return 1;
    }
    return 0;
}

static int resolve_path(const char *content_dir, const char *relpath, char *out, size_t out_cap) {
    const char *rel = relpath;
    char maps_path[1024];

    if (!content_dir || !relpath || !out || out_cap < 2)
        return 0;

    if (under_content_tree(rel))
        return join2(content_dir, rel, out, out_cap);

    if (!join2(content_dir, "Maps", maps_path, sizeof(maps_path)))
        return 0;
    return join2(maps_path, rel, out, out_cap);
}

int s4g_content_load(const char *content_dir, const char *relpath, ue_package *pkg, char *path, size_t path_cap) {
    return resolve_path(content_dir, relpath, path, path_cap) && ue_package_load_file(pkg, path);
}

const char *s4g_content_name(const char *path) {
    const char *slash = strrchr(path, '/');
    const char *bslash = strrchr(path, '\\');
    const char *base = path;
    char *dot;
    static char buf[128];

    if (slash && slash + 1 > base)
        base = slash + 1;
    if (bslash && bslash + 1 > base)
        base = bslash + 1;

    strncpy(buf, base, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    dot = strrchr(buf, '.');
    if (dot)
        *dot = '\0';
    return buf;
}
