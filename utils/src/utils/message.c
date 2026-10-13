#include "message.h"
#include <netdb.h>
#include <stddef.h>
#include <stdlib.h>

int handshake_req_decode(const t_package *package, t_module_type *module) {
    if(!package) return -1;
    if(package_get_op_code(package) != OP_HANDSHAKE_REQ) return -1;

    t_buffer *buffer = package_get_buffer(package);
    if(!buffer) return -1;

    uint32_t req_res_net;
    
    if(buffer_read(buffer, (uint8_t*)&req_res_net, sizeof(req_res_net)) == -1) return -1;

    t_module_type req_module = ntohl(req_res_net);

    *module = req_module;
    return 0;
}

t_package* handshake_req_encode(t_module_type module) {
    
    uint32_t res_net = htonl((uint32_t)module);

    t_buffer *buffer = buffer_create(sizeof(res_net));

    if(!buffer) return NULL;

    if(buffer_add(buffer, (uint8_t*)&res_net, sizeof(res_net)) == -1) {
        buffer_destroy(buffer);
        return NULL;
    }

    t_package *package = package_create(OP_HANDSHAKE_REQ, buffer);

    if(!package) {
        buffer_destroy(buffer);
        return NULL;
    };

    return package;
}

int handshake_res_decode(const t_package *package, t_handshake_res *res) {
    if(!package) return -1;
    if(package_get_op_code(package) != OP_HANDSHAKE_RES) return -1;

    t_buffer *buffer = package_get_buffer(package);
    if(!buffer) return -1;

    uint32_t handshake_res_net;
    
    if(buffer_read(buffer, (uint8_t*)&handshake_res_net, sizeof(handshake_res_net)) == -1) return -1;

    t_handshake_res handshake_res = ntohl(handshake_res_net);

    *res = handshake_res;
    return 0;
}

t_package* handshake_res_encode(t_handshake_res res) {
    uint32_t res_net = htonl((uint32_t)res);

    t_buffer *buffer = buffer_create(sizeof(res_net));

    if(!buffer) return NULL;

    if(buffer_add(buffer, (uint8_t*)&res_net, sizeof(res_net)) == -1) {
        buffer_destroy(buffer);
        return NULL;
    }

    t_package *package = package_create(OP_HANDSHAKE_RES, buffer);

    if(!package) {
        buffer_destroy(buffer);
        return NULL;
    };

    return package;
}

int message_decode(const t_package *package, char **message) {
    if (!package || !message || package_get_op_code(package) != OP_MESSAGE) return -1;

    t_buffer *buffer = package_get_buffer(package);
    if (!buffer) return -1;

    char *decoded = buffer_read_string(buffer);
    if (!decoded) return -1;

    *message = decoded;
    return 0;
}

t_package* message_encode(const char *message) {
    if (!message) return NULL;

    t_buffer *buffer = buffer_create(0);
    if (!buffer) return NULL;

    if (buffer_add_string(buffer, message) == -1) {
        buffer_destroy(buffer);
        return NULL;
    }

    t_package *package = package_create(OP_MESSAGE, buffer);
    if (!package) buffer_destroy(buffer);
    return package;
}
