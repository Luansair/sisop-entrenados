#include "storage.h"
#include <ctype.h>
#include <strings.h>
#include <commons/string.h>
#include <sys/mman.h>
#include <unistd.h>

static int parse_hex_byte(const char *s, uint8_t *out)
{
    if (!isxdigit(s[0]) || !isxdigit(s[1])) return -1;
    char tmp[3] = {s[0], s[1], 0};
    *out = (uint8_t)strtoul(tmp, NULL, 16);
    return 0;
}

static uint8_t *bloque_ptr(uint32_t nro)
{
    return volumen_map + offset_bloque(nro);
}

static uint32_t proximo_asiento = 1;

void cmd_info(void)
{
    pthread_mutex_lock(&mutex_fs);
    printf("=== INFO Superbloque ===\n");
    printf("  Firma              : %.11s\n", superbloque.firma);
    printf("  Tam. bloque        : %u bytes\n", superbloque.tam_bloque);
    printf("  Cant. bloques      : %u\n", superbloque.cant_bloques);
    printf("  Bloques directorio : %u\n", superbloque.bloques_directorio);
    printf("  Bloques FAT        : %u\n", cant_bloques_fat_pub());
    printf("  Primer bloque datos: %u\n", primer_bloque_datos_pub());
    printf("  Entradas directorio: %u\n", entradas_directorio());
    pthread_mutex_unlock(&mutex_fs);
}

void cmd_ls(void)
{
    pthread_mutex_lock(&mutex_fs);
    printf("=== Directorio (%u entradas) ===\n", entradas_directorio());
    t_entrada_directorio e;
    int mostradas = 0;
    for (uint32_t i = 0; i < entradas_directorio(); i++) {
        if (leer_entrada_directorio(i, &e) != 0) continue;
        if (e.estado != 1) continue;
        printf("  [%3u] %-23s  tamanio=%-6u  primer_bloque=0x%08X\n",
               i, e.nombre, e.tamanio, e.primer_bloque);
        mostradas++;
    }
    printf("  Total ocupadas: %d\n", mostradas);
    pthread_mutex_unlock(&mutex_fs);
}

void cmd_cat(const char *nombre, uint32_t cant_bytes)
{
    pthread_mutex_lock(&mutex_fs);

    int idx = buscar_entrada_por_nombre(nombre);
    if (idx < 0) {
        printf("ERROR: no existe el checkpoint '%s'\n", nombre);
        pthread_mutex_unlock(&mutex_fs);
        return;
    }

    t_entrada_directorio e;
    leer_entrada_directorio((uint32_t)idx, &e);

    if (cant_bytes > e.tamanio) cant_bytes = e.tamanio;

    printf("=== CAT %s (%u bytes) ===\n", nombre, cant_bytes);

    uint32_t restantes = cant_bytes;
    uint32_t bloque    = e.primer_bloque;
    uint32_t col       = 0;

    while (restantes > 0 && bloque != FIN_CADENA_FAT && bloque < (uint32_t)cant_bloques) {
        uint8_t *ptr = bloque_ptr(bloque);
        uint32_t a_leer = restantes > (uint32_t)tam_bloque ? (uint32_t)tam_bloque : restantes;

        for (uint32_t i = 0; i < a_leer; i++) {
            printf("%02X ", ptr[i]);
            if (++col % 16 == 0) printf("\n");
        }

        restantes -= a_leer;
        bloque = tabla_fat[bloque];
    }
    if (col % 16 != 0) printf("\n");

    pthread_mutex_unlock(&mutex_fs);
}

