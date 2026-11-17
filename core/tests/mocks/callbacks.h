#include <utils/shared.h>

/// @brief One request received through the real shared protocol: the
/// op_code already consumed by recibir_operacion(), plus the remaining
/// payload buffer (NULL if that op_code carries no payload, e.g. SOLICITUD_JOB).
typedef struct {
    op_code codigo;
    t_buffer *buffer;
} t_mock_request;

/// @brief Callback that answers a request over the real shared protocol.
/// It is responsible for sending its own response on "fd" (e.g. using
/// enviar_job()/enviar_paquete() from utils/conexiones.h or utils/shared.h),
/// mirroring what the real Planificador/Placa would do. Should be
/// implemented in the test.
typedef void (*t_res_fn)(t_mock_request *req, int fd, void *ctx);
