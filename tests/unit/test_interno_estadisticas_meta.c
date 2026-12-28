/* estadisticas_meta.c por dentro: valores nulos, partidos atipicos y grupos de clima sin datos. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"

#include "../../estadisticas_meta.c" // NOSONAR: es la forma de llegar a sus funciones static

static const char *g_sql;
static ClimaRealGrupo g_grupos[2];

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static void rendimientos(int primero, int cantidad, int valor)
{
    for (int id = primero; id < primero + cantidad; id++)
    {
        char sql[300];
        snprintf(sql, sizeof(sql),
                 "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                 "rendimiento_general, resultado) VALUES(%d, 1, '2026-01-01 10:00', 0, 0, 1, %d, 1)",
                 id, valor);
        entorno_sql(sql);
    }
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte')");
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_resultado_desconocido(void)
{
    TEST_ASSERT_EQUAL_STRING("Victoria", resultado_a_texto(1));
    TEST_ASSERT_EQUAL_STRING("Empate", resultado_a_texto(2));
    TEST_ASSERT_EQUAL_STRING("Derrota", resultado_a_texto(3));
    TEST_ASSERT_EQUAL_STRING("Desconocido", resultado_a_texto(0));
}

static void consulta(void)
{
    query("Titulo", g_sql);
}

static void test_cada_tipo_de_valor_se_muestra(void)
{
    g_sql = "SELECT NULL";
    mono_guion(consulta, "");
    TEST_ASSERT_TRUE(contiene("Titulo                         : N/A"));
    g_sql = "SELECT 'hola'";
    mono_guion(consulta, "");
    TEST_ASSERT_TRUE(contiene("Titulo                         : hola"));
    g_sql = "SELECT NULL, 7";
    mono_guion(consulta, "");
    TEST_ASSERT_TRUE(contiene("Desconocido                    : 7"));
}

#define ALTOS "excepcionalmente alto (+2 desviaciones)"
#define BAJOS "excepcionalmente bajo (-2 desviaciones)"

static void en_orden(const char *const partes[], int cuantas)
{
    const char *desde = mono_salida();
    for (int i = 0; i < cuantas; i++)
    {
        desde = strstr(desde, partes[i]);
        TEST_ASSERT_NOT_NULL_MESSAGE(desde, partes[i]);
        desde += strlen(partes[i]);
    }
}

/* Los bajos salian primero, bajo el titulo de los altos. */
static void test_atipicos_altos_y_bajos(void)
{
    rendimientos(1, 20, 5);
    rendimientos(30, 1, 10);
    rendimientos(31, 1, 0);
    mono_guion(mostrar_partidos_outliers, "\n");
    en_orden((const char *const[]){ALTOS, "Partido ID: 30, Fecha: 2026-01-01 10:00, Rendimiento: 10,",
                                   BAJOS, "Partido ID: 31, Fecha: 2026-01-01 10:00, Rendimiento: 0,"}, 4);
    TEST_ASSERT_FALSE(contiene("Partido ID: 1,"));
    TEST_ASSERT_FALSE(contiene("No se encontraron"));
}

static void test_solo_atipicos_altos(void)
{
    rendimientos(1, 20, 5);
    rendimientos(30, 1, 10);
    mono_guion(mostrar_partidos_outliers, "\n");
    const char *bajos = strstr(mono_salida(), "excepcionalmente bajo (-2 desviaciones)");
    TEST_ASSERT_NOT_NULL(bajos);
    TEST_ASSERT_NULL(strstr(bajos + 1, "excepcionalmente bajo"));
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Partido ID: 30,") < bajos);
    TEST_ASSERT_NOT_NULL(strstr(bajos, "No se encontraron partidos atipicos bajos."));
    TEST_ASSERT_FALSE(contiene("No se encontraron partidos atipicos altos."));
}

