#include "storage.h"
#include <unistd.h>
#include <sys/mman.h>
#include <errno.h>

static uint32_t next_id = 1;
static void journal_error(void) {
    log_error(logger_storage, "## ERROR - Journal no durable o corrupto: %s", strerror(errno));
    exit(EXIT_FAILURE); /* Never apply an operation whose WAL could not be persisted. */
}
static void record(const char *text) {
    FILE *f = fdopen(dup(fd_journal), "a");
    if (!f) journal_error();
    bool ok = fwrite(text, 1, strlen(text), f) == strlen(text);
    if (fflush(f) != 0 || fsync(fileno(f)) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok) journal_error();
}
uint32_t journal_siguiente_id(void) {
    if (next_id == UINT32_MAX) journal_error();
    return next_id++;
}
static char *hex(const void *data, size_t n) {
    char *s = malloc(n * 2 + 1); if (!s) journal_error();
    for (size_t i = 0; i < n; i++) sprintf(s + i*2, "%02X", ((const uint8_t *)data)[i]);
    s[n*2] = 0; return s;
}
static bool unhex(const char *s, void *data, size_t n) {
    if (strcspn(s, "\r\n") != n*2) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned value; char pair[3] = {s[i*2], s[i*2+1], 0};
        if (strspn(pair, "0123456789ABCDEFabcdef") != 2 || sscanf(pair, "%x", &value) != 1) return false;
        ((uint8_t *)data)[i] = value;
    }
    return true;
}
void journal_iniciar_asiento(uint32_t id) {
    char s[64]; snprintf(s, sizeof(s), "RECORD_STARTED: %u\n", id); record(s);
    log_info(logger_storage, "## Asiento iniciado: %u", id);
}
void journal_registrar_mod_fat(uint32_t id, uint32_t block, uint32_t value) {
    char s[128]; snprintf(s, sizeof(s), "OP_FAT: Entrada 0x%08X -> Valor 0x%08X\n", block, value); record(s);
    log_info(logger_storage, "## Asiento: %u - Modificacion: FAT[%u]=0x%08X", id, block, value);
}
static void record_hex(uint32_t id, const char *kind, uint32_t index, const void *data, size_t n) {
    char *content = hex(data, n), *s = malloc(n*2 + 100); if (!s) journal_error();
    snprintf(s, n*2+100, "%s: %u %s\n", kind, index, content); record(s);
    free(s); free(content);
    log_info(logger_storage, "## Asiento: %u - Modificacion: %s[%u]", id, kind, index);
}
void journal_registrar_mod_dir(uint32_t id, uint32_t index, t_entrada_directorio *entry) {
    record_hex(id, "OP_DIR_HEX", index, entry, sizeof(*entry));
}
void journal_registrar_mod_data(uint32_t id, uint32_t block, const uint8_t *data) {
    record_hex(id, "OP_WRITE_HEX", block, data, tam_bloque);
}
void journal_commit(uint32_t id) {
    usleep((useconds_t)retardo_commit * 1000);
    char s[64]; snprintf(s, sizeof(s), "RECORD_COMMITED %u\n", id); record(s);
    log_info(logger_storage, "## Nueva marca en asiento: %u: - COMMIT", id);
}
void sincronizar_volumen(void) {
    if (sincronizar_fs && (msync(volumen_map, volumen_size, MS_SYNC) != 0 || fsync(fd_volumen) != 0)) journal_error();
}
void journal_applied(uint32_t id) {
    sincronizar_volumen();
    char s[64]; snprintf(s, sizeof(s), "RECORD_APPLIED %u\n", id); record(s);
    log_info(logger_storage, "## Nueva marca en asiento: %u: - APPLIED", id);
}

typedef struct mod { int type; uint32_t index, value; void *data; struct mod *next; } mod;
typedef struct tx { uint32_t id; bool commit, applied, valid; mod *first, *last; struct tx *next; } tx;
void recuperar_journal(void) {
    FILE *f = fopen(path_journal, "r"); if (!f) journal_error();
    char *line = NULL; size_t capacity = 0;
    tx *first = NULL, *last = NULL, *current = NULL;
    while (getline(&line, &capacity, f) != -1) {
        if (!strchr(line, '\n')) {
            off_t start = ftello(f) - (off_t)strlen(line);
            if (ftruncate(fd_journal, start) != 0 || fsync(fd_journal) != 0) journal_error();
            break;
        }
        uint32_t id, index = 0, value; int used = 0;
        if (sscanf(line, "RECORD_STARTED: %u", &id) == 1) {
            if (id >= next_id) { if (id == UINT32_MAX) journal_error(); next_id = id + 1; }
            tx *t = calloc(1, sizeof(*t)); if (!t) journal_error();
            t->id = id; t->valid = true;
            if (last) last->next = t; else first = t;
            last = current = t;
        } else if (sscanf(line, "RECORD_COMMITED %u", &id) == 1) {
            if (!current || current->id != id) journal_error();
            current->commit = true;
        } else if (sscanf(line, "RECORD_APPLIED %u", &id) == 1) {
            for (tx *t = first; t; t = t->next) if (t->id == id) t->applied = true;
        } else if (current && !current->commit) {
            mod *m = calloc(1, sizeof(*m)); if (!m) journal_error();
            if (sscanf(line, "OP_FAT: Entrada 0x%X -> Valor 0x%X", &index, &value) == 2) {
                m->type = 1; m->index = index; m->value = value;
                current->valid &= index >= primer_bloque_datos_pub() && index < (uint32_t)cant_bloques &&
                    (value == BLOQUE_LIBRE || value == FIN_CADENA_FAT || (value >= primer_bloque_datos_pub() && value < (uint32_t)cant_bloques));
            } else {
                size_t bytes = 0;
                if (sscanf(line, "OP_DIR_HEX: %u %n", &index, &used) == 1 && used) {
                    m->type = 2; bytes = sizeof(t_entrada_directorio);
                    current->valid &= index < entradas_directorio();
                } else if (sscanf(line, "OP_WRITE_HEX: %u %n", &index, &used) == 1 && used) {
                    m->type = 3; bytes = tam_bloque;
                    current->valid &= index >= primer_bloque_datos_pub() && index < (uint32_t)cant_bloques;
                } else current->valid = false;
                m->index = index;
                if (bytes) { m->data = malloc(bytes); if (!m->data) journal_error(); current->valid &= unhex(line + used, m->data, bytes); }
            }
            if (current->last) current->last->next = m; else current->first = m;
            current->last = m;
        }
    }
    if (ferror(f)) journal_error();
    fclose(f); free(line);
    for (tx *t = first; t;) {
        if (t->commit && !t->applied) {
            if (!t->valid) journal_error();
            for (mod *m = t->first; m; m = m->next) {
                if (m->type == 1) fs_fat_write(m->index, m->value);
                else if (m->type == 2) escribir_entrada_directorio(m->index, m->data);
                else if (m->type == 3) fs_data_write("RECUPERACION", m->index, m->data);
            }
            journal_applied(t->id);
            log_info(logger_storage, "## Recuperación - Asiento: %u - APLICADO", t->id);
        } else log_info(logger_storage, "## Recuperación - Asiento: %u - DESCARTADO", t->id);
        for (mod *m = t->first; m;) { mod *next = m->next; free(m->data); free(m); m = next; }
        tx *next = t->next; free(t); t = next;
    }
    /* End a torn line before the next START, so records never concatenate. */
    if (lseek(fd_journal, 0, SEEK_END) > 0) record("\n");
}
