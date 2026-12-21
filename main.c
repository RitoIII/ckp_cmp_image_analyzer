/*
#include <stdio.h>
#include "waveform.h"

int main(void)
{
    ckp_waveform_t ckp;
    cmp_waveform_t cmp;

    waveform_sync_step_t sync_steps[WAVEFORM_MAX_STEPS];

    size_t sync_count = 0;

    waveform_init(&ckp, 0);
    waveform_init(&cmp, 0);

    /* =================================
       EVENTOS CKP
       ================================= */
/*
    waveform_add_ckp(&ckp, 1100, 1);
    waveform_add_ckp(&ckp, 2200, 0);
    waveform_add_ckp(&ckp, 3300, 1);
    waveform_add_ckp(&ckp, 4400, 0);

    /* =================================
       EVENTOS CMP DETECTADOS EN IMAGEN
       ================================= */
/*
    waveform_add_cmp(&cmp, 3300, 1);
    waveform_add_cmp(&cmp, 5500, 0);

    /* =================================
       CONSTRUIR MATRIZ SINCRONIZADA
       ================================= */
/*
    if (!waveform_build_sync_steps(
        &ckp,
        &cmp,
        6600,
        sync_steps,
        WAVEFORM_MAX_STEPS,
        &sync_count))
    {
        printf("Error construyendo matriz sincronizada\n");
        return 1;
    }

    /* =================================
       MOSTRAR RESULTADOS
       ================================= */
/*
    printf("\nCKP / CMP SIGNAL ANALYZER V1.2\n");
    printf("PIC18F46K22 - XC8 CODE GENERATOR\n");

    printf("\n========== MATRIZ CKP / CMP ==========\n");

    printf("STEP  CKP  CMP  TIME(us)  PRELOAD\n");

    for (size_t i = 0; i < sync_count; i++)
    {
        printf("%-5zu %-4u %-4u %-9lu 0x%04X\n",
            i,
            sync_steps[i].ckp_state,
            sync_steps[i].cmp_state,
            (unsigned long)sync_steps[i].duration_us,
            sync_steps[i].preload);
    }

    printf("\nTotal de pasos: %zu\n", sync_count);

    printf("\nMatriz sincronizada correctamente.\n");
    return 0;
}

*/
#include <stdio.h>
#include "image_reader.h"

int main(void)
{
    analyzer_image_t image = {0};

    printf("\nCKP / CMP SIGNAL ANALYZER V1.3\n");

    if (!image_load("ngc4.jpg", &image)) {
        return 1;
    }

    printf("\nImage loaded successfully!\n");

    image_scan_channels(&image);

    image_free(&image);

    printf("\nImage analysis completed.\n");

    return 0;
}


