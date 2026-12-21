
#ifndef VISUALIZER_H
#define VISUALIZER_H

#include "image_reader.h"
#include "edge_detector.h"

int save_detection_overlay(
    const analyzer_image_t *image,
    const detected_signal_t *ckp,
    const detected_signal_t *cmp,
    const char *filename
);

#endif
