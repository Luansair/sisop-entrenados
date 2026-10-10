#include "planificador.h"

typedef struct {
    uint32_t jid;
    int fd_core;
} t_args_quantum;

void *planificador_corto_plazo(void *arg)
{
    while (1)
    {
        sem_wait(&sem_jobs_ready);
        sem_wait(&sem_cores_libres);

        t_pcb *pcb = seleccionar_siguiente_job();

        pthread_mutex_lock(&mutex_cola_cores_libres);
        int *fd_core = (int *)queue_pop(cola_cores_libres);
        pthread_mutex_unlock(&mutex_cola_cores_libres);

        pcb->estado = EXEC;
        pcb->tiempo_inicio_exec = time(NULL);

        pthread_mutex_lock(&mutex_exec);
        job_en_exec_actual = pcb;
        pthread_mutex_unlock(&mutex_exec);

        log_info(logger_planificador,
                 "## (%u) Pasa del estado READY al estado EXEC", pcb->jid);

        enviar_job_a_core(*fd_core, pcb);
        free(fd_core);

        if (strcmp(algoritmo_planificacion, "RR") == 0)
        {
            lanzar_timer_quantum(pcb, fd_core);
        }
    }
    return NULL;
}

t_pcb *seleccionar_siguiente_job(void)
{
    t_pcb *pcb = NULL;

    pthread_mutex_lock(&mutex_ready);
    if (!queue_is_empty(cola_ready))
    {
        pcb = queue_pop(cola_ready);
    }
    pthread_mutex_unlock(&mutex_ready);

    return pcb;
}

void lanzar_timer_quantum(t_pcb *pcb, int fd_core)
{
    t_args_quantum *args = malloc(sizeof(t_args_quantum));
    args->jid = pcb->jid;
    free(pcb);
    args->fd_core = fd_core;

    pthread_t hilo_timer;
        pthread_create(&hilo_timer, NULL, timer_quantum, args);
    pthread_detach(hilo_timer);
}

void *timer_quantum(void *arg)
{
    t_args_quantum *args = (t_args_quantum *)arg;
    uint32_t jid = args->jid;
    int fd_core = args->fd_core;
    free(args);

    usleep(rr_quantum * 1000);

    pthread_mutex_lock(&mutex_exec);
    bool sigue_en_exec = (job_en_exec_actual != NULL &&
                          job_en_exec_actual->jid == jid);
    pthread_mutex_unlock(&mutex_exec);

    if (!sigue_en_exec)
        return NULL;
    
    log_info(logger_planificador,
             "## (%u) - Desalojado por fin de quantum", jid);

    enviar_interrupcion(fd_core, jid, MOTIVO_QUANTUM);

    return NULL;
}