#include "commands/commands.h"
#include "commands/output_path.h"
#include "game_export/game_export.h"
#include "options.h"
#include "platform.h"
#include "unreal/content.h"

#include <stdio.h>
#include <string.h>

static int has_extension(const char *path, const char *ext) {
    size_t n = strlen(path), e = strlen(ext);
    return n >= e && s4g_stricmp(path + n - e, ext) == 0;
}

static int render(s4g_options *opt) {
    char default_out[512];
    int is_map = has_extension(opt->map_relpath, ".s4m");

    if (!is_map && !has_extension(opt->map_relpath, ".usx")) {
        fprintf(stderr, "Unknown package type for render (use .s4m or .usx): %s\n", opt->map_relpath);
        return 0;
    }
    if (is_map && opt->game_dir)
        return s4g_export_game(opt);
    if (!opt->out_path) {
        if (!(is_map ? s4g_output_path_numbered(opt->map_relpath, default_out, sizeof(default_out))
                     : s4g_output_path(s4g_content_name(opt->map_relpath), default_out, sizeof(default_out)))) {
            fprintf(stderr, "Failed to build default path under %s/\n", S4G_OUTPUT_DIR);
            return 0;
        }
        opt->out_path = default_out;
    }
    return is_map ? s4g_render_map(opt) : s4g_render_mesh(opt);
}

int main(int argc, char **argv) {
    s4g_options opt;

    if (!s4g_parse_options(argc, argv, &opt))
        return 1;
    if (opt.list_exports)
        return s4g_list_exports(&opt) ? 0 : 2;
    if (opt.probe_mesh)
        return s4g_probe_mesh(&opt) ? 0 : 2;
    if (opt.smoke)
        return s4g_render_test(&opt) ? 0 : 2;
    if (opt.content_dir && opt.map_relpath)
        return render(&opt) ? 0 : 2;

    fprintf(stderr, "Need --content and --map for map/mesh render (optional --out; default renders/), or use --smoke / --list-exports.\n");
    s4g_print_usage(argv[0]);
    return 1;
}
