#include "planificador.h"

typedef struct {
    uint32_t jid;
    int fd_core;
} t_args_quantum;

void *planificador_corto_plazo(void *arg)
{
    while (1)
    {
        // Ambas llamadas bloquean hasta que haya un Job READY y un Core
        // libre respectivamente (ver monitoresListas.h).
        t_pcb *pcb = sacar_de_lista(cola_ready, 0);
        int *fd_core_ptr = (int *)sacar_de_lista(cola_cores_libres, 0);
        int fd_core = *fd_core_ptr;
        free(fd_core_ptr);

        pcb->estado = EXEC;
        pcb->tiempo_inicio_exec = time(NULL);

        pthread_mutex_lock(&mutex_exec);
        job_en_exec_actual = pcb;
        pthread_mutex_unlock(&mutex_exec);

        log_info(logger_planificador,
                 "## (%u) Pasa del estado READY al estado EXEC", pcb->jid);

        enviar_job_a_core(fd_core, pcb);

        if (strcmp(algoritmo_planificacion, "RR") == 0)
        {
            lanzar_timer_quantum(pcb->jid, fd_core);
        }
        else if (strcmp(algoritmo_planificacion, "HRRN") == 0)
        {
            // TODO (próximo checkpoint): calcular prioridad HRRN real.
            // Por ahora se comporta como FIFO para no bloquear este check.
            log_warning(logger_planificador,
                        "## HRRN todavía no está implementado - comportándose como FIFO");
        }
    }
    return NULL;
}

void lanzar_timer_quantum(uint32_t jid, int fd_core)
{
    t_args_quantum *args = malloc(sizeof(t_args_quantum));
    args->jid = jid;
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
