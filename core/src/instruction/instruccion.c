#include "instruccion.h"
#include <stdlib.h>
#include <string.h>

// Array indicating whether each instruction requires address translation.
static const bool needs_addr[] = {
    [INST_NOOP] = false,
    [INST_EXIT] = false,
    [INST_SET] = false,
    [INST_SUM] = false,
    [INST_SUB] = false,
    [INST_JNZ] = false,
    [INST_FORWARD] = false,
    [INST_BACKWARD] = false,
    [INST_UPDATE] = false,
    [INST_ALLOC] = false,
    [INST_FREE] = true,
    [INST_LOAD_BATCH] = true,
    [INST_LABEL] = true,
    [INST_REPORT] = true,
    [INST_SAVE_CHECKPOINT] = true,
    [INST_LOAD_CHECKPOINT] = true,
    [INST_DELETE_CHECKPOINT] = false,
    [INST_INIT_JOB] = false,
    [INST_UNKNOWN] = false
};

struct t_parametro {
    tipo_parametro tipo;
    union {
        reg_name nombre_reg;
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


t_instruccion *crear_instruccion(nombre_inst nombre, tipo_inst tipo) {
    t_instruccion *inst = malloc(sizeof(t_instruccion));
    if (!inst) return NULL;

    inst->nombre = nombre;
    inst->tipo = tipo;
    inst->cant_parametros = 0;

    for (int i = 0; i < MAX_PARAMETROS; i++) {
        inst->parametros[i].tipo = PARAM_NONE;
    }

    return inst;
}

void destruir_instruccion(t_instruccion *inst) {
    if (!inst) return;
    for (int i = 0; i < inst->cant_parametros; i++) {
        if (inst->parametros[i].tipo == PARAM_STR) {
            free(inst->parametros[i].value.str);
        }
    }
    free(inst);
}

int obt_nombre_inst(const t_instruccion *inst, nombre_inst *nombre) {
    if (!inst || !nombre) return -1;
    *nombre = inst->nombre;
    return 0;
}

int obt_tipo_inst(const t_instruccion *inst, tipo_inst *tipo) {
    if (!inst || !tipo) return -1;
    *tipo = inst->tipo;
    return 0;
}

int obt_cant_param_inst(const t_instruccion *inst, uint8_t *cant_parametros) {
    if (!inst || !cant_parametros) return -1;
    *cant_parametros = inst->cant_parametros;
    return 0;
}

int agr_reg_param_inst(t_instruccion *inst, reg_name reg) {
    if (!inst || inst->cant_parametros >= MAX_PARAMETROS) return -1;
    inst->parametros[inst->cant_parametros].tipo = PARAM_REG;
    inst->parametros[inst->cant_parametros].value.nombre_reg = reg;
    inst->cant_parametros++;
    return 0;
}

int agr_num_param_inst(t_instruccion *inst, uint32_t num) {
    if (!inst || inst->cant_parametros >= MAX_PARAMETROS) return -1;
    inst->parametros[inst->cant_parametros].tipo = PARAM_NUMBER;
    inst->parametros[inst->cant_parametros].value.numero = num;
    inst->cant_parametros++;
    return 0;
}

int agr_str_param_inst(t_instruccion *inst, const char *str) {
    if (!inst || inst->cant_parametros >= MAX_PARAMETROS) return -1;

    inst->parametros[inst->cant_parametros].tipo = PARAM_STR;
    inst->parametros[inst->cant_parametros].value.str = strdup(str);

    if (!inst->parametros[inst->cant_parametros].value.str) return -1;
    
    inst->cant_parametros++;
    return 0;
}

int obt_reg_param_inst(const t_instruccion *inst, orden_parametro orden, reg_name *reg) {
    if (!inst || !reg || orden >= inst->cant_parametros) return -1;
    if (inst->parametros[orden].tipo != PARAM_REG) return -1;
    *reg = inst->parametros[orden].value.nombre_reg;
    return 0;
}

int obt_num_param_inst(const t_instruccion *inst, orden_parametro orden, uint32_t *num) {
    if (!inst || !num || orden >= inst->cant_parametros) return -1;
    if (inst->parametros[orden].tipo != PARAM_NUMBER) return -1;
    *num = inst->parametros[orden].value.numero;
    return 0;
}

int obt_str_param_inst(const t_instruccion *inst, orden_parametro orden, char **str) {
    if (!inst || !str || orden >= inst->cant_parametros) return -1;
    if (inst->parametros[orden].tipo != PARAM_STR) return -1;
    *str = inst->parametros[orden].value.str;
    return 0;
}

int obt_tipo_param_inst(const t_instruccion *inst, orden_parametro orden, tipo_parametro *tipo) {
    if (!inst || !tipo || orden >= inst->cant_parametros) return -1;
    *tipo = inst->parametros[orden].tipo;
    return 0;
}

bool es_syscall(const t_instruccion *inst) {
    if (!inst) return false;
    return inst->tipo == TYPE_BLOCK_SYS || inst->tipo == TYPE_NON_BLOCK_SYS;
}

bool es_syscall_bloqueante(const t_instruccion *inst) {
    if (!inst) return false;
    return inst->tipo == TYPE_BLOCK_SYS;
}

bool es_training(const t_instruccion *inst) {
    if (!inst) return false;
    return inst->tipo == TYPE_TRAINING;
}

bool inst_modify_pc(const t_instruccion *inst) {
    if (!inst) return false;
    return inst->nombre == INST_JNZ;
}

bool inst_needs_addr_translation(const t_instruccion *inst) {
    if (!inst) return false;
    if (inst->nombre >= INST_UNKNOWN) return false; // Out of bounds check
    return needs_addr[inst->nombre];
}

bool inst_has_single_address(const t_instruccion *inst) {
    if (!inst) return false;
    if (inst->nombre >= INST_UNKNOWN) return false; // Out of bounds check
    return inst->nombre == INST_FREE;
}
