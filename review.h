
#ifndef REVIEW_H
#define REVIEW_H

#include "edge_detector.h"

int generate_review_html(
    const detected_signal_t *ckp,
    const detected_signal_t *cmp,
    const char *html_filename,
    const char *image_filename
);

#endif
