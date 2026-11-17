#include "planificador.h"

typedef struct t_alloc_record { uint32_t address, size; struct t_alloc_record *next; } t_alloc_record;
void registrar_asignacion(t_pcb *p, uint32_t address, uint32_t size) {
    t_alloc_record *r = malloc(sizeof(*r)); if (!r) return;
    *r = (t_alloc_record){address, size, p->allocations}; p->allocations = r;
    p->memory_current += size;
    if (p->memory_current > p->memory_peak) p->memory_peak = p->memory_current;
}
void registrar_liberacion(t_pcb *p, uint32_t address) {
    t_alloc_record **r = &p->allocations;
    while (*r && (*r)->address != address) r = &(*r)->next;
    if (*r) { t_alloc_record *old = *r; *r = old->next; p->memory_current -= old->size; free(old); }
}
void planificar_largo_plazo(void) {
    pthread_mutex_lock(&mutex_exec);
    while (!lista_vacia(cola_new) && jobs_en_sistema < grado_multiprogramacion) {
        t_pcb *p = sacar_de_lista(cola_new, 0);
        p->wait_new_ms = ahora_ms() - p->created_ms;
        jobs_en_sistema++; poner_ready(p);
        log_info(logger_planificador, "## (%u) Pasa del estado NEW al estado READY", p->jid);
    }
    pthread_mutex_unlock(&mutex_exec);
}
void liberar_cupo_multiprogramacion(void) {
    pthread_mutex_lock(&mutex_exec); jobs_en_sistema--; planificar_largo_plazo(); pthread_mutex_unlock(&mutex_exec);
}
bool crear_job_inicial(const char *path) {
    static uint32_t next_jid;
    pthread_mutex_lock(&mutex_exec);
    t_pcb *p = calloc(1, sizeof(*p));
    if (!p) { pthread_mutex_unlock(&mutex_exec); return false; }
    p->jid = next_jid++; p->estado = NEW; p->created_ms = ahora_ms();
    p->estimate = estimacion_inicial > 0 ? estimacion_inicial : 1; p->core_fd = -1;
    p->path_pseudocodigo = strdup(path);
    pthread_mutex_lock(&mutex_socket_placa);
    bool ok = p->path_pseudocodigo && placa_crear_job(socket_placa, p->jid, path);
    pthread_mutex_unlock(&mutex_socket_placa);
    if (!ok) { destruir_pcb(p); pthread_mutex_unlock(&mutex_exec); return false; }
    char *key = uint32_a_string(p->jid); agregar_a_diccionario(pcbs_por_jid, key, p); free(key);
    agregar_a_lista(cola_new, p);
    log_info(logger_planificador, "## (%u) Se crea el Job - Estado: NEW", p->jid);
    planificar_largo_plazo(); pthread_mutex_unlock(&mutex_exec); return true;
}
void destruir_pcb(void *element) {
    t_pcb *p = element;
    while (p->allocations) { t_alloc_record *r = p->allocations; p->allocations = r->next; free(r); }
    if (p->pending) destruir_solicitud_servicio(p->pending);
    free(p->path_pseudocodigo); free(p);
}
t_pcb *buscar_pcb(uint32_t jid) {
    char *key = uint32_a_string(jid); t_pcb *p = leer_de_diccionario(pcbs_por_jid, key); free(key); return p;
}
void finalizar_job(t_pcb *p) {
    pthread_mutex_lock(&mutex_exec);
    for (t_core_slot *c = cores; c; c = c->next) if (c->pcb == p) { c->pcb = NULL; c->generation++; }
    t_estado_job previous = p->estado; p->estado = EXIT;
    pthread_mutex_lock(&mutex_socket_placa); placa_finalizar_job(socket_placa, p->jid); pthread_mutex_unlock(&mutex_socket_placa);
    log_info(logger_planificador, "## (%u) Pasa del estado %s al estado EXIT", p->jid, previous == BLOCKED ? "BLOCKED" : "EXEC");
    log_info(logger_planificador, "## (%u) finalizó su ejecución con motivo de %s. Estadísticas: Total(ms): %.3f - READY(ms): %.3f - NEW(ms): %.3f - Memoria máxima: %u - Syscalls: %llu - Page faults: %llu - READY=>EXEC: %llu",
        p->jid, p->finish_reason ? p->finish_reason : "EXIT", ahora_ms() - p->created_ms, p->wait_ready_ms, p->wait_new_ms, p->memory_peak,
        (unsigned long long)p->syscalls, (unsigned long long)p->faults, (unsigned long long)p->dispatches);
    char *key = uint32_a_string(p->jid); sacar_de_diccionario(pcbs_por_jid, key); free(key);
    destruir_pcb(p); liberar_cupo_multiprogramacion(); pthread_mutex_unlock(&mutex_exec);
}
