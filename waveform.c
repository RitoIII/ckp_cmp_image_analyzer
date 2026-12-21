
#include "waveform.h"

/* =========================================
   INICIALIZAR SEÑAL
   ========================================= */

void waveform_init(waveform_t *wave, uint8_t initial_state)
{
    if (wave == NULL) {
        return;
    }

    wave->count = 0;
    wave->initial_state = initial_state ? 1 : 0;
}

/* =========================================
   AGREGAR EVENTO
   ========================================= */

static int waveform_add(
    waveform_t *wave,
    uint32_t time_us,
    uint8_t state
)
{
    uint8_t previous_state;

    if (wave == NULL || state > 1) {
        return 0;
    }

    if (wave->count >= WAVEFORM_MAX_EVENTS) {
        return 0;
    }

    if (wave->count > 0) {
        previous_state =
            wave->events[wave->count - 1].state;

        if (time_us <= wave->events[wave->count - 1].time_us) {
            return 0;
        }
    } else {
        previous_state = wave->initial_state;
    }

    if (state == previous_state) {
        return 0;
    }

    wave->events[wave->count].time_us = time_us;
    wave->events[wave->count].state = state;

    wave->count++;

    return 1;
}

int waveform_add_ckp(
    ckp_waveform_t *wave,
    uint32_t time_us,
    uint8_t state
)
{
    return waveform_add(wave, time_us, state);
}

int waveform_add_cmp(
    cmp_waveform_t *wave,
    uint32_t time_us,
    uint8_t state
)
{
    return waveform_add(wave, time_us, state);
}

/* =========================================
   CONVERTIR TIEMPO A PRELOAD TIMER0
   ========================================= */

static int calculate_preload(
    uint32_t duration_us,
    uint16_t *preload
)
{
    uint64_t ticks;
    uint64_t denominator;

    if (duration_us == 0 || preload == NULL) {
        return 0;
    }

    denominator = 4000000ULL * TMR0_PRESCALER;

    ticks =
        ((uint64_t)duration_us * FOSC_HZ) /
        denominator;

    if (ticks == 0 || ticks > 65535ULL) {
        return 0;
    }

    *preload = (uint16_t)(65536ULL - ticks);

    return 1;
}

/* =========================================
   AGREGAR INTERVALO A UNA MATRIZ
   ========================================= */

static int add_interval(
    waveform_step_t *steps,
    size_t capacity,
    size_t *count,
    uint8_t state,
    uint32_t duration_us
)
{
    uint16_t preload;

    if (duration_us == 0) {
        return 1;
    }

    if (*count >= capacity) {
        return 0;
    }

    if (!calculate_preload(duration_us, &preload)) {
        return 0;
    }

    steps[*count].state = state;
    steps[*count].duration_us = duration_us;
    steps[*count].preload = preload;

    (*count)++;

    return 1;
}

/* =========================================
   CONSTRUIR MATRIZ INDEPENDIENTE
   ========================================= */

int waveform_build_steps(
    const waveform_t *wave,
    uint32_t cycle_us,
    waveform_step_t *steps,
    size_t capacity,
    size_t *step_count
)
{
    uint32_t cursor = 0;
    uint8_t current_state;
    size_t count = 0;
    size_t i;

    if (wave == NULL || steps == NULL || step_count == NULL) {
        return 0;
    }

    if (cycle_us == 0 || capacity == 0) {
        return 0;
    }

    current_state = wave->initial_state;

    for (i = 0; i < wave->count; i++) {

        uint32_t event_time = wave->events[i].time_us;

        if (event_time <= cursor || event_time >= cycle_us) {
            return 0;
        }

        if (!add_interval(
            steps,
            capacity,
            &count,
            current_state,
            event_time - cursor
        )) {
            return 0;
        }

        cursor = event_time;
        current_state = wave->events[i].state;
    }

    /* Completar hasta el final del ciclo */

    if (!add_interval(
        steps,
        capacity,
        &count,
        current_state,
        cycle_us - cursor
    )) {
        return 0;
    }

    *step_count = count;

    return count > 0;
}


/* =========================================
   AGREGAR INTERVALO SINCRONIZADO
   ========================================= */

static int add_sync_interval(
    waveform_sync_step_t *steps,
    size_t capacity,
    size_t *count,
    uint8_t ckp_state,
    uint8_t cmp_state,
    uint32_t duration_us
)
{
    uint16_t preload;

    if (duration_us == 0) {
        return 1;
    }

    if (*count >= capacity) {
        return 0;
    }

    if (!calculate_preload(duration_us, &preload)) {
        return 0;
    }

    steps[*count].ckp_state = ckp_state;
    steps[*count].cmp_state = cmp_state;
    steps[*count].duration_us = duration_us;
    steps[*count].preload = preload;

    (*count)++;

    return 1;
}

/* =========================================
   CONSTRUIR MATRIZ CKP / CMP SINCRONIZADA
   CKP ES LA REFERENCIA DE TIEMPO
   ========================================= */

int waveform_build_sync_steps(
    const ckp_waveform_t *ckp,
    const cmp_waveform_t *cmp,
    uint32_t cycle_us,
    waveform_sync_step_t *steps,
    size_t capacity,
    size_t *step_count
)
{
    uint32_t cursor = 0;

    uint8_t ckp_state;
    uint8_t cmp_state;

    size_t count = 0;
    size_t cmp_index = 0;
    size_t i;

    if (ckp == NULL || cmp == NULL ||
        steps == NULL || step_count == NULL) {
        return 0;
    }

    if (cycle_us == 0 || capacity == 0) {
        return 0;
    }

    ckp_state = ckp->initial_state;
    cmp_state = cmp->initial_state;

    for (i = 0; i < ckp->count; i++) {

        uint32_t event_time = ckp->events[i].time_us;

        if (event_time <= cursor || event_time >= cycle_us) {
            return 0;
        }

        /* Mantener los estados durante el intervalo CKP */

        if (!add_sync_interval(
            steps,
            capacity,
            &count,
            ckp_state,
            cmp_state,
            event_time - cursor
        )) {
            return 0;
        }

        cursor = event_time;

        /* Actualizar CKP */

        ckp_state = ckp->events[i].state;

        /* Registrar CMP pendiente hasta este flanco CKP */

        while (cmp_index < cmp->count &&
               cmp->events[cmp_index].time_us <= event_time) {

            cmp_state = cmp->events[cmp_index].state;
            cmp_index++;
        }
    }

    /* Completar el ciclo */

    if (!add_sync_interval(
        steps,
        capacity,
        &count,
        ckp_state,
        cmp_state,
        cycle_us - cursor
    )) {
        return 0;
    }

    *step_count = count;

    return count > 0;
}

