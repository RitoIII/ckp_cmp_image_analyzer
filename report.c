
#include "report.h"
#include <stdio.h>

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
