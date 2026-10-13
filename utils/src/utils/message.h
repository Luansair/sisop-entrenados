#include <utils/protocol.h>

int handshake_req_decode(const t_package *package, t_module_type *module);
t_package* handshake_req_encode(t_module_type module);

int handshake_res_decode(const t_package *package, t_handshake_res *res);
t_package* handshake_res_encode(t_handshake_res res);

/* A checkpoint message is a length-prefixed UTF-8 string inside OP_MESSAGE. */
int message_decode(const t_package *package, char **message);
t_package* message_encode(const char *message);
