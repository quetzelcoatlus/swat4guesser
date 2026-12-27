#include "platform.h"

#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static int lower(int c) {
    return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c;
}

int s4g_stricmp(const char *a, const char *b) {
    while (*a && lower((unsigned char)*a) == lower((unsigned char)*b)) {
        a++;
        b++;
    }
    return lower((unsigned char)*a) - lower((unsigned char)*b);
}

#ifdef _WIN32

void s4g_make_dir(const char *path) {
    (void)_mkdir(path);
}

void s4g_each_file(const char *dir, int (*fn)(const char *name, void *user), void *user) {
    char pattern[1024];
    WIN32_FIND_DATAA fd;
    HANDLE h;

    snprintf(pattern, sizeof(pattern), "%s/*", dir);
    h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    while (fn(fd.cFileName, user) && FindNextFileA(h, &fd))
        ;
    FindClose(h);
}

FILE *s4g_open_read(const char *path) {
    return fopen(path, "rb");
}

#else

void s4g_make_dir(const char *path) {
    (void)mkdir(path, 0777);
}

void s4g_each_file(const char *dir, int (*fn)(const char *name, void *user), void *user) {
    DIR *d = opendir(dir);
    struct dirent *e;

    if (!d)
        return;
    while ((e = readdir(d)) != NULL && fn(e->d_name, user))
        ;
    closedir(d);
}

typedef struct case_search {
    char *part; /* replaced by the name found; same length */
    int found;
} case_search;

static int match_case(const char *name, void *user) {
    case_search *c = (case_search *)user;
    if (s4g_stricmp(name, c->part))
        return 1;
    memcpy(c->part, name, strlen(name));
    c->found = 1;
    return 0;
}

FILE *s4g_open_read(const char *path) {
    char p[2048];
    char *part, *end;
    FILE *f = fopen(path, "rb");

    if (f || strlen(path) >= sizeof(p))
        return f;
    strcpy(p, path);
    for (part = p; *part; part++)
        if (*part == '\\')
            *part = '/';
    /* Correct one part of the path after the other. */
    for (part = p; *part; part = end) {
        char keep;
        while (*part == '/')
            part++;
        end = part + strcspn(part, "/");
        if (end == part)
            break;
        keep = *end;
        *end = '\0';
        if (access(p, F_OK) != 0) {
            case_search c = {part, 0};
            char dir[2048];
            size_t n = (size_t)(part - p);
            memcpy(dir, p, n);
            dir[n] = '\0';
            s4g_each_file(n ? dir : ".", match_case, &c);
            if (!c.found)
                return NULL;
        }
        *end = keep;
    }
    return fopen(p, "rb");
}

#endif
