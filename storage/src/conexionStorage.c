#include "storage.h"

void *atender_clientes(void *arg)
{
    while (1)
    {
        int *fd_conexion = malloc(sizeof(int));
        *fd_conexion = esperar_cliente(socket_escucha_storage);

        if (*fd_conexion == -1)
        {
            free(fd_conexion);
            continue;
        }

        log_info(logger_storage, "## Cliente conectado - FD del socket: <%d>", *fd_conexion);

        pthread_t hilo_cliente;
        pthread_create(&hilo_cliente, NULL, atender_cliente, fd_conexion);
        pthread_detach(hilo_cliente);
    }
    return NULL;
}

void *atender_cliente(void *arg)
{
    int fd_conexion = *(int *)arg;
    free(arg);

    char *identificador_cliente = NULL;

    while (1)
    {
        int cod_op = recibir_operacion(fd_conexion);

        switch (cod_op)
        {
        case HANDSHAKE:
            free(identificador_cliente);
            identificador_cliente = recibir_handshake(logger_storage, fd_conexion);
            break;

        case MENSAJE_PRUEBA:
            recibir_mensaje_de_prueba(logger_storage, fd_conexion);
            break;

        case GUARDAR_CHECKPOINT:
        case CARGAR_CHECKPOINT:
        case ELIMINAR_CHECKPOINT: {
            t_buffer *b = recibir_paquete(fd_conexion);
            char *name = recibir_string_de_buffer(b);
            if (!name) { limpiar_buffer(b); liberar_conexion(fd_conexion); free(identificador_cliente); return NULL; }
            uint8_t *data = NULL; uint32_t size = 0; bool ok;
            if (cod_op == GUARDAR_CHECKPOINT) {
                int bytes; data = recibir_bytes_de_buffer(b, &bytes);
                ok = bytes >= 0 && fs_guardar(name, data, (uint32_t)bytes);
            } else if (cod_op == CARGAR_CHECKPOINT) ok = fs_cargar(name, &data, &size);
            else ok = fs_eliminar(name);
            t_paquete *response = crear_paquete(RESPUESTA_CHECKPOINT);
            cargar_int_a_paquete(response, ok);
            cargar_bytes_a_paquete(response, data, ok && cod_op == CARGAR_CHECKPOINT ? (int)size : 0);
            enviar_paquete(response, fd_conexion); eliminar_paquete(response);
            free(data); free(name); limpiar_buffer(b); break;
        }
        case -1:
            log_info(logger_storage, "## Se desconectó <%s> - FD: <%d>",
                     identificador_cliente ? identificador_cliente : "desconocido", fd_conexion);
            free(identificador_cliente);
            liberar_conexion(fd_conexion);
            pthread_exit(NULL);

        default:
            log_warning(logger_storage, "## Operación desconocida <%d> recibida", cod_op);
            break;
        }
    }
}
