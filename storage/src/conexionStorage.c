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