#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "visualizer.h"
#include <stdlib.h>
#include <string.h>


static void draw_vertical_line(
    uint8_t *pixels,
    int width,
    int height,
    int x,
    int y_min,
    int y_max,
    uint8_t r,
    uint8_t g,
    uint8_t b)
{
    int y;

    if (x < 0 || x >= width)
        return;

    if (y_min < 0) y_min = 0;
    if (y_max >= height) y_max = height - 1;

    for (y = y_min; y <= y_max; y++) {
        int index = (y * width + x) * 3;

        pixels[index] = r;
        pixels[index + 1] = g;
        pixels[index + 2] = b;
    }
}


int save_detection_overlay(
    const analyzer_image_t *image,
    const detected_signal_t *ckp,
    const detected_signal_t *cmp,
    const char *filename)
{
    uint8_t *output;
    size_t i;
    int result;
    int is_fnirsi;
    int ckp_y1, ckp_y2;
    int cmp_y1, cmp_y2;

    if (!image || !image->pixels || !ckp || !cmp || !filename)
        return 0;

    output = malloc(
        (size_t)image->width * image->height * 3
    );

    if (!output)
        return 0;

    memcpy(
        output,
        image->pixels,
        (size_t)image->width * image->height * 3
    );

    /* Ajustar altura de las lineas segun el tamano de la captura */
    is_fnirsi = (image->width <= 700 && image->height <= 500);
    ckp_y1 = is_fnirsi ? 205 : 300;
    ckp_y2 = is_fnirsi ? 300 : 425;
    cmp_y1 = is_fnirsi ? 120 : 150;
    cmp_y2 = is_fnirsi ? 205 : 280;

    /* CKP: rojo brillante */
    for (i = 0; i < ckp->count; i++) {
        draw_vertical_line(
            output, image->width, image->height,
            ckp->edges[i].x,
            ckp_y1, ckp_y2,
            255, 0, 0
        );
    }

    /* CMP: azul brillante */
    for (i = 0; i < cmp->count; i++) {
        draw_vertical_line(
            output, image->width, image->height,
            cmp->edges[i].x,
            cmp_y1, cmp_y2,
            0, 100, 255
        );
    }

    result = stbi_write_bmp(
        filename,
        image->width,
        image->height,
        3,
        output
    );

    free(output);

    return result;
}
