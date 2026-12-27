#include "commands/commands.h"

#include "unreal/content.h"
#include "unreal/static_mesh.h"

#include <stdio.h>

int s4g_list_exports(const s4g_options *opt) {
    char path[1024];
    ue_package pkg;
    size_t i, shown = 0;
    size_t sane, data_end;

    if (!opt->content_dir || !opt->map_relpath ||
        !s4g_content_load(opt->content_dir, opt->map_relpath, &pkg, path, sizeof(path))) {
        fprintf(stderr, "Failed to parse package (need --content and --map)\n");
        return 0;
    }

    sane = ue_package_sane_export_count(&pkg);
    ue_package_serial_bounds(&pkg, &data_end);

    fprintf(stderr, "Package summary: ver=%u lic=%u names=%zu exports=%zu sane_exports=%zu\n",
            pkg.version, pkg.licensee, pkg.name_count, pkg.export_count, sane);
    fprintf(stderr, "Tables: name@%u..%zu import@%u(%u) export@%u serial_end@%zu\n",
            pkg.name_offset, pkg.name_table_end, pkg.import_offset, pkg.import_count, pkg.export_offset,
            data_end);

    {
        long idx = ue_package_find_export_by_name(&pkg, s4g_content_name(path));
        if (idx >= 0) {
            const ue_export *e = &pkg.exports[idx];
            fprintf(stderr, "Named export: index=%ld name=%s serial=%d @ %d class=%d\n", idx,
                    ue_package_name(&pkg, e->name_index), e->serial_size, e->serial_offset,
                    e->class_index);
        }
    }

    printf("Package: %s\n", path);
    printf("Exports (sane only, max 60 rows):\n");
    for (i = 0; i < pkg.export_count && shown < 60; i++) {
        const ue_export *e = &pkg.exports[i];
        const char *name;

        if (!ue_export_sane(&pkg, e))
            continue;
        name = ue_package_name(&pkg, e->name_index);
        printf("%4zu  %-36s class=%6d  serial=%7d @ %d\n", i, name, e->class_index,
               e->serial_size, e->serial_offset);
        shown++;
    }
    if (shown == 0)
        printf("(no sane exports; table layout may still be wrong for this package)\n");

    ue_package_free(&pkg);
    return 1;
}

int s4g_probe_mesh(const s4g_options *opt) {
    char path[1024];
    ue_package pkg;
    s4g_static_mesh mesh;
    int hit;

    if (!opt->content_dir || !opt->map_relpath ||
        !s4g_content_load(opt->content_dir, opt->map_relpath, &pkg, path, sizeof(path))) {
        fprintf(stderr, "Failed to parse package\n");
        return 0;
    }
    hit = s4g_static_mesh_find(&pkg, NULL);
    if (hit < 0 || !s4g_static_mesh_load_export(&pkg, (size_t)hit, &mesh)) {
        fprintf(stderr, "No loadable StaticMesh export in %s\n", path);
        ue_package_free(&pkg);
        return 0;
    }
    printf("Package: %s\n", path);
    printf("StaticMesh export #%d name=%s serial=%d @ %d\n", hit, ue_package_name(&pkg, pkg.exports[hit].name_index),
           pkg.exports[hit].serial_size, pkg.exports[hit].serial_offset);
    printf("Probe: verts=%zu indices=%zu\n", mesh.vertex_count, mesh.index_count);
    s4g_static_mesh_free(&mesh);
    ue_package_free(&pkg);
    return 1;
}
