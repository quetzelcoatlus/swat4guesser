#ifndef OPTIONS_H
#define OPTIONS_H

#include <stddef.h>

typedef enum s4g_camera_mode {
    S4G_CAMERA_SPAWN = 0,
    S4G_CAMERA_OVERVIEW = 1,
    S4G_CAMERA_EDITOR = 2 /* level designer viewports saved in the map */
} s4g_camera_mode;

typedef struct s4g_options {
    const char *content_dir;
    const char *map_relpath;
    const char *out_path;
    unsigned width;
    unsigned height;
    unsigned seed;
    s4g_camera_mode camera_mode;
    float look_yaw_add;
    float look_pitch_add;
    float overview_yaw_deg;
    float overview_pitch_deg;
    int have_pos;
    float pos[3];
    float fov_deg;  /* horizontal */
    float exposure; /* light multiplier; the engine modulates by 2 */
    float display[3]; /* brightness, contrast, gamma: the game's video settings */
    const char *game_dir; /* export guess frames, plans and map.json here */
    unsigned game_frames;
    int list_exports;
    int probe_mesh;
    int smoke;
    int verbose;
} s4g_options;

void s4g_print_usage(const char *argv0);

/* Returns 0 if the program should stop: the arguments are wrong or --help was asked for. */
int s4g_parse_options(int argc, char **argv, s4g_options *opt);

#endif
