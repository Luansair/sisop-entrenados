#include "planificador.h"


/**
 * Intenta admitir Jobs desde NEW a READY mientras haya grado
 * de multiprogramación disponible y Jobs esperando en NEW.
 */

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
    if (pcb == NULL)
    {
        log_error(logger_planificador,
                  "## Error: no se pudo reservar memoria para el PCB");
        return;
    }
    pcb->jid = proximo_jid++;
    pcb->estado = NEW;

        // Contexto: todos los registros en 0 (calloc ya lo hace)
    // Si querés setear PC=0 explícitamente:
    pcb->contexto.pc = 0;

    char clave[16];
    snprintf(clave, sizeof(clave), "%u", pcb->jid);

    pthread_mutex_lock(&mutex_pcbs_por_jid);
    dictionary_put(pcbs_por_jid, clave, pcb);
    pthread_mutex_unlock(&mutex_pcbs_por_jid);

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
    char clave[16];
    snprintf(clave, sizeof(clave), "%u", jid);

    pthread_mutex_lock(&mutex_pcbs_por_jid);
    t_pcb *pcb = dictionary_get(pcbs_por_jid, clave);
    pthread_mutex_unlock(&mutex_pcbs_por_jid);

    return pcb;

    void finalizar_job(t_pcb *pcb)
{
    if (pcb == NULL) return;

    pcb->estado = EXIT;
    pcb->tiempo_fin = time(NULL);

    pthread_mutex_lock(&mutex_exit);
    queue_push(cola_exit, pcb);
    pthread_mutex_unlock(&mutex_exit);

    log_info(logger_planificador,
             "## (%u) Pasa del estado EXEC al estado EXIT", pcb->jid);

    // --- Estadísticas (Check 2: básicas; Check 3: completas) ---
    double tiempo_total = difftime(pcb->tiempo_fin, pcb->tiempo_llegada);

    log_info(logger_planificador,
             "## (%u) finalizó su ejecución con motivo de EXIT. "
             "Estadísticas: Tiempo total: %.0f seg",
             pcb->jid, tiempo_total);

    // Liberar cupo para admitir otro Job de NEW
    liberar_cupo_multiprogramacion();
}
    // Repetir para EXEC, BLOCKED, EXIT según necesidad
    // Para el Check 2 alcanza con buscar en READY y EXEC.
}