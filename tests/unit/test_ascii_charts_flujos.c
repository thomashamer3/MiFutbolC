/*
 * Tests de ascii_charts.c: minigraficos (constantes e interpolados) y
 * chart_min/chart_max.
 *
 */

#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "ascii_charts.h"
#include <math.h>
#include <string.h>

#define BLOCK_U5 "\xe2\x96\x85"

static const double *g_valores = NULL;
static int g_cantidad = 0;
static int g_param1 = 0;

static void ejecutar_minigrafico(void)
{
    dibujar_minigrafico(g_valores, g_cantidad, g_param1);
}

static const char *dibujar_con_guion_vacio(void (*accion)(void))
{
    MonoFin fin = mono_guion(accion, "");
    TEST_ASSERT_EQUAL_INT((int)MONO_OK, (int)fin);
    const char *salida = mono_salida();
    TEST_ASSERT_TRUE(salida != NULL);
    return salida;
}

static void afirmar_sin_salida(void (*accion)(void))
{
    MonoFin fin = mono_guion(accion, "");
    TEST_ASSERT_EQUAL_INT((int)MONO_OK, (int)fin);
    const char *salida = mono_salida();
    TEST_ASSERT_TRUE(salida == NULL || salida[0] == '\0');
}

static int contar_subcadena(const char *texto, const char *aguja)
{
    int total = 0;
    size_t largo = strlen(aguja);
    const char *p = texto;
    while ((p = strstr(p, aguja)) != NULL)
    {
        total++;
        p += largo;
    }
    return total;
}

/* Cada tramo del grafico de lineas se dibuja segun suba, baje o se mantenga. */
static void ejecutar_lineas(void)
{
    static const double sube_baja[] = {0, 10, 0};
    static const double plano[] = {5, 5, 5};
    dibujar_grafico_lineas(sube_baja, 3, "PICO", 13, 7);
    dibujar_grafico_lineas(plano, 3, "PLANO", 5, 3);
}

static void test_lineas_dibuja_subidas_y_bajadas(void)
{
    const char *salida = dibujar_con_guion_vacio(ejecutar_lineas);
    TEST_ASSERT_NOT_NULL(strstr(salida, "10.0 |       *      "));
    TEST_ASSERT_NOT_NULL(strstr(salida, "0.0 | *           *"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "/ \\"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "*-*-*"));
}

/* ---------------------------------------------------------------
 * chart_min / chart_max
 * --------------------------------------------------------------- */

void test_chart_min_max_valores(void)
{
    const double valores[] = {3.5, -2.0, 8.25, 8.25, 0.0};
    const double unico[] = {4.25};

    TEST_ASSERT_TRUE(fabs(chart_min(valores, 5) - (-2.0)) < 1e-12);
    TEST_ASSERT_TRUE(fabs(chart_max(valores, 5) - 8.25) < 1e-12);
    TEST_ASSERT_TRUE(fabs(chart_min(unico, 1) - 4.25) < 1e-12);
    TEST_ASSERT_TRUE(fabs(chart_max(unico, 1) - 4.25) < 1e-12);
}

void test_chart_min_max_vacio(void)
{
    const double valores[] = {1.0, 2.0};

    TEST_ASSERT_TRUE(fabs(chart_min(NULL, 3) - 0.0) < 1e-12);
    TEST_ASSERT_TRUE(fabs(chart_min(valores, 0) - 0.0) < 1e-12);
    TEST_ASSERT_TRUE(fabs(chart_min(valores, -4) - 0.0) < 1e-12);
    TEST_ASSERT_TRUE(fabs(chart_max(NULL, 3) - 0.0) < 1e-12);
    TEST_ASSERT_TRUE(fabs(chart_max(valores, 0) - 0.0) < 1e-12);
    TEST_ASSERT_TRUE(fabs(chart_max(valores, -4) - 0.0) < 1e-12);
}

/* ---------------------------------------------------------------
 * Histograma
 * --------------------------------------------------------------- */

/* ---------------------------------------------------------------
 * Grafico de pastel
 * --------------------------------------------------------------- */

/* ---------------------------------------------------------------
 * Minigrafico (sparkline)
 * --------------------------------------------------------------- */

void test_minigrafico_sin_variacion(void)
{
    /* Todos iguales -> un caracter repetido width veces: '~' o bloque 4. */
    static const double valores[] = {5.0, 5.0, 5.0, 5.0};
    g_valores = valores;
    g_cantidad = 4;
    g_param1 = 4;

    const char *s = dibujar_con_guion_vacio(ejecutar_minigrafico);

    int c_tilde = contar_subcadena(s, "~");
    int c_block = contar_subcadena(s, BLOCK_U5);
    TEST_ASSERT_TRUE(c_tilde == 4 || c_block == 4);
}

void test_minigrafico_interpolado(void)
{
    /* {0,7} en 8 columnas: niveles 0..7 dan "_.,-=+*#" (ASCII) o la escalera
     * de bloques Unicode (U+2581..U+2588). */
    static const double valores[] = {0.0, 7.0};
    g_valores = valores;
    g_cantidad = 2;
    g_param1 = 8;

    const char *s = dibujar_con_guion_vacio(ejecutar_minigrafico);

    static const char *ladder_u =
        "\xe2\x96\x81\xe2\x96\x82\xe2\x96\x83\xe2\x96\x84"
        "\xe2\x96\x85\xe2\x96\x86\xe2\x96\x87\xe2\x96\x88";

    TEST_ASSERT_TRUE(strstr(s, "_.,-=+*#") != NULL
                     || strstr(s, ladder_u) != NULL);
}

void test_minigrafico_datos_invalidos(void)
{
    static const double valores[] = {1.0, 2.0};

    g_valores = NULL;
    g_cantidad = 2;
    g_param1 = 5;
    afirmar_sin_salida(ejecutar_minigrafico);

    g_valores = valores;
    g_cantidad = 0;
    afirmar_sin_salida(ejecutar_minigrafico);

    g_cantidad = 2;
    g_param1 = 0;
    afirmar_sin_salida(ejecutar_minigrafico);
}

/* ---------------------------------------------------------------
 * Setup / teardown / main
 * --------------------------------------------------------------- */

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

int main(void)
{
    if (!entorno_abrir("ascii_charts_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_lineas_dibuja_subidas_y_bajadas);
    RUN_TEST(test_chart_min_max_valores);
    RUN_TEST(test_chart_min_max_vacio);
    RUN_TEST(test_minigrafico_sin_variacion);
    RUN_TEST(test_minigrafico_interpolado);
    RUN_TEST(test_minigrafico_datos_invalidos);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
