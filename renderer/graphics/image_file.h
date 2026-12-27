#ifndef IMAGE_FILE_H
#define IMAGE_FILE_H

#include <stddef.h>

/* rgb row-major, bottom-up from glReadPixels; writes an upright PNG, or a JPEG when the path ends in .jpg */
int s4g_write_image(const char *path, int width, int height, const unsigned char *rgb_bottom_up);

#endif
