#include "graphics/texture.h"

#include <glad/glad.h>

#include <stdlib.h>
#include <string.h>

#ifndef GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83F2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif

/* ETextureFormat */
enum { TEXF_P8 = 0, TEXF_DXT1 = 3, TEXF_RGBA8 = 5, TEXF_DXT3 = 7, TEXF_DXT5 = 8, TEXF_L8 = 9 };

static int read_palette(s4g_package_store *store, const ue_package *pkg, const ue_props *p, unsigned char pal[256][4]) {
    int32_t ref, n, i;
    s4g_obj o;
    ue_reader r;
    ue_props q;
    size_t end;
    if (!ue_prop_ref(p, "Palette", &ref) || !s4g_package_store_resolve(store, pkg, ref, &o) ||
        !ue_object_open(o.pkg, o.index, &r, &end) || !ue_props_read(o.pkg, &r, end, &q))
        return 0;
    ue_props_free(&q);
    if (!ue_read_compact_index(&r, &n) || n < 1 || n > 256)
        return 0;
    for (i = 0; i < n; i++)
        if (!ue_read_bytes(&r, pal[i], 4))
            return 0;
    return 1;
}

static size_t mip_bytes(int fmt, int w, int h) {
    size_t blocks = (size_t)((w + 3) / 4) * (size_t)((h + 3) / 4);
    switch (fmt) {
    case TEXF_DXT1: return blocks * 8;
    case TEXF_DXT3:
    case TEXF_DXT5: return blocks * 16;
    case TEXF_RGBA8: return (size_t)w * h * 4;
    case TEXF_P8:
    case TEXF_L8: return (size_t)w * h;
    default: return 0;
    }
}

unsigned s4g_texture_load(s4g_package_store *store, const s4g_obj *o, const ue_props *p, ue_reader *r, size_t end) {
    unsigned char pal[256][4];
    int fmt = TEXF_P8, level;
    int32_t mips;
    GLuint id;

    ue_prop_int(p, "Format", &fmt);
    if (!mip_bytes(fmt, 4, 4) || !ue_read_compact_index(r, &mips) || mips < 1 || mips > 16)
        return 0;
    memset(pal, 255, sizeof(pal));
    if (fmt == TEXF_P8 && !read_palette(store, o->pkg, p, pal))
        return 0;

    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (level = 0; level < mips; level++) {
        int32_t self, stop, n, w, h;
        const unsigned char *data;
        size_t need;
        if (!ue_read_swat_header(r, NULL, NULL) || !ue_read_i32_le(r, &self) || !ue_skip(r, 1) || !ue_read_i32_le(r, &stop) ||
            !ue_read_compact_index(r, &n) || n < 0 || r->pos + (size_t)n != (size_t)stop || (size_t)stop + 10 > end)
            break;
        data = r->data + r->pos;
        r->pos = (size_t)stop;
        if (!ue_read_i32_le(r, &w) || !ue_read_i32_le(r, &h) || !ue_skip(r, 2) || w < 1 || h < 1 || w > 4096 || h > 4096)
            break;
        need = mip_bytes(fmt, w, h);
        if ((size_t)n < need)
            break;
        if (fmt == TEXF_DXT1 || fmt == TEXF_DXT3 || fmt == TEXF_DXT5) {
            GLenum gf = fmt == TEXF_DXT1   ? GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
                        : fmt == TEXF_DXT3 ? GL_COMPRESSED_RGBA_S3TC_DXT3_EXT
                                           : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
            glCompressedTexImage2D(GL_TEXTURE_2D, level, gf, w, h, 0, (GLsizei)need, data);
        } else if (fmt == TEXF_RGBA8) {
            glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA8, w, h, 0, GL_BGRA, GL_UNSIGNED_BYTE, data);
        } else {
            size_t i;
            unsigned char *px = (unsigned char *)malloc(need * 4);
            if (!px)
                break;
            for (i = 0; i < need; i++) {
                if (fmt == TEXF_P8)
                    memcpy(px + i * 4, pal[data[i]], 4);
                else {
                    px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = data[i];
                    px[i * 4 + 3] = 255;
                }
            }
            glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
            free(px);
        }
    }
    if (level == 0) {
        glDeleteTextures(1, &id);
        return 0;
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, level - 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, 8);
    return id;
}

void s4g_texture_free(unsigned id) {
    glDeleteTextures(1, &id);
}
