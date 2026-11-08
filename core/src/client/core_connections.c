#include "core_connections.h"

#include <net/protocol/message.h>
#include <net/protocol/protocol.h>
#include <net/socket/client.h>

#include <stddef.h>

t_connection *core_connect_to_placa(
    char *placa_ip, 
    char *placa_port, 
    uint32_t *page_size_out) {
    if (!placa_ip || !placa_port || !page_size_out) return NULL;

    // Handshake with Placa
    t_connection *connection = client_connect(placa_ip, placa_port);
    if (!connection) return NULL;

    t_package *handshake = handshake_req_encode(MODULE_CORE);
    if (!handshake) {
        connection_destroy(connection);
        return NULL;
    }

    if (protocol_send_package(connection, handshake) == -1) {
        package_destroy(handshake);
        connection_destroy(connection);
        return NULL;
    }

    t_package *response = NULL;
    if (protocol_recv_package(connection, &response) == -1) {
        connection_destroy(connection);
        return NULL;
    }

    t_handshake_res res;
    t_module_type module;
    if (handshake_res_decode(response, &res, &module) == -1) {
        package_destroy(response);
        connection_destroy(connection);
        return NULL;
    }

    if (res != HANDSHAKE_ACCEPTED) {
        package_destroy(response);
        connection_destroy(connection);
        return NULL;
    }

    if (module != MODULE_PLACA) {
        package_destroy(response);
        connection_destroy(connection);
        return NULL;
    }

    package_destroy(response);

    // Page size request
    uint8_t flag;
    t_buffer *buffer = buffer_create(sizeof(uint8_t));
    if (!buffer) {
        connection_destroy(connection);
        return NULL;
    }

    if (buffer_add_ui8(buffer, 1) == -1) {
        buffer_destroy(buffer);
        connection_destroy(connection);
        return NULL;
    }

    t_package *page_size_request = package_create(OP_REQ_PAGE_SIZE, buffer);
    if (!page_size_request) {
        buffer_destroy(buffer);
        connection_destroy(connection);
        return NULL;
    }

    if (protocol_send_package(connection, page_size_request) == -1) {
        package_destroy(page_size_request);
        connection_destroy(connection);
        return NULL;
    }

    package_destroy(page_size_request);

    t_package *page_size_response = NULL;
    if (protocol_recv_package(connection, &page_size_response) == -1) {
        connection_destroy(connection);
        return NULL;
    }

    t_buffer *response_buffer = package_get_buffer(page_size_response);
    if (!response_buffer) {
        package_destroy(page_size_response);
        connection_destroy(connection);
        return NULL;
    }
    uint32_t page_size;
    if (buffer_read_ui32(response_buffer, &page_size) == -1) {
        package_destroy(page_size_response);
        connection_destroy(connection);
        return NULL;
    }

    *page_size_out = page_size;

    package_destroy(page_size_response);

    return connection;
}

t_connection *core_connect_to_scheduler(
    char *scheduler_ip, 
    char *scheduler_port) {
    if (!scheduler_ip || !scheduler_port) return NULL;

    // Handshake with Scheduler
    t_connection *connection = client_connect(scheduler_ip, scheduler_port);
    if (!connection) return NULL;

    t_package *handshake = handshake_req_encode(MODULE_CORE);
    if (!handshake) {
        connection_destroy(connection);
        return NULL;
    }

    if (protocol_send_package(connection, handshake) == -1) {
        package_destroy(handshake);
        connection_destroy(connection);
        return NULL;
    }

    t_package *response = NULL;
    if (protocol_recv_package(connection, &response) == -1) {
        connection_destroy(connection);
        return NULL;
    }

    t_handshake_res res;
    t_module_type module;
    if (handshake_res_decode(response, &res, &module) == -1) {
        package_destroy(response);
        connection_destroy(connection);
        return NULL;
    }

    if (res != HANDSHAKE_ACCEPTED) {
        package_destroy(response);
        connection_destroy(connection);
        return NULL;
    }

    if (module != MODULE_PLANIFICADOR) {
        package_destroy(response);
        connection_destroy(connection);
        return NULL;
    }

    package_destroy(response);

    return connection;
}
