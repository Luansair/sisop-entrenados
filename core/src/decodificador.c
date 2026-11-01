#include "decodificador.h"
#include <commons/string.h>
#include <stdlib.h>

#define MAX_FUNC_nombre_LENGTH 32
#define MAX_STRING_PARAM_LENGTH 64

t_parametro decodificar_parametro(char *parametro_str, uint8_t orden, t_instruccion inst) {
    t_parametro parametro = {.tipo = PARAM_NONE};

    if (orden >= inst.cant_parametros) return parametro;

    if (string_equals_ignore_case(parametro_str, "PC")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_PC;
    } else if (string_equals_ignore_case(parametro_str, "P0")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_P0;
    } else if (string_equals_ignore_case(parametro_str, "P1")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_P1;
    } else if (string_equals_ignore_case(parametro_str, "P2")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_P2;
    } else if (string_equals_ignore_case(parametro_str, "P3")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_P3;
    } else if (string_equals_ignore_case(parametro_str, "P4")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_P4;
    } else if (string_equals_ignore_case(parametro_str, "P5")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_P5;
    } else if (string_equals_ignore_case(parametro_str, "AX")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_AX;
    } else if (string_equals_ignore_case(parametro_str, "BX")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_BX;
    } else if (string_equals_ignore_case(parametro_str, "CX")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_CX;
    } else if (string_equals_ignore_case(parametro_str, "DX")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_DX;
    } else if (string_equals_ignore_case(parametro_str, "E1")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_E1;
    } else if (string_equals_ignore_case(parametro_str, "E2")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_E2;
    } else if (string_equals_ignore_case(parametro_str, "E3")) {
        parametro.tipo = PARAM_REG;
        parametro.value.nombre_reg = REG_E3;
    } else if (orden == 0) {
        parametro.tipo = PARAM_STR;
        parametro.value.str = string_duplicate(parametro_str);
    } else {
        parametro.tipo = PARAM_NUMBER;
        parametro.value.numero = (uint32_t)atoi(parametro_str);
    }

    return parametro;
}

t_instruccion decodificar_instruccion(char *linea) {
    t_instruccion instruccion = 
        {.nombre = INST_UNKNOWN,
        .tipo = TYPE_UNKNOWN, 
        .cant_parametros = 0};

    char *nombre_inst;
    char **tokens = string_split(linea, " ");

    int cant_param = string_array_size(tokens) - 1;
    nombre_inst = string_duplicate(tokens[0]);

    instruccion.cant_parametros = cant_param;

    if (string_equals_ignore_case(nombre_inst, "NOOP")) {
        instruccion.nombre = INST_NOOP;
        instruccion.tipo = TYPE_BASIC;
    } else if (string_equals_ignore_case(nombre_inst, "EXIT")) {
        instruccion.nombre = INST_EXIT;
        instruccion.tipo = TYPE_SYSCALL;
    } else if (string_equals_ignore_case(nombre_inst, "SET")) {
        instruccion.nombre = INST_SET;
        instruccion.tipo = TYPE_BASIC;
    } else if (string_equals_ignore_case(nombre_inst, "SUM")) {
        instruccion.nombre = INST_SUM;
        instruccion.tipo = TYPE_BASIC;
    } else if (string_equals_ignore_case(nombre_inst, "SUB")) {
        instruccion.nombre = INST_SUB;
        instruccion.tipo = TYPE_BASIC;
    } else if (string_equals_ignore_case(nombre_inst, "JNZ")) {
        instruccion.nombre = INST_JNZ;
        instruccion.tipo = TYPE_BASIC;
    } else if (string_equals_ignore_case(nombre_inst, "FORWARD")) {
        instruccion.nombre = INST_FORWARD;
        instruccion.tipo = TYPE_TRAINING;
    } else if (string_equals_ignore_case(nombre_inst, "BACKWARD")) {
        instruccion.nombre = INST_BACKWARD;
        instruccion.tipo = TYPE_TRAINING;
    } else if (string_equals_ignore_case(nombre_inst, "UPDATE")) {
        instruccion.nombre = INST_UPDATE;
        instruccion.tipo = TYPE_TRAINING;
    } else if (string_equals_ignore_case(nombre_inst, "ALLOC")) {
        instruccion.nombre = INST_ALLOC;
        instruccion.tipo = TYPE_SYSCALL;
    } else if (string_equals_ignore_case(nombre_inst, "FREE")) {
        instruccion.nombre = INST_FREE;
        instruccion.tipo = TYPE_SYSCALL;
    } else if (string_equals_ignore_case(nombre_inst, "LOAD_BATCH")) {
        instruccion.nombre = INST_LOAD_BATCH;
        instruccion.tipo = TYPE_SYSCALL;
    } else if (string_equals_ignore_case(nombre_inst, "LABEL")) {
        instruccion.nombre = INST_LABEL;
        instruccion.tipo = TYPE_SYSCALL;
    } else if (string_equals_ignore_case(nombre_inst, "REPORT")) {
        instruccion.nombre = INST_REPORT;
        instruccion.tipo = TYPE_SYSCALL;
    } else if (string_equals_ignore_case(nombre_inst, "SAVE_CHECKPOINT")) {
        instruccion.nombre = INST_SAVE_CHECKPOINT;
        instruccion.tipo = TYPE_SYSCALL;
    } else if (string_equals_ignore_case(nombre_inst, "LOAD_CHECKPOINT")) {
        instruccion.nombre = INST_LOAD_CHECKPOINT;
        instruccion.tipo = TYPE_SYSCALL;
    } else if (string_equals_ignore_case(nombre_inst, "DELETE_CHECKPOINT")) {
        instruccion.nombre = INST_DELETE_CHECKPOINT;
        instruccion.tipo = TYPE_SYSCALL;
    } else if (string_equals_ignore_case(nombre_inst, "INIT_JOB")) {
        instruccion.nombre = INST_INIT_JOB;
        instruccion.tipo = TYPE_SYSCALL;
    }
    
    for (int i = 0; i < MAX_PARAMETROS; i++) {
        if (i >= cant_param) break;
        instruccion.parametros[i] = decodificar_parametro(tokens[i+1], i, instruccion);
    }

    for (int i = 0; tokens[i] != NULL; i++)
        free(tokens[i]);
    free(tokens);
    free(nombre_inst);
    return instruccion;
}

bool es_syscall(const t_instruccion *inst) {
    return inst->tipo == TYPE_SYSCALL;
}

void destruir_instruccion(t_instruccion *inst) {
    if (inst == NULL) return;
    for (int i = 0; i < MAX_PARAMETROS; i++)
        if (inst->parametros[i].tipo == PARAM_STR)
            free(inst->parametros[i].value.str);
}