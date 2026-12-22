
#include <stdio.h>
#include "image_reader.h"
#include "edge_detector.h"
#include "visualizer.h"
#include "report.h"
#include "review.h"
#include "synchronizer.h"
#include "review_reader.h"
#include <stdlib.h>

static void print_signal(
    const char *name,
    const detected_signal_t *signal)
{
    size_t i;

    printf("\n========== %s ==========\n", name);
    printf("Estado inicial: %u\n", signal->initial_state);
    printf("Flancos detectados: %zu\n", signal->count);
    printf("NUMERO       X (PIXEL)       ESTADO\n");

    for (i = 0; i < signal->count; i++) {
        printf("%-12zu %-15d %u\n",
            i,
            signal->edges[i].x,
            signal->edges[i].state);
    }
}


int main(void)
{
    analyzer_image_t image = {0};
    detected_signal_t ckp = {0};
    detected_signal_t cmp = {0};
    synchronized_signal_t sync = {0};

    printf("\nCKP / CMP SIGNAL ANALYZER V1.3\n");
    printf("\n*** VERSION CON EXPORTACION CSV ***\n");
    printf("DETECCION DE FLANCOS\n");

    if (!image_load("ngc4.jpg", &image))
        return 1;

    printf("\nImagen cargada: %d x %d\n",
        image.width, image.height);

    if (!detect_ckp_edges(&image, &ckp)) {
        printf("Error detectando CKP\n");
        image_free(&image);
        return 1;
    }

    if (!detect_cmp_edges(&image, &cmp)) {
        printf("Error detectando CMP\n");
        image_free(&image);
        return 1;
    }

    /* EXPORTAR CSV */
    printf("\n*** VOY A GENERAR EL CSV ***\n");

    if (export_edge_table_csv(
        &ckp,
        &cmp,
        "flancos_detectados.csv"))
    {
        printf("\nTabla exportada: flancos_detectados.csv\n");
    }
    else {
        printf("\nError exportando tabla de flancos.\n");
    }

    /* GENERAR INTERFAZ DE REVISION */
    printf("\nGenerando interfaz de revision...\n");

    if (generate_review_html(
        &ckp,
        &cmp,
        "revision.html",
        "ngc4.jpg"))
    {
        printf("Interfaz creada: revision.html\n");
    }
    else {
        printf("Error generando interfaz de revision.\n");
    }

    /* GUARDAR IMAGEN CON DETECCIONES */
    if (save_detection_overlay(
        &image,
        &ckp,
        &cmp,
        "ngc4_detected.bmp"))
    {
        printf("\nImagen de detecciones guardada correctamente.\n");
    }
    else {
        printf("\nError guardando imagen de detecciones.\n");
    }

    char reviewed_path[512];

const char *user_profile = getenv("USERPROFILE");

if (user_profile == NULL) {
    printf("No se encontro USERPROFILE.\n");
}
else {
    snprintf(
        reviewed_path,
        sizeof(reviewed_path),
        "%s\\Downloads\\flancos_revisados.csv",
        user_profile
    );

    printf("\nCargando flancos revisados...\n");

    if (load_reviewed_csv(reviewed_path, &ckp, &cmp)) {

        printf("CSV revisado cargado correctamente.\n");
        printf("CKP revisados: %zu\n", ckp.count);
        printf("CMP revisados: %zu\n", cmp.count);
    }
    else {
        printf("No se pudieron cargar los flancos revisados.\n");
        printf("Se conservaran las detecciones originales.\n");
    }
}

printf("\nSincronizando CKP y CMP...\n");

if (synchronize_ckp_cmp(&ckp, &cmp, &sync)) {

    print_synchronized_signal(&sync);

    /* =========================================
       CALIBRACION HORIZONTAL DE ESTA IMAGEN
       ========================================= */

    int grid_x_start;
    int grid_x_end;
    double total_grid_ms;

    printf("\n====================================\n");
    printf("     CALIBRACION DE LA IMAGEN\n");
    printf("====================================\n");

    printf("\nPixel X de la primera referencia: ");
    if (scanf("%d", &grid_x_start) != 1) {
        printf("Error leyendo X inicial.\n");
        return 1;
    }

    printf("Pixel X de la segunda referencia: ");
    if (scanf("%d", &grid_x_end) != 1) {
        printf("Error leyendo X final.\n");
        return 1;
    }

    printf("Tiempo entre ambas referencias (ms): ");
    if (scanf("%lf", &total_grid_ms) != 1) {
        printf("Error leyendo tiempo.\n");
        return 1;
    }

    if (grid_x_end <= grid_x_start || total_grid_ms <= 0.0) {
        printf("Calibracion invalida.\n");
        return 1;
    }

    /* Calcular tiempos individuales */
    calibrate_and_print_timing(
        &sync,
        grid_x_start,
        grid_x_end,
        total_grid_ms
    );

    /* Generar tablas */
    if (export_pic_tables(
        &sync,
        "ngc_generated_tables.c",
        1))
    {
        printf("\nTablas para PIC18F46K22 generadas correctamente.\n");
    }
    else {
        printf("\nError generando las tablas PIC.\n");
    }

}
else {
    printf("Error sincronizando las señales.\n");
}

    print_signal("CKP ROJO", &ckp);
    print_signal("CMP AZUL", &cmp);

    image_free(&image);

    printf("\nAnalisis terminado.\n");

    return 0;
}
