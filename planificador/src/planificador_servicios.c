#include "planificador.h"
#include <limits.h>

t_lista_con_semaforos *cola_checkpoint;
pthread_mutex_t mutex_socket_storage;

const char *nombre_syscall_a_string(t_tipo_syscall type) {
    const char *names[] = {"INIT_JOB", "ALLOC", "FREE", "LOAD_BATCH", "LABEL", "REPORT", "SAVE_CHECKPOINT", "LOAD_CHECKPOINT", "DELETE_CHECKPOINT"};
    return type >= 0 && type <= SYSCALL_DELETE_CHECKPOINT ? names[type] : "DESCONOCIDA";
}
void destruir_solicitud_servicio(t_solicitud_servicio *s) { free(s->nombre_archivo); free(s->rangos); free(s); }
void responder_syscall(int fd, bool ok, uint32_t value) {
    t_paquete *p = crear_paquete(RESPUESTA_SYSCALL);
    cargar_int_a_paquete(p, ok); cargar_uint32_a_paquete(p, value);
    pthread_mutex_lock(&mutex_exec); enviar_paquete(p, fd); pthread_mutex_unlock(&mutex_exec);
    eliminar_paquete(p);
}
void despachar_pendiente(t_pcb *p) {
    if (!p->pending || p->estado != BLOCKED) return;
    t_solicitud_servicio *s = p->pending; p->pending = NULL;
    t_lista_con_semaforos *queue = s->type == SYSCALL_LOAD_BATCH ? cola_loader :
        s->type == SYSCALL_LABEL ? cola_labeler : s->type == SYSCALL_REPORT ? cola_logger : cola_checkpoint;
    agregar_a_lista(queue, s);
}
void manejar_solicitud_syscall(int fd) {
    uint32_t jid, arg; t_tipo_syscall type; char *name; t_rango_fisico *ranges; int count;
    recibir_solicitud_syscall_ext(fd, &jid, &type, &name, &arg, &ranges, &count);
    if (!name || count < 0 || arg > INT_MAX) { free(name); free(ranges); return; }
    pthread_mutex_lock(&mutex_exec);
    t_pcb *p = buscar_pcb(jid);
    if (!p || p->estado != EXEC || p->core_fd != fd) { free(name); free(ranges); pthread_mutex_unlock(&mutex_exec); return; }
    p->syscalls++;
    log_info(logger_planificador, "## (%u) - Solicitó syscall: %s", jid, nombre_syscall_a_string(type));
    if (type == SYSCALL_INIT_JOB) responder_syscall(fd, crear_job_inicial(name), 0);
    else if (type == SYSCALL_ALLOC || type == SYSCALL_FREE) {
        uint32_t value = 0;
        pthread_mutex_unlock(&mutex_exec);
        pthread_mutex_lock(&mutex_socket_placa);
        bool ok = type == SYSCALL_ALLOC ? placa_asignar_memoria(socket_placa, jid, arg, &value) : placa_liberar_memoria(socket_placa, jid, arg);
        pthread_mutex_unlock(&mutex_socket_placa);
        pthread_mutex_lock(&mutex_exec);
        if (ok) { if (type == SYSCALL_ALLOC) registrar_asignacion(p, value, arg); else registrar_liberacion(p, arg); }
        responder_syscall(fd, ok, value);
        if (!ok) { p->finish_reason = "ERROR_MEMORIA"; finalizar_job(p); }
    } else if (type >= SYSCALL_LOAD_BATCH && type <= SYSCALL_DELETE_CHECKPOINT && !p->pending) {
        uint64_t total = 0; for (int i = 0; i < count; i++) total += ranges[i].tamanio;
        if (count < 0 || total != arg) { free(name); free(ranges); finalizar_job(p); pthread_mutex_unlock(&mutex_exec); return; }
        t_solicitud_servicio *s = calloc(1, sizeof(*s));
        if (!s) { free(name); free(ranges); finalizar_job(p); pthread_mutex_unlock(&mutex_exec); return; }
        s->jid = jid; s->nombre_archivo = name; s->rangos = ranges; s->cant_rangos = count;
        s->type = type; s->size = arg; p->pending = s;
        /* The queue is populated only after DEVOLUCION_CONTEXTO. */
        pthread_mutex_unlock(&mutex_exec); return;
    }
    free(name); free(ranges); pthread_mutex_unlock(&mutex_exec);
}
/**
 * Wrap-up común a los 3 Servicios: deslockea las páginas del Job en la
 * Placa, lo saca de BLOCKED y lo vuelve a encolar en READY.
 */
