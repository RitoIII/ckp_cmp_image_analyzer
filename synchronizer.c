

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
