
#include "report.h"
#include <stdio.h>
#include <stdint.h>
#include "synchronizer.h"
#include <stdlib.h>
#include <limits.h>

/* Bits que indican qué salida cambia en cada evento */
#define NGC_EVENT_CKP  0x01
#define NGC_EVENT_CMP  0x02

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

/* Convierte una duración en microsegundos a preload de Timer0.
   Se utiliza un tick de 1 us. */
static uint16_t time_to_preload(double duration_us)
{
    long counts;
    long preload;

    counts = (long)(duration_us + 0.5);

    if (counts < 1)
        counts = 1;

    if (counts > 65535)
        counts = 65535;

    preload = 65536L - counts;

    return (uint16_t)preload;
}

/* Genera la secuencia cronológica de eventos CKP y CMP. */

/* Evento interno del generador de Windows.
   Esta estructura NO se exporta a MPLAB. */
typedef struct {
    int x;
    uint8_t ckp;
    uint8_t cmp;
    uint16_t preload;
} generated_event_t;


/* Genera dos tablas paralelas compatibles con ngc_step_t. */
static int write_event_table(
    FILE *f,
    const synchronized_signal_t *sync,
    const detected_signal_t *cmp,
    size_t start_idx)
{
    size_t ckp_index = 1;
    size_t cmp_index = 0;
    size_t event_count = 0;

    size_t last_idx = sync->count - 1;
    size_t capacity = sync->count + cmp->count + 1;

    int origin_x = sync->steps[start_idx].x;
    int end_x = sync->steps[last_idx].x;

    uint8_t current_ckp =
        sync->steps[start_idx].ckp_state;

    uint8_t current_cmp =
        sync->steps[start_idx].cmp_state;

    double us_per_px = sync->us_per_px;

    generated_event_t *events;

    if (!sync->calibrated || us_per_px <= 0.0)
        return 0;

    events = malloc(capacity * sizeof(generated_event_t));

    if (events == NULL) {
        printf("Error reservando memoria para eventos.\n");
        return 0;
    }

    /* Obtener el estado CMP correspondiente al inicio. */
    while (cmp_index < cmp->count &&
           cmp->edges[cmp_index].x <= origin_x) {

        current_cmp = cmp->edges[cmp_index].state;
        cmp_index++;
    }

    /* Primera posición: estado inicial CKP y CMP. */
    events[event_count].x = origin_x;
    events[event_count].ckp = current_ckp;
    events[event_count].cmp = current_cmp;
    events[event_count].preload = 0;

    event_count++;

    /* Unir todos los flancos en orden cronológico. */
    while (1) {

        int ckp_x = INT_MAX;
        int cmp_x = INT_MAX;
        int event_x;

        if (start_idx + ckp_index <= last_idx) {
            ckp_x =
                sync->steps[start_idx + ckp_index].x;
        }

        if (cmp_index < cmp->count &&
            cmp->edges[cmp_index].x <= end_x) {

            cmp_x = cmp->edges[cmp_index].x;
        }

        if (ckp_x == INT_MAX && cmp_x == INT_MAX)
            break;

        if (ckp_x < cmp_x) {
            event_x = ckp_x;
        }
        else if (cmp_x < ckp_x) {
            event_x = cmp_x;
        }
        else {
            event_x = ckp_x;
        }

        /* Actualizar estado CKP cuando corresponda. */
        if (ckp_x == event_x) {

            current_ckp =
                sync->steps[start_idx + ckp_index].ckp_state;

            ckp_index++;
        }

        /* Actualizar estado CMP cuando corresponda. */
        if (cmp_x == event_x) {

            while (cmp_index < cmp->count &&
                   cmp->edges[cmp_index].x == event_x) {

                current_cmp = cmp->edges[cmp_index].state;
                cmp_index++;
            }
        }

        if (event_count >= capacity) {
            printf("Error: capacidad de eventos excedida.\n");
            free(events);
            return 0;
        }

        events[event_count].x = event_x;
        events[event_count].ckp = current_ckp;
        events[event_count].cmp = current_cmp;
        events[event_count].preload = 0;

        event_count++;
    }

    if (event_count < 2) {
        printf("No hay suficientes eventos para generar tablas.\n");
        free(events);
        return 0;
    }

    /*
     * Calcular los preloads.
     *
     * Cada posición contiene el tiempo hasta
     * la siguiente posición.
     *
     * La última posición continúa con el primer
     * intervalo para permitir la repetición cíclica.
     */
    for (size_t i = 0; i < event_count; i++) {

        size_t next = (i + 1) % event_count;

        double delta_us;

        if (next != 0) {
            delta_us =
                (double)(events[next].x - events[i].x)
                * us_per_px;
        }
        else {
            delta_us =
                (double)(events[1].x - events[0].x)
                * us_per_px;
        }

        if (delta_us <= 0.0) {
            printf("Error calculando preload en evento %zu.\n", i);
            free(events);
            return 0;
        }

        events[i].preload = time_to_preload(delta_us);
    }

    /* Exportar tabla CKP con estructura original. */
    fprintf(f, "/* CKP: secuencia cronologica ampliada */\n");

    fprintf(f,
        "static const ngc_step_t ngc_ckp_steps[%zu] = {\n",
        event_count);

    for (size_t i = 0; i < event_count; i++) {

        fprintf(f,
            "    {%u, 0x%04X}, "
            "/* Evento %zu | X=%d */\n",
            events[i].ckp,
            events[i].preload,
            i,
            events[i].x);
    }

    fprintf(f, "};\n\n");

    /* Exportar tabla CMP en las mismas posiciones. */
    fprintf(f, "/* CMP: sincronizada posicion por posicion con CKP */\n");

    fprintf(f,
        "static const uint8_t ngc_cmp_sync_steps[%zu] = {\n",
        event_count);

    for (size_t i = 0; i < event_count; i++) {

        fprintf(f,
            "    %u, /* Evento %zu | X=%d */\n",
            events[i].cmp,
            i,
            events[i].x);
    }

    fprintf(f, "};\n\n");

    fprintf(f, "#define NGC_CKP_STEP_COUNT %zu\n", event_count);
    fprintf(f, "#define NGC_CMP_STEP_COUNT %zu\n\n", event_count);

    printf("Tabla CKP generada: %zu posiciones\n", event_count);
    printf("Tabla CMP generada: %zu posiciones\n", event_count);

    free(events);

    return 1;
}


