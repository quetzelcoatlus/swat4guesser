#ifndef TEXTURE_H
#define TEXTURE_H

#include "unreal/object.h"
#include "unreal/package_store.h"

/* Uploads a Texture object with its mipmaps. `p` holds its properties and `r` is placed just after them.
   Returns the OpenGL texture, or 0 if it cannot be read. */
unsigned s4g_texture_load(s4g_package_store *store, const s4g_obj *o, const ue_props *p, ue_reader *r, size_t end);
void s4g_texture_free(unsigned id);

#endif
