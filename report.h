
#ifndef REPORT_H
#define REPORT_H

#include <stdint.h>
#include "edge_detector.h"
#include "synchronizer.h"

int export_edge_table_csv(
    const detected_signal_t *ckp,
    const detected_signal_t *cmp,
    const char *filename
);

int export_pic_tables(
    const synchronized_signal_t *sync,
    const detected_signal_t *cmp,
    const char *filename,
    int use_captured_rpm
);

#endif