void finalizar_servicio(t_solicitud_servicio *solicitud, const char *nombre_servicio)
{
    uint32_t jid = solicitud->jid;

    pthread_mutex_lock(&mutex_socket_placa);
    enviar_deslockeo_paginas(socket_placa, jid);
    pthread_mutex_unlock(&mutex_socket_placa);
    log_info(logger_planificador, "## (%u) - Deslockeo de páginas", jid);

    pthread_mutex_lock(&mutex_exec);
    t_pcb *pcb = buscar_pcb(jid);
    if (pcb != NULL)
    {
        sacar_elemento_de_lista(cola_blocked, pcb);
        poner_ready(pcb);

        log_info(logger_planificador,
                 "## (%u) Pasa del estado BLOCKED al estado READY", jid);
    }

    log_info(logger_planificador, "## (%u) finalizó %s y pasa a READY", jid, nombre_servicio);

    pthread_mutex_unlock(&mutex_exec);
    destruir_solicitud_servicio(solicitud);
}

void fallar_servicio(t_solicitud_servicio *solicitud, const char *mensaje)
{
    uint32_t jid = solicitud->jid;
    log_error(logger_planificador, "## (%u) Servicio fallido: %s", jid, mensaje);
    pthread_mutex_lock(&mutex_exec);
    t_pcb *pcb = buscar_pcb(jid);
    if (pcb != NULL)
    {
        sacar_elemento_de_lista(cola_blocked, pcb);
        pcb->finish_reason = mensaje;
        finalizar_job(pcb);
    }
    pthread_mutex_unlock(&mutex_exec);
    destruir_solicitud_servicio(solicitud);
}

void *hilo_loader(void *arg)
{
    while (1)
    {
        t_solicitud_servicio *solicitud = sacar_de_lista(cola_loader, 0);

        log_info(logger_planificador, "## (%u) inicia Loader", solicitud->jid);

        char path_archivo[512];
        snprintf(path_archivo, sizeof(path_archivo), "%s%s%s", path_datos, *path_datos && path_datos[strlen(path_datos)-1] == '/' ? "" : "/", solicitud->nombre_archivo);

        usleep(retardo_loader * 1000);

        FILE *archivo = fopen(path_archivo, "rb");
        if (archivo == NULL)
        {
            log_error(logger_planificador,
                      "## (%u) Loader: no se pudo abrir el archivo de datos <%s>",
                      solicitud->jid, path_archivo);
            fallar_servicio(solicitud, "Loader no pudo abrir el archivo de datos");
            continue;
        }

        bool ok = true;
        for (int i = 0; i < solicitud->cant_rangos; i++)
        {
            t_rango_fisico rango = solicitud->rangos[i];

            void *buffer = calloc(1, rango.tamanio == 0 ? 1 : rango.tamanio);
            if (buffer == NULL)
            {
                ok = false;
                break;
            }
            size_t leidos = fread(buffer, 1, rango.tamanio, archivo);
            if (leidos != rango.tamanio)
                log_warning(logger_planificador,
                            "## (%u) Loader: se esperaban %u bytes y se leyeron %zu de <%s>",
                            solicitud->jid, rango.tamanio, leidos, path_archivo);

            pthread_mutex_lock(&mutex_socket_placa);
            bool escrito = placa_escribir_datos(socket_placa, solicitud->jid,
                                                rango.direccion_fisica, rango.tamanio, buffer);
            log_info(logger_planificador, "## (%u) - Escritura - Dirección Física: %u - Tamaño: %u", solicitud->jid, rango.direccion_fisica, rango.tamanio);
            pthread_mutex_unlock(&mutex_socket_placa);

            free(buffer);
            if (!escrito)
            {
                ok = false;
                break;
            }
        }

        fclose(archivo);

        if (ok) finalizar_servicio(solicitud, "Loader");
        else fallar_servicio(solicitud, "Loader no pudo escribir la memoria");
    }
    return NULL;
}

