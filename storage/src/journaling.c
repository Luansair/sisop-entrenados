#include "storage.h"
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/mman.h>

static void journal_escribir(const char *texto) {
    size_t len = strlen(texto);
    write(fd_journal, texto, len);
    fsync(fd_journal); 
}

void journal_iniciar_asiento(uint32_t id_asiento) {
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "RECORD_STARTED: %u\n", id_asiento);
    journal_escribir(buffer);
    log_info(logger_storage, "## Asiento iniciado: %u", id_asiento);
}

void journal_registrar_mod_fat(uint32_t id_asiento, uint32_t nro_bloque, uint32_t valor) {
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "OP_FAT: Entrada 0x%08X -> Valor 0x%08X\n", nro_bloque, valor);
    journal_escribir(buffer);
    log_info(logger_storage, "## Asiento: %u - Modificación: FAT[%u]=0x%08X", id_asiento, nro_bloque, valor);
}

void journal_registrar_mod_dir(uint32_t id_asiento, uint32_t idx_dir, t_entrada_directorio *entrada) {
    char buffer[256];
    snprintf(buffer, sizeof(buffer), "OP_DIR: Indice %u - Estado %u - Nombre %s - Tamanio %u - Bloque 0x%08X\n",
             idx_dir, entrada->estado, entrada->nombre, entrada->tamanio, entrada->primer_bloque);
    journal_escribir(buffer);
    log_info(logger_storage, "## Asiento: %u - Modificación: DIR[%u]=%s", id_asiento, idx_dir, entrada->nombre);
}

void journal_registrar_mod_data(uint32_t id_asiento, uint32_t nro_bloque, const uint8_t *data) {
    char buffer[512];
    int offset = snprintf(buffer, sizeof(buffer), "OP_WRITE: Bloque 0x%08X - Contenido: ", nro_bloque);
    for (int i = 0; i < tam_bloque && i < 16; i++) { 
        offset += snprintf(buffer + offset, sizeof(buffer) - offset, "%02X", data[i]);
    }
    snprintf(buffer + offset, sizeof(buffer) - offset, "\n");
    journal_escribir(buffer);
    log_info(logger_storage, "## Asiento: %u - Modificación: DATA[%u]", id_asiento, nro_bloque);
}

void journal_commit(uint32_t id_asiento) {
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "RECORD_COMMITED %u\n", id_asiento);
    journal_escribir(buffer);
    log_info(logger_storage, "## Nueva marca en asiento: %u - COMMIT", id_asiento);
}

void journal_applied(uint32_t id_asiento) {
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "RECORD_APPLIED %u\n", id_asiento);
    journal_escribir(buffer);
    log_info(logger_storage, "## Nueva marca en asiento: %u - APPLIED", id_asiento);
}

void recuperar_journal(void) {
    struct stat st;
    fstat(fd_journal, &st);
    if (st.st_size == 0) return;

    log_info(logger_storage, "## Iniciando recuperación del Journal...");
    lseek(fd_journal, 0, SEEK_SET);

    FILE *f = fdopen(dup(fd_journal), "r");
    if (!f) return;

    char linea[512];
    uint32_t asiento_actual = 0;
    bool en_asiento = false;
    bool tiene_commit = false;
    bool tiene_applied = false;

    typedef struct {
        char tipo[16];
        uint32_t idx;
        uint32_t val;
    } t_mod_temp;
    
    t_mod_temp mods[100]; 
    int cant_mods = 0;

    while (fgets(linea, sizeof(linea), f)) {
        if (strncmp(linea, "RECORD_STARTED:", 15) == 0) {
            sscanf(linea, "RECORD_STARTED: %u", &asiento_actual);
            en_asiento = true;
            tiene_commit = false;
            tiene_applied = false;
            cant_mods = 0;
        } else if (strncmp(linea, "RECORD_COMMITED", 15) == 0) {
            tiene_commit = true;
        } else if (strncmp(linea, "RECORD_APPLIED", 14) == 0) {
            tiene_applied = true;
        } else if (strncmp(linea, "OP_FAT:", 7) == 0 && cant_mods < 100) {
            sscanf(linea, "OP_FAT: Entrada 0x%X -> Valor 0x%X", &mods[cant_mods].idx, &mods[cant_mods].val);
            strcpy(mods[cant_mods].tipo, "FAT");
            cant_mods++;
        }

        if ((strncmp(linea, "RECORD_STARTED:", 15) == 0 && asiento_actual != 0) || feof(f)) {
            if (en_asiento) {
                if (!tiene_commit) {
                    log_info(logger_storage, "## Recuperación - Asiento: %u - DESCARTADO (Sin commit)", asiento_actual);
                } else if (tiene_commit && tiene_applied) {
                    log_info(logger_storage, "## Recuperación - Asiento: %u - DESCARTADO (Ya aplicado)", asiento_actual);
                } else if (tiene_commit && !tiene_applied) {
                    log_info(logger_storage, "## Recuperación - Asiento: %u - APLICADO (Re-aplicando...)", asiento_actual);
                    
                    for (int i = 0; i < cant_mods; i++) {
                        if (strcmp(mods[i].tipo, "FAT") == 0) {
                            tabla_fat[mods[i].idx] = mods[i].val;
                        }
                    }
                    journal_applied(asiento_actual);
                    msync(volumen_map, volumen_size, MS_SYNC);
                }
            }
            en_asiento = false;
        }
    }

    fclose(f);
    log_info(logger_storage, "## Recuperación del Journal finalizada.");
}