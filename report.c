
#include "report.h"
#include <stdio.h>
#include "synchronizer.h"
static void write_signal(
    FILE *file,
    const char *name,
    const detected_signal_t *signal)
{
    size_t i;

    for (i = 0; i < signal->count; i++) {
        fprintf(file,
            "%s;%zu;%d;%u;PENDIENTE\n",
            name,
            i,
            signal->edges[i].x,
            signal->edges[i].state
        );
    }
}

int export_edge_table_csv(
    const detected_signal_t *ckp,
    const detected_signal_t *cmp,
    const char *filename)
{
    FILE *file;
    printf("\n>>> ENTRANDO A EXPORTACION CSV <<<\n");
    if (ckp == NULL || cmp == NULL || filename == NULL)
        return 0;

    printf("\nExportando archivo: %s\n", filename);

    file = fopen(filename, "w");

    if (file == NULL) {
        perror("Error al crear CSV");
        return 0;
    }

    fprintf(file, "SENAL;FLANCO;X_PIXEL;ESTADO;REVISION\n");

    write_signal(file, "CKP", ckp);
    write_signal(file, "CMP", cmp);

    if (fclose(file) != 0) {
        perror("Error cerrando CSV");
        return 0;
    }
    printf(">>> CSV CREADO CORRECTAMENTE <<<\n");
    return 1;
}
int export_pic_tables(
    const synchronized_signal_t *sync,
    const char *filename,
    int use_captured_rpm)
{
    FILE *f;
    size_t start_idx = 0;
    size_t i;
    double sum_normal_us = 0.0;
    size_t count_normal = 0;
    uint16_t normal_preload;
    uint16_t gap_preload;

    if (sync == NULL || filename == NULL)
        return 0;

    /* 1. Buscar el primer GAP (Paso 33 en tu matriz) como Diente 1 */
    for (i = 1; i < sync->count; i++) {
        if (sync->steps[i].delta_us > 3500.0) {
            start_idx = i;
            break;
        }
    }

   size_t available = sync->count - start_idx;

if (available < 68) {
    printf("No hay suficientes pasos para la tabla CKP (68): hay %zu.\n", available);
    return 0;
}
if (available < 136) {
    printf("AVISO: solo hay %zu de 136 pasos para 720 grados; "
           "la tabla CMP quedara incompleta.\n", available);
}

       /* 2. Calcular tiempo promedio limpio de medio diente normal */
    for (i = start_idx + 1; i < start_idx + 128; i++) {
        if (sync->steps[i].delta_us > 800.0 && sync->steps[i].delta_us < 2500.0) {
            sum_normal_us += sync->steps[i].delta_us;
            count_normal++;
        }
    }

    double avg_half_tooth = (count_normal > 0) ? (sum_normal_us / (double)count_normal) : 1446.5;

    /* ===== NUEVO: promedio del GAP ===== */
    double sum_gap = 0.0;
    size_t count_gap = 0;
    for (i = start_idx; i < sync->count; i++) {
        if (sync->steps[i].delta_us > 3500.0) {
            sum_gap += sync->steps[i].delta_us;
            count_gap++;
        }
    }
    double avg_gap = (count_gap > 0) ? sum_gap / (double)count_gap : avg_half_tooth * 4.8;
    /* ===== FIN NUEVO ===== */

    if (use_captured_rpm) {
        normal_preload = (uint16_t)(65536.0 - avg_half_tooth);
        gap_preload = (uint16_t)(65536.0 - avg_gap);   /* <-- CAMBIADO (antes: avg_half_tooth * 5.0) */
    } else {
        normal_preload = 0xFBB4;
        gap_preload = 0xEA74;
    }


    f = fopen(filename, "w");
    if (f == NULL)
        return 0;

    fprintf(f, "/* Tablas generadas automaticamente desde captura de osciloscopio */\n");
    fprintf(f, "/* Medio diente promedio: %.1f us | Preload normal: 0x%04X | Preload GAP: 0x%04X */\n\n",
            avg_half_tooth, normal_preload, gap_preload);

        /* 3. Exportar tabla ngc_ckp_steps[64] */
    fprintf(f, "static const ngc_step_t ngc_ckp_steps[64] = {\n");
    for (i = 0; i < 64; i++) {
        size_t idx = start_idx + i;

        /* El preload de la entrada i dura hasta el evento i+1.
           Si el siguiente paso es un GAP, esta entrada lleva el preload largo. */
        int is_long = (idx + 1 < sync->count) &&
                      (sync->steps[idx + 1].delta_us > 3500.0);
        uint16_t preload = is_long ? gap_preload : normal_preload;

        fprintf(f, "    {%u, 0x%04X}, /* Paso %2zu | X=%4d %s */\n",
                sync->steps[idx].ckp_state,
                preload,
                i,
                sync->steps[idx].x,
                is_long ? "<-- NIVEL LARGO (dura hasta el gap)" : "");
    }
    fprintf(f, "};\n\n");

        /* 4. Exportar tabla ngc_cmp_sync_steps[128] (720 grados completos) */
    fprintf(f, "static const uint8_t ngc_cmp_sync_steps[128] = {\n");
    for (i = 0; i < 128; i++) {
        size_t idx = start_idx + i;

        if (i == 0)
            fprintf(f, "    /* === PRIMERA VUELTA (0 - 360 grados) === */\n");
        if (i == 64)
            fprintf(f, "\n    /* === SEGUNDA VUELTA (360 - 720 grados) === */\n");

        fprintf(f, "    %u, /* Paso %3zu | Diente %2zu | X=%4d | CKP=%u */\n",
                sync->steps[idx].cmp_state,
                i,
                (i / 2) + 1,
                sync->steps[idx].x,
                sync->steps[idx].ckp_state);
    }
    fprintf(f, "};\n");

    fclose(f);
    return 1;
}
