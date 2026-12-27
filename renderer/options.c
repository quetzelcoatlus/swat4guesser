#include "options.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void s4g_print_usage(const char *argv0) {
    fprintf(stderr,
            "Usage: %s --content DIR --map PATH [options]\n"
            "Options:\n"
            "  --out file.png    PNG output (default: renders/... for map/mesh; required for --smoke)\n"
            "  --seed N          RNG seed (default 1)\n"
            "  --width W         framebuffer width (default 1280)\n"
            "  --height H        framebuffer height (default 720)\n"
            "  --list-exports    List sane exports (summary on stderr)\n"
            "  --probe-mesh      Probe the largest StaticMesh in a .usx (without this option it is rendered)\n"
            "  --smoke           Hidden GL test pattern\n"
            "  --verbose         Log to stderr\n"
            "  --camera MODE     Map camera: spawn (default), editor or overview; --seed picks which\n"
            "  --pos X,Y,Z       Explicit eye position (use with --look-yaw / --look-pitch)\n"
            "  --game DIR        Write guess frames, floor plans and map.json for the map into DIR\n"
            "  --frames N        Number of guess frames for --game (default 30)\n"
            "  --fov DEG         Horizontal field of view (default 85)\n"
            "  --exposure X      Light multiplier (default 2)\n"
            "  --display B,C,G   Brightness, contrast, gamma as in Swat4.ini (default 0.6,0.6,1.2; 0.5,0.5,1 = off)\n"
            "  --look-yaw DEG    Add yaw for spawn FPS view (default 0)\n"
            "  --look-pitch DEG  Add pitch for spawn FPS view (default 0)\n"
            "  --overview-yaw DEG   Orbit yaw for overview (default 25)\n"
            "  --overview-pitch DEG Orbit pitch for overview (default 55)\n",
            argv0);
}

int s4g_parse_options(int argc, char **argv, s4g_options *opt) {
    int i;
    memset(opt, 0, sizeof(*opt));
    opt->width = 1280;
    opt->height = 720;
    opt->seed = 1;
    opt->camera_mode = S4G_CAMERA_SPAWN;
    opt->overview_yaw_deg = 25.f;
    opt->overview_pitch_deg = 55.f;
    opt->fov_deg = 85.f; /* SwatGame.ini DefaultFOV */
    opt->display[0] = 0.6f; /* Default.ini Brightness, Contrast, Gamma */
    opt->display[1] = 0.6f;
    opt->display[2] = 1.2f;
    opt->exposure = 2.f;
    opt->game_frames = 30;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--content") && i + 1 < argc)
            opt->content_dir = argv[++i];
        else if (!strcmp(argv[i], "--map") && i + 1 < argc)
            opt->map_relpath = argv[++i];
        else if (!strcmp(argv[i], "--out") && i + 1 < argc)
            opt->out_path = argv[++i];
        else if (!strcmp(argv[i], "--game") && i + 1 < argc)
            opt->game_dir = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc)
            opt->game_frames = (unsigned)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc)
            opt->seed = (unsigned)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--width") && i + 1 < argc)
            opt->width = (unsigned)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--height") && i + 1 < argc)
            opt->height = (unsigned)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--list-exports"))
            opt->list_exports = 1;
        else if (!strcmp(argv[i], "--probe-mesh"))
            opt->probe_mesh = 1;
        else if (!strcmp(argv[i], "--smoke"))
            opt->smoke = 1;
        else if (!strcmp(argv[i], "--camera") && i + 1 < argc) {
            const char *m = argv[++i];
            if (!strcmp(m, "overview"))
                opt->camera_mode = S4G_CAMERA_OVERVIEW;
            else if (!strcmp(m, "editor"))
                opt->camera_mode = S4G_CAMERA_EDITOR;
            else if (!strcmp(m, "spawn"))
                opt->camera_mode = S4G_CAMERA_SPAWN;
            else {
                fprintf(stderr, "Unknown --camera mode: %s (use spawn, editor or overview)\n", m);
                return 0;
            }
        }
        else if (!strcmp(argv[i], "--look-yaw") && i + 1 < argc)
            opt->look_yaw_add = strtof(argv[++i], NULL);
        else if (!strcmp(argv[i], "--look-pitch") && i + 1 < argc)
            opt->look_pitch_add = strtof(argv[++i], NULL);
        else if (!strcmp(argv[i], "--overview-yaw") && i + 1 < argc)
            opt->overview_yaw_deg = strtof(argv[++i], NULL);
        else if (!strcmp(argv[i], "--overview-pitch") && i + 1 < argc)
            opt->overview_pitch_deg = strtof(argv[++i], NULL);
        else if (!strcmp(argv[i], "--fov") && i + 1 < argc)
            opt->fov_deg = strtof(argv[++i], NULL);
        else if (!strcmp(argv[i], "--exposure") && i + 1 < argc)
            opt->exposure = strtof(argv[++i], NULL);
        else if (!strcmp(argv[i], "--display") && i + 1 < argc) {
            if (sscanf(argv[++i], "%f,%f,%f", &opt->display[0], &opt->display[1], &opt->display[2]) != 3 || opt->display[2] <= 0.f) {
                fprintf(stderr, "--display expects BRIGHTNESS,CONTRAST,GAMMA\n");
                return 0;
            }
        }
        else if (!strcmp(argv[i], "--pos") && i + 1 < argc) {
            if (sscanf(argv[++i], "%f,%f,%f", &opt->pos[0], &opt->pos[1], &opt->pos[2]) != 3) {
                fprintf(stderr, "--pos expects X,Y,Z\n");
                return 0;
            }
            opt->have_pos = 1;
        }
        else if (!strcmp(argv[i], "--verbose"))
            opt->verbose = 1;
        else if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
            s4g_print_usage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "Unknown argument: %s\n", argv[i]);
            s4g_print_usage(argv[0]);
            return 0;
        }
    }
    return 1;
}
