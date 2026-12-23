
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
    double time_us;
    double delta_us;
} sync_step_t;

typedef struct {
    sync_step_t steps[MAX_SYNC_STEPS];
    size_t count;

    /* Datos de calibración de la imagen */
    int grid_x_start;
    int grid_x_end;
    double us_per_px;
    uint8_t calibrated;

} synchronized_signal_t;

int synchronize_ckp_cmp(
    const detected_signal_t *ckp,
    const detected_signal_t *cmp,
    synchronized_signal_t *sync
);

void print_synchronized_signal(
    const synchronized_signal_t *sync
);

void calibrate_and_print_timing(
    synchronized_signal_t *sync,
    int grid_x_start,
    int grid_x_end,
    double total_grid_ms
);

#endif
