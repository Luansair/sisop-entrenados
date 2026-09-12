#ifndef UTILS_MONITORES_DICCIONARIOS_H_
#define UTILS_MONITORES_DICCIONARIOS_H_

#include <semaphore.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <commons/collections/dictionary.h>

typedef struct
{
	t_dictionary *diccionario;
	sem_t *semaforo_mutex;
} t_diccionario_con_semaforos;

t_diccionario_con_semaforos *crear_diccionario_con_semaforos(void);

void agregar_a_diccionario(t_diccionario_con_semaforos *diccionario, char *clave, void *valor);

void *leer_de_diccionario(t_diccionario_con_semaforos *diccionario, char *clave);

void *sacar_de_diccionario(t_diccionario_con_semaforos *diccionario, char *clave);

void destruir_diccionario(t_diccionario_con_semaforos *diccionario, void (*destructor_elemento)(void *));

/**
 * @brief Convierte un uint32_t a string (el llamador debe hacer free).
 * Útil para usar JIDs/PIDs numéricos como clave de diccionario.
 */
char *uint32_a_string(uint32_t numero);

#endif
