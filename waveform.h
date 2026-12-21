
#ifndef WAVEFORM_H
#define WAVEFORM_H

#include <stdint.h>
#include <stddef.h>

#define WAVEFORM_MAX_EVENTS 256
#define WAVEFORM_MAX_STEPS  (WAVEFORM_MAX_EVENTS + 1)

#define FOSC_HZ        16000000UL
#define TMR0_PRESCALER 4UL

typedef struct {
    uint32_t time_us;
    uint8_t state;
} waveform_event_t;

typedef struct {
    waveform_event_t events[WAVEFORM_MAX_EVENTS];
    size_t count;
    uint8_t initial_state;
} waveform_t;

typedef waveform_t ckp_waveform_t;
typedef waveform_t cmp_waveform_t;

typedef struct {
    uint8_t state;
    uint32_t duration_us;
    uint16_t preload;
} waveform_step_t;

typedef struct {
    uint8_t ckp_state;
    uint8_t cmp_state;
    uint32_t duration_us;
    uint16_t preload;
} waveform_sync_step_t;

void waveform_init(waveform_t *wave, uint8_t initial_state);

int waveform_add_ckp(
    ckp_waveform_t *wave,
    uint32_t time_us,
    uint8_t state
);

int waveform_add_cmp(
    cmp_waveform_t *wave,
    uint32_t time_us,
    uint8_t state
);

int waveform_build_steps(
    const waveform_t *wave,
    uint32_t cycle_us,
    waveform_step_t *steps,
    size_t capacity,
    size_t *step_count
);

int waveform_build_sync_steps(
    const ckp_waveform_t *ckp,
    const cmp_waveform_t *cmp,
    uint32_t cycle_us,
    waveform_sync_step_t *steps,
    size_t capacity,
    size_t *step_count
);

#endif
