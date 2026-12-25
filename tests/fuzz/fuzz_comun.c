#include "fuzz.h"

#include "helpers/entorno.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Unity los pide aunque aca no se use su runner. */
void setUp(void)
{
    /* Unity exige que exista. */
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

static sqlite3 *g_original;
static int g_cambios;

static int copiar(sqlite3 *destino, sqlite3 *origen)
{
    sqlite3_backup *b = sqlite3_backup_init(destino, "main", origen, "main");
    if (!b)
    {
        return 0;
    }
    sqlite3_backup_step(b, -1);
    return sqlite3_backup_finish(b) == SQLITE_OK;
}

void fuzz_preparar(const char *nombre)
{
    if (!entorno_abrir(nombre) || !entorno_sembrar(6))
    {
        fprintf(stderr, "fuzz: no se pudo abrir la base\n");
        abort();
    }
    sqlite3_exec(db, "PRAGMA synchronous=OFF", NULL, NULL, NULL);
    if (sqlite3_open(":memory:", &g_original) != SQLITE_OK || !copiar(g_original, db))
    {
        abort();
    }
#ifdef _WIN32
    const char *nulo = "NUL";
#else
    const char *nulo = "/dev/null";
#endif
    if (!freopen(nulo, "r", stdin) || !freopen(nulo, "w", stdout)) // NOSONAR: estandar; el aviso es solo de MSVC
    {
        abort();
    }
    entorno_fijar_descriptores();
}

void fuzz_antes(void)
{
    app_test_reiniciar_eof();
    g_cambios = sqlite3_total_changes(db);
}

void fuzz_despues(void)
{
    char motivo[512];
    if (!entorno_invariantes(motivo, sizeof(motivo)))
    {
        fprintf(stderr, "fuzz: %s\n", motivo);
        abort();
    }
    /* Con la entrada agotada la app cierra la base y sale. */
    int reabierta = !db && db_init();
    if ((reabierta || sqlite3_total_changes(db) != g_cambios) && !copiar(db, g_original))
    {
        abort();
    }
}

char *fuzz_texto(const uint8_t *datos, size_t largo)
{
    char *texto = malloc(largo + 1);
    if (!texto)
    {
        abort();
    }
    if (largo)
    {
        memcpy(texto, datos, largo);
    }
    texto[largo] = '\0';
    return texto;
}

void fuzz_archivo(const char *dir, const char *archivo, const uint8_t *datos, size_t largo)
{
    char ruta[1200];
    FILE *f = NULL;
    snprintf(ruta, sizeof(ruta), "%s/%s", dir, archivo);
    f = fopen(ruta, "wb"); // NOSONAR: archivo del sandbox
    if (!f)
    {
        abort();
    }
    if (largo)
    {
        fwrite(datos, 1, largo, f);
    }
    fclose(f);
}
