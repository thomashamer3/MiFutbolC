/* analisis.c por dentro: datos nulos de bases viejas, consultas que fallan, parametros invalidos
 * y los limites del comparador. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "settings.h"
#include "utils.h"
#include <sqlite3.h>
#include <stdlib.h>
#include <string.h>

static char *falso_get_user_name(void)
{
    if (FALLA(get_user_name))
    {
        return NULL;
    }
    if (FALLA(nombre_vacio))
    {
        return calloc(1, 1);
    }
    return get_user_name();
}

static int g_sin_memoria;

static void *falso_malloc(size_t n)
{
    return g_sin_memoria ? NULL : malloc(n);
}

static int falso_sqlite3_exec(sqlite3 *base, const char *sql, int (*cb)(void *, int, char **, char **),
                              void *ctx, char **err)
{
    return FALLA(sqlite3_exec) ? SQLITE_BUSY : sqlite3_exec(base, sql, cb, ctx, err);
}

#define get_user_name falso_get_user_name
#define malloc falso_malloc
#define sqlite3_exec falso_sqlite3_exec
#include "../../analisis.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef get_user_name
#undef malloc
#undef sqlite3_exec

static int g_res;
static Estadisticas g_ultimos;
static Estadisticas g_generales;

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static void sembrar(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte'), (2, 'Sur');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "resultado) VALUES(1, 1, '2026-01-02 10:00', 2, 1, 1, 1),"
                "(2, 1, '2026-02-02 10:00', 0, 0, 1, 3)");
}

static void quimica(void)
{
    TEST_ASSERT_TRUE(asegurar_tabla_quimica_jugador_estadistica());
    entorno_sql("INSERT INTO quimica_jugador_estadistica(id, partido_id, jugador, posicion) "
                "VALUES(1, 1, 'Beto', 'Arco')");
}

void setUp(void)
{
    g_falla = NULL;
    g_sin_memoria = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    g_falla = NULL;
    g_sin_memoria = 0;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void migrar(void)
{
    g_res = migrar_columna_duplicable("ALTER TABLE camiseta ADD COLUMN nueva_de_prueba TEXT");
}

static void test_migrar_una_columna(void)
{
    mono_guion(migrar, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    mono_guion(migrar, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_FALSE(contiene("Error al actualizar"));
    g_falla = "sqlite3_exec";
    mono_guion(migrar, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("Error al actualizar tabla de quimica: desconocido"));
}

static void motivar(void)
{
    mensaje_motivacional(&g_ultimos, &g_generales);
}

static const char *mensaje(double goles, double rendimiento)
{
    g_ultimos.avg_goles = goles;
    g_ultimos.avg_rendimiento = rendimiento;
    mono_guion(motivar, "");
    if (contiene("racha ascendente"))
    {
        return "sube";
    }
    if (contiene("No te desanimes"))
    {
        return "baja";
    }
    return contiene("manteniendo el nivel") ? "igual" : "?";
}

static void test_mensaje_segun_la_diferencia(void)
{
    g_generales.avg_goles = 2;
    g_generales.avg_rendimiento = 5;
    TEST_ASSERT_EQUAL_STRING("sube", mensaje(2.6, 5.6));
    TEST_ASSERT_EQUAL_STRING("igual", mensaje(2.5, 5.6));
    TEST_ASSERT_EQUAL_STRING("igual", mensaje(2.6, 5.5));
    TEST_ASSERT_EQUAL_STRING("baja", mensaje(1.4, 5));
    TEST_ASSERT_EQUAL_STRING("baja", mensaje(2, 4.4));
    TEST_ASSERT_EQUAL_STRING("igual", mensaje(1.5, 4.5));
}

static void test_partidos_sin_fecha_de_una_base_vieja(void)
{
    entorno_sql("CREATE TEMP TABLE partido(id INTEGER, fecha_hora TEXT, goles INTEGER, "
                "asistencias INTEGER, resultado INTEGER, rendimiento_general INTEGER);"
                "INSERT INTO partido(id, goles, asistencias, resultado) VALUES(4, 1, 0, 1)");
    mono_guion(listar_partidos_para_quimica, "");
    TEST_ASSERT_TRUE(contiene("ID:4 | N/A | G:1 A:0"));
    mono_guion(calcular_progreso_total, "\n");
    TEST_ASSERT_TRUE(contiene("Periodo: N/A - N/A"));
    TEST_ASSERT_TRUE(contiene("Total de partidos: 1"));
}

static void test_dupla_sin_nombre_de_usuario(void)
{
    sembrar();
    quimica();
    entorno_sql("INSERT INTO usuario(id, nombre) VALUES(1, 'Ana')");
    mono_guion(mostrar_mejor_quimica_jugadores, "\n");
    TEST_ASSERT_TRUE(contiene("Ana + Beto"));
    g_falla = "get_user_name";
    mono_guion(mostrar_mejor_quimica_jugadores, "\n");
    TEST_ASSERT_TRUE(contiene("Usuario + Beto"));
    g_falla = "nombre_vacio";
    mono_guion(mostrar_mejor_quimica_jugadores, "\n");
    TEST_ASSERT_TRUE(contiene("Usuario + Beto"));
    g_sin_memoria = 1;
    mono_guion(mostrar_mejor_quimica_jugadores, "\n");
    TEST_ASSERT_TRUE(contiene("N/A + Beto"));
}

static void test_dupla_de_jugadores_sin_nombre(void)
{
    sembrar();
    entorno_sql("CREATE TEMP TABLE equipo(id INTEGER, partido_id INTEGER);"
                "CREATE TEMP TABLE jugador(id INTEGER, equipo_id INTEGER, nombre TEXT);"
                "INSERT INTO equipo VALUES(1, 1);"
                "INSERT INTO jugador(id, equipo_id) VALUES(1, 1), (2, 1)");
    mono_guion(mostrar_mejor_quimica_jugadores, "\n");
    TEST_ASSERT_TRUE(contiene("N/A + N/A"));
}

static void test_listar_una_estadistica_sin_datos(void)
{
    entorno_sql("CREATE TEMP TABLE quimica_jugador_estadistica(id INTEGER, partido_id INTEGER, "
                "jugador TEXT, companero_asistido TEXT, posicion TEXT, goles INTEGER, "
                "asistencias_al_usuario INTEGER, asistencias_del_usuario INTEGER, rating INTEGER);"
                "INSERT INTO quimica_jugador_estadistica(id, partido_id) VALUES(9, 77)");
    mono_guion(listar_estadisticas_quimica_jugador, "\n");
    TEST_ASSERT_TRUE(contiene("ID:9 | P:77 (N/A) | N/A | N/A |"));
}

#define DATOS_NUEVOS "Caro\nAla\n1\n1\n1\n7\n\n"

static void editar(const char *guion)
{
    mono_guion(editar_estadistica_quimica_jugador, guion);
    TEST_ASSERT_EQUAL_STRING("Beto",
                             entorno_texto("SELECT jugador FROM quimica_jugador_estadistica"));
}

static void test_editar_sin_elegir_partido_o_con_la_base_ocupada(void)
{
    sembrar();
    quimica();
    editar("\n1\n0\n" DATOS_NUEVOS);
    TEST_ASSERT_FALSE(contiene("actualizada"));
    TEST_ASSERT_FALSE(contiene("Nombre del companero"));
    mock_base_fallar_sql("UPDATE quimica_jugador_estadistica");
    editar("\n1\n1\n" DATOS_NUEVOS "\n");
    TEST_ASSERT_TRUE(contiene("Error al consultar la base de datos."));
    mock_base_fallar_sql(NULL);
    entorno_sql("CREATE TEMP TRIGGER no_cambiar BEFORE UPDATE ON quimica_jugador_estadistica "
                "BEGIN SELECT RAISE(ABORT, 'no'); END");
    editar("\n1\n1\n" DATOS_NUEVOS "\n");
    TEST_ASSERT_TRUE(contiene("No se pudo actualizar la estadistica."));
}

static void test_una_estadistica_que_no_se_puede_borrar(void)
{
    sembrar();
    quimica();
    entorno_sql("CREATE TEMP TRIGGER no_borrar BEFORE DELETE ON quimica_jugador_estadistica "
                "BEGIN SELECT RAISE(ABORT, 'no'); END");
    mono_guion(eliminar_estadistica_quimica_jugador, "\n1\ns\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo eliminar la estadistica."));
    TEST_ASSERT_FALSE(contiene("eliminada correctamente"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM quimica_jugador_estadistica"));
}

static void test_parametros_de_metricas_invalidos(void)
{
    sqlite3_stmt *stmt;
    ParametroMetricas entero = {METRICAS_PARAM_INT, 3, NULL};
    ParametroMetricas texto = {METRICAS_PARAM_TEXT, 0, NULL};
    ParametroMetricas malo = {(TipoParametroMetricas)99, 0, NULL};
    TEST_ASSERT_TRUE(preparar_stmt(&stmt, "SELECT ?"));
    TEST_ASSERT_EQUAL_INT(SQLITE_MISUSE, enlazar_parametro_metricas(NULL, 1, &entero));
    TEST_ASSERT_EQUAL_INT(SQLITE_MISUSE, enlazar_parametro_metricas(stmt, 1, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_MISUSE, enlazar_parametro_metricas(stmt, 1, &malo));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, enlazar_parametro_metricas(stmt, 1, &texto));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    TEST_ASSERT_EQUAL_INT(SQLITE_TEXT, sqlite3_column_type(stmt, 0));
    sqlite3_finalize(stmt);

    MetricasComparacion m = {.partidos = 8};
    calcular_metricas_preparadas(NULL, "SELECT 1", NULL, 0);
    calcular_metricas_preparadas(&m, NULL, NULL, 0);
    calcular_metricas_preparadas(&m, "SELECT 1", NULL, -1);
    TEST_ASSERT_EQUAL_INT(8, m.partidos);
    calcular_metricas_preparadas(&m, "SELECT 5, 1, 1, 1 WHERE ? IS NULL", &malo, 1);
    TEST_ASSERT_EQUAL_INT(0, m.partidos);
}

static void comparar_sin_consultas(void)
{
    ConsultaMetricas c = {"SELECT 1", NULL, 0, "a"};
    comparar_y_mostrar_metricas_preparadas(NULL, &c);
    comparar_y_mostrar_metricas_preparadas(&c, NULL);
}

static void comparar_canchas(void)
{
    comparar_entidades_por_tabla("COMPARADOR", "cancha", "Cancha", "A", "B");
}

static void test_comparar_lo_que_no_se_puede(void)
{
    sembrar();
    mono_guion(comparar_sin_consultas, "\n");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    mono_guion(comparar_canchas, "1\n2\n\n");
    TEST_ASSERT_TRUE(contiene("Sur"));
    TEST_ASSERT_FALSE(contiene("COMPARACION:"));
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(2, 'Azul')");
    mono_guion(comparar_camisetas, "1\n0\n");
    TEST_ASSERT_TRUE(contiene("Azul"));
    TEST_ASSERT_FALSE(contiene("COMPARACION:"));
}

static void test_valores_de_condicion_fuera_de_rango_o_repetidos(void)
{
    mono_guion(comparar_condiciones, "1\n-1\n1\n0\n3\n1\n1\n0\n2\n\n");
    TEST_ASSERT_TRUE(contiene("Valores invalidos. Rango permitido: 0 a 2."));
    TEST_ASSERT_TRUE(contiene("Los valores deben ser diferentes."));
    TEST_ASSERT_TRUE(contiene("COMPARACION: Clima 0 vs Clima 2"));
    mono_guion(comparar_condiciones, "2\n0\n7\n7\n0\n6\n-1\n6\n0\n\n");
    TEST_ASSERT_TRUE(contiene("COMPARACION: Dia 6 vs Dia 0"));
    const char *aviso = strstr(mono_salida(), "Rango permitido: 0 a 6.");
    for (int i = 0; i < 2; i++)
    {
        TEST_ASSERT_NOT_NULL(aviso);
        aviso = strstr(aviso + 1, "Rango permitido: 0 a 6.");
    }
    TEST_ASSERT_NOT_NULL(aviso);
}

static void test_nombre_de_mes_fuera_de_rango(void)
{
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", mes_to_text(0));
    TEST_ASSERT_EQUAL_STRING("Enero", mes_to_text(1));
    TEST_ASSERT_EQUAL_STRING("Diciembre", mes_to_text(12));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", mes_to_text(13));
}

static void test_los_meses_no_pasan_del_maximo_pedido(void)
{
    sembrar();
    EstadisticasMensuales stats[2] = {{0}, {.mes = 99}};
    TEST_ASSERT_EQUAL_INT(1, calcular_estadisticas_mensuales(stats, 1, "goles"));
    TEST_ASSERT_EQUAL_INT(2, stats[0].mes);
    TEST_ASSERT_EQUAL_INT(99, stats[1].mes);
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_analisis"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_migrar_una_columna);
    RUN_TEST(test_mensaje_segun_la_diferencia);
    RUN_TEST(test_partidos_sin_fecha_de_una_base_vieja);
    RUN_TEST(test_dupla_sin_nombre_de_usuario);
    RUN_TEST(test_dupla_de_jugadores_sin_nombre);
    RUN_TEST(test_listar_una_estadistica_sin_datos);
    RUN_TEST(test_editar_sin_elegir_partido_o_con_la_base_ocupada);
    RUN_TEST(test_una_estadistica_que_no_se_puede_borrar);
    RUN_TEST(test_parametros_de_metricas_invalidos);
    RUN_TEST(test_comparar_lo_que_no_se_puede);
    RUN_TEST(test_valores_de_condicion_fuera_de_rango_o_repetidos);
    RUN_TEST(test_nombre_de_mes_fuera_de_rango);
    RUN_TEST(test_los_meses_no_pasan_del_maximo_pedido);
    entorno_cerrar();
    return UNITY_END();
}
