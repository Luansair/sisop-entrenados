#include "monitoresListas.h"

t_lista_con_semaforos *crear_lista_con_semaforos(void)
{
	t_lista_con_semaforos *nueva = malloc(sizeof(t_lista_con_semaforos));
	nueva->lista = list_create();
	nueva->semaforo_mutex = malloc(sizeof(sem_t));
	nueva->semaforo_cant_elementos = malloc(sizeof(sem_t));
	sem_init(nueva->semaforo_mutex, 0, 1);
	sem_init(nueva->semaforo_cant_elementos, 0, 0);
	return nueva;
}

void agregar_a_lista(t_lista_con_semaforos *lista, void *elemento)
{
	sem_wait(lista->semaforo_mutex);
	list_add(lista->lista, elemento);
	sem_post(lista->semaforo_mutex);
	sem_post(lista->semaforo_cant_elementos);
}

void agregar_a_lista_ordenada(t_lista_con_semaforos *lista, void *elemento, bool (*comparador)(void *, void *))
{
	sem_wait(lista->semaforo_mutex);
	list_add_sorted(lista->lista, elemento, comparador);
	sem_post(lista->semaforo_mutex);
	sem_post(lista->semaforo_cant_elementos);
}

void *sacar_de_lista(t_lista_con_semaforos *lista, unsigned int posicion)
{
	sem_wait(lista->semaforo_cant_elementos);
	sem_wait(lista->semaforo_mutex);
	void *elemento = list_remove(lista->lista, posicion);
	sem_post(lista->semaforo_mutex);
	return elemento;
}

void *sacar_de_lista_segun_condicion(t_lista_con_semaforos *lista, bool (*condicion)(void *))
{
	sem_wait(lista->semaforo_mutex);
	void *elemento = list_remove_by_condition(lista->lista, condicion);
    if (elemento) sem_trywait(lista->semaforo_cant_elementos);
	sem_post(lista->semaforo_mutex);
	return elemento;
}

bool sacar_elemento_de_lista(t_lista_con_semaforos *lista, void *elemento)
{
	sem_wait(lista->semaforo_mutex);
	bool encontrado = list_remove_element(lista->lista, elemento);
    if (encontrado) sem_trywait(lista->semaforo_cant_elementos);
	sem_post(lista->semaforo_mutex);
	return encontrado;
}

void *leer_de_lista(t_lista_con_semaforos *lista, unsigned int posicion)
{
	sem_wait(lista->semaforo_cant_elementos);
	sem_wait(lista->semaforo_mutex);
	void *elemento = list_get(lista->lista, posicion);
	sem_post(lista->semaforo_mutex);
	sem_post(lista->semaforo_cant_elementos);
	return elemento;
}

void *leer_de_lista_segun_condicion(t_lista_con_semaforos *lista, bool (*condicion)(void *))
{
	sem_wait(lista->semaforo_mutex);
	void *elemento = list_find(lista->lista, condicion);
	sem_post(lista->semaforo_mutex);
	return elemento;
}

bool lista_vacia(t_lista_con_semaforos *lista)
{
	sem_wait(lista->semaforo_mutex);
	bool vacia = list_is_empty(lista->lista);
	sem_post(lista->semaforo_mutex);
	return vacia;
}

void destruir_lista_con_semaforos(t_lista_con_semaforos *lista)
{
	list_destroy(lista->lista);
	sem_destroy(lista->semaforo_mutex);
	sem_destroy(lista->semaforo_cant_elementos);
	free(lista->semaforo_mutex);
	free(lista->semaforo_cant_elementos);
	free(lista);
}
