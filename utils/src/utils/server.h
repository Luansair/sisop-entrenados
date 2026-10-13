#include <utils/connection.h>

typedef struct t_server t_server;

t_server* server_start(const char *port);

t_connection* server_accept(t_server *server);

void server_close(t_server *server);
void server_destroy(t_server *server);
