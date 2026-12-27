#ifndef UE_PACKAGE_H
#define UE_PACKAGE_H

#include "unreal/reader.h"

#include <stddef.h>
#include <stdint.h>

typedef struct ue_name {
    char *text;
    uint32_t flags;
} ue_name;

typedef struct ue_import {
    int32_t class_package_index;
    int32_t class_name_index;
    int32_t package_index;
    int32_t object_name_index;
} ue_import;

typedef struct ue_export {
    int32_t class_index;
    int32_t super_index;
    int32_t package_index;
    int32_t name_index;
    uint32_t object_flags;
    int32_t serial_size;
    int32_t serial_offset;
} ue_export;

typedef struct ue_package {
    uint8_t *owned_data;
    size_t data_size;
    uint16_t version;
    uint16_t licensee;
    uint32_t flags;
    uint32_t name_offset;
    size_t name_table_end;
    uint32_t import_count;
    uint32_t import_offset;
    uint32_t export_offset;
    ue_import *imports;
    ue_name *names;
    size_t name_count;
    ue_export *exports;
    size_t export_count;
} ue_package;

int ue_package_load_file(ue_package *pkg, const char *path);
void ue_package_free(ue_package *pkg);
const char *ue_package_name(const ue_package *pkg, int32_t index);
const char *ue_package_class_name(const ue_package *pkg, int32_t class_index);
const char *ue_package_object_name(const ue_package *pkg, int32_t package_ref);

int ue_export_sane(const ue_package *pkg, const ue_export *e);
size_t ue_package_sane_export_count(const ue_package *pkg);
long ue_package_find_export_by_name(const ue_package *pkg, const char *name);
int ue_package_serial_bounds(const ue_package *pkg, size_t *data_end_out);

const ue_export *ue_package_get_export(const ue_package *pkg, size_t index);
int ue_package_reader_for_export_relaxed(const ue_package *pkg, size_t export_index, ue_reader *out);

#endif
