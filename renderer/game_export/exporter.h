#ifndef EXPORTER_H
#define EXPORTER_H

/* Shared by the files that write the game's data. Not for use outside game_export/. */

#include "graphics/map_session.h"
#include "options.h"

#include <stdint.h>

#define MAX_FLOORS 8

/* size of the small pictures used to judge a view */
#define PROBE_W 128
#define PROBE_H 72

typedef struct nav_link {
    float a[3], b[3];
    float len;
} nav_link;

typedef struct spot {
    float eye[3], floor_z, yaw, pitch;
} spot;

typedef struct exporter {
    const s4g_options *opt;
    s4g_session *ses;
    const s4g_scene *sc;
    float (*nav)[3]; /* location per export */
    char *is_nav;    /* 1 = endpoint of a link */
    size_t export_count;
    nav_link *links;
    size_t link_count;
    float total_len;
    float nav_height;             /* above the floor */
    float floors[MAX_FLOORS];     /* floor surface heights, ascending */
    float floor_top[MAX_FLOORS], floor_low[MAX_FLOORS];
    int floor_count;
    float min[2], max[2]; /* plan bounds */
    uint32_t rng;
} exporter;

/* navigation.c */
int nav_load_links(exporter *e);
int nav_measure_height(exporter *e);
void nav_find_floors(exporter *e);
int nav_nearest_floor(const exporter *e, float z);
float nav_floor_below(const exporter *e, float x, float y, float z);
int compare_floats(const void *a, const void *b); /* for qsort */

/* spots.c */
int spot_random(exporter *e, spot *s);
int spot_pick_direction(exporter *e, const s4g_target *probe, spot *s);
/* Distance from s to the nearest of the n spots in `all`. */
float spot_distance(const spot *s, const spot *all, int n);

#endif
