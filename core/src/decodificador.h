#ifndef CORE_DECODIFICADOR_H
#define CORE_DECODIFICADOR_H

#include "registros.h"
#include <stdint.h>
#include <stdbool.h>

#define MAX_PARAMETROS 4

typedef enum {
    PARAM_REG,
    PARAM_NUMBER,
    PARAM_STR,
    PARAM_NONE
} tipo_parametro;

typedef enum {
    INST_NOOP,
    INST_EXIT,
    INST_SET,
    INST_SUM,
    INST_SUB,
    INST_JNZ,
    INST_FORWARD,
    INST_BACKWARD,
    INST_UPDATE,
    INST_ALLOC,
    INST_FREE,
    INST_LOAD_BATCH,
    INST_LABEL,
    INST_REPORT,
    INST_SAVE_CHECKPOINT,
    INST_LOAD_CHECKPOINT,
    INST_DELETE_CHECKPOINT,
    INST_INIT_JOB,
    INST_UNKNOWN
} nombre_inst;

typedef enum {
    TYPE_SYSCALL,
    TYPE_BASIC,
    TYPE_TRAINING,
    TYPE_UNKNOWN
} tipo_inst;

typedef struct t_parametro t_parametro;
typedef struct t_instruccion t_instruccion;

struct t_parametro {
    tipo_parametro tipo;
    union {
        nombre_registro nombre_reg;
        uint32_t numero;
        char *str;
    } value;
};

struct t_instruccion {
    nombre_inst nombre;
    tipo_inst tipo;
    t_parametro parametros[MAX_PARAMETROS];
    uint8_t cant_parametros;
};

t_instruccion decodificar_instruccion(char *linea);
bool es_syscall(const t_instruccion *inst);
void destruir_instruccion(t_instruccion *inst);

#endif  // CORE_DECODIFICADOR_H