static void test_solo_atipicos_bajos(void)
{
    rendimientos(1, 20, 5);
    rendimientos(31, 1, 0);
    mono_guion(mostrar_partidos_outliers, "\n");
    en_orden((const char *const[]){ALTOS, "No se encontraron partidos atipicos altos.", BAJOS,
                                   "Partido ID: 31,"}, 4);
    TEST_ASSERT_FALSE(contiene("No se encontraron partidos atipicos bajos."));
}

static void test_un_grupo_de_clima_fuera_de_rango_se_descarta(void)
{
    ClimaRealGrupo grupos[3] = {{0}};
    TEST_ASSERT_TRUE(cargar_grupos_clima_real(
                         "SELECT column1, 4, 0, 0, 0, 0, 0, 0, 0, 0 FROM (VALUES(-1),(2),(1)) "
                         "WHERE ?1 = 0",
                         grupos, 2, 0));
    TEST_ASSERT_EQUAL_INT(0, grupos[0].partidos);
    TEST_ASSERT_EQUAL_INT(4, grupos[1].partidos);
    TEST_ASSERT_EQUAL_INT(0, grupos[2].partidos);
}

static void test_mejor_clima_con_empates(void)
{
    ClimaRealGrupo g[3] =
    {
        {.partidos = 3, .con_rendimiento = 3, .rendimiento_promedio = 7},
        {.partidos = 4, .con_rendimiento = 4, .rendimiento_promedio = 7},
        {.partidos = 4, .con_rendimiento = 4, .rendimiento_promedio = 7},
    };
    const ClimaRealGrupo *mejor = NULL;
    elegir_mejor_clima_real(g, 3, &mejor);
    TEST_ASSERT_EQUAL_PTR(&g[1], mejor);
}

static void imprimir(void)
{
    imprimir_grupos_clima_real("Grupo", g_grupos, 2);
}

static void test_grupos_sin_datos(void)
{
    memset(g_grupos, 0, sizeof(g_grupos));
    mono_guion(imprimir, "");
    TEST_ASSERT_TRUE(contiene("Sin datos para este grupo."));
    g_grupos[1].etiqueta = "Seco";
    g_grupos[1].partidos = 2;
    mono_guion(imprimir, "");
    TEST_ASSERT_TRUE(contiene("Seco                        2     N/A     N/A     N/A     N/A"));
    TEST_ASSERT_FALSE(contiene("Sin datos"));
}

static void test_sin_partidos_suficientes_no_hay_mejor_condicion(void)
{
    rendimientos(1, 1, 8);
    entorno_sql("UPDATE partido SET weather_code = 0, precip_mm = 0, wind_kmh = 1");
    mono_guion(mostrar_rendimiento_por_clima_real, "\n");
    TEST_ASSERT_TRUE(contiene("Tu mejor condicion: sin datos suficientes (hace falta un grupo con al "
                              "menos 3 partidos)."));
}

static void test_tendencia_con_datos_de_una_base_vieja(void)
{
    entorno_sql("CREATE TEMP TABLE partido(id INTEGER, fecha_hora TEXT, rendimiento_general "
                "INTEGER, goles INTEGER, asistencias INTEGER, resultado INTEGER);"
                "INSERT INTO partido VALUES(8, NULL, 6, 1, 2, 4)");
    mono_guion(mostrar_tendencia_rendimiento_sparkline, "\n");
    TEST_ASSERT_TRUE(contiene("#8  | G:1 A:2 | R:6 ?"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_estadisticas_meta"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_resultado_desconocido);
    RUN_TEST(test_cada_tipo_de_valor_se_muestra);
    RUN_TEST(test_atipicos_altos_y_bajos);
    RUN_TEST(test_solo_atipicos_altos);
    RUN_TEST(test_solo_atipicos_bajos);
    RUN_TEST(test_un_grupo_de_clima_fuera_de_rango_se_descarta);
    RUN_TEST(test_mejor_clima_con_empates);
    RUN_TEST(test_grupos_sin_datos);
    RUN_TEST(test_sin_partidos_suficientes_no_hay_mejor_condicion);
    RUN_TEST(test_tendencia_con_datos_de_una_base_vieja);
    entorno_cerrar();
    return UNITY_END();
}
