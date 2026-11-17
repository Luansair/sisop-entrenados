#include "planificador.h"

static bool storage_request(t_solicitud_servicio *s, uint8_t **data, int *size) {
    op_code op = s->type == SYSCALL_SAVE_CHECKPOINT ? GUARDAR_CHECKPOINT :
        s->type == SYSCALL_LOAD_CHECKPOINT ? CARGAR_CHECKPOINT : ELIMINAR_CHECKPOINT;
    t_paquete *p = crear_paquete(op); cargar_string_a_paquete(p, s->nombre_archivo);
    if (op == GUARDAR_CHECKPOINT) cargar_bytes_a_paquete(p, *data, *size);
    pthread_mutex_lock(&mutex_socket_storage);
    enviar_paquete(p, socket_storage); eliminar_paquete(p);
    bool ok = recibir_operacion(socket_storage) == RESPUESTA_CHECKPOINT;
    if (ok) {
        t_buffer *b = recibir_paquete(socket_storage);
        ok = recibir_int_de_buffer(b) != 0;
        int count; void *received = recibir_bytes_de_buffer(b, &count);
        if (op == CARGAR_CHECKPOINT) { *data = received; *size = count; } else free(received);
        limpiar_buffer(b);
    }
    pthread_mutex_unlock(&mutex_socket_storage); return ok;
}
void *hilo_checkpoint(void *arg) {
    (void)arg;
    while (1) {
        t_solicitud_servicio *s = sacar_de_lista(cola_checkpoint, 0);
        uint8_t *data = NULL; int size = s->size; bool ok = true;
        if (s->type == SYSCALL_SAVE_CHECKPOINT) {
            data = malloc(s->size ? s->size : 1);
            if (!data) ok = false;
            uint32_t offset = 0;
            for (int i = 0; ok && i < s->cant_rangos; i++) {
                t_rango_fisico r = s->rangos[i]; void *part = NULL; int n = 0;
                pthread_mutex_lock(&mutex_socket_placa);
                ok = placa_leer_datos(socket_placa, s->jid, r.direccion_fisica, r.tamanio, &part, &n);
                pthread_mutex_unlock(&mutex_socket_placa);
                ok = ok && n == (int)r.tamanio;
                if (ok) {
                    memcpy(data + offset, part, n); offset += n;
                    log_info(logger_planificador, "## (%u) - Lectura - Dirección Física: %u - Tamaño: %u", s->jid, r.direccion_fisica, r.tamanio);
                }
                free(part);
            }
        }
        if (ok) ok = storage_request(s, &data, &size);
        if (ok && s->type == SYSCALL_LOAD_CHECKPOINT) {
            ok = size >= 0 && (uint32_t)size >= s->size;
            uint32_t offset = 0;
            for (int i = 0; ok && i < s->cant_rangos; i++) {
                t_rango_fisico r = s->rangos[i];
                pthread_mutex_lock(&mutex_socket_placa);
                ok = placa_escribir_datos(socket_placa, s->jid, r.direccion_fisica, r.tamanio, data + offset);
                pthread_mutex_unlock(&mutex_socket_placa); offset += r.tamanio;
                if (ok) log_info(logger_planificador, "## (%u) - Escritura - Dirección Física: %u - Tamaño: %u", s->jid, r.direccion_fisica, r.tamanio);
            }
        }
        free(data);
        if (ok || s->type == SYSCALL_DELETE_CHECKPOINT) {
            if (!ok) log_warning(logger_planificador, "## (%u) Checkpoint inexistente al eliminar: %s", s->jid, s->nombre_archivo);
            finalizar_servicio(s, "Checkpoint");
        } else fallar_servicio(s, "No se pudo guardar/cargar el checkpoint");
    }
    return NULL;
}