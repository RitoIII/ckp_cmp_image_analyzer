
#ifndef REPORT_H
#define REPORT_H

#include "edge_detector.h"

int export_edge_table_csv(
    const detected_signal_t *ckp,
    const detected_signal_t *cmp,
    const char *filename
);

#endif
