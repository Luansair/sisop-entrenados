#ifndef CORE_INSTRUCCION_H
#define CORE_INSTRUCCION_H

#include <registros.h>
#include <memory/page_lock_policy.h>

#include <stdbool.h>

typedef enum {
    PARAM_1,
    PARAM_2,
    PARAM_3,
    PARAM_4,
    MAX_PARAMETROS,
} orden_parametro;

typedef enum {
    PARAM_REG,
    PARAM_NUMBER,
    PARAM_STR,
    PARAM_NONE
} tipo_parametro;

// Code Name of the instruction. Useful in a dispatch table.
typedef enum nombre_inst {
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

// Type of an instruction.
typedef enum tipo_inst {
    TYPE_BASIC,
    TYPE_BLOCK_SYS,
    TYPE_NON_BLOCK_SYS,
    TYPE_TRAINING,
    TYPE_UNKNOWN
} tipo_inst;

// Represents a parameter of an instruction.
typedef struct t_parametro t_parametro;

// Represents an instruction. It has a name, a type and a number of parameters.
typedef struct t_instruccion t_instruccion;

// Crea una instruccion con el nombre y tipo especificados. Inicializa todos los parametros como PARAM_NONE.
t_instruccion *crear_instruccion(nombre_inst nombre, tipo_inst tipo);

/// Destroy the instruction and any resources it may have allocated. Can accept NULL (it does nothing).
void destruir_instruccion(t_instruccion *inst);

int obt_nombre_inst(const t_instruccion *inst, nombre_inst *nombre);
int obt_tipo_inst(const t_instruccion *inst, tipo_inst *tipo);
int obt_cant_param_inst(const t_instruccion *inst, uint8_t *cant_parametros);

// Intenta agregar un parametro de tipo registro a la instruccion. Retorna 0 si tuvo exito, -1 si hubo error (inst es NULL o ya tiene MAX_PARAMETROS).
int agr_reg_param_inst(t_instruccion *inst, reg_name reg);
// Intenta agregar un parametro de tipo numero a la instruccion. Retorna 0 si tuvo exito, -1 si hubo error (inst es NULL o ya tiene MAX_PARAMETROS).
int agr_num_param_inst(t_instruccion *inst, uint32_t num);
// Intenta agregar un parametro de tipo string a la instruccion. Retorna 0 si tuvo exito, -1 si hubo error (inst es NULL o ya tiene MAX_PARAMETROS).
int agr_str_param_inst(t_instruccion *inst, const char *str);

/** *
 * @brief Intenta obtener el parametro de tipo registro en la posicion 'orden' de la instruccion y lo almacena en 'reg'. 
 * @return Devuelve 0 si tuvo exito, -1 si hubo error (inst es NULL, reg es NULL, orden es invalido o el parametro no es de tipo registro).
 * */ 
int obt_reg_param_inst(const t_instruccion *inst, orden_parametro orden, reg_name *reg);
/** *
 * @brief Intenta obtener el parametro de tipo numero en la posicion 'orden' de la instruccion y lo almacena en 'num'. 
 * @return Devuelve 0 si tuvo exito, -1 si hubo error (inst es NULL, num es NULL, orden es invalido o el parametro no es de tipo numero).
 * */ 
int obt_num_param_inst(const t_instruccion *inst, orden_parametro orden, uint32_t *num);
/** *
 * @brief Intenta obtener el parametro de tipo string en la posicion 'orden' de la instruccion y lo almacena en 'str'. 
 * @return Devuelve 0 si tuvo exito, -1 si hubo error (inst es NULL, str es NULL, orden es invalido o el parametro no es de tipo string).
 * */ 
int obt_str_param_inst(const t_instruccion *inst, orden_parametro orden, char **str);

// Almacena el tipo de parámetro de orden 'orden' de la instruccion en 'tipo'.
int obt_tipo_param_inst(const t_instruccion *inst, orden_parametro orden, tipo_parametro *tipo);

bool es_syscall(const t_instruccion *inst);

bool es_training(const t_instruccion *inst);

/// @brief Returns the page lock policy of the instruction
/// @param inst Instruction to get the policy from.
/// @return The page lock policy.
t_page_lock_policy inst_page_lock_policy(const t_instruccion *inst);

#endif // CORE_INSTRUCCION_H
