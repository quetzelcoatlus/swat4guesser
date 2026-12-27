#include "unreal/package.h"
#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define S4G_PKG_MAGIC 0x9E2A83C1u

static int read_names(ue_reader *r, ue_package *pkg) {
    size_t i;

    if (pkg->name_count == 0)
        return 1;

    pkg->names = (ue_name *)calloc(pkg->name_count, sizeof(ue_name));
    if (!pkg->names)
        return 0;

    for (i = 0; i < pkg->name_count; i++) {
        int32_t len = 0;
        char *buf;

        if (!ue_read_compact_index(r, &len))
            return 0;

        if (len < 0)
            len = -len;

        buf = (char *)malloc((size_t)len + 1);
        if (!buf)
            return 0;
        if (len > 0 && !ue_read_bytes(r, buf, (size_t)len))
            return 0;
        buf[len] = '\0';

        if (len > 0 && buf[len - 1] == '\0')
            buf[len - 1] = '\0';

        pkg->names[i].text = buf;
        if (!ue_read_u32_le(r, &pkg->names[i].flags))
            return 0;
    }
    return 1;
}

static int read_one_import(ue_reader *r, ue_import *imp) {
    if (!ue_read_compact_index(r, &imp->class_package_index))
        return 0;
    if (!ue_read_compact_index(r, &imp->class_name_index))
        return 0;
    if (!ue_read_i32_le(r, &imp->package_index))
        return 0;
    if (!ue_read_compact_index(r, &imp->object_name_index))
        return 0;
    return 1;
}

static int read_imports(ue_reader *r, ue_package *pkg, size_t region_end) {
    size_t i;
    size_t cap;

    if (pkg->import_count == 0)
        return 1;
    if (pkg->import_offset == 0 || pkg->import_offset >= pkg->data_size)
        return 0;
    if (region_end <= pkg->import_offset || region_end > pkg->data_size)
        region_end = pkg->data_size;

    cap = pkg->import_count;
    pkg->imports = (ue_import *)calloc(cap, sizeof(ue_import));
    if (!pkg->imports)
        return 0;
    if (!ue_seek(r, pkg->import_offset))
        return 0;
    for (i = 0; i < cap; i++) {
        if (r->pos >= region_end)
            break;
        if (!read_one_import(r, &pkg->imports[i]))
            break;
    }
    pkg->import_count = i;
    return 1;
}

const char *ue_package_class_name(const ue_package *pkg, int32_t class_index) {
    if (!pkg)
        return "";
    if (class_index < 0) {
        size_t ii = (size_t)(-class_index - 1);
        if (pkg->imports && ii < pkg->import_count)
            return ue_package_name(pkg, pkg->imports[ii].object_name_index);
    } else if (class_index > 0) {
        size_t ei = (size_t)(class_index - 1);
        if (pkg->exports && ei < pkg->export_count)
            return ue_package_name(pkg, pkg->exports[ei].name_index);
    }
    return "";
}

const char *ue_package_object_name(const ue_package *pkg, int32_t package_ref) {
    if (!pkg)
        return "";
    if (package_ref > 0) {
        size_t ei = (size_t)(package_ref - 1);
        if (pkg->exports && ei < pkg->export_count)
            return ue_package_name(pkg, pkg->exports[ei].name_index);
    } else if (package_ref < 0) {
        size_t ii = (size_t)(-package_ref - 1);
        if (pkg->imports && ii < pkg->import_count)
            return ue_package_name(pkg, pkg->imports[ii].object_name_index);
    }
    return "";
}

static int read_one_export(ue_reader *r, ue_export *e) {
    e->serial_offset = 0;
    return ue_read_compact_index(r, &e->class_index) && ue_read_compact_index(r, &e->super_index) &&
           ue_read_i32_le(r, &e->package_index) && ue_read_compact_index(r, &e->name_index) &&
           ue_read_u32_le(r, &e->object_flags) && ue_read_compact_index(r, &e->serial_size) &&
           (e->serial_size <= 0 || ue_read_compact_index(r, &e->serial_offset));
}

int ue_package_serial_bounds(const ue_package *pkg, size_t *data_end_out) {
    size_t data_end;

    if (!pkg)
        return 0;
    data_end = pkg->data_size;
    if (pkg->import_offset > pkg->name_offset && pkg->import_offset < pkg->data_size)
        data_end = pkg->import_offset;
    if (data_end_out)
        *data_end_out = data_end;
    return 1;
}

int ue_export_sane(const ue_package *pkg, const ue_export *e) {
    size_t data_end = 0;
    size_t serial_end;

    if (!pkg || !e)
        return 0;
    if (e->name_index < 0 || (size_t)e->name_index >= pkg->name_count)
        return 0;
    if (e->serial_size < 0 || e->serial_size > 64 * 1024 * 1024)
        return 0;
    if (e->serial_size == 0)
        return 1;
    if (!ue_package_serial_bounds(pkg, &data_end))
        return 0;
    if (e->serial_offset < (int32_t)pkg->name_offset)
        return 0;
    if (e->serial_offset < 0 || (size_t)e->serial_offset >= data_end)
        return 0;
    serial_end = (size_t)e->serial_offset + (size_t)e->serial_size;
    if (serial_end > data_end || serial_end > pkg->data_size)
        return 0;
    return 1;
}

