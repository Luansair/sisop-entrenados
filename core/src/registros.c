#include "registros.h"



struct t_registros {
    uint32_t registros[CANT_REGISTROS] = {
        [REG_PC] = 0,
        [REG_P0] = 0,
        [REG_P1] = 0,
        [REG_P2] = 0,
        [REG_P3] = 0,
        [REG_P4] = 0,
        [REG_P5] = 0,
        [REG_AX] = 0,
        [REG_BX] = 0,
        [REG_CX] = 0,
        [REG_DX] = 0,
        [REG_E1] = 0,
        [REG_E2] = 0,
        [REG_E3] = 0
    };
};

t_registros crear_registros(uint32_t registros[CANT_REGISTROS]) {
    t_registros nuevos_registros;
    for (int i = 0; i < CANT_REGISTROS; i++) {
        nuevos_registros.registros[i] = registros[i];
    }
    return nuevos_registros;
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
