#include "decoded.h"

void decoded_destroy(t_decoded *decoded) {
    if (!decoded) return;
    if (decoded->inst) destruir_instruccion(decoded->inst);
    if (decoded->page_runs) run_array_destroy(decoded->page_runs);
    decoded->inst = NULL;
    decoded->page_runs = NULL;
}
