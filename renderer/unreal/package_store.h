#ifndef PACKAGE_STORE_H
#define PACKAGE_STORE_H

#include "unreal/package.h"

/* Loads content packages on demand and resolves references across them. */
typedef struct s4g_package_store s4g_package_store;

typedef struct s4g_obj {
    const ue_package *pkg;
    size_t index; /* export index */
} s4g_obj;

s4g_package_store *s4g_package_store_create(const char *content_dir);
void s4g_package_store_destroy(s4g_package_store *s);
const ue_package *s4g_package_store_get(s4g_package_store *s, const char *package_name);
/* Follow an object reference; imports are looked up by name and class in their package. */
int s4g_package_store_resolve(s4g_package_store *s, const ue_package *pkg, int32_t ref, s4g_obj *out);

const char *s4g_obj_class(const s4g_obj *o);
const char *s4g_obj_name(const s4g_obj *o);

#endif
