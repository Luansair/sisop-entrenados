#include "parser.h"
#include <commons/string.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FUNC_nombre_LENGTH 32
#define MAX_STRING_PARAM_LENGTH 64

// Decodifica y agrega el parametro a la instruccion.
int agregar_parametro(char *parametro_str, uint8_t orden, t_instruccion *inst) {
    if (!parametro_str || !inst) return -1;

    if (string_equals_ignore_case(parametro_str, "PC"))
        return agr_reg_param_inst(inst, REG_PC);

    if (string_equals_ignore_case(parametro_str, "P0"))
        return agr_reg_param_inst(inst, REG_P0);

    if (string_equals_ignore_case(parametro_str, "P1"))
        return agr_reg_param_inst(inst, REG_P1);

    if (string_equals_ignore_case(parametro_str, "P2"))
        return agr_reg_param_inst(inst, REG_P2);

    if (string_equals_ignore_case(parametro_str, "P3"))
        return agr_reg_param_inst(inst, REG_P3);

    if (string_equals_ignore_case(parametro_str, "P4"))
        return agr_reg_param_inst(inst, REG_P4);

    if (string_equals_ignore_case(parametro_str, "P5"))
        return agr_reg_param_inst(inst, REG_P5);

    if (string_equals_ignore_case(parametro_str, "AX"))
        return agr_reg_param_inst(inst, REG_AX);

    if (string_equals_ignore_case(parametro_str, "BX"))
        return agr_reg_param_inst(inst, REG_BX);

    if (string_equals_ignore_case(parametro_str, "CX"))
        return agr_reg_param_inst(inst, REG_CX);

    if (string_equals_ignore_case(parametro_str, "DX"))
        return agr_reg_param_inst(inst, REG_DX);

    if (string_equals_ignore_case(parametro_str, "E1"))
        return agr_reg_param_inst(inst, REG_E1);

    if (string_equals_ignore_case(parametro_str, "E2"))
        return agr_reg_param_inst(inst, REG_E2);

    if (string_equals_ignore_case(parametro_str, "E3"))
        return agr_reg_param_inst(inst, REG_E3);

    if (orden == 0)
        return agr_str_param_inst(inst, parametro_str);

    return agr_num_param_inst(inst, (uint32_t) atoi(parametro_str));
}

t_instruccion *parse_instruction(const char *linea) {
    if (!linea) return NULL;

    int cant_param = 0;
    nombre_inst nombre = INST_UNKNOWN;
    tipo_inst tipo = TYPE_UNKNOWN;

    char *nombre_inst;
    char *copy = strdup(linea);
    if (!copy) return NULL;
    char **tokens = string_split(copy, " ");
    free(copy);

    cant_param = string_array_size(tokens) - 1;
    nombre_inst = string_duplicate(tokens[0]);

    if (string_equals_ignore_case(nombre_inst, "NOOP")) {
        nombre = INST_NOOP;
        tipo = TYPE_BASIC;
    } else if (string_equals_ignore_case(nombre_inst, "EXIT")) {
        nombre = INST_EXIT;
        tipo = TYPE_BLOCK_SYS;
    } else if (string_equals_ignore_case(nombre_inst, "SET")) {
        nombre = INST_SET;
        tipo = TYPE_BASIC;
    } else if (string_equals_ignore_case(nombre_inst, "SUM")) {
        nombre = INST_SUM;
        tipo = TYPE_BASIC;
    } else if (string_equals_ignore_case(nombre_inst, "SUB")) {
        nombre = INST_SUB;
        tipo = TYPE_BASIC;
    } else if (string_equals_ignore_case(nombre_inst, "JNZ")) {
        nombre = INST_JNZ;
        tipo = TYPE_BASIC;
    } else if (string_equals_ignore_case(nombre_inst, "FORWARD")) {
        nombre = INST_FORWARD;
        tipo = TYPE_TRAINING;
    } else if (string_equals_ignore_case(nombre_inst, "BACKWARD")) {
        nombre = INST_BACKWARD;
        tipo = TYPE_TRAINING;
    } else if (string_equals_ignore_case(nombre_inst, "UPDATE")) {
        nombre = INST_UPDATE;
        tipo = TYPE_TRAINING;
    } else if (string_equals_ignore_case(nombre_inst, "ALLOC")) {
        nombre = INST_ALLOC;
        tipo = TYPE_NON_BLOCK_SYS;
    } else if (string_equals_ignore_case(nombre_inst, "FREE")) {
        nombre = INST_FREE;
        tipo = TYPE_NON_BLOCK_SYS;
    } else if (string_equals_ignore_case(nombre_inst, "LOAD_BATCH")) {
        nombre = INST_LOAD_BATCH;
        tipo = TYPE_BLOCK_SYS;
    } else if (string_equals_ignore_case(nombre_inst, "LABEL")) {
        nombre = INST_LABEL;
        tipo = TYPE_BLOCK_SYS;
    } else if (string_equals_ignore_case(nombre_inst, "REPORT")) {
        nombre = INST_REPORT;
        tipo = TYPE_BLOCK_SYS;
    } else if (string_equals_ignore_case(nombre_inst, "SAVE_CHECKPOINT")) {
        nombre = INST_SAVE_CHECKPOINT;
        tipo = TYPE_BLOCK_SYS;
    } else if (string_equals_ignore_case(nombre_inst, "LOAD_CHECKPOINT")) {
        nombre = INST_LOAD_CHECKPOINT;
        tipo = TYPE_BLOCK_SYS;
    } else if (string_equals_ignore_case(nombre_inst, "DELETE_CHECKPOINT")) {
        nombre = INST_DELETE_CHECKPOINT;
        tipo = TYPE_BLOCK_SYS  ;
    } else if (string_equals_ignore_case(nombre_inst, "INIT_JOB")) {
        nombre = INST_INIT_JOB;
        tipo = TYPE_NON_BLOCK_SYS;
    }

    t_instruccion *instruccion = crear_instruccion(nombre, tipo);

    if (!instruccion) {
        string_array_destroy(tokens);
        free(nombre_inst);
        return NULL;
    }

    for (int i = 1; i <= cant_param; i++) {
        if (agregar_parametro(tokens[i], i - 1, instruccion) == -1) break;
    }

    string_array_destroy(tokens);
    free(nombre_inst);
    return instruccion;
}
