/*
 * Tests de filtros.c: aplica filtros avanzados sobre partido y navega los menus
 * de filtros por guiones fijos.
 *
 * Cubre:
 *   - aplicar_filtros_partidos: filtro vacio (con y sin partidos), por
 *     resultado (victoria, empate, sin coincidencias), por fecha desde,
 *     por fecha hasta, rango de fechas, rango invertido, combinado
 *     resultado+fecha y flag activo con valor vacio.
 *   - menu_filtros_avanzados: opcion 0 (volver), opcion 1 (busqueda por
 *     filtros sin filtro, por resultado, por derrota, por fecha desde) y
 *     opcion 2 (estadisticas filtradas con y sin fecha desde).
 */

#include "unity/unity.h"
#include "filtros.h"
#include "helpers/entorno.h"
#include "compat_port.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"

#include <string.h>

static FiltrosBusqueda g_filtro;
static int g_retorno;

static void envoltura_aplicar(void)
{
    g_retorno = aplicar_filtros_partidos(&g_filtro);
}

static int salida_contiene(const char *texto)
{
    const char *s = mono_salida();
    return s != NULL && strstr(s, texto) != NULL;
}

static void sembrar_partidos_base(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha Uno')");
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (2, 'Cancha Dos')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Titular')");

    entorno_sql(
        "INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, resultado) "
        "VALUES (1, 1, '2024-01-10 10:00', 2, 1, 1, 1)");
    entorno_sql(
        "INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, resultado) "
        "VALUES (2, 1, '2024-02-15 15:30', 0, 0, 1, 2)");
    entorno_sql(
        "INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, resultado) "
        "VALUES (3, 2, '2024-03-20 20:00', 1, 2, 1, 3)");
    entorno_sql(
        "INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, resultado) "
        "VALUES (4, 1, '2024-04-01 10:00', 3, 0, 1, 1)");
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    memset(&g_filtro, 0, sizeof(g_filtro));
    g_retorno = -1;
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

static void test_filtro_vacio_devuelve_todos(void)
{
    sembrar_partidos_base();
    mono_guion(envoltura_aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(4, g_retorno);
    TEST_ASSERT_TRUE(salida_contiene("Total: 4 partidos encontrados."));
}

static void test_filtro_vacio_sin_partidos(void)
{
    mono_guion(envoltura_aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_retorno);
    TEST_ASSERT_FALSE(salida_contiene("Total:"));
}

static void test_filtro_resultado_victoria(void)
{
    sembrar_partidos_base();
    g_filtro.usar_resultado = 1;
    g_filtro.resultado = 1;
    mono_guion(envoltura_aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(2, g_retorno);
    TEST_ASSERT_TRUE(salida_contiene("Total: 2 partidos encontrados."));
}

static void test_filtro_resultado_empate(void)
{
    sembrar_partidos_base();
    g_filtro.usar_resultado = 1;
    g_filtro.resultado = 2;
    mono_guion(envoltura_aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(1, g_retorno);
    TEST_ASSERT_TRUE(salida_contiene("Total: 1 partidos encontrados."));
}

static void test_filtro_resultado_sin_coincidencias(void)
{
    sembrar_partidos_base();
    g_filtro.usar_resultado = 1;
    g_filtro.resultado = 0;
    mono_guion(envoltura_aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_retorno);
    TEST_ASSERT_FALSE(salida_contiene("Total:"));
}

static void test_filtro_fecha_desde(void)
{
    sembrar_partidos_base();
    g_filtro.usar_fecha_desde = 1;
    strcpy_s(g_filtro.fecha_desde, sizeof(g_filtro.fecha_desde), "2024-02-15");
    mono_guion(envoltura_aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(3, g_retorno);
    TEST_ASSERT_TRUE(salida_contiene("Total: 3 partidos encontrados."));
}

static void test_filtro_fecha_hasta(void)
{
    sembrar_partidos_base();
    g_filtro.usar_fecha_hasta = 1;
    strcpy_s(g_filtro.fecha_hasta, sizeof(g_filtro.fecha_hasta), "2024-02-28");
    mono_guion(envoltura_aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(2, g_retorno);
    TEST_ASSERT_TRUE(salida_contiene("Total: 2 partidos encontrados."));
}

static void test_filtro_rango_fechas(void)
{
    sembrar_partidos_base();
    g_filtro.usar_fecha_desde = 1;
    g_filtro.usar_fecha_hasta = 1;
    strcpy_s(g_filtro.fecha_desde, sizeof(g_filtro.fecha_desde), "2024-02-01");
    strcpy_s(g_filtro.fecha_hasta, sizeof(g_filtro.fecha_hasta), "2024-03-31");
    mono_guion(envoltura_aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(2, g_retorno);
}

static void test_filtro_rango_invertido_devuelve_cero(void)
{
    sembrar_partidos_base();
    g_filtro.usar_fecha_desde = 1;
    g_filtro.usar_fecha_hasta = 1;
    strcpy_s(g_filtro.fecha_desde, sizeof(g_filtro.fecha_desde), "2024-06-01");
    strcpy_s(g_filtro.fecha_hasta, sizeof(g_filtro.fecha_hasta), "2024-05-01");
    mono_guion(envoltura_aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_retorno);
}

static void test_filtro_combinado_resultado_y_fecha(void)
{
    sembrar_partidos_base();
    g_filtro.usar_resultado = 1;
    g_filtro.resultado = 1;
    g_filtro.usar_fecha_desde = 1;
    strcpy_s(g_filtro.fecha_desde, sizeof(g_filtro.fecha_desde), "2024-04-01");
    mono_guion(envoltura_aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(1, g_retorno);
    TEST_ASSERT_TRUE(salida_contiene("Total: 1 partidos encontrados."));
}

static void test_filtro_flag_vacio_no_filtra(void)
{
    sembrar_partidos_base();
    g_filtro.usar_fecha_desde = 1;
    g_filtro.fecha_desde[0] = '\0';
    g_filtro.usar_resultado = 1;
    g_filtro.resultado = 1;
    mono_guion(envoltura_aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(2, g_retorno);
}

static void test_menu_filtros_avanzados_volver(void)
{
    mono_guion(menu_filtros_avanzados, "0\n");
    TEST_ASSERT_TRUE(salida_contiene("Busqueda por Filtros"));
}

static void test_menu_filtros_avanzados_sin_filtros(void)
{
    sembrar_partidos_base();
    mono_guion(menu_filtros_avanzados, "1\n0\n\n0\n");
    TEST_ASSERT_TRUE(salida_contiene("Total: 4 partidos encontrados."));
}

static void test_menu_filtros_avanzados_con_resultado(void)
{
    sembrar_partidos_base();
    mono_guion(menu_filtros_avanzados, "1\n3\n1\n0\n\n0\n");
    TEST_ASSERT_TRUE(salida_contiene("Total: 2 partidos encontrados."));
}

static void test_menu_filtros_avanzados_derrota(void)
{
    sembrar_partidos_base();
    mono_guion(menu_filtros_avanzados, "1\n3\n3\n0\n\n0\n");
    TEST_ASSERT_TRUE(salida_contiene("Total: 1 partidos encontrados."));
}

static void test_menu_filtros_avanzados_fecha_desde(void)
{
    sembrar_partidos_base();
    mono_guion(menu_filtros_avanzados, "1\n1\n2024-02-01\n0\n\n0\n");
    TEST_ASSERT_TRUE(salida_contiene("Total: 3 partidos encontrados."));
}

static void test_menu_estadisticas_con_fecha(void)
{
    sembrar_partidos_base();
    mono_guion(menu_filtros_avanzados, "2\n1\n2024-04-01\n\n0\n");
    TEST_ASSERT_TRUE(salida_contiene("Total partidos: 1"));
}

static void test_menu_estadisticas_sin_fecha(void)
{
    sembrar_partidos_base();
    mono_guion(menu_filtros_avanzados, "2\n2\n\n\n0\n");
    TEST_ASSERT_TRUE(salida_contiene("Total partidos: 1"));
}

int main(void)
{
    if (!entorno_abrir("filtros"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_filtro_vacio_devuelve_todos);
    RUN_TEST(test_filtro_vacio_sin_partidos);
    RUN_TEST(test_filtro_resultado_victoria);
    RUN_TEST(test_filtro_resultado_empate);
    RUN_TEST(test_filtro_resultado_sin_coincidencias);
    RUN_TEST(test_filtro_fecha_desde);
    RUN_TEST(test_filtro_fecha_hasta);
    RUN_TEST(test_filtro_rango_fechas);
    RUN_TEST(test_filtro_rango_invertido_devuelve_cero);
    RUN_TEST(test_filtro_combinado_resultado_y_fecha);
    RUN_TEST(test_filtro_flag_vacio_no_filtra);
    RUN_TEST(test_menu_filtros_avanzados_volver);
    RUN_TEST(test_menu_filtros_avanzados_sin_filtros);
    RUN_TEST(test_menu_filtros_avanzados_con_resultado);
    RUN_TEST(test_menu_filtros_avanzados_derrota);
    RUN_TEST(test_menu_filtros_avanzados_fecha_desde);
    RUN_TEST(test_menu_estadisticas_con_fecha);
    RUN_TEST(test_menu_estadisticas_sin_fecha);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
