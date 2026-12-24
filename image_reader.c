#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "image_reader.h"

int image_load(
    const char *filename,
    analyzer_image_t *image
)
{
    if (filename == NULL || image == NULL)
        return 0;

    image->pixels = stbi_load(
        filename,
        &image->width,
        &image->height,
        &image->channels,
        3
    );

    if (image->pixels == NULL) {
        printf("Error leyendo imagen: %s\n",
               filename);
        return 0;
    }

    image->channels = 3;

    return 1;
}

void image_free(analyzer_image_t *image)
{
    if (image == NULL)
        return;

    if (image->pixels != NULL)
        stbi_image_free(image->pixels);

    image->pixels = NULL;
}

void image_scan_channels(
    const analyzer_image_t *image
)
{
    int x, y;
    int red_count = 0;
    int blue_count = 0;
    int yellow_count = 0;
    int green_count = 0;

    if (image == NULL || image->pixels == NULL)
        return;

    for (y = 0; y < image->height; y++) {

        for (x = 0; x < image->width; x++) {

            int index =
                (y * image->width + x) * 3;

            uint8_t r = image->pixels[index];
            uint8_t g = image->pixels[index + 1];
            uint8_t b = image->pixels[index + 2];

            /* CKP: ROJO (Original) */
            if (r > 130 && g < 150 && b < 160)
                red_count++;

            /* CMP: AZUL (Original) */
            if (b > 100 &&
                b > r * 1.25 &&
                b > g * 1.15)
                blue_count++;

            /* CANAL AMARILLO (FNIRSI CH1) */
            if (r > 150 && g > 150 && b < 100)
                yellow_count++;

            /* CANAL VERDE (FNIRSI CH2) */
            if (g > 150 && r < 100 && b < 100)
                green_count++;
        }
    }

    printf("\n========== IMAGE ANALYSIS ==========\n");

    printf("Resolution: %d x %d\n",
           image->width,
           image->height);

    printf("Red pixels (CKP):    %d\n", red_count);
    printf("Blue pixels (CMP):   %d\n", blue_count);
    printf("Yellow pixels (CH1): %d\n", yellow_count);
    printf("Green pixels (CH2):  %d\n", green_count);
}
