#ifndef CORE_REGISTROS_H
#define CORE_REGISTROS_H

#include <stdint.h>

typedef struct t_registros t_registros;

typedef enum {
    REG_PC,
    REG_P0,
    REG_P1,
    REG_P2,
    REG_P3,
    REG_P4,
    REG_P5,
    REG_AX,
    REG_BX,
    REG_CX,
    REG_DX,
    REG_E1,
    REG_E2,
    REG_E3,
} nombre_registro;

static const uint8_t CANT_REGISTROS = REG_E3 + 1;

t_registros crear_registros(uint32_t registros[CANT_REGISTROS]);
void actualizar_registros(t_registros *registros, uint32_t nuevos_valores[CANT_REGISTROS]);

uint32_t obtener_valor_registro(const t_registros *registros, nombre_registro registro);
void setear_valor_registro(t_registros *registros, nombre_registro registro, uint32_t valor);
void incrementar_pc(t_registros *registros);


#endif  // CORE_REGISTROS_H
