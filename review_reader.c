
#include "review_reader.h"

#include <stdio.h>
#include <string.h>

static void sort_edges(detected_signal_t *signal)
{
    size_t i, j;
    detected_edge_t key;

    for (i = 1; i < signal->count; i++) {

        key = signal->edges[i];
        j = i;

        while (j > 0 &&
               signal->edges[j - 1].x > key.x) {

            signal->edges[j] = signal->edges[j - 1];
            j--;
        }

        signal->edges[j] = key;
    }
}

int load_reviewed_csv(
    const char *filename,
    detected_signal_t *ckp,
    detected_signal_t *cmp)
{
    FILE *file;
    char line[256];
    char signal_name[16];
    char review[32];

    size_t index;
    int x;
    unsigned int state;

    detected_signal_t new_ckp = {0};
    detected_signal_t new_cmp = {0};

    if (filename == NULL || ckp == NULL || cmp == NULL)
        return 0;

    new_ckp.initial_state = ckp->initial_state;
    new_cmp.initial_state = cmp->initial_state;

    file = fopen(filename, "r");

    if (file == NULL) {
        perror("No se pudo abrir flancos_revisados.csv");
        return 0;
    }

    /* Saltar encabezado */
    if (fgets(line, sizeof(line), file) == NULL) {
        fclose(file);
        return 0;
    }

    while (fgets(line, sizeof(line), file) != NULL) {

        int fields = sscanf(
            line,
            "%15[^;];%zu;%d;%u;%31[^\r\n]",
            signal_name,
            &index,
            &x,
            &state,
            review
        );

        if (fields != 5 || x < 0 || state > 1) {
            printf("Error en una fila del CSV: %s", line);
            fclose(file);
            return 0;
        }

        (void)index;

        if (strcmp(signal_name, "CKP") == 0) {

            if (new_ckp.count >= MAX_DETECTED_EDGES) {
                fclose(file);
                return 0;
            }

            new_ckp.edges[new_ckp.count].x = x;
            new_ckp.edges[new_ckp.count].state = (uint8_t)state;
            new_ckp.count++;
        }
        else if (strcmp(signal_name, "CMP") == 0) {

            if (new_cmp.count >= MAX_DETECTED_EDGES) {
                fclose(file);
                return 0;
            }

            new_cmp.edges[new_cmp.count].x = x;
            new_cmp.edges[new_cmp.count].state = (uint8_t)state;
            new_cmp.count++;
        }
        else {
            printf("Tipo de señal desconocido: %s\n", signal_name);
            fclose(file);
            return 0;
        }
    }

    fclose(file);

    sort_edges(&new_ckp);
    sort_edges(&new_cmp);

    *ckp = new_ckp;
    *cmp = new_cmp;

    return 1;
}
