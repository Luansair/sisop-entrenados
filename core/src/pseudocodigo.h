#ifndef CORE_PSEUDOCODIGO_H
#define CORE_PSEUDOCODIGO_H

#include <commons/collections/list.h>

/**
 * @brief Carga un archivo de pseudocódigo línea por línea en una t_list de
 * char* (una entrada por instrucción, en el mismo orden que el archivo). El
 * PC del Job es el índice dentro de esta lista.
 *
 * Simplificación del Checkpoint 2 (todavía sin Placa/MMU): en el diseño
 * final estas líneas las va entregando la Placa instrucción por instrucción
 * a medida que el Core las pide por PC, no de una sola vez.
 *
 * @return NULL si el archivo no pudo abrirse. Si no es NULL, el llamador
 * debe destruirla con list_destroy_and_destroy_elements(lista, free).
 */
t_list *cargar_pseudocodigo(const char *path);

#endif
