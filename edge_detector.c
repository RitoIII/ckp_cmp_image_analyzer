
#include "edge_detector.h"
#include <stdio.h>
#include <string.h>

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

static int detect_signal(
    const analyzer_image_t *image,
    detected_signal_t *signal,
    signal_type_t type)
{
    int x, y;
    int y_min, y_max, y_mid;
    int previous_state = -1;
    int red_count, blue_count;
    int upper_count, lower_count;
    int current_state;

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

    y_mid = (y_min + y_max) / 2;

    for (x = 0; x < image->width; x++) {

        upper_count = 0;
        lower_count = 0;

        for (y = y_min; y <= y_max; y++) {

            int index = (y * image->width + x) * 3;

            uint8_t r = image->pixels[index];
            uint8_t g = image->pixels[index + 1];
            uint8_t b = image->pixels[index + 2];

            if (type == SIGNAL_CKP) {
                if (is_red(r, g, b)) {
                    if (y < y_mid)
                        upper_count++;
                    else
                        lower_count++;
                }
            } else {
                if (is_blue(r, g, b)) {
                    if (y < y_mid)
                        upper_count++;
                    else
                        lower_count++;
                }
            }
        }

        /* Ignorar columnas sin suficientes píxeles. */
        if (upper_count + lower_count < 1)
            continue;

        /* La parte superior representa 1.
           La parte inferior representa 0. */
        if (upper_count > lower_count)
            current_state = 1;
        else if (lower_count > upper_count)
            current_state = 0;
        else
            continue;

        if (previous_state == -1) {
            previous_state = current_state;
            signal->initial_state = (uint8_t)current_state;
            continue;
        }

        if (current_state != previous_state) {

            if (signal->count >= MAX_DETECTED_EDGES)
                return 0;

            signal->edges[signal->count].x = x;
            signal->edges[signal->count].state =
                (uint8_t)current_state;

            signal->count++;

            previous_state = current_state;
        }
    }

    return 1;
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