static int read_generations(ue_reader *r) {
    int32_t count = 0;
    if (!ue_skip(r, 16) || !ue_read_i32_le(r, &count) || count < 0 || count > 4096)
        return 0;
    return ue_skip(r, (size_t)count * 8);
}

static int read_exports(ue_reader *r, ue_package *pkg) {
    size_t i;
    if (pkg->export_count == 0)
        return 1;
    pkg->exports = (ue_export *)calloc(pkg->export_count, sizeof(ue_export));
    if (!pkg->exports || !ue_seek(r, pkg->export_offset))
        return 0;
    for (i = 0; i < pkg->export_count; i++)
        if (!read_one_export(r, &pkg->exports[i]))
            return 0;
    return 1;
}

int ue_package_load_file(ue_package *pkg, const char *path) {
    FILE *f;
    long fsize;
    ue_reader r;
    uint32_t magic;

    memset(pkg, 0, sizeof(*pkg));

    f = s4g_open_read(path);
    if (!f)
        return 0;

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return 0;
    }
    fsize = ftell(f);
    if (fsize <= 0) {
        fclose(f);
        return 0;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return 0;
    }

    pkg->owned_data = (uint8_t *)malloc((size_t)fsize);
    if (!pkg->owned_data) {
        fclose(f);
        return 0;
    }
    if (fread(pkg->owned_data, 1, (size_t)fsize, f) != (size_t)fsize) {
        fclose(f);
        return 0;
    }
    fclose(f);

    pkg->data_size = (size_t)fsize;
    ue_reader_init(&r, pkg->owned_data, pkg->data_size);

    if (!ue_read_u32_le(&r, &magic) || magic != S4G_PKG_MAGIC)
        return 0;
    if (!ue_read_u16_le(&r, &pkg->version))
        return 0;
    if (!ue_read_u16_le(&r, &pkg->licensee))
        return 0;
    if (!ue_read_u32_le(&r, &pkg->flags))
        return 0;
    if (!ue_read_u32_le(&r, (uint32_t *)&pkg->name_count))
        return 0;
    if (!ue_read_u32_le(&r, &pkg->name_offset))
        return 0;
    if (!ue_read_u32_le(&r, (uint32_t *)&pkg->export_count))
        return 0;
    if (!ue_read_u32_le(&r, &pkg->export_offset))
        return 0;
    if (!ue_read_u32_le(&r, &pkg->import_count))
        return 0;
    if (!ue_read_u32_le(&r, &pkg->import_offset))
        return 0;
    if (!read_generations(&r))
        return 0;

    if (!ue_seek(&r, pkg->name_offset))
        return 0;
    if (!read_names(&r, pkg))
        return 0;
    pkg->name_table_end = r.pos;

    if (!read_imports(&r, pkg, pkg->export_offset))
        pkg->import_count = 0;
    if (!read_exports(&r, pkg))
        return 0;

    return 1;
}

void ue_package_free(ue_package *pkg) {
    size_t i;
    if (!pkg)
        return;
    if (pkg->names) {
        for (i = 0; i < pkg->name_count; i++)
            free(pkg->names[i].text);
        free(pkg->names);
    }
    free(pkg->imports);
    free(pkg->exports);
    free(pkg->owned_data);
    memset(pkg, 0, sizeof(*pkg));
}

const char *ue_package_name(const ue_package *pkg, int32_t index) {
    if (!pkg || index < 0 || (size_t)index >= pkg->name_count)
        return "";
    return pkg->names[index].text ? pkg->names[index].text : "";
}

size_t ue_package_sane_export_count(const ue_package *pkg) {
    size_t i, n = 0;
    if (!pkg || !pkg->exports)
        return 0;
    for (i = 0; i < pkg->export_count; i++) {
        if (ue_export_sane(pkg, &pkg->exports[i]))
            n++;
    }
    return n;
}

static int find_name_index(const ue_package *pkg, const char *name) {
    size_t i;
    if (!pkg || !name)
        return -1;
    for (i = 0; i < pkg->name_count; i++) {
        if (pkg->names[i].text && !strcmp(pkg->names[i].text, name))
            return (int)i;
    }
    return -1;
}

long ue_package_find_export_by_name(const ue_package *pkg, const char *name) {
    int name_index;
    long best = -1;
    int32_t best_serial = -1;
    size_t i;

    name_index = find_name_index(pkg, name);
    if (name_index < 0)
        return -1;

    for (i = 0; i < pkg->export_count; i++) {
        const ue_export *e = &pkg->exports[i];
        if (e->name_index != name_index)
            continue;
        if (!ue_export_sane(pkg, e))
            continue;
        if (e->serial_size > best_serial) {
            best_serial = e->serial_size;
            best = (long)i;
        }
    }
    return best;
}

const ue_export *ue_package_get_export(const ue_package *pkg, size_t index) {
    if (!pkg || !pkg->exports || index >= pkg->export_count)
        return NULL;
    return &pkg->exports[index];
}

int ue_package_reader_for_export_relaxed(const ue_package *pkg, size_t export_index,
                                         ue_reader *out) {
    const ue_export *e;

    if (!pkg || !out)
        return 0;
    e = ue_package_get_export(pkg, export_index);
    if (!e || e->serial_size <= 0 || e->serial_offset < 0)
        return 0;
    if ((size_t)e->serial_offset + (size_t)e->serial_size > pkg->data_size)
        return 0;
    ue_reader_init(out, pkg->owned_data, pkg->data_size);
    return ue_seek(out, (size_t)e->serial_offset);
}
