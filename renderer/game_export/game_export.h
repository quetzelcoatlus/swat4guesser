#ifndef GAME_EXPORT_H
#define GAME_EXPORT_H

#include "options.h"

/* Writes guess frames, one plan image per floor and map.json for a single map into opt->game_dir. */
int s4g_export_game(const s4g_options *opt);

#endif
