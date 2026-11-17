#include "storage.h"
#include <ctype.h>
#include <strings.h>

void cmd_info(void) {
    pthread_mutex_lock(&mutex_fs);
    fs_delay();
    printf("Firma=%.11s Tam_bloque=%u Cant_bloques=%u Bloques_directorio=%u Bloques_FAT=%u\n",
        superbloque.firma, superbloque.tam_bloque, superbloque.cant_bloques,
        superbloque.bloques_directorio, cant_bloques_fat_pub());
    pthread_mutex_unlock(&mutex_fs);
}
void cmd_ls(void) {
    pthread_mutex_lock(&mutex_fs);
    for (uint32_t i = 0; i < entradas_directorio(); i++) {
        t_entrada_directorio e; leer_entrada_directorio(i, &e);
        printf("[%u] estado=%u nombre=%.23s tamanio=%u primer_bloque=0x%08X\n", i, e.estado, e.nombre, e.tamanio, e.primer_bloque);
    }
    pthread_mutex_unlock(&mutex_fs);
}
void cmd_cat(const char *name, uint32_t count) {
    uint8_t *data; uint32_t size;
    if (!fs_cargar(name, &data, &size)) { printf("ERROR: checkpoint inexistente o corrupto\n"); return; }
    if (count > size) count = size;
    for (uint32_t i = 0; i < count; i++) printf("%02X%s", data[i], (i+1)%16 ? " " : "\n");
    printf("\n"); free(data);
}
void cmd_write(const char *name, const char *hex, bool journal) {
    (void)journal; /* All mutations use WAL, including local commands. */
    size_t n = strlen(hex);
    if (n > 40 || n % 2) { printf("ERROR: se admiten hasta 20 bytes hexadecimales\n"); return; }
    uint8_t data[20];
    for (size_t i = 0; i < n; i++) if (!isxdigit((unsigned char)hex[i])) { printf("ERROR: hexadecimal invalido\n"); return; }
    for (size_t i = 0; i < n/2; i++) { char pair[3] = {hex[i*2], hex[i*2+1], 0}; data[i] = strtoul(pair, NULL, 16); }
    printf("%s\n", fs_guardar(name, data, n/2) ? "OK" : "ERROR: no se pudo guardar");
}
void cmd_rm(const char *name, bool journal) {
    (void)journal; printf("%s\n", fs_eliminar(name) ? "OK" : "ERROR: checkpoint inexistente o corrupto");
}
void *hilo_consola(void *arg) {
    (void)arg;
    char *line = NULL; size_t capacity = 0;
    while (getline(&line, &capacity, stdin) != -1) {
        char *state, *cmd = strtok_r(line, " \t\r\n", &state);
        if (!cmd) continue;
        char *name = strtok_r(NULL, " \t\r\n", &state), *value = strtok_r(NULL, " \t\r\n", &state);
        if (!strcasecmp(cmd, "INFO")) cmd_info();
        else if (!strcasecmp(cmd, "LS")) cmd_ls();
        else if (!strcasecmp(cmd, "CAT") && name && value) cmd_cat(name, strtoul(value, NULL, 10));
        else if (!strcasecmp(cmd, "WRITE") && name && value) cmd_write(name, value, true);
        else if (!strcasecmp(cmd, "RM") && name) cmd_rm(name, true);
        else printf("Uso: INFO | LS | CAT nombre bytes | WRITE nombre hex | RM nombre\n");
        fflush(stdout);
    }
    free(line); return NULL;
}
