#include "planificador.h"
#include <unistd.h>

t_core_slot *cores;
static uint64_t next_generation;
static double comparison_ms;
typedef struct { t_core_slot *slot; uint64_t generation; } t_timer;

double ahora_ms(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}
void poner_ready(t_pcb *p) {
    p->estado = READY; p->ready_since = ahora_ms(); p->core_fd = -1;
    agregar_a_lista(cola_ready, p);
}
void iniciar_core(int fd) {
    t_core_slot *c = calloc(1, sizeof(*c));
    c->fd = fd; c->connected = true;
    pthread_mutex_lock(&mutex_exec); c->next = cores; cores = c;
    pthread_mutex_unlock(&mutex_exec);
}
void registrar_core_libre(int fd, const char *id) {
    (void)id;
    pthread_mutex_lock(&mutex_exec);
    for (t_core_slot *c = cores; c; c = c->next) if (c->fd == fd && c->connected) {
        if (!c->queued && !c->pcb) { c->queued = true; agregar_a_lista(cola_cores_libres, c); }
        break;
    }
    pthread_mutex_unlock(&mutex_exec);
}
void desconectar_core(int fd) {
    pthread_mutex_lock(&mutex_exec);
    for (t_core_slot *c = cores; c; c = c->next) if (c->fd == fd && c->connected) {
        c->connected = false; c->generation = ++next_generation;
        if (c->pcb) {
            t_pcb *p = c->pcb; c->pcb = NULL;
            p->burst_ms += ahora_ms() - p->exec_since;
            if (p->pending) { destruir_solicitud_servicio(p->pending); p->pending = NULL; }
            pthread_mutex_lock(&mutex_socket_placa); enviar_deslockeo_paginas(socket_placa, p->jid);
            pthread_mutex_unlock(&mutex_socket_placa);
            log_info(logger_planificador, "## (%u) - Deslockeo de páginas", p->jid);
            poner_ready(p);
            log_info(logger_planificador, "## (%u) Pasa del estado EXEC al estado READY", p->jid);
        }
        break;
    }
    pthread_mutex_unlock(&mutex_exec);
}
static bool mayor_prioridad(void *a, void *b) {
    t_pcb *pa = a, *pb = b; double now = comparison_ms;
    double ra = 1.0 + (now - pa->ready_since) / pa->estimate;
    double rb = 1.0 + (now - pb->ready_since) / pb->estimate;
    return ra > rb || (ra == rb && pa->jid < pb->jid);
}
void *planificador_corto_plazo(void *arg) {
    (void)arg;
    while (1) {
        t_core_slot *c = sacar_de_lista(cola_cores_libres, 0);
        sem_wait(cola_ready->semaforo_cant_elementos);
        pthread_mutex_lock(&mutex_exec);
        if (!c->connected) {
            sem_post(cola_ready->semaforo_cant_elementos);
            pthread_mutex_unlock(&mutex_exec); continue;
        }
        sem_wait(cola_ready->semaforo_mutex);
        comparison_ms = ahora_ms();
        if (strcmp(algoritmo_planificacion, "HRRN") == 0) list_sort(cola_ready->lista, mayor_prioridad);
        t_pcb *p = list_remove(cola_ready->lista, 0);
        sem_post(cola_ready->semaforo_mutex);
        double now = ahora_ms();
        if (strcmp(algoritmo_planificacion, "HRRN") == 0)
            log_info(logger_planificador, "## (%u) - Prioridad HRRN calculada: %.3f - Estimación próxima ráfaga: %.3f",
                p->jid, 1.0 + (now - p->ready_since) / p->estimate, p->estimate);
        p->wait_ready_ms += now - p->ready_since;
        p->estado = EXEC; p->exec_since = now; p->core_fd = c->fd; p->dispatches++;
        c->queued = false; c->pcb = p; c->generation = ++next_generation;
        log_info(logger_planificador, "## (%u) Pasa del estado READY al estado EXEC", p->jid);
        enviar_job_a_core(c->fd, p);
        if (strcmp(algoritmo_planificacion, "RR") == 0) lanzar_timer_quantum(p->jid, c->fd);
        pthread_mutex_unlock(&mutex_exec);
    }
    return NULL;
}
void lanzar_timer_quantum(uint32_t jid, int fd) {
    (void)jid;
    for (t_core_slot *c = cores; c; c = c->next) if (c->fd == fd && c->connected) {
        t_timer *t = malloc(sizeof(*t)); if (!t) return;
        *t = (t_timer){c, c->generation};
        pthread_t thread;
        if (pthread_create(&thread, NULL, timer_quantum, t) != 0) free(t); else pthread_detach(thread);
        break;
    }
}
void *timer_quantum(void *arg) {
    t_timer t = *(t_timer *)arg; free(arg);
    usleep((useconds_t)rr_quantum * 1000);
    pthread_mutex_lock(&mutex_exec);
    if (t.slot->connected && t.slot->pcb && t.slot->generation == t.generation) {
        log_info(logger_planificador, "## (%u) - Desalojado por fin de quantum", t.slot->pcb->jid);
        enviar_interrupcion(t.slot->fd, t.slot->pcb->jid, MOTIVO_QUANTUM);
    }
    pthread_mutex_unlock(&mutex_exec); return NULL;
}
