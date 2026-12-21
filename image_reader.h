
#ifndef IMAGE_READER_H
#define IMAGE_READER_H

#include <stdint.h>

typedef struct {
    int width;
    int height;
    int channels;
    uint8_t *pixels;
} analyzer_image_t;

int image_load(
    const char *filename,
    analyzer_image_t *image
);

void image_free(analyzer_image_t *image);

void image_scan_channels(
    const analyzer_image_t *image
);

#endif