int export_pic_tables(
    const synchronized_signal_t *sync,
    const detected_signal_t *cmp,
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

    if (sync == NULL || cmp == NULL || filename == NULL)
        return 0;

    if (!sync->calibrated) {
        printf("Error: la imagen no ha sido calibrada.\n");
        return 0;
    }

    /* 1. Buscar el primer GAP como inicio de la tabla */
    for (i = 1; i < sync->count; i++) {
        if (sync->steps[i].delta_us > 3500.0) {
            start_idx = i;
            break;
        }
    }

    size_t available = sync->count - start_idx;

if (available < 128) {
    printf(
        "No hay suficientes pasos para generar los eventos: "
        "se necesitan 128 y hay %zu.\n",
        available
    );
    return 0;
}

if (available < 136) {
    printf(
        "AVISO: hay %zu pasos disponibles. "
        "Se generaran los eventos con el tramo disponible.\n",
        available
    );
}

    /* 2. Calcular tiempo promedio limpio de medio diente normal.
       Se conserva exactamente el promedio original. */

    for (i = start_idx + 1; i < start_idx + 128; i++) {

        if (sync->steps[i].delta_us > 800.0 &&
            sync->steps[i].delta_us < 2500.0) {

            sum_normal_us += sync->steps[i].delta_us;
            count_normal++;
        }
    }

    double avg_half_tooth =
        (count_normal > 0)
        ? (sum_normal_us / (double)count_normal)
        : 1446.5;

    /* Promedio GAP original: NO MODIFICADO */

    double sum_gap = 0.0;
    size_t count_gap = 0;

    for (i = start_idx; i < sync->count; i++) {

        if (sync->steps[i].delta_us > 3500.0) {
            sum_gap += sync->steps[i].delta_us;
            count_gap++;
        }
    }

    double avg_gap =
        (count_gap > 0)
        ? sum_gap / (double)count_gap
        : avg_half_tooth * 4.8;

    /* Preloads originales: NO MODIFICADOS */

    if (use_captured_rpm) {

        normal_preload =
            (uint16_t)(65536.0 - avg_half_tooth);

        gap_preload =
            (uint16_t)(65536.0 - avg_gap);

    }
    else {

        normal_preload = 0xFBB4;
        gap_preload = 0xEA74;
    }

    f = fopen(filename, "w");

    if (f == NULL)
        return 0;

    fprintf(f,
        "/* Tablas generadas automaticamente desde captura */\n");

    fprintf(f,
        "/* Medio diente promedio: %.1f us | "
        "Preload normal: 0x%04X | Preload GAP: 0x%04X */\n\n",
        avg_half_tooth,
        normal_preload,
        gap_preload
    );

  /* 3. Generar tablas CKP y CMP sincronizadas */

if (!write_event_table(f, sync, cmp, start_idx)) {
    printf("Error generando las tablas sincronizadas.\n");
    fclose(f);
    return 0;
}
   

    return 1;
}
