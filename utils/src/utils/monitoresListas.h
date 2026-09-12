#ifndef UTILS_MONITORES_LISTAS_H_
#define UTILS_MONITORES_LISTAS_H_

#include <semaphore.h>
#include <stdlib.h>
#include <stdbool.h>
#include <commons/collections/list.h>


typedef struct
{
	t_list *lista;
	sem_t *semaforo_mutex;
	sem_t *semaforo_cant_elementos;
} t_lista_con_semaforos;

t_lista_con_semaforos *crear_lista_con_semaforos(void);

void agregar_a_lista(t_lista_con_semaforos *lista, void *elemento);

void agregar_a_lista_ordenada(t_lista_con_semaforos *lista, void *elemento, bool (*comparador)(void *, void *));

void *sacar_de_lista(t_lista_con_semaforos *lista, unsigned int posicion);

void *sacar_de_lista_segun_condicion(t_lista_con_semaforos *lista, bool (*condicion)(void *));

bool sacar_elemento_de_lista(t_lista_con_semaforos *lista, void *elemento);

void *leer_de_lista(t_lista_con_semaforos *lista, unsigned int posicion);

void *leer_de_lista_segun_condicion(t_lista_con_semaforos *lista, bool (*condicion)(void *));

bool lista_vacia(t_lista_con_semaforos *lista);

void destruir_lista_con_semaforos(t_lista_con_semaforos *lista);

#endif
