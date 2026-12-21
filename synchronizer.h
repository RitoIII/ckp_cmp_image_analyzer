
#ifndef SYNCHRONIZER_H
#define SYNCHRONIZER_H

#include <stdint.h>
#include <stddef.h>
#include "edge_detector.h"

#define MAX_SYNC_STEPS MAX_DETECTED_EDGES

typedef struct {
    int x;
    uint8_t ckp_state;
    uint8_t cmp_state;
    size_t ckp_index;
} sync_step_t;

typedef struct {
    sync_step_t steps[MAX_SYNC_STEPS];
    size_t count;
} synchronized_signal_t;

int synchronize_ckp_cmp(
    const detected_signal_t *ckp,
    const detected_signal_t *cmp,
    synchronized_signal_t *sync
);

void print_synchronized_signal(
    const synchronized_signal_t *sync
);

#endif