void cmd_write(const char *nombre, const char *hexa_content, bool con_journal)
{
    if (strlen(nombre) >= NOMBRE_MAX) {
        printf("ERROR: nombre demasiado largo (máx %d)\n", NOMBRE_MAX - 1);
        return;
    }

    size_t len_hexa = strlen(hexa_content);
    if (len_hexa % 2 != 0) {
        printf("ERROR: hexa de longitud impar\n");
        return;
    }
    size_t cant_bytes = len_hexa / 2;
    if (cant_bytes > 20) cant_bytes = 20;

    uint8_t bytes[20];
    for (size_t i = 0; i < cant_bytes; i++) {
        if (parse_hex_byte(&hexa_content[i * 2], &bytes[i]) != 0) {
            printf("ERROR: hexa inválido en posición %zu\n", i);
            return;
        }
    }

    pthread_mutex_lock(&mutex_fs);

    int idx = buscar_entrada_por_nombre(nombre);
    t_entrada_directorio e;
    uint32_t bloques_necesarios = (uint32_t)((cant_bytes + tam_bloque - 1) / tam_bloque);
    if (bloques_necesarios == 0) bloques_necesarios = 1;

    if (idx >= 0) {
        leer_entrada_directorio((uint32_t)idx, &e);
        uint32_t b = e.primer_bloque;
        while (b != FIN_CADENA_FAT && b < (uint32_t)cant_bloques) {
            uint32_t sig = tabla_fat[b];
            tabla_fat[b] = BLOQUE_LIBRE;
            b = sig;
        }
    } else {
        int libre = -1;
        t_entrada_directorio tmp;
        for (uint32_t i = 0; i < entradas_directorio(); i++) {
            leer_entrada_directorio(i, &tmp);
            if (tmp.estado == 0) { libre = (int)i; break; }
        }
        if (libre < 0) {
            printf("ERROR: directorio lleno\n");
            pthread_mutex_unlock(&mutex_fs);
            return;
        }
        idx = libre;
        memset(&e, 0, sizeof(e));
        e.estado = 1;
        strncpy(e.nombre, nombre, NOMBRE_MAX - 1);
        e.nombre[NOMBRE_MAX - 1] = '\0';
    }

    uint32_t asignados[20];
    uint32_t n_asignados = 0;
    bool sin_espacio = false;

    for (uint32_t i = 0; i < bloques_necesarios && !sin_espacio; i++) {
        uint32_t libre = FIN_CADENA_FAT;
        for (uint32_t b = primer_bloque_datos_pub(); b < (uint32_t)cant_bloques; b++) {
            if (tabla_fat[b] == BLOQUE_LIBRE) { libre = b; break; }
        }
        if (libre == FIN_CADENA_FAT) {
            sin_espacio = true;
        } else {
            asignados[n_asignados++] = libre;
            tabla_fat[libre] = FIN_CADENA_FAT;
        }
    }

    if (sin_espacio) {
        for (uint32_t j = 0; j < n_asignados; j++) tabla_fat[asignados[j]] = BLOQUE_LIBRE;
        printf("ERROR: falta de espacio en FAT\n");
        pthread_mutex_unlock(&mutex_fs);
        return;
    }

    for (uint32_t i = 0; i + 1 < n_asignados; i++) {
        tabla_fat[asignados[i]] = asignados[i + 1];
    }

    e.estado        = 1;
    e.tamanio       = (uint32_t)cant_bytes;
    e.primer_bloque = asignados[0];

    uint32_t id_asiento = proximo_asiento++;
    if (con_journal) {
        journal_iniciar_asiento(id_asiento);
        for (uint32_t i = 0; i < n_asignados; i++) {
            journal_registrar_mod_data(id_asiento, asignados[i], &bytes[i * tam_bloque]);
        }
        for (uint32_t i = 0; i + 1 < n_asignados; i++) {
            journal_registrar_mod_fat(id_asiento, asignados[i], asignados[i + 1]);
        }
        journal_registrar_mod_fat(id_asiento, asignados[n_asignados - 1], FIN_CADENA_FAT);
        journal_registrar_mod_dir(id_asiento, idx, &e);
        journal_commit(id_asiento);
        usleep(retardo_commit * 1000); 
    }

    uint32_t restantes = (uint32_t)cant_bytes;
    for (uint32_t i = 0; i < n_asignados; i++) {
        uint32_t a_escribir = restantes > (uint32_t)tam_bloque ? (uint32_t)tam_bloque : restantes;
        uint8_t *dst = bloque_ptr(asignados[i]);
        memset(dst, 0, tam_bloque);
        memcpy(dst, &bytes[i * tam_bloque], a_escribir);
        restantes -= a_escribir;
    }

    escribir_entrada_directorio((uint32_t)idx, &e);
    msync(volumen_map, volumen_size, MS_SYNC);
    fsync(fd_volumen);

    if (con_journal) {
        journal_applied(id_asiento);
    }

    printf("OK: '%s' escrito (%zu bytes)\n", nombre, cant_bytes);
    pthread_mutex_unlock(&mutex_fs);
}

