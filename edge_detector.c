#include "edge_detector.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------
 * PARAMETROS AJUSTABLES
 * ------------------------------------------------------------------ */

/* Zona util para capturas grandes (1200+ px) */
#define X_PLOT_MIN        92
#define X_PLOT_MAX        1138

/* Zona util para capturas FNIRSI (601x447) */
#define FNIRSI_X_MIN      21
#define FNIRSI_X_MAX      580
#define FNIRSI_Y_MIN      65
#define FNIRSI_Y_MAX      302

#define THR_HIGH          0.65
#define THR_LOW           0.35
#define SLOPE_EPS         0.05
#define MIN_PULSE_PX      2
#define OCCLUSION_WARN_PX 2
#define MIN_PIXELS_COL    1
#define MIN_SWING_PX      15.0


static int match_color(uint8_t r, uint8_t g, uint8_t b, color_channel_t color)
{
    switch (color) {
        case COLOR_RED:
            return r > 130 &&
                   g < 150 &&
                   b < 160 &&
                   r > g * 1.20 &&
                   r > b * 1.20;

        case COLOR_BLUE:
            return b > 100 &&
                   b > r * 1.25 &&
                   b > g * 1.15;

        case COLOR_GREEN:
            return g > 150 &&
                   r < 110 &&
                   b < 110;

        case COLOR_YELLOW:
            return r > 150 &&
                   g > 150 &&
                   b < 110;
    }
    return 0;
}

static int compare_double(const void *a, const void *b)
{
    double da = *(const double *)a;
    double db = *(const double *)b;

    return (da > db) - (da < db);
}

/* Elimina pulsos angostos (par de flancos opuestos muy juntos). */
static void remove_narrow_pulses(detected_signal_t *signal)
{
    size_t n = (size_t)signal->count;
    size_t i;
    int changed = 1;

    while (changed) {
        changed = 0;
        for (i = 0; i + 1 < n; i++) {
            if (signal->edges[i + 1].x - signal->edges[i].x < MIN_PULSE_PX) {
                memmove(&signal->edges[i],
                        &signal->edges[i + 2],
                        (n - i - 2) * sizeof(signal->edges[0]));
                n -= 2;
                changed = 1;
                break;
            }
        }
    }

    signal->count = n;
}

