#include "planificador.h"

const char *nombre_syscall_a_string(t_tipo_syscall tipo)
{
    switch (tipo)
    {
    case SYSCALL_INIT_JOB: return "INIT_JOB";
    case SYSCALL_ALLOC:    return "ALLOC";
    case SYSCALL_FREE:     return "FREE";
    case SYSCALL_LOAD_BATCH: return "LOAD_BATCH";
    case SYSCALL_LABEL:      return "LABEL";
    case SYSCALL_REPORT:     return "REPORT";
    }
    return "DESCONOCIDA";
}

void destruir_solicitud_servicio(t_solicitud_servicio *solicitud)
{
    free(solicitud->nombre_archivo);
    free(solicitud->rangos);
    free(solicitud);
}

void manejar_solicitud_syscall(int fd_core)
{
    uint32_t jid;
    uint32_t argumento;
    t_tipo_syscall tipo;
    char *nombre_archivo;
    t_rango_fisico *rangos;
    int cant_rangos;

    recibir_solicitud_syscall_ext(fd_core, &jid, &tipo, &nombre_archivo, &argumento, &rangos, &cant_rangos);

    log_info(logger_planificador, "## (%u) - Solicitó syscall: %s", jid, nombre_syscall_a_string(tipo));

    if (tipo == SYSCALL_INIT_JOB)
    {
        bool ok = crear_job_inicial(nombre_archivo);
        t_paquete *respuesta = crear_paquete(RESPUESTA_SYSCALL);
        cargar_int_a_paquete(respuesta, ok ? 1 : 0);
        cargar_uint32_a_paquete(respuesta, 0);
        enviar_paquete(respuesta, fd_core);
        eliminar_paquete(respuesta);
        free(nombre_archivo);
        free(rangos);
        return;
    }

    if (tipo == SYSCALL_ALLOC || tipo == SYSCALL_FREE)
    {
        bool ok;
        uint32_t valor = 0;
        pthread_mutex_lock(&mutex_socket_placa);
        if (tipo == SYSCALL_ALLOC)
            ok = placa_asignar_memoria(socket_placa, jid, argumento, &valor);
        else
            ok = placa_liberar_memoria(socket_placa, jid, argumento);
        pthread_mutex_unlock(&mutex_socket_placa);

        t_paquete *respuesta = crear_paquete(RESPUESTA_SYSCALL);
        cargar_int_a_paquete(respuesta, ok ? 1 : 0);
        cargar_uint32_a_paquete(respuesta, valor);
        enviar_paquete(respuesta, fd_core);
        eliminar_paquete(respuesta);
        if (!ok)
            log_error(logger_planificador, "## (%u) No se pudo ejecutar %s", jid, nombre_syscall_a_string(tipo));
        free(nombre_archivo);
        free(rangos);
        return;
    }

    if (tipo != SYSCALL_LOAD_BATCH && tipo != SYSCALL_LABEL && tipo != SYSCALL_REPORT)
    {
        free(nombre_archivo);
        free(rangos);
        return;
    }

    t_solicitud_servicio *solicitud = malloc(sizeof(t_solicitud_servicio));
    if (solicitud == NULL)
    {
        free(nombre_archivo);
        free(rangos);
        log_error(logger_planificador, "## No se pudo reservar la solicitud de syscall");
        return;
    }
    solicitud->jid = jid;
    solicitud->nombre_archivo = nombre_archivo;
    solicitud->rangos = rangos;
    solicitud->cant_rangos = cant_rangos;

    switch (tipo)
    {
    case SYSCALL_LOAD_BATCH:
        agregar_a_lista(cola_loader, solicitud);
        break;
    case SYSCALL_LABEL:
        agregar_a_lista(cola_labeler, solicitud);
        break;
    case SYSCALL_REPORT:
        agregar_a_lista(cola_logger, solicitud);
        break;
    }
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

    t_pcb *pcb = buscar_pcb(jid);
    if (pcb != NULL)
    {
        sacar_elemento_de_lista(cola_blocked, pcb);
        pcb->estado = READY;
        agregar_a_lista(cola_ready, pcb);

        log_info(logger_planificador,
                 "## (%u) Pasa del estado BLOCKED al estado READY", jid);
    }

    log_info(logger_planificador, "## (%u) finalizó %s y pasa a READY", jid, nombre_servicio);

    destruir_solicitud_servicio(solicitud);
}

static void fallar_servicio(t_solicitud_servicio *solicitud, const char *mensaje)
{
    uint32_t jid = solicitud->jid;
    log_error(logger_planificador, "## (%u) Servicio fallido: %s", jid, mensaje);
    t_pcb *pcb = buscar_pcb(jid);
    if (pcb != NULL)
    {
        sacar_elemento_de_lista(cola_blocked, pcb);
        finalizar_job(pcb);
    }
    destruir_solicitud_servicio(solicitud);
}

void *hilo_loader(void *arg)
{
    while (1)
    {
        t_solicitud_servicio *solicitud = sacar_de_lista(cola_loader, 0);

        log_info(logger_planificador, "## (%u) inicia Loader", solicitud->jid);

        char path_archivo[512];
        snprintf(path_archivo, sizeof(path_archivo), "%s%s", path_datos, solicitud->nombre_archivo);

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
