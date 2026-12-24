#include "edge_detector.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------
 * PARAMETROS AJUSTABLES
 * ------------------------------------------------------------------ */

/* Zona util de la grafica (excluye ejes y numeros de los lados, que son
   rojos/azules y generaban flancos falsos). Pon X_PLOT_MIN = 0 y
   X_PLOT_MAX = 100000 para desactivar el recorte. */
#define X_PLOT_MIN        92
#define X_PLOT_MAX        1138

/* Umbrales del disparador con histeresis sobre el nivel normalizado
   (0 = bajo, 1 = alto). */
#define THR_HIGH          0.65
#define THR_LOW           0.35

/* Pendiente minima por columna (derivada) para seguir retrocediendo
   hasta el punto de partida de la subida/bajada. */
#define SLOPE_EPS         0.05

/* Pulsos mas angostos que esto (en pixeles) se eliminan como ruido.
   2 = solo elimina pulsos de 1 px (como 946/947). */
#define MIN_PULSE_PX      2

/* Columnas consecutivas sin datos a partir de las cuales se avisa de
   una posible oclusion (anotaciones hechas a mano sobre la imagen). */
#define OCCLUSION_WARN_PX 2

/* Minimo de pixeles de color en una columna para considerarla valida. */
#define MIN_PIXELS_COL    1

/* Amplitud minima (en pixeles) entre nivel alto y bajo para aceptar
   que hay una senal. */
#define MIN_SWING_PX      20.0

typedef enum {
    SIGNAL_CKP,
    SIGNAL_CMP
} signal_type_t;

static int is_red(uint8_t r, uint8_t g, uint8_t b)
{
    return r > 130 &&
           g < 150 &&
           b < 160 &&
           r > g * 1.20 &&
           r > b * 1.20;
}

static int is_blue(uint8_t r, uint8_t g, uint8_t b)
{
    return b > 100 &&
           b > r * 1.25 &&
           b > g * 1.15;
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

static int detect_signal(
    const analyzer_image_t *image,
    detected_signal_t *signal,
    signal_type_t type)
{
    int x, y;
    int y_min, y_max;
    int x_begin, x_end;
    int state = -1;
    int last_edge_x;
    int ok = 0;
    size_t n_valid = 0;
    double ref_high, ref_low, span;
    double *mean_y = NULL;
    double *level = NULL;
    double *sorted = NULL;
    unsigned char *valid = NULL;

    if (image == NULL || image->pixels == NULL ||
        signal == NULL)
        return 0;

    memset(signal, 0, sizeof(*signal));

    if (type == SIGNAL_CKP) {
        y_min = 300;
        y_max = 425;
    } else {
        y_min = 150;
        y_max = 280;
    }

    if (y_max >= image->height)
        return 0;

    x_begin = (X_PLOT_MIN > 0) ? X_PLOT_MIN : 0;
    x_end   = (X_PLOT_MAX < image->width) ? X_PLOT_MAX : image->width;
    if (x_begin >= x_end)
        return 0;

    mean_y = (double *)calloc((size_t)image->width, sizeof(double));
    level  = (double *)calloc((size_t)image->width, sizeof(double));
    sorted = (double *)calloc((size_t)image->width, sizeof(double));
    valid  = (unsigned char *)calloc((size_t)image->width, 1);
    if (mean_y == NULL || level == NULL || sorted == NULL || valid == NULL)
        goto done;

    /* --- 1. Posicion vertical media del trazo en cada columna ---------
       Columna en nivel alto  -> trazo arriba (y chica)
       Columna en nivel bajo  -> trazo abajo  (y grande)
       Columna de flanco      -> trazo repartido en medio.              */
    for (x = x_begin; x < x_end; x++) {
        double sum = 0.0;
        int count = 0;

        for (y = y_min; y <= y_max; y++) {
            int index = (y * image->width + x) * 3;
            uint8_t r = image->pixels[index];
            uint8_t g = image->pixels[index + 1];
            uint8_t b = image->pixels[index + 2];
            int match = (type == SIGNAL_CKP) ? is_red(r, g, b)
                                             : is_blue(r, g, b);
            if (match) {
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

    /* --- 2. Niveles de referencia (alto/bajo) por percentiles --------- */
    qsort(sorted, n_valid, sizeof(double), compare_double);
    ref_high = sorted[(size_t)(n_valid * 0.05)];
    ref_low  = sorted[(size_t)(n_valid * 0.95)];
    span = ref_low - ref_high;

    if (span < MIN_SWING_PX)
        goto done;

    /* --- 3. Nivel normalizado: 0 = bajo, 1 = alto --------------------- */
    for (x = x_begin; x < x_end; x++) {
        double v;

        if (!valid[x])
            continue;
        v = (ref_low - mean_y[x]) / span;
        if (v < 0.0) v = 0.0;
        if (v > 1.0) v = 1.0;
        level[x] = v;
    }

    /* --- 4. Disparador con histeresis + retroceso por derivada -------- */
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

            /* Retrocede mientras haya pendiente en el mismo sentido
               (derivada por columna). Asi se llega al punto donde el
               pulso empezo a subir/bajar, aunque sea inclinado. */
            while (k - 1 > last_edge_x && valid[k - 1] &&
                   dir * (level[k] - level[k - 1]) > SLOPE_EPS)
                k--;

            if (k - 1 > last_edge_x && !valid[k - 1]) {
                /* Columnas sin datos justo antes del flanco. */
                int j = k - 1;
                int gap = 0;

                while (j > last_edge_x && !valid[j]) {
                    gap++;
                    j--;
                }
                if (gap >= OCCLUSION_WARN_PX)
                    printf("AVISO [%s]: flanco en X=%d precedido por %d columnas "
                           "sin datos (posible anotacion sobre la imagen)\n",
                           type == SIGNAL_CKP ? "CKP" : "CMP", k, gap);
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

    /* --- 5. Quitar pulsos de ruido --------------------------------- */
    remove_narrow_pulses(signal);

    ok = 1;

done:
    free(mean_y);
    free(level);
    free(sorted);
    free(valid);
    return ok;
}

int detect_ckp_edges(
    const analyzer_image_t *image,
    detected_signal_t *signal)
{
    return detect_signal(image, signal, SIGNAL_CKP);
}

int detect_cmp_edges(
    const analyzer_image_t *image,
    detected_signal_t *signal)
{
    return detect_signal(image, signal, SIGNAL_CMP);
}