#include "instruccion.h"
#include <stdlib.h>
#include <string.h>

// Array indicating whether each instruction requires address translation.
static const t_page_lock_policy pl_policy[] = {
    [INST_NOOP] = PL_POLICY_NONE,
    [INST_EXIT] = PL_POLICY_NONE,
    [INST_SET] = PL_POLICY_NONE,
    [INST_SUM] = PL_POLICY_NONE,
    [INST_SUB] = PL_POLICY_NONE,
    [INST_JNZ] = PL_POLICY_NONE,
    [INST_FORWARD] = PL_POLICY_CORE_OWNS,
    [INST_BACKWARD] = PL_POLICY_CORE_OWNS,
    [INST_UPDATE] = PL_POLICY_CORE_OWNS,
    [INST_ALLOC] = PL_POLICY_NONE,
    [INST_FREE] = PL_POLICY_CORE_OWNS,
    [INST_LOAD_BATCH] = PL_POLICY_TRANSFERRED,
    [INST_LABEL] = PL_POLICY_TRANSFERRED,
    [INST_REPORT] = PL_POLICY_TRANSFERRED,
    [INST_SAVE_CHECKPOINT] = PL_POLICY_TRANSFERRED,
    [INST_LOAD_CHECKPOINT] = PL_POLICY_TRANSFERRED,
    [INST_DELETE_CHECKPOINT] = PL_POLICY_NONE,
    [INST_INIT_JOB] = PL_POLICY_NONE,
    [INST_UNKNOWN] = PL_POLICY_NONE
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

bool es_training(const t_instruccion *inst) {
    if (!inst) return false;
    return inst->tipo == TYPE_TRAINING;
}

t_page_lock_policy inst_page_lock_policy(const t_instruccion *inst) {
    if (!inst) return PL_POLICY_NONE;

    return pl_policy[inst->nombre]; 
}
