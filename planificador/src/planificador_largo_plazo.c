#include "planificador.h"

/**
 * Intenta admitir Jobs desde NEW a READY mientras haya grado
 * de multiprogramación disponible y Jobs esperando en NEW.
 */
void planificar_largo_plazo(void)
{
    pthread_mutex_lock(&mutex_multiprogramacion);

    while (!lista_vacia(cola_new) && jobs_en_sistema < grado_multiprogramacion)
    {
        t_pcb *pcb = sacar_de_lista(cola_new, 0);
        pcb->estado = READY;
        pcb->tiempo_llegada = time(NULL);

        agregar_a_lista(cola_ready, pcb);
        jobs_en_sistema++;

        log_info(logger_planificador,
                 "## (%u) Pasa del estado NEW al estado READY", pcb->jid);
    }

    pthread_mutex_unlock(&mutex_multiprogramacion);
}

void liberar_cupo_multiprogramacion(void)
{
    pthread_mutex_lock(&mutex_multiprogramacion);
    jobs_en_sistema--;
    pthread_mutex_unlock(&mutex_multiprogramacion);

    planificar_largo_plazo();
}

bool crear_job_inicial(const char *path_job_inicial)
{
    static uint32_t proximo_jid = 0;

    t_pcb *pcb = calloc(1, sizeof(t_pcb));
    if (pcb == NULL)
    	return false;
    pcb->jid = proximo_jid++;
    pcb->estado = NEW;
    // Se resuelve a ruta absoluta porque este path viaja al Core (ver
    // enviar_job() en utils/conexiones.c), y el Core puede estar corriendo
    // desde un directorio de trabajo distinto al del Planificador.
    char *path_absoluto = realpath(path_job_inicial, NULL);
    if (path_absoluto == NULL)
    {
        // INIT_JOB may name a script below the instruction path configured in
        // the Placa, so preserve the relative name when it is not local here.
        pcb->path_pseudocodigo = strdup(path_job_inicial);
    }
    else
    {
        pcb->path_pseudocodigo = path_absoluto;
    }
    if (pcb->path_pseudocodigo == NULL)
    {
        free(pcb);
        return false;
    }

    pthread_mutex_lock(&mutex_socket_placa);
    bool creado_en_placa = placa_crear_job(socket_placa, pcb->jid, pcb->path_pseudocodigo);
    pthread_mutex_unlock(&mutex_socket_placa);
    if (!creado_en_placa)
    {
        log_error(logger_planificador, "## No se pudo registrar el Job %u en la Placa", pcb->jid);
        free(pcb->path_pseudocodigo);
        free(pcb);
        return false;
    }

    // Contexto en cero: todos los registros arrancan en 0 (calloc ya lo hace).

    char *clave = uint32_a_string(pcb->jid);
    agregar_a_diccionario(pcbs_por_jid, clave, pcb);
    free(clave);

    agregar_a_lista(cola_new, pcb);

    log_info(logger_planificador,
             "## (%u) Se crea el Job - Estado: NEW", pcb->jid);

    planificar_largo_plazo();
    return true;
}

void destruir_pcb(void *elemento)
{
    t_pcb *pcb = (t_pcb *)elemento;
    free(pcb->path_pseudocodigo);
    free(pcb);
}

t_pcb *buscar_pcb(uint32_t jid)
{
    char *clave = uint32_a_string(jid);
    t_pcb *pcb = leer_de_diccionario(pcbs_por_jid, clave);
    free(clave);

    return pcb;
}

void finalizar_job(t_pcb *pcb)
{
    pthread_mutex_lock(&mutex_socket_placa);
    bool liberado = placa_finalizar_job(socket_placa, pcb->jid);
    pthread_mutex_unlock(&mutex_socket_placa);
    if (!liberado)
    	log_error(logger_planificador, "## No se pudo liberar el Job %u en la Placa", pcb->jid);

    pcb->estado = EXIT;
    pcb->tiempo_fin = time(NULL);

    agregar_a_lista(cola_exit, pcb);

    log_info(logger_planificador,
             "## (%u) Pasa del estado EXEC al estado EXIT", pcb->jid);

    double tiempo_total = difftime(pcb->tiempo_fin, pcb->tiempo_llegada);

    log_info(logger_planificador,
             "## (%u) finalizó su ejecución con motivo de EXIT. "
             "Estadísticas: Tiempo total: %.0f seg",
             pcb->jid, tiempo_total);

    // Libera el cupo de multiprogramación y admite el siguiente Job de NEW.
    liberar_cupo_multiprogramacion();
}
