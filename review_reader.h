
#ifndef REVIEW_READER_H
#define REVIEW_READER_H

#include "edge_detector.h"

int load_reviewed_csv(
    const char *filename,
    detected_signal_t *ckp,
    detected_signal_t *cmp
);

#endif