static int detect_color_channel(
    const analyzer_image_t *image,
    detected_signal_t *signal,
    color_channel_t color,
    int x_begin,
    int x_end,
    int y_min,
    int y_max,
    const char *label)
{
    int x, y;
    int state = -1;
    int last_edge_x;
    int ok = 0;
    size_t n_valid = 0;
    double ref_high, ref_low, span;
    double *mean_y = NULL;
    double *level = NULL;
    double *sorted = NULL;
    unsigned char *valid = NULL;

    if (image == NULL || image->pixels == NULL || signal == NULL)
        return 0;

    memset(signal, 0, sizeof(*signal));

    if (y_max >= image->height) y_max = image->height - 1;
    if (x_end > image->width)   x_end = image->width;
    if (x_begin >= x_end || y_min >= y_max)
        return 0;

    mean_y = (double *)calloc((size_t)image->width, sizeof(double));
    level  = (double *)calloc((size_t)image->width, sizeof(double));
    sorted = (double *)calloc((size_t)image->width, sizeof(double));
    valid  = (unsigned char *)calloc((size_t)image->width, 1);
    if (mean_y == NULL || level == NULL || sorted == NULL || valid == NULL)
        goto done;

    /* 1. Posicion vertical media del trazo en cada columna */
    for (x = x_begin; x < x_end; x++) {
        double sum = 0.0;
        int count = 0;

        for (y = y_min; y <= y_max; y++) {
            int index = (y * image->width + x) * 3;
            uint8_t r = image->pixels[index];
            uint8_t g = image->pixels[index + 1];
            uint8_t b = image->pixels[index + 2];

            if (match_color(r, g, b, color)) {
                sum += y;
                count++;
            }
        }

        if (count >= MIN_PIXELS_COL) {
            valid[x] = 1;
            mean_y[x] = sum / count;
            sorted[n_valid++] = mean_y[x];
        }
    }

    if (n_valid < 2)
        goto done;

    /* 2. Niveles de referencia (alto/bajo) por percentiles */
    qsort(sorted, n_valid, sizeof(double), compare_double);
    ref_high = sorted[(size_t)(n_valid * 0.05)];
    ref_low  = sorted[(size_t)(n_valid * 0.95)];
    span = ref_low - ref_high;

    if (span < MIN_SWING_PX)
        goto done;

    /* 3. Nivel normalizado: 0 = bajo, 1 = alto */
    for (x = x_begin; x < x_end; x++) {
        double v;

        if (!valid[x])
            continue;
        v = (ref_low - mean_y[x]) / span;
        if (v < 0.0) v = 0.0;
        if (v > 1.0) v = 1.0;
        level[x] = v;
    }

    /* 4. Disparador con histeresis + retroceso por derivada */
    last_edge_x = x_begin - 1;

    for (x = x_begin; x < x_end; x++) {
        double v;
        int new_state;

        if (!valid[x])
            continue;

        v = level[x];

        if (state == -1) {
            state = (v >= 0.5) ? 1 : 0;
            signal->initial_state = (uint8_t)state;
            continue;
        }

        new_state = state;
        if (state == 0 && v >= THR_HIGH)
            new_state = 1;
        else if (state == 1 && v <= THR_LOW)
            new_state = 0;

        if (new_state != state) {
            int dir = new_state ? 1 : -1;
            int k = x;
            int foot;

            while (k - 1 > last_edge_x && valid[k - 1] &&
                   dir * (level[k] - level[k - 1]) > SLOPE_EPS)
                k--;

            if (k - 1 > last_edge_x && !valid[k - 1]) {
                int j = k - 1;
                int gap = 0;

                while (j > last_edge_x && !valid[j]) {
                    gap++;
                    j--;
                }
                if (gap >= OCCLUSION_WARN_PX)
                    printf("AVISO [%s]: flanco en X=%d precedido por %d columnas "
                           "sin datos (posible anotacion sobre la imagen)\n",
                           label, k, gap);
                foot = k;
            } else {
                foot = (k < x) ? k + 1 : x;
            }

            if (foot <= last_edge_x)
                foot = last_edge_x + 1;

            if ((size_t)signal->count >= MAX_DETECTED_EDGES)
                goto done;

            signal->edges[signal->count].x = foot;
            signal->edges[signal->count].state = (uint8_t)new_state;
            signal->count++;

            last_edge_x = foot;
            state = new_state;
        }
    }

    /* 5. Quitar pulsos de ruido */
    remove_narrow_pulses(signal);


    ok = 1;

done:
    free(mean_y);
    free(level);
    free(sorted);
    free(valid);
    return ok;
}

/* Busca automaticamente la altura donde aparece el trazo de un color.
 * Se limita a la zona horizontal de la grafica para evitar encabezados
 * y controles del osciloscopio.
 */
