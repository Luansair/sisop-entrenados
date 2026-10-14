#include "pseudocodigo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void quitar_fin_de_linea(char *linea)
{
    size_t largo = strlen(linea);
    while (largo > 0 && (linea[largo - 1] == '\n' || linea[largo - 1] == '\r'))
    {
        linea[--largo] = '\0';
    }
}

t_list *cargar_pseudocodigo(const char *path)
{
    FILE *archivo = fopen(path, "r");
    if (archivo == NULL)
        return NULL;

    t_list *instrucciones = list_create();

    char *linea = NULL;
    size_t capacidad = 0;
    ssize_t leidos;

    while ((leidos = getline(&linea, &capacidad, archivo)) != -1)
    {
        quitar_fin_de_linea(linea);

        if (strlen(linea) == 0)
            continue;

        list_add(instrucciones, strdup(linea));
    }

    free(linea);
    fclose(archivo);

    return instrucciones;
}