void *hilo_labeler(void *arg)
{
    while (1)
    {
        t_solicitud_servicio *solicitud = sacar_de_lista(cola_labeler, 0);

        log_info(logger_planificador, "## (%u) inicia Labeler", solicitud->jid);

        uint32_t tamanio_total = 0;
        for (int i = 0; i < solicitud->cant_rangos; i++)
            tamanio_total += solicitud->rangos[i].tamanio;

        log_info(logger_planificador,
                 "## (%u) - Ingrese %u caracteres:", solicitud->jid, tamanio_total);

        char *entrada = calloc(1, tamanio_total == 0 ? 1 : tamanio_total);
        if (entrada == NULL)
        {
            fallar_servicio(solicitud, "Labeler no pudo reservar el buffer de entrada");
            continue;
        }
        for (uint32_t i = 0; i < tamanio_total; i++)
        {
            int c = getchar();
            entrada[i] = (c == EOF) ? '\0' : (char)c;
        }

        uint32_t offset = 0;
        bool ok = true;
        for (int i = 0; i < solicitud->cant_rangos; i++)
        {
            t_rango_fisico rango = solicitud->rangos[i];
            pthread_mutex_lock(&mutex_socket_placa);
            bool escrito = placa_escribir_datos(socket_placa, solicitud->jid,
                                                rango.direccion_fisica, rango.tamanio, entrada + offset);
            log_info(logger_planificador, "## (%u) - Escritura - Dirección Física: %u - Tamaño: %u", solicitud->jid, rango.direccion_fisica, rango.tamanio);
            pthread_mutex_unlock(&mutex_socket_placa);
            offset += rango.tamanio;
            if (!escrito)
            {
                ok = false;
                break;
            }
        }

        free(entrada);

        if (ok) finalizar_servicio(solicitud, "Labeler");
        else fallar_servicio(solicitud, "Labeler no pudo escribir la memoria");
    }
    return NULL;
}

void *hilo_logger(void *arg)
{
    while (1)
    {
        t_solicitud_servicio *solicitud = sacar_de_lista(cola_logger, 0);

        log_info(logger_planificador, "## (%u) inicia Logger", solicitud->jid);

        uint32_t tamanio_total = 0;
        for (int i = 0; i < solicitud->cant_rangos; i++)
            tamanio_total += solicitud->rangos[i].tamanio;

        uint8_t *contenido = malloc(tamanio_total == 0 ? 1 : tamanio_total);
        if (contenido == NULL)
        {
            fallar_servicio(solicitud, "Logger no pudo reservar el buffer de lectura");
            continue;
        }
        uint32_t offset = 0;
        bool ok = true;

        for (int i = 0; i < solicitud->cant_rangos; i++)
        {
            t_rango_fisico rango = solicitud->rangos[i];

            pthread_mutex_lock(&mutex_socket_placa);
            void *parcial = NULL;
            int size_parcial = 0;
            bool leido = placa_leer_datos(socket_placa, solicitud->jid,
                                          rango.direccion_fisica, rango.tamanio,
                                          &parcial, &size_parcial);
            log_info(logger_planificador, "## (%u) - Lectura - Dirección Física: %u - Tamaño: %u", solicitud->jid, rango.direccion_fisica, rango.tamanio);
            pthread_mutex_unlock(&mutex_socket_placa);

            if (!leido || size_parcial != (int)rango.tamanio)
            {
                free(parcial);
                ok = false;
                break;
            }
            memcpy(contenido + offset, parcial, size_parcial);
            offset += size_parcial;
            free(parcial);
        }

        if (!ok)
        {
            free(contenido);
            fallar_servicio(solicitud, "Logger no pudo leer la memoria");
            continue;
        }

        char *hexadecimal = malloc((size_t)tamanio_total * 2 + 1);
        if (hexadecimal == NULL)
        {
            free(contenido);
            fallar_servicio(solicitud, "Logger no pudo reservar el buffer hexadecimal");
            continue;
        }
        for (uint32_t i = 0; i < tamanio_total; i++)
            sprintf(hexadecimal + i * 2, "%02X", contenido[i]);
        hexadecimal[tamanio_total * 2] = '\0';

        pthread_mutex_lock(&mutex_archivo_reportes);
        fprintf(archivo_reportes, "## (%u) - %s\n", solicitud->jid, hexadecimal);
        fflush(archivo_reportes);
        pthread_mutex_unlock(&mutex_archivo_reportes);

        free(contenido);
        free(hexadecimal);

        finalizar_servicio(solicitud, "Logger");
    }
    return NULL;
}
