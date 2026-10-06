#include "registros.h"
#include <stdlib.h>
#include <string.h>

struct t_registros {
    uint32_t registros[CANT_REGISTROS];
};

t_registros* crear_registros(void) {
    t_registros *registros = calloc(1, sizeof(t_registros));

    if (!registros) return NULL;

    return registros;
}

void destruir_registros(t_registros *registros) {
    if (!registros) return;
    free(registros);
}

int actualizar_registros(t_registros *registros, const t_valores_reg *nuevos_valores) {
    if (!registros || !nuevos_valores) return -1;

    memcpy(registros->registros, nuevos_valores->v, sizeof(registros->registros));
    return 0;
}

int obtener_valor_registro(const t_registros *registros, nombre_registro registro, uint32_t *valor) {
    if (!registros || !valor) return -1;
    if (registro >= CANT_REGISTROS) return -1;

    *valor = registros->registros[registro];

    return 0;
}

int setear_valor_registro(t_registros *registros, nombre_registro registro, uint32_t valor) {
    if (!registros) return -1;
    if (registro >= CANT_REGISTROS) return -1;

    registros->registros[registro] = valor;
    return 0;
}

int obtener_valores_registros(const t_registros *registros, t_valores_reg *valores) {
    if (!registros || !valores) return -1;

    memcpy(valores->v, registros->registros, sizeof(registros->registros));
    return 0;
}

int incrementar_pc(t_registros *registros) {
    if (!registros) return -1;

    registros->registros[REG_PC]++;

    return 0;
}
