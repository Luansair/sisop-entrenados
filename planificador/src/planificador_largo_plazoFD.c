#include "planificador.h"

void planificar_largo_plazo(void)
{
    pthread_mutex_lock(&mutex_new);
    pthread_mutex_lock(&mutex_ready);

    while (!queue_is_empty(cola_new) &&
           jobs_en_sistema < grado_multiprogramacion)
    {
        t_pcb *pcb = queue_pop(cola_new);
        pcb->estado = READY;
        pcb->tiempo_llegada = time(NULL);

        queue_push(cola_ready, pcb);
        jobs_en_sistema++;

        log_info(logger_planificador,
                 "## (%u) Pasa del estado NEW al estado READY", pcb->jid);

        sem_post(&sem_jobs_ready);
        }

    pthread_mutex_unlock(&mutex_ready);
    pthread_mutex_unlock(&mutex_new);
}

void liberar_cupo_multiprogramacion(void)
{
    pthread_mutex_lock(&mutex_ready);
    jobs_en_sistema--;
    pthread_mutex_unlock(&mutex_ready);

    planificar_largo_plazo();
}

void crear_job_inicial(const char *path_job_inicial)
{
    static uint32_t proximo_jid = 0;

    t_pcb *pcb = calloc(1, sizeof(t_pcb));
    pcb->jid = proximo_jid++;
    pcb->estado = NEW;

        // Contexto: todos los registros en 0 (calloc ya lo hace)
    // Si querés setear PC=0 explícitamente:
    pcb->contexto.pc = 0;

    pthread_mutex_lock(&mutex_new);
    queue_push(cola_new, pcb);
    pthread_mutex_unlock(&mutex_new);

    log_info(logger_planificador,
             "## (%u) Se crea el Job - Estado: NEW", pcb->jid);

    // Avisar a la Placa que cree el Job con su archivo de pseudocódigo
    // (esto requiere protocolo con Placa; para el Check 2 podés stubearlo)
    // enviar_creacion_job_a_placa(pcb->jid, path_job_inicial);

    planificar_largo_plazo();
}

t_pcb *buscar_pcb(uint32_t jid)
{
    t_pcb *encontrado = NULL;

    pthread_mutex_lock(&mutex_ready);
    
    // Buscar en READY
    // (recorrer la cola sin desencolar)
    // ... implementación con queue_iterator o similar ...
    pthread_mutex_unlock(&mutex_ready);

    // Repetir para EXEC, BLOCKED, EXIT según necesidad
    // Para el Check 2 alcanza con buscar en READY y EXEC.

    return encontrado;
}