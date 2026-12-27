#include "graphics/image_file.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include "platform.h"

#include <stdlib.h>
#include <string.h>

#define JPEG_QUALITY 84

int s4g_write_image(const char *path, int width, int height, const unsigned char *rgb_bottom_up) {
    unsigned char *flipped;
    int y, ok;
    size_t row = (size_t)width * 3;
    size_t nbytes = row * (size_t)height;

    if (!path || !rgb_bottom_up || width <= 0 || height <= 0)
        return 0;

    flipped = (unsigned char *)malloc(nbytes);
    if (!flipped)
        return 0;

    for (y = 0; y < height; y++)
        memcpy(flipped + (size_t)y * row, rgb_bottom_up + (size_t)(height - 1 - y) * row, row);

    if (strlen(path) >= 4 && !s4g_stricmp(path + strlen(path) - 4, ".jpg"))
        ok = stbi_write_jpg(path, width, height, 3, flipped, JPEG_QUALITY);
    else
        ok = stbi_write_png(path, width, height, 3, flipped, (int)row);
    free(flipped);
    return ok != 0;
}
