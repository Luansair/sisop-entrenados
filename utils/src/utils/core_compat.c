#include "core_compat.h"
#include "conexiones.h"
_Static_assert(CANT_REGISTROS_CONTEXTO == 14, "Core context layout changed");
_Static_assert(SYSCALL_INIT_JOB == 0 && SYSCALL_ALLOC == 1 && SYSCALL_FREE == 2 &&
    SYSCALL_LOAD_BATCH == 3 && SYSCALL_LABEL == 4 && SYSCALL_REPORT == 5 &&
    SYSCALL_SAVE_CHECKPOINT == 6 && SYSCALL_LOAD_CHECKPOINT == 7 && SYSCALL_DELETE_CHECKPOINT == 8,
    "Update the Core compatibility syscall mapping");
static _Thread_local bool deferred_interrupt;
static _Thread_local uint32_t deferred_jid;

bool lc_handshake(int fd) {
    enviar_handshake(fd, "CORE");
    t_paquete *p = crear_paquete(MENSAJE_PRUEBA);
    cargar_string_a_paquete(p, "CORE"); cargar_uint32_a_paquete(p, 1);
    enviar_paquete(p, fd); eliminar_paquete(p);
    return recibir_operacion(fd) == OK;
}
bool lc_job(int fd, uint32_t *jid, uint32_t regs[14]) {
    deferred_interrupt = false;
    enviar_solicitud_job(fd);
    t_contexto_ejecucion ctx; char *path = NULL;
    bool ok = recibir_job(fd, jid, &ctx, &path);
    if (ok) memcpy(regs, ctx.registros, sizeof(ctx.registros));
    free(path); return ok;
}
bool lc_notify(int fd, uint32_t jid, int reason, const uint32_t regs[14], uint32_t page) {
    t_contexto_ejecucion ctx; memcpy(ctx.registros, regs, sizeof(ctx.registros));
    /* Core reasons: EXIT, PAGE_FAULT, BLOCKING, QUANTUM, ERROR. */
    const t_motivo_devolucion reasons[] = {MOTIVO_EXIT, MOTIVO_PAGE_FAULT,
        MOTIVO_SYSCALL_BLOQUEANTE, MOTIVO_QUANTUM, MOTIVO_ERROR};
    if (reason < 0 || reason > 4) return false;
    enviar_devolucion_contexto_con_pagina(fd, jid, &ctx, reasons[reason], page);
    return true;
}
bool lc_frame(int fd, uint32_t jid, uint32_t page, int *result, uint32_t *frame) {
    t_resultado_memoria r;
    if (!placa_obtener_marco(fd, jid, page, frame, &r)) return false;
    *result = r; return true;
}
void lc_request(int fd, uint32_t jid, int type, const char *name, uint32_t arg,
                const uint32_t *pairs, int count) {
    t_rango_fisico *ranges = count ? malloc((size_t)count * sizeof(*ranges)) : NULL;
    if (count && !ranges) { shutdown(fd, SHUT_RDWR); return; }
    for (int i = 0; i < count; i++) ranges[i] = (t_rango_fisico){pairs[2*i], pairs[2*i+1]};
    enviar_solicitud_syscall_ext(fd, jid, (t_tipo_syscall)type, name, arg,
                                ranges, count);
    free(ranges);
}
bool lc_response(int fd, uint32_t *value) {
    /* An expired quantum can be queued before a synchronous response. */
    int op;
    while ((op = recibir_operacion(fd)) == INTERRUPCION) {
        t_buffer *b = recibir_paquete(fd);
        deferred_jid = recibir_uint32_de_buffer(b);
        deferred_interrupt = true;
        limpiar_buffer(b);
    }
    if (op != RESPUESTA_SYSCALL) return false;
    t_buffer *b = recibir_paquete(fd);
    bool ok = recibir_int_de_buffer(b) != 0;
    *value = recibir_uint32_de_buffer(b); limpiar_buffer(b); return ok;
}
bool lc_interrupt(int fd, uint32_t current_jid, bool *pending) {
    *pending = deferred_interrupt && deferred_jid == current_jid;
    deferred_interrupt = false;
    while (hay_datos_pendientes(fd)) {
        uint32_t jid; t_motivo_devolucion reason;
        if (!recibir_interrupcion(fd, &jid, &reason)) return false;
        if (jid == current_jid) *pending = true;
    }
    return true;
}
bool lc_fetch(int fd, uint32_t jid, uint32_t pc, char **text) {
    return placa_obtener_instruccion(fd, jid, pc, text);
}
bool lc_read(int fd, uint32_t jid, uint32_t address, uint32_t size, void *data) {
    void *bytes = NULL; int n = 0;
    bool ok = placa_leer_datos(fd, jid, address, size, &bytes, &n);
    ok = ok && n == (int)size;
    if (ok) memcpy(data, bytes, size);
    free(bytes); return ok;
}
bool lc_write(int fd, uint32_t jid, uint32_t address, uint32_t size, const void *data) {
    return placa_escribir_datos(fd, jid, address, size, data);
}
void lc_unlock(int fd, uint32_t jid) { enviar_deslockeo_paginas(fd, jid); }
bool lc_page_size(int fd, uint32_t *size) { return placa_obtener_tam_pagina(fd, size); }
