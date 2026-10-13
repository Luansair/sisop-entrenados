#ifndef CORE_REGISTROS_H
#define CORE_REGISTROS_H

#include <stdint.h>
#include <stddef.h>

// Representa el conjunto de registros de un proceso en ejecución.
typedef struct t_registros t_registros;

// Para obtener y modificar registros específicos. 
// Uso: REG_<nombre>. Ej: REG_PC.
typedef enum nombre_registro {
    REG_PC,
    REG_P0, REG_P1, REG_P2, REG_P3, REG_P4, REG_P5,
    REG_AX, REG_BX, REG_CX, REG_DX,
    REG_E1, REG_E2, REG_E3,
    CANT_REGISTROS,   // Siempre al final
} nombre_registro;


// Valores de los registros, utilizados para actualizar el estado de un proceso y obtener el contexto.
typedef struct t_valores_reg {
    uint32_t v[CANT_REGISTROS];
} t_valores_reg;

// Crea un nuevo conjunto de registros inicializados en cero.
t_registros* crear_registros(void);

void destruir_registros(t_registros *registros);

// Actualiza los registros con los nuevos valores proporcionados.
int actualizar_registros(t_registros *registros, const t_valores_reg *nuevos_valores);

// Obtiene el valor de un registro específico y lo almacena en la variable 'valor' proporcionada.
int obtener_valor_registro(const t_registros *registros, nombre_registro registro, uint32_t *valor);
   
int setear_valor_registro(t_registros *registros, nombre_registro registro, uint32_t valor);

// Obtiene los valores de todos los registros dentro de una estructura t_valores_reg.
int obtener_valores_registros(const t_registros *registros, t_valores_reg *valores);

// Incrementa el "Program Counter" (PC) en 1.
int incrementar_pc(t_registros *registros);


#endif  // CORE_REGISTROS_H
