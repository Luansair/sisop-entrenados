#include "storage.h"
#include <unistd.h>
#include <limits.h>

void fs_delay(void) { if (retardo_acceso_bloque) usleep((useconds_t)retardo_acceso_bloque * 1000); }
uint32_t fs_fat_read(uint32_t block) {
    fs_delay(); uint32_t value = tabla_fat[block];
    log_info(logger_storage, "## Acceso FAT - Entrada: %u - Valor: 0x%08X", block, value); return value;
}
void fs_fat_write(uint32_t block, uint32_t value) {
    fs_delay(); tabla_fat[block] = value;
    log_info(logger_storage, "## Acceso FAT - Entrada: %u - Valor: 0x%08X", block, value);
}
void fs_data_write(const char *name, uint32_t block, const void *data) {
    fs_delay(); memcpy(volumen_map + offset_bloque(block), data, tam_bloque);
    log_info(logger_storage, "## Acceso Bloque - Checkpoint: %s - Bloque: %u", name, block);
}
static bool valid_name(const char *name) { return name && *name && strlen(name) < NOMBRE_MAX; }
static bool chain(const t_entrada_directorio *e, uint32_t **blocks, uint32_t *count) {
    *count = 0; *blocks = malloc((size_t)cant_bloques * sizeof(uint32_t));
    if (!*blocks) return false;
    uint32_t b = e->primer_bloque;
    while (b != FIN_CADENA_FAT) {
        if (b < primer_bloque_datos_pub() || b >= (uint32_t)cant_bloques || *count >= (uint32_t)cant_bloques) { free(*blocks); *blocks = NULL; return false; }
        (*blocks)[(*count)++] = b; b = fs_fat_read(b);
    }
    return true;
}
bool fs_guardar(const char *name, const uint8_t *data, uint32_t size) {
    if (!valid_name(name) || size > INT_MAX || (size && !data)) return false;
    pthread_mutex_lock(&mutex_fs);
    log_info(logger_storage, "## Solicitud Guardar Checkpoint: %s", name);
    int index = buscar_entrada_por_nombre(name); t_entrada_directorio entry = {0};
    uint32_t *old = NULL, old_count = 0;
    if (index >= 0) {
        leer_entrada_directorio(index, &entry);
        if (!chain(&entry, &old, &old_count)) { pthread_mutex_unlock(&mutex_fs); return false; }
    } else {
        for (uint32_t i = 0; i < entradas_directorio(); i++) {
            leer_entrada_directorio(i, &entry); if (!entry.estado) { index = i; break; }
        }
        if (index < 0) {
            log_error(logger_storage, "## ERROR - Directorio lleno al intentar guardar: %s", name);
            pthread_mutex_unlock(&mutex_fs); return false;
        }
    }
    uint32_t needed = (uint32_t)(((uint64_t)size + tam_bloque - 1) / tam_bloque);
    if (needed > (uint32_t)cant_bloques) {
        log_error(logger_storage, "## ERROR - Falta de espacio en FAT al intentar guardar: %s", name);
        free(old); pthread_mutex_unlock(&mutex_fs); return false;
    }
    uint32_t *selected = malloc((size_t)(needed ? needed : 1) * sizeof(uint32_t));
    uint8_t *block = calloc(1, tam_bloque);
    if (!selected || !block) { free(selected); free(block); free(old); pthread_mutex_unlock(&mutex_fs); return false; }
    uint32_t found = 0;
    for (uint32_t i = 0; i < old_count && found < needed; i++) selected[found++] = old[i];
    for (uint32_t b = primer_bloque_datos_pub(); b < (uint32_t)cant_bloques && found < needed; b++)
        if (fs_fat_read(b) == BLOQUE_LIBRE) selected[found++] = b;
    if (found != needed) {
        log_error(logger_storage, "## ERROR - Falta de espacio en FAT al intentar guardar: %s", name);
        free(selected); free(block); free(old); pthread_mutex_unlock(&mutex_fs); return false;
    }
    memset(&entry, 0, sizeof(entry)); entry.estado = 1; strcpy(entry.nombre, name);
    entry.tamanio = size; entry.primer_bloque = needed ? selected[0] : FIN_CADENA_FAT;
    uint32_t id = journal_siguiente_id(); journal_iniciar_asiento(id);
    for (uint32_t i = needed; i < old_count; i++) journal_registrar_mod_fat(id, old[i], BLOQUE_LIBRE);
    for (uint32_t i = 0; i < needed; i++) {
        journal_registrar_mod_fat(id, selected[i], i+1 < needed ? selected[i+1] : FIN_CADENA_FAT);
        uint64_t offset = (uint64_t)i * tam_bloque;
        uint32_t n = size - offset < (uint32_t)tam_bloque ? size - offset : (uint32_t)tam_bloque;
        memset(block, 0, tam_bloque); memcpy(block, data + offset, n);
        journal_registrar_mod_data(id, selected[i], block);
    }
    journal_registrar_mod_dir(id, index, &entry); journal_commit(id);
    for (uint32_t i = needed; i < old_count; i++) fs_fat_write(old[i], BLOQUE_LIBRE);
    for (uint32_t i = 0; i < needed; i++) {
        fs_fat_write(selected[i], i+1 < needed ? selected[i+1] : FIN_CADENA_FAT);
        uint64_t offset = (uint64_t)i * tam_bloque;
        uint32_t n = size - offset < (uint32_t)tam_bloque ? size - offset : (uint32_t)tam_bloque;
        memset(block, 0, tam_bloque); memcpy(block, data + offset, n); fs_data_write(name, selected[i], block);
    }
    escribir_entrada_directorio(index, &entry); journal_applied(id);
    log_info(logger_storage, "## Guardado Checkpoint: %s - Tamaño: %u completada", name, size);
    free(selected); free(block); free(old); pthread_mutex_unlock(&mutex_fs); return true;
}
bool fs_cargar(const char *name, uint8_t **data, uint32_t *size) {
    *data = NULL; *size = 0;
    if (!valid_name(name)) return false;
    pthread_mutex_lock(&mutex_fs);
    log_info(logger_storage, "## Solicitud Cargar Checkpoint: %s", name);
    int index = buscar_entrada_por_nombre(name); if (index < 0) { pthread_mutex_unlock(&mutex_fs); return false; }
    t_entrada_directorio e; leer_entrada_directorio(index, &e);
    uint32_t *blocks = NULL, count;
    if (!chain(&e, &blocks, &count) || (uint64_t)count * tam_bloque < e.tamanio) { free(blocks); pthread_mutex_unlock(&mutex_fs); return false; }
    uint8_t *bytes = malloc(e.tamanio ? e.tamanio : 1);
    if (!bytes) { free(blocks); pthread_mutex_unlock(&mutex_fs); return false; }
    uint32_t offset = 0;
    for (uint32_t i = 0; i < count && offset < e.tamanio; i++) {
        uint32_t n = e.tamanio - offset < (uint32_t)tam_bloque ? e.tamanio - offset : (uint32_t)tam_bloque;
        fs_delay(); memcpy(bytes + offset, volumen_map + offset_bloque(blocks[i]), n); offset += n;
        log_info(logger_storage, "## Acceso Bloque - Checkpoint: %s - Bloque: %u", name, blocks[i]);
    }
    *data = bytes; *size = e.tamanio; free(blocks);
    log_info(logger_storage, "## Carga Checkpoint: %s - Tamaño: %u completada", name, e.tamanio);
    pthread_mutex_unlock(&mutex_fs); return true;
}
bool fs_eliminar(const char *name) {
    if (!valid_name(name)) return false;
    pthread_mutex_lock(&mutex_fs); log_info(logger_storage, "## Solicitud Eliminacion Checkpoint: %s", name);
    int index = buscar_entrada_por_nombre(name); if (index < 0) { pthread_mutex_unlock(&mutex_fs); return false; }
    t_entrada_directorio e, empty = {0}; leer_entrada_directorio(index, &e);
    uint32_t *blocks = NULL, count;
    if (!chain(&e, &blocks, &count)) { pthread_mutex_unlock(&mutex_fs); return false; }
    uint32_t id = journal_siguiente_id(); journal_iniciar_asiento(id);
    for (uint32_t i = 0; i < count; i++) journal_registrar_mod_fat(id, blocks[i], BLOQUE_LIBRE);
    journal_registrar_mod_dir(id, index, &empty); journal_commit(id);
    for (uint32_t i = 0; i < count; i++) fs_fat_write(blocks[i], BLOQUE_LIBRE);
    escribir_entrada_directorio(index, &empty); journal_applied(id); free(blocks);
    log_info(logger_storage, "## Eliminacion Checkpoint: %s - Tamaño: %u completada", name, e.tamanio);
    pthread_mutex_unlock(&mutex_fs); return true;
}
