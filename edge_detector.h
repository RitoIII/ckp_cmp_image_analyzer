
#ifndef EDGE_DETECTOR_H
#define EDGE_DETECTOR_H

#include <stdint.h>
#include <stddef.h>
#include "image_reader.h"

#define MAX_DETECTED_EDGES 256

typedef struct {
    int x;
    uint8_t state;
} detected_edge_t;

typedef struct {
    detected_edge_t edges[MAX_DETECTED_EDGES];
    size_t count;
    uint8_t initial_state;
} detected_signal_t;

typedef enum {
    COLOR_RED,
    COLOR_BLUE,
    COLOR_GREEN,
    COLOR_YELLOW
} color_channel_t;

static int find_color_y_range(
    const analyzer_image_t *image,
    color_channel_t color,
    int *out_y_min,
    int *out_y_max);

int detect_ckp_edges(
    const analyzer_image_t *image,
    detected_signal_t *signal
);

int detect_cmp_edges(
    const analyzer_image_t *image,
    detected_signal_t *signal
);

#endif
