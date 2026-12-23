

#include "synchronizer.h"
#include <stdio.h>

static int edges_are_ordered(const detected_signal_t *signal)
{
    size_t i;

    for (i = 1; i < signal->count; i++) {
        if (signal->edges[i].x < signal->edges[i - 1].x)
            return 0;
    }

    return 1;
}

int synchronize_ckp_cmp(
    const detected_signal_t *ckp,
    const detected_signal_t *cmp,
    synchronized_signal_t *sync)
{
    size_t i;
    size_t cmp_index = 0;
    uint8_t current_cmp;

    if (ckp == NULL || cmp == NULL || sync == NULL)
        return 0;

    if (ckp->count > MAX_SYNC_STEPS)
        return 0;

    if (!edges_are_ordered(ckp) || !edges_are_ordered(cmp))
        return 0;

    sync->count = 0;
    current_cmp = cmp->initial_state;

    for (i = 0; i < ckp->count; i++) {

        int current_x = ckp->edges[i].x;

        /*
         * Aplicar todos los cambios CMP ocurridos
         * antes o exactamente en este flanco CKP.
         */
        while (cmp_index < cmp->count &&
               cmp->edges[cmp_index].x <= current_x) {

            current_cmp = cmp->edges[cmp_index].state;
            cmp_index++;
        }

        sync->steps[sync->count].x = current_x;
        sync->steps[sync->count].ckp_state =
            ckp->edges[i].state;
        sync->steps[sync->count].cmp_state = current_cmp;
        sync->steps[sync->count].ckp_index = i;

        sync->count++;
    }

    return 1;
}

void print_synchronized_signal(
    const synchronized_signal_t *sync)
{
    size_t i;

    if (sync == NULL)
        return;

    printf("\n");
    printf("===============================================\n");
    printf("          MATRIZ SINCRONIZADA CKP / CMP\n");
    printf("===============================================\n");
    printf("PASO       X_PIXEL       CKP       CMP\n");

    for (i = 0; i < sync->count; i++) {
        printf("%-10zu %-13d %-9u %u\n",
            i,
            sync->steps[i].x,
            sync->steps[i].ckp_state,
            sync->steps[i].cmp_state
        );
    }

    printf("-----------------------------------------------\n");
    printf("Total de pasos sincronizados: %zu\n", sync->count);
}
void calibrate_and_print_timing(
    synchronized_signal_t *sync,
    int grid_x_start,
    int grid_x_end,
    double total_grid_ms)
{
    size_t i;
    int grid_width_px = grid_x_end - grid_x_start;
    double us_per_px;
    double rev_time_us = 0.0;

    if (sync == NULL || sync->count == 0 || grid_width_px <= 0)
        return;

    us_per_px = (total_grid_ms * 1000.0) / (double)grid_width_px;
sync->grid_x_start = grid_x_start;
sync->grid_x_end = grid_x_end;
sync->us_per_px = us_per_px;
sync->calibrated = 1;

    printf("\n====================================================================\n");
    printf("          CALIBRACION TEMPORAL (%.2f us/pixel)\n", us_per_px);
    printf("====================================================================\n");
    printf("PASO   X_PX    CKP   CMP    TIEMPO (us)     DELTA (us)    TIPO\n");

    for (i = 0; i < sync->count; i++) {
        sync->steps[i].time_us = (double)(sync->steps[i].x - grid_x_start) * us_per_px;

        if (i == 0) {
            sync->steps[i].delta_us = 0.0;
        } else {
            sync->steps[i].delta_us = sync->steps[i].time_us - sync->steps[i - 1].time_us;
        }

        /* Detectar si el intervalo corresponde a un GAP (dientes faltantes > 3500 us) */
        const char *tipo = (sync->steps[i].delta_us > 3500.0) ? "<-- GAP" : "";

        printf("%-6zu %-7d %-5u %-6u %-15.1f %-13.1f %s\n",
               i,
               sync->steps[i].x,
               sync->steps[i].ckp_state,
               sync->steps[i].cmp_state,
               sync->steps[i].time_us,
               sync->steps[i].delta_us,
               tipo);
    }

    /* Calculo de RPM usando 1 vuelta completa entre GAP 1 (paso 32) y GAP 3 (paso 96) */
    if (sync->count > 96) {
        rev_time_us = sync->steps[96].time_us - sync->steps[32].time_us;
        if (rev_time_us > 0.0) {
            double rpm = 60000000.0 / rev_time_us;
            printf("--------------------------------------------------------------------\n");
            printf("Periodo 1 vuelta (360 deg): %.2f ms (%.1f us)\n", rev_time_us / 1000.0, rev_time_us);
            printf("Velocidad estimada motor : %.1f RPM\n", rpm);
        }
    }
    printf("====================================================================\n");
}
