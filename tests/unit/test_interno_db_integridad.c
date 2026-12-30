/* db_integridad.c por dentro: errores de integridad y de SQLite, con y sin mensaje. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Cuantas verificaciones seguidas encuentran una fila con error. */
static int g_danadas;
/* Consulta que falla; sin g_mensaje no da el texto del error (sin memoria). */
static const char *g_sin_mensaje;
/* Cuantas de esas consultas salen bien antes de empezar a fallar. */
static int g_saltar;
static const char *g_mensaje;

static int falso_sqlite3_exec(sqlite3 *base, const char *sql, int (*fila)(void *, int, char **, char **),
                              void *ctx, char **error)
{
    if (g_sin_mensaje && strstr(sql, g_sin_mensaje))
    {
        g_saltar--;
        if (g_saltar < 0)
        {
            if (g_mensaje)
            {
                *error = sqlite3_mprintf("%s", g_mensaje);
            }
            return SQLITE_NOMEM;
        }
    }
    if (g_danadas > 0 && fila && strstr(sql, "_check"))
    {
        char texto[] = "indice roto";
        char *argv[] = {texto};
        char *nombres[] = {texto};
        g_danadas--;
        fila(ctx, 1, argv, nombres);
        return SQLITE_OK;
    }
    return sqlite3_exec(base, sql, fila, ctx, error);
}

#define sqlite3_exec falso_sqlite3_exec
#include "../../db_integridad.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef sqlite3_exec

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static void ruta_log(char *ruta, size_t tam)
{
    snprintf(ruta, tam, "%s\\mifutbol_interno_db_integridad.log", get_data_dir());
}

static int en_el_log(const char *parte)
{
    char ruta[1200];
    ruta_log(ruta, sizeof(ruta));
    app_log_close();
    char *log = entorno_leer(ruta, NULL);
    int esta = log && strstr(log, parte);
    free(log);
    return esta;
}

void setUp(void)
{
    g_danadas = 0;
    g_sin_mensaje = NULL;
    g_saltar = 0;
    g_mensaje = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
    char ruta[1200];
    ruta_log(ruta, sizeof(ruta));
    app_log_close();
    remove(ruta);
}

