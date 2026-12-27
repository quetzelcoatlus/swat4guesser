#ifndef UE_OBJECT_H
#define UE_OBJECT_H

#include "unreal/package.h"

/* Exact UE2 / SWAT 4 (v129, licensee 27) object header and tagged property decoding. */

enum {
    UE_PROP_BYTE = 1, UE_PROP_INT = 2, UE_PROP_BOOL = 3, UE_PROP_FLOAT = 4, UE_PROP_OBJECT = 5,
    UE_PROP_NAME = 6, UE_PROP_CLASS = 8, UE_PROP_ARRAY = 9, UE_PROP_STRUCT = 10,
    UE_PROP_VECTOR = 11, UE_PROP_ROTATOR = 12, UE_PROP_STR = 13
};

typedef struct ue_prop {
    const char *name;
    const char *struct_name;
    int type;
    int index;
    int bool_value;
    size_t start; /* absolute offset of the value */
    size_t size;
} ue_prop;

typedef struct ue_props {
    const ue_package *pkg;
    ue_prop *items;
    size_t count;
    size_t end; /* absolute offset just past the terminating None */
} ue_props;

void ue_props_free(ue_props *p);

/* Parse a tagged property list at r->pos. Fails if anything would cross `end`. */
int ue_props_read(const ue_package *pkg, ue_reader *r, size_t end, ue_props *out);

/* Version header (3, v1, v2) used throughout SWAT 4 serialisation. */
int ue_read_swat_header(ue_reader *r, int *v1, int *v2);

/* Position a reader after the object header and script state frame, at the property list. */
int ue_object_open(const ue_package *pkg, size_t export_index, ue_reader *r, size_t *end);
int ue_object_props(const ue_package *pkg, size_t export_index, ue_props *out);
/* A class export ends with its default properties. */
int ue_class_defaults(const ue_package *pkg, size_t export_index, ue_props *out);

const ue_prop *ue_prop_find(const ue_props *p, const char *name);
int ue_prop_float(const ue_props *p, const char *name, float *v);
int ue_prop_int(const ue_props *p, const char *name, int *v); /* byte, int and bool */
int ue_prop_ref(const ue_props *p, const char *name, int32_t *v);
int ue_prop_vec(const ue_props *p, const char *name, float v[3]);
int ue_prop_rot(const ue_props *p, const char *name, int32_t v[3]);
/* Actors deleted in the editor can stay in the file; the level's own actor list no longer contains them. */
int ue_actor_deleted(const ue_props *p);

#endif
