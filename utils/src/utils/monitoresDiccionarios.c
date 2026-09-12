#include "monitoresDiccionarios.h"

t_diccionario_con_semaforos *crear_diccionario_con_semaforos(void)
{
	t_diccionario_con_semaforos *nuevo = malloc(sizeof(t_diccionario_con_semaforos));
	nuevo->diccionario = dictionary_create();
	nuevo->semaforo_mutex = malloc(sizeof(sem_t));
	sem_init(nuevo->semaforo_mutex, 0, 1);
	return nuevo;
}

void agregar_a_diccionario(t_diccionario_con_semaforos *diccionario, char *clave, void *valor)
{
	sem_wait(diccionario->semaforo_mutex);
	dictionary_put(diccionario->diccionario, clave, valor);
	sem_post(diccionario->semaforo_mutex);
}

void *leer_de_diccionario(t_diccionario_con_semaforos *diccionario, char *clave)
{
	sem_wait(diccionario->semaforo_mutex);
	void *valor = dictionary_get(diccionario->diccionario, clave);
	sem_post(diccionario->semaforo_mutex);
	return valor;
}

void *sacar_de_diccionario(t_diccionario_con_semaforos *diccionario, char *clave)
{
	sem_wait(diccionario->semaforo_mutex);
	void *valor = dictionary_remove(diccionario->diccionario, clave);
	sem_post(diccionario->semaforo_mutex);
	return valor;
}

void destruir_diccionario(t_diccionario_con_semaforos *diccionario, void (*destructor_elemento)(void *))
{
	dictionary_destroy_and_destroy_elements(diccionario->diccionario, destructor_elemento);
	sem_destroy(diccionario->semaforo_mutex);
	free(diccionario->semaforo_mutex);
	free(diccionario);
}

char *uint32_a_string(uint32_t numero)
{
	char *buffer = malloc(12);
	snprintf(buffer, 12, "%u", numero);
	return buffer;
}