void tearDown(void)
{
    mock_base_fallar_sql(NULL);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static int g_errores;
static int *g_contador;
static char *g_valor;
static char *g_nombre;

static void una_fila(void)
{
    char *argv[] = {g_valor};
    char *nombres[] = {g_nombre};
    callback_integridad(g_contador, 1, argv, nombres);
}

static void una_fila_info(void)
{
    char *argv[] = {g_valor};
    char *nombres[] = {g_nombre};
    callback_info(NULL, 1, argv, nombres);
}

static void test_una_fila_vacia_no_es_un_error(void)
{
    g_errores = 0;
    g_contador = &g_errores;
    g_nombre = "n";
    g_valor = NULL;
    mono_guion(una_fila, "");
    TEST_ASSERT_EQUAL_INT(0, g_errores);
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    g_valor = "mal";
    mono_guion(una_fila, "");
    TEST_ASSERT_EQUAL_INT(1, g_errores);
    g_contador = NULL;
    mono_guion(una_fila, "");
    TEST_ASSERT_TRUE(contiene("[ERROR] mal"));
}

static void test_un_dato_sin_nombre_o_sin_valor_no_se_muestra(void)
{
    g_nombre = NULL;
    g_valor = "1";
    mono_guion(una_fila_info, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    g_nombre = "n";
    g_valor = NULL;
    mono_guion(una_fila_info, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    g_valor = "1";
    mono_guion(una_fila_info, "");
    TEST_ASSERT_TRUE(contiene("  n: 1"));
}

static void sin_titulo(void)
{
    g_errores = ejecutar_pragma("PRAGMA user_version;", NULL, callback_info, NULL);
}

static void test_un_pragma_sin_titulo(void)
{
    mono_guion(sin_titulo, "");
    TEST_ASSERT_EQUAL_INT(1, g_errores);
    TEST_ASSERT_TRUE(contiene("Ejecutando: PRAGMA user_version;"));
    TEST_ASSERT_TRUE(contiene("user_version: "));
}

static void test_la_verificacion_cuenta_los_errores(void)
{
    g_danadas = 1;
    mono_guion(verificar_integridad_rapida, "\n");
    TEST_ASSERT_TRUE(contiene("SE ENCONTRARON 1 ERROR(ES) EN LA VERIFICACION RAPIDA."));
    TEST_ASSERT_FALSE(contiene("sin errores"));
    TEST_ASSERT_TRUE(en_el_log("Quick check FAILED"));
    mono_guion(verificar_integridad_rapida, "\n");
    TEST_ASSERT_TRUE(contiene("Verificacion rapida completada sin errores."));
    TEST_ASSERT_TRUE(en_el_log("Quick check OK"));
}

static void test_reindex_que_soluciona(void)
{
    g_danadas = 1;
    mono_guion(reparar_bd, "\n");
    TEST_ASSERT_TRUE(contiene("[OK] Indices reconstruidos."));
    TEST_ASSERT_TRUE(contiene("REINDEX soluciono los errores de integridad."));
}

static void test_reindex_que_falla_y_errores_que_siguen(void)
{
    g_danadas = 2;
    mock_base_fallar_sql("REINDEX");
    mono_guion(reparar_bd, "\n");
    TEST_ASSERT_TRUE(contiene("[ERROR] REINDEX fallo: database is locked"));
    TEST_ASSERT_TRUE(contiene("Aun hay 1 error(es)."));
    TEST_ASSERT_TRUE(en_el_log("Reparar: errores persistentes"));
    mock_base_fallar_sql(NULL);
    g_danadas = 1;
    g_sin_mensaje = "REINDEX";
    mono_guion(reparar_bd, "\n");
    TEST_ASSERT_TRUE(contiene("[ERROR] REINDEX fallo: desconocido"));
    TEST_ASSERT_TRUE(en_el_log("REINDEX fallo"));
}

static void reparar_hasta_la_segunda_verificacion(void)
{
    g_danadas = 1;
    reparar_bd();
}

static void test_no_poder_volver_a_verificar_no_dice_que_se_soluciono(void)
{
    /* La primera verificacion (fingida) no llega a SQLite: falla la segunda. */
    g_sin_mensaje = "integrity_check";
    g_saltar = 1;
    mono_guion(reparar_hasta_la_segunda_verificacion, "\n");
    TEST_ASSERT_TRUE(contiene("Error al verificar integridad: desconocido"));
    TEST_ASSERT_FALSE(contiene("REINDEX soluciono"));
    TEST_ASSERT_FALSE(contiene("Aun hay"));
    g_saltar = 1;
    g_mensaje = "sin memoria";
    mono_guion(reparar_hasta_la_segunda_verificacion, "\n");
    TEST_ASSERT_TRUE(contiene("Error al verificar integridad: sin memoria"));
    TEST_ASSERT_FALSE(contiene("REINDEX soluciono"));
}

static void test_errores_sin_mensaje(void)
{
    static void (*const acciones[])(void) = {verificar_integridad_bd, analizar_bd, reparar_bd,
                                             mostrar_info_bd, reconstruir_bd
                                            };
    static const char *const sql[] = {"integrity_check", "ANALYZE", "integrity_check", "page_size",
                                      "VACUUM"
                                     };
    static const char *const entradas[] = {"\n", "\n", "\n", "\n", "n\ns\n\n"};
    static const char *const esperado[] = {"Error: desconocido", "ANALYZE fallo: desconocido",
                                           "Error al verificar integridad: desconocido",
                                           "PRAGMA 2 - Error: desconocido",
                                           "VACUUM fallo: desconocido"
                                          };
    for (int i = 0; i < 5; i++)
    {
        g_sin_mensaje = sql[i];
        mono_guion(acciones[i], entradas[i]);
        TEST_ASSERT_TRUE_MESSAGE(contiene(esperado[i]), esperado[i]);
    }
    TEST_ASSERT_TRUE(en_el_log("Error al ejecutar PRAGMA"));
    TEST_ASSERT_TRUE(en_el_log("ANALYZE fallo"));
    TEST_ASSERT_TRUE(en_el_log("VACUUM fallo"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_db_integridad"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_una_fila_vacia_no_es_un_error);
    RUN_TEST(test_un_dato_sin_nombre_o_sin_valor_no_se_muestra);
    RUN_TEST(test_un_pragma_sin_titulo);
    RUN_TEST(test_la_verificacion_cuenta_los_errores);
    RUN_TEST(test_reindex_que_soluciona);
    RUN_TEST(test_reindex_que_falla_y_errores_que_siguen);
    RUN_TEST(test_no_poder_volver_a_verificar_no_dice_que_se_soluciono);
    RUN_TEST(test_errores_sin_mensaje);
    entorno_cerrar();
    return UNITY_END();
}
