#include "decodificador.h"
#include <commons/string.h>

#define MAX_FUNC_NAME_LENGTH 32
#define MAX_STRING_PARAM_LENGTH 64

t_parametro decodificar_parametro(const char *parametro_str, uint8_t orden, nombre_inst nombre_inst) {
    t_parametro parametro = {.tipo = PARAM_NONE};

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
    } else if (orden == 1) {
        parametro.tipo = PARAM_STR;
        parametro.value.str = string_duplicate(parametro_str);
    } else {
        parametro.tipo = PARAM_NUMBER;
        parametro.value.numero = (uint32_t)atoi(parametro_str);
    }

    return parametro;
}

t_instruccion decodificar_instruccion(const char *linea) {
    t_instruccion instruccion = {.type = INST_UNKNOWN, .cant_parametros = 0};
    char *nombre_inst;
    char *parametros[MAX_PARAMETROS];
    char **tokens = string_split(linea, " ");

    int cant_param = string_array_size(tokens) - 1;
    nombre_inst = string_duplicate(tokens[0]);

    instruccion.cant_parametros = cant_param;

    if (string_equals_ignore_case(nombre_inst, "NOOP")) {
        instruccion.name = INST_NOOP;
    } else if (string_equals_ignore_case(nombre_inst, "EXIT")) {
        instruccion.name = INST_EXIT;
    } else if (string_equals_ignore_case(nombre_inst, "SET")) {
        instruccion.name = INST_SET;
    } else if (string_equals_ignore_case(nombre_inst, "SUM")) {
        instruccion.name = INST_SUM;
    } else if (string_equals_ignore_case(nombre_inst, "SUB")) {
        instruccion.name = INST_SUB;
    } else if (string_equals_ignore_case(nombre_inst, "JNZ")) {
        instruccion.name = INST_JNZ;
    } else if (string_equals_ignore_case(nombre_inst, "FORWARD")) {
        instruccion.name = INST_FORWARD;
    } else if (string_equals_ignore_case(nombre_inst, "BACKWARD")) {
        instruccion.name = INST_BACKWARD;
    } else if (string_equals_ignore_case(nombre_inst, "UPDATE")) {
        instruccion.name = INST_UPDATE;
    } else if (string_equals_ignore_case(nombre_inst, "ALLOC")) {
        instruccion.name = INST_ALLOC;
    } else if (string_equals_ignore_case(nombre_inst, "FREE")) {
        instruccion.name = INST_FREE;
    } else if (string_equals_ignore_case(nombre_inst, "LOAD_BATCH")) {
        instruccion.name = INST_LOAD_BATCH;
    } else if (string_equals_ignore_case(nombre_inst, "LABEL")) {
        instruccion.name = INST_LABEL;
    } else if (string_equals_ignore_case(nombre_inst, "REPORT")) {
        instruccion.name = INST_REPORT;
    } else if (string_equals_ignore_case(nombre_inst, "SAVE_CHECKPOINT")) {
        instruccion.name = INST_SAVE_CHECKPOINT;
    } else if (string_equals_ignore_case(nombre_inst, "LOAD_CHECKPOINT")) {
        instruccion.name = INST_LOAD_CHECKPOINT;
    } else if (string_equals_ignore_case(nombre_inst, "DELETE_CHECKPOINT")) {
        instruccion.name = INST_DELETE_CHECKPOINT;
    } else if (string_equals_ignore_case(nombre_inst, "INIT_JOB")) {
        instruccion.name = INST_INIT_JOB;
    }
    
    for (int i = 0; i < cant_param && i < MAX_PARAMETROS; i++) {
        instruccion.parametros[i] = decodificar_parametro(tokens[i + 1], i, instruccion.name);
    }

    for (int i = cant_param; i < MAX_PARAMETROS; i++) {
        instruccion.parametros[i].tipo = PARAM_NONE;
    }

    return instruccion;
}