static int find_color_y_range(
    const analyzer_image_t *image,
    color_channel_t color,
    int *out_y_min,
    int *out_y_max)
{
    int x, y;
    int x_begin = X_PLOT_MIN;
    int x_end = X_PLOT_MAX;
    int max_count = 0;
    int threshold;
    int found_min = -1;
    int found_max = -1;
    int *row_count;

    if (image == NULL || image->pixels == NULL ||
        out_y_min == NULL || out_y_max == NULL)
        return 0;

    if (x_begin >= image->width)
        x_begin = 0;

    if (x_end > image->width)
        x_end = image->width;

    if (x_begin >= x_end || image->height <= 0)
        return 0;

    row_count = (int *)calloc((size_t)image->height, sizeof(int));

    if (row_count == NULL)
        return 0;

    /* Contar pixeles del color en cada fila. */
    for (y = 0; y < image->height; y++) {
        for (x = x_begin; x < x_end; x++) {
            int index = (y * image->width + x) * 3;

            uint8_t r = image->pixels[index];
            uint8_t g = image->pixels[index + 1];
            uint8_t b = image->pixels[index + 2];

            if (match_color(r, g, b, color))
                row_count[y]++;
        }

        if (row_count[y] > max_count)
            max_count = row_count[y];
    }

    if (max_count < 3) {
        free(row_count);
        return 0;
    }

    /* Ignorar filas con muy poca presencia del color. */
    threshold = max_count / 10;

    if (threshold < 2)
        threshold = 2;

    for (y = 0; y < image->height; y++) {
        if (row_count[y] >= threshold) {
            if (found_min == -1)
                found_min = y;

            found_max = y;
        }
    }

    free(row_count);

    if (found_min == -1 || found_max == -1)
        return 0;

    /* Margen para incluir el grosor del trazo y sus transiciones. */
    found_min -= 6;
    found_max += 6;

    if (found_min < 0)
        found_min = 0;

    if (found_max >= image->height)
        found_max = image->height - 1;

    if (found_max - found_min < MIN_SWING_PX)
        return 0;

    *out_y_min = found_min;
    *out_y_max = found_max;

    printf("Region vertical automatica: Y=%d a Y=%d\n",
           found_min, found_max);

    return 1;
}

/* Funcion auxiliar para auto-asignar CKP (mas flancos) y CMP (menos flancos) en FNIRSI */
static int detect_fnirsi_pair(
    const analyzer_image_t *image,
    detected_signal_t *out_ckp,
    detected_signal_t *out_cmp)
{
    detected_signal_t sig_green = {0};
    detected_signal_t sig_yellow = {0};

    int ok_green = detect_color_channel(
        image, &sig_green, COLOR_GREEN,
        FNIRSI_X_MIN, FNIRSI_X_MAX, FNIRSI_Y_MIN, FNIRSI_Y_MAX, "VERDE");

    int ok_yellow = detect_color_channel(
        image, &sig_yellow, COLOR_YELLOW,
        FNIRSI_X_MIN, FNIRSI_X_MAX, FNIRSI_Y_MIN, FNIRSI_Y_MAX, "AMARILLO");

    if (!ok_green && !ok_yellow)
        return 0;

    /* El canal con mayor cantidad de flancos es CKP (dientes del ciguenal) */
    if (sig_green.count >= sig_yellow.count) {
        if (out_ckp) *out_ckp = sig_green;
        if (out_cmp) *out_cmp = sig_yellow;
        return ok_green;
    } else {
        if (out_ckp) *out_ckp = sig_yellow;
        if (out_cmp) *out_cmp = sig_green;
        return ok_yellow;
    }
}
int detect_ckp_edges(
    const analyzer_image_t *image,
    detected_signal_t *signal)
{
    int y_min;
    int y_max;

    if (image == NULL || signal == NULL)
        return 0;

    /* FNIRSI: conservar deteccion automatica verde/amarillo. */
    if (image->width <= 700 && image->height <= 500) {
        detected_signal_t dummy_cmp;
        return detect_fnirsi_pair(image, signal, &dummy_cmp);
    }

    /* Capturas grandes: CKP AZUL */
    if (!find_color_y_range(image, COLOR_BLUE, &y_min, &y_max))
        return 0;

    return detect_color_channel(
        image, signal, COLOR_BLUE,
        X_PLOT_MIN, X_PLOT_MAX,
        y_min, y_max, "CKP");
}int detect_cmp_edges(
    const analyzer_image_t *image,
    detected_signal_t *signal)
{
    int y_min;
    int y_max;

    if (image == NULL || signal == NULL)
        return 0;

    /* FNIRSI: conservar deteccion automatica verde/amarillo. */
    if (image->width <= 700 && image->height <= 500) {
        detected_signal_t dummy_ckp;
        return detect_fnirsi_pair(image, &dummy_ckp, signal);
    }

    /* Capturas grandes: CMP ROJO */
    if (!find_color_y_range(image, COLOR_RED, &y_min, &y_max))
        return 0;

    return detect_color_channel(
        image, signal, COLOR_RED,
        X_PLOT_MIN, X_PLOT_MAX,
        y_min, y_max, "CMP");
}