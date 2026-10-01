#include "registros.h"

struct t_registros {
    uint32_t registros[CANT_REGISTROS];
};

void inicializar_registros(t_registros *nuevos_registros) {
    for (int i = 0; i < CANT_REGISTROS; i++) {
        nuevos_registros->registros[i] = 0;
    }
}

void actualizar_registros(t_registros *registros, uint32_t nuevos_valores[CANT_REGISTROS]) {
    for (int i = 0; i < CANT_REGISTROS; i++) {
        registros->registros[i] = nuevos_valores[i];
    }
}

uint32_t obtener_valor_registro(const t_registros *registros, nombre_registro registro) {
    return registros->registros[registro];
}

void setear_valor_registro(t_registros *registros, nombre_registro registro, uint32_t valor) {
    registros->registros[registro] = valor;
}

void incrementar_pc(t_registros *registros) {
    registros->registros[REG_PC]++;
}
