#ifndef UTILS_PROTOCOL_H
#define UTILS_PROTOCOL_H

#include <utils/connection.h>
#include <utils/package.h>

// Module
typedef enum {
    MODULE_NONE,
    MODULE_CORE,
    MODULE_PLANIFICADOR,
    MODULE_PLACA,
    MODULE_STORAGE,
    module_types
} t_module_type;

typedef enum {
    HANDSHAKE_ACCEPTED,
    HANDSHAKE_REJECTED
} t_handshake_res;

typedef enum {
    STATUS_OK,
    STATUS_ERROR,
    STATUS_INVALID_REQUEST,
    STATUS_NOT_FOUND
} t_status_code;

typedef enum {
    MSG_REQUEST,
    MSG_RESPONSE
} t_msg_type;

int protocol_send_package(t_connection *connection, t_package *package);
int protocol_recv_package(t_connection *connection, t_package **package);

#endif  // UTILS_PROTOCOL_H