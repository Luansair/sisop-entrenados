#include "page_run_array.h"

static const size_t INITIAL_CAPACITY = 4;

struct t_page_run_array {
    t_page_run *runs;
    size_t size;
    size_t capacity;
};

t_page_run_array *run_array_create() {
    t_page_run_array *array = malloc(sizeof(t_page_run_array));
    if (!array) return NULL;

    t_page_run *runs = malloc(INITIAL_CAPACITY * sizeof(t_page_run));
    if (!runs) {
        free(array);
        return NULL;
    }
    array->runs = runs;
    array->size = 0;
    array->capacity = INITIAL_CAPACITY;

    return array;
}

void run_array_destroy(t_page_run_array *array) {
    if (!array) return;

    free(array->runs);
    free(array);
}

void run_array_clear(t_page_run_array *array) {
    if (!array) return;
    array->size = 0;
}

int run_array_add(t_page_run_array *array, t_page_run run) {
    if (!array) return -1;

    if (array->size >= array->capacity) {
        size_t new_capacity = array->capacity * 2;
        t_page_run *new_runs = realloc(array->runs, new_capacity * sizeof(t_page_run));
        if (!new_runs) return -1;

        array->runs = new_runs;
        array->capacity = new_capacity;
    }

    array->runs[array->size] = run;
    array->size++;

    return 0;
}

int run_array_get(const t_page_run_array *array, size_t index, t_page_run *out) {
    if (!array || index >= array->size || !out) return -1;

    *out = array->runs[index];
    return 0;
}

size_t run_array_size(const t_page_run_array *array) {
    return array ? array->size : 0;
}