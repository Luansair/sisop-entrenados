#ifndef ENTRENADOS_CORE_CLIENT_H
#define ENTRENADOS_CORE_CLIENT_H

#include <utils/connection.h>
#include "registros.h"
#include "instruccion.h"

// Handles the communication between the core and the scheduler or placa (memory).
typedef struct t_core_client t_core_client;

// Reason of interruption.
typedef enum t_motivo {
    REASON_START,
    REASON_YIELD,
    REASON_EXIT
} t_motivo;

t_core_client *core_client_create(t_connection *conn_sched, t_connection *conn_placa);
void core_client_destroy(t_core_client *client);

// ========= Scheduler Communication Protocol =========

int core_client_request_job(
    t_core_client *client, 
    int *jid_out, 
    t_valores_reg *ctx_out
);

int core_client_notify_interrupt(
    t_core_client *client, 
    int jid, 
    t_valores_reg ctx, 
    t_motivo motivo
);

int core_client_send_syscall(
    t_core_client *c, 
    int jid, 
    t_instruccion *inst
);

// For next checkpoint. Alloc doesnt block but we need the response.
int core_client_wait_syscall_ack(t_core_client *client);

// ========= Placa Communication Protocol =========

int core_client_request_instruction(
    t_core_client *client, 
    int jid,
    uint32_t pc, 
    char **inst_out
);

#endif // ENTRENADOS_CORE_CLIENT_H