#ifndef UTILS_MESSAGE_H
#define UTILS_MESSAGE_H

/*
Common utility functions for encoding and decoding messages and handshakes between modules.
Since the Core can use an ID, this code may be useless and need to be implemented per module.
*/

#include <utils/protocol.h>

// Defines the module type or name. Useful for handshake and identification.
typedef enum t_module_type {
    MODULE_NONE,
    MODULE_CORE,
    MODULE_PLANIFICADOR,
    MODULE_PLACA,
    MODULE_STORAGE,
    module_types            // Module type limit. Always check against this.
} t_module_type;

typedef enum t_handshake_res {
    HANDSHAKE_ACCEPTED,
    HANDSHAKE_REJECTED,
    handshake_res_types      // Handshake response limit. Always check against this.
} t_handshake_res;

int handshake_req_decode(const t_package *package, t_module_type *module);
t_package* handshake_req_encode(t_module_type module);

int handshake_res_decode(const t_package *package, t_handshake_res *res, t_module_type *module);
t_package* handshake_res_encode(t_handshake_res res, t_module_type module);

/* A checkpoint message is a length-prefixed UTF-8 string inside OP_MESSAGE. */
int message_decode(const t_package *package, char **message);
t_package* message_encode(const char *message);

#endif  // UTILS_MESSAGE_H
