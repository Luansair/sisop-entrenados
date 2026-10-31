#ifndef CORE_UTILS_PAGE_RUN_ARRAY_H
#define CORE_UTILS_PAGE_RUN_ARRAY_H

#include <stdint.h>
#include <stdlib.h>
#include "../memory/page_run.h"

/**
 * Dynamic array of t_page_run structures.
 */
typedef struct t_page_run_array t_page_run_array;

t_page_run_array *run_array_create();
void run_array_destroy(t_page_run_array *array);

void run_array_clear(t_page_run_array *array);

int run_array_add(t_page_run_array *array, t_page_run run);
int run_array_get(const t_page_run_array *array, size_t index, t_page_run *out);
size_t run_array_size(const t_page_run_array *array);

#endif // CORE_UTILS_PAGE_RUN_ARRAY_H