void cmd_rm(const char *nombre, bool con_journal)
{
    pthread_mutex_lock(&mutex_fs);

    int idx = buscar_entrada_por_nombre(nombre);
    if (idx < 0) {
        printf("ERROR: no existe el checkpoint '%s'\n", nombre);
        pthread_mutex_unlock(&mutex_fs);
        return;
    }

    t_entrada_directorio e;
    leer_entrada_directorio((uint32_t)idx, &e);

    t_entrada_directorio e_vacia = {0};
    e_vacia.estado = 0;

    uint32_t id_asiento = proximo_asiento++;
    if (con_journal) {
        journal_iniciar_asiento(id_asiento);
        uint32_t b = e.primer_bloque;
        while (b != FIN_CADENA_FAT && b < (uint32_t)cant_bloques) {
            journal_registrar_mod_fat(id_asiento, b, BLOQUE_LIBRE);
            b = tabla_fat[b];
        }
        journal_registrar_mod_dir(id_asiento, idx, &e_vacia);
        journal_commit(id_asiento);
        usleep(retardo_commit * 1000); 
    }

    uint32_t b = e.primer_bloque;
    while (b != FIN_CADENA_FAT && b < (uint32_t)cant_bloques) {
        uint32_t sig = tabla_fat[b];
        tabla_fat[b] = BLOQUE_LIBRE;
        b = sig;
    }

    e.estado = 0;
    memset(e.nombre, 0, NOMBRE_MAX);
    e.tamanio = 0;
    e.primer_bloque = 0;
    escribir_entrada_directorio((uint32_t)idx, &e);

    msync(volumen_map, volumen_size, MS_SYNC);
    fsync(fd_volumen);

    if (con_journal) {
        journal_applied(id_asiento);
    }

    printf("OK: '%s' eliminado\n", nombre);
    pthread_mutex_unlock(&mutex_fs);
}

void *hilo_consola(void *arg)
{
    (void)arg;
    char line[256];
    printf("Consola Storage lista. Comandos: INFO | LS | CAT <nombre> <bytes> | WRITE <nombre> <hexa> | RM <nombre>\n");

    while (fgets(line, sizeof(line), stdin)) {
        size_t n = strlen(line);
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (n == 0) continue;

        char *cmd = strtok(line, " ");
        if (!cmd) continue;

        if (strcasecmp(cmd, "INFO") == 0) {
            cmd_info();
        } else if (strcasecmp(cmd, "LS") == 0) {
            cmd_ls();
        } else if (strcasecmp(cmd, "CAT") == 0) {
            char *nom = strtok(NULL, " ");
            char *cant = strtok(NULL, " ");
            if (!nom || !cant) { printf("Uso: CAT <nombre> <bytes>\n"); continue; }
            cmd_cat(nom, (uint32_t)strtoul(cant, NULL, 10));
        } else if (strcasecmp(cmd, "WRITE") == 0) {
            char *nom = strtok(NULL, " ");
            char *hexa = strtok(NULL, " ");
            if (!nom || !hexa) { printf("Uso: WRITE <nombre> <hexa>\n"); continue; }
            cmd_write(nom, hexa, true);
        } else if (strcasecmp(cmd, "RM") == 0) {
            char *nom = strtok(NULL, " ");
            if (!nom) { printf("Uso: RM <nombre>\n"); continue; }
            cmd_rm(nom, true);
        } else {
            printf("Comando desconocido: %s\n", cmd);
        }
    }
    return NULL;
}