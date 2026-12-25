/*
 * Concurrencia: la app tiene un solo hilo, pero se puede abrir dos veces sobre
 * la misma base. Se prueba con otra conexion y con procesos de verdad (este
 * mismo ejecutable con argumentos), sin agregar hilos.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "camiseta.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#endif

#define PROCESOS 3
#define ALTAS 60

static const char *g_programa;

void setUp(void)
{
    mock_sistema.bloquear = 1;
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

/* Proceso hijo: altas de a una, cada una en su transaccion. */
static int escribir_como_otro_proceso(const char *ruta, int numero)
{
    sqlite3 *otra = NULL;
    int ok = sqlite3_open(ruta, &otra) == SQLITE_OK;
    sqlite3_busy_timeout(otra, 20000);
    int i = 0;
    while (ok && i < ALTAS)
    {
        char sql[200];
        snprintf(sql, sizeof(sql), "BEGIN IMMEDIATE; INSERT INTO camiseta(id, nombre) "
                 "VALUES(%d, 'P%d-%d'); COMMIT;", 1000 * numero + i, numero, i);
        ok = sqlite3_exec(otra, sql, NULL, NULL, NULL) == SQLITE_OK;
        i++;
    }
    sqlite3_close(otra);
    return ok ? 0 : 1;
}

static void test_tres_procesos_escriben_a_la_vez(void)
{
    FILE *hijos[PROCESOS];
    /* SQLite espera el bloqueo con Sleep: aca tiene que ser el de verdad. */
    mock_sistema.bloquear = 0;
    for (int i = 0; i < PROCESOS; i++)
    {
        char orden[2600];
#ifdef _WIN32
        snprintf(orden, sizeof(orden), "\"\"%s\" escribir \"%s\" %d\"", g_programa,
                 entorno_ruta_db(), i + 1);
#else
        snprintf(orden, sizeof(orden), "\"%s\" escribir \"%s\" %d", g_programa, entorno_ruta_db(),
                 i + 1);
#endif
        hijos[i] = popen(orden, "r"); /* Flawfinder: ignore */
        TEST_ASSERT_NOT_NULL(hijos[i]);
    }
    /* Mientras tanto, esta conexion tambien escribe y lee. */
    for (int i = 0; i < ALTAS; i++)
    {
        char sql[100];
        snprintf(sql, sizeof(sql), "INSERT INTO camiseta(id, nombre) VALUES(%d, 'App')", i + 1);
        TEST_ASSERT_EQUAL_INT_MESSAGE(SQLITE_OK, sqlite3_exec(db, sql, NULL, NULL, NULL),
                                      sqlite3_errmsg(db));
        TEST_ASSERT_GREATER_THAN_INT(i, entorno_entero("SELECT COUNT(*) FROM camiseta"));
    }
    for (int i = 0; i < PROCESOS; i++)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, pclose(hijos[i]), "el proceso no pudo escribir");
    }
    mock_sistema.bloquear = 1;
    TEST_ASSERT_EQUAL_INT((PROCESOS + 1) * ALTAS, entorno_entero("SELECT COUNT(*) FROM camiseta"));
    TEST_ASSERT_TRUE(entorno_base_integra());
}

static sqlite3 *abrir_otra(void)
{
    sqlite3 *otra = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(entorno_ruta_db(), &otra));
    return otra;
}

static void test_base_bloqueada_avisa_y_no_guarda_a_medias(void)
{
    sqlite3 *otra = abrir_otra();
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(otra, "BEGIN IMMEDIATE", NULL, NULL, NULL));
    sqlite3_busy_timeout(db, 50);
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(crear_camiseta, "Bloqueada\n\n\n\n\n\n\n\n"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM camiseta"));
    TEST_ASSERT_TRUE(sqlite3_get_autocommit(db));
    sqlite3_exec(otra, "ROLLBACK", NULL, NULL, NULL);
    sqlite3_close(otra);
    entorno_sql("INSERT INTO camiseta(nombre) VALUES('Despues')");
}

static void test_la_app_espera_a_que_se_libere(void)
{
    TEST_ASSERT_GREATER_OR_EQUAL_INT(5000, entorno_entero("PRAGMA busy_timeout"));
}

static void test_lectura_ve_una_foto_estable(void)
{
    sqlite3 *otra = abrir_otra();
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    entorno_sql("BEGIN");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM camiseta"));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(otra, "INSERT INTO camiseta(id, nombre) "
                          "VALUES(2, 'Azul')", NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, entorno_entero("SELECT COUNT(*) FROM camiseta"),
                                  "la lectura abierta no ve el cambio ajeno");
    entorno_sql("COMMIT");
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM camiseta"));
    sqlite3_close(otra);
}

static void test_copia_de_seguridad_con_otra_conexion_escribiendo(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    sqlite3 *otra = abrir_otra();
    sqlite3_exec(otra, "BEGIN IMMEDIATE; INSERT INTO camiseta(id, nombre) VALUES(2, 'A medias')",
                 NULL, NULL, NULL);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo("copia.db"));
    sqlite3_exec(otra, "ROLLBACK", NULL, NULL, NULL);
    sqlite3_close(otra);
    sqlite3 *copia = NULL;
    sqlite3_stmt *stmt = NULL;
    sqlite3_open("copia.db", &copia);
    sqlite3_prepare_v2(copia, "SELECT group_concat(nombre) FROM camiseta", -1, &stmt, NULL);
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    TEST_ASSERT_EQUAL_STRING("Roja", (const char *)sqlite3_column_text(stmt, 0));
    sqlite3_finalize(stmt);
    sqlite3_close(copia);
    remove("copia.db");
}

static void test_segunda_apertura_no_dana_a_la_primera(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    sqlite3 *primera = db;
    db = NULL;
    TEST_ASSERT_TRUE(db_init());
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(2, 'Azul')");
    db_close();
    db = primera;
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM camiseta"));
}

int main(int argc, char **argv)
{
    if (argc == 4 && strcmp(argv[1], "escribir") == 0)
    {
        return escribir_como_otro_proceso(argv[2], atoi(argv[3]));
    }
    static char programa[1200];
#ifdef _WIN32
    const char *entero = _fullpath(programa, argv[0], sizeof(programa));
    if (entero && !strstr(programa, ".exe"))
    {
        strcat_s(programa, sizeof(programa), ".exe");
    }
#else
    char *entero = realpath(argv[0], NULL); /* Flawfinder: ignore */
    snprintf(programa, sizeof(programa), "%s", entero ? entero : argv[0]);
    free(entero);
#endif
    g_programa = programa;
    if (!entorno_abrir("dos_procesos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_tres_procesos_escriben_a_la_vez);
    RUN_TEST(test_base_bloqueada_avisa_y_no_guarda_a_medias);
    RUN_TEST(test_la_app_espera_a_que_se_libere);
    RUN_TEST(test_lectura_ve_una_foto_estable);
    RUN_TEST(test_copia_de_seguridad_con_otra_conexion_escribiendo);
    RUN_TEST(test_segunda_apertura_no_dana_a_la_primera);
    entorno_cerrar();
    return UNITY_END();
}
