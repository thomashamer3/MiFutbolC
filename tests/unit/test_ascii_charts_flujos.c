/*
 * Tests de ascii_charts.c: histogramas (bins, frecuencias, negativos,
 * constantes, tope de bins y datos invalidos), grafico de pastel (porcentajes,
 * total, valores no positivos, sin datos y datos invalidos), minigraficos
 * (constantes e interpolados) y chart_min/chart_max. Los estaticos
 * (sparkline_char, imprimir_fila_histograma, imprimir_fila_pastel) se
 * ejercitan a traves de sus funciones publicas.
 *
 * SOSPECHA: dibujar_histograma: con todos los valores iguales y negativos,
 *   min_val*=0.9 y max_val*=1.1 dejan min_val > max_val (rango negativo) y
 *   los bins se generan con ancho negativo.
 * SOSPECHA: dibujar_grafico_lineas: mismo ajuste con constantes negativas
 *   deja min_val > max_val y etiquetas de eje invertidas.
 * SOSPECHA: dibujar_grafico_lineas: no fuerza width>=2 con count>1; con
 *   width==1 calcular_rows_grafico_lineas divide 0.0/0.0 y castea NaN a int.
 * SOSPECHA: dibujar_minigrafico: con width==1 y count>1 con variacion,
 *   dibujar_sparkline_interpolar divide 0.0/0.0 y castea NaN a int.
 */

#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "ascii_charts.h"
#include <math.h>
#include <string.h>

#define BLOCK_U5 "\xe2\x96\x85"

static const double *g_valores = NULL;
static const char **g_etiquetas = NULL;
static int g_cantidad = 0;
static const char *g_titulo = NULL;
static int g_param1 = 0;
static int g_param2 = 0;

static void ejecutar_histograma(void)
{
    dibujar_histograma(g_valores, g_cantidad, g_param1, g_titulo);
}

static void ejecutar_pastel(void)
{
    dibujar_grafico_pastel(g_valores, g_etiquetas, g_cantidad, g_titulo);
}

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

void test_histograma_bins_uniformes(void)
{
    /* min=1 max=8, bins=4 -> ancho 1.75. Cada bin recibe 2 valores. */
    static const double valores[] = {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0};
    g_valores = valores;
    g_cantidad = 8;
    g_param1 = 4;
    g_titulo = "Histograma uniforme";

    const char *s = dibujar_con_guion_vacio(ejecutar_histograma);

    TEST_ASSERT_TRUE(strstr(s, "Histograma uniforme") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "[1.00, 2.75)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "[2.75, 4.50)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "[4.50, 6.25)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "[6.25, 8.00]") != NULL);
    TEST_ASSERT_EQUAL_INT(4, contar_subcadena(s, "|    2 "));
}

void test_histograma_valores_negativos(void)
{
    /* min=-10 max=10, bins=2 -> ancho 10. -10 va al bin 0; 0 y 10 al bin 1. */
    static const double valores[] = {-10.0, 0.0, 10.0};
    g_valores = valores;
    g_cantidad = 3;
    g_param1 = 2;
    g_titulo = "Histograma negativo";

    const char *s = dibujar_con_guion_vacio(ejecutar_histograma);

    TEST_ASSERT_TRUE(strstr(s, "[-10.00, 0.00)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "[0.00, 10.00]") != NULL);
    TEST_ASSERT_EQUAL_INT(1, contar_subcadena(s, "|    1 "));
    TEST_ASSERT_EQUAL_INT(1, contar_subcadena(s, "|    2 "));
}

void test_histograma_valores_constantes_cero(void)
{
    /* Todos 0 -> min=-1 max=1, ancho 1. Todos caen en el bin [0.00, 1.00]. */
    static const double valores[] = {0.0, 0.0, 0.0};
    g_valores = valores;
    g_cantidad = 3;
    g_param1 = 2;
    g_titulo = "Histograma cero";

    const char *s = dibujar_con_guion_vacio(ejecutar_histograma);

    TEST_ASSERT_TRUE(strstr(s, "[-1.00, 0.00)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "[0.00, 1.00]") != NULL);
    TEST_ASSERT_EQUAL_INT(1, contar_subcadena(s, "|    0 "));
    TEST_ASSERT_EQUAL_INT(1, contar_subcadena(s, "|    3 "));
}

void test_histograma_valores_constantes_positivos(void)
{
    /* 5 -> min=4.5 max=5.5, ancho 0.5. 5 cae en el bin [5.00, 5.50]. */
    static const double valores[] = {5.0, 5.0};
    g_valores = valores;
    g_cantidad = 2;
    g_param1 = 2;
    g_titulo = "Histograma constante";

    const char *s = dibujar_con_guion_vacio(ejecutar_histograma);

    TEST_ASSERT_TRUE(strstr(s, "[4.50, 5.00)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "[5.00, 5.50]") != NULL);
    TEST_ASSERT_EQUAL_INT(1, contar_subcadena(s, "|    0 "));
    TEST_ASSERT_EQUAL_INT(1, contar_subcadena(s, "|    2 "));
}

void test_histograma_un_solo_bin(void)
{
    /* Un solo bin, etiqueta con corchete cerrado. */
    static const double valores[] = {1.0, 2.0, 3.0};
    g_valores = valores;
    g_cantidad = 3;
    g_param1 = 1;
    g_titulo = "Histograma un bin";

    const char *s = dibujar_con_guion_vacio(ejecutar_histograma);

    TEST_ASSERT_TRUE(strstr(s, "[1.00, 3.00]") != NULL);
    TEST_ASSERT_EQUAL_INT(1, contar_subcadena(s, "|    3 "));
}

void test_histograma_tope_bins(void)
{
    /* bins=50 se recorta a MAX_BINS=40. min=0 max=40 ancho 1: 0->bin0, 40->bin39. */
    static const double valores[] = {0.0, 40.0};
    g_valores = valores;
    g_cantidad = 2;
    g_param1 = 50;
    g_titulo = "Histograma tope";

    const char *s = dibujar_con_guion_vacio(ejecutar_histograma);

    TEST_ASSERT_TRUE(strstr(s, "[0.00, 1.00)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "[39.00, 40.00]") != NULL);
    TEST_ASSERT_EQUAL_INT(2, contar_subcadena(s, "|    1 "));
    TEST_ASSERT_EQUAL_INT(38, contar_subcadena(s, "|    0 "));
}

void test_histograma_datos_invalidos(void)
{
    static const double valores[] = {1.0, 2.0};

    g_valores = NULL;
    g_cantidad = 2;
    g_param1 = 2;
    g_titulo = "x";
    afirmar_sin_salida(ejecutar_histograma);

    g_valores = valores;
    g_param1 = 0;
    afirmar_sin_salida(ejecutar_histograma);

    g_param1 = 2;
    g_cantidad = 0;
    afirmar_sin_salida(ejecutar_histograma);

    g_cantidad = 2;
    g_titulo = NULL;
    afirmar_sin_salida(ejecutar_histograma);
}

/* ---------------------------------------------------------------
 * Grafico de pastel
 * --------------------------------------------------------------- */

void test_pastel_normal(void)
{
    /* Total=100: porcentajes exactos 30/20/50. */
    static const double valores[] = {30.0, 20.0, 50.0};
    static const char *etiquetas[] = {"A", "B", "C"};
    g_valores = valores;
    g_etiquetas = etiquetas;
    g_cantidad = 3;
    g_titulo = "Pastel normal";

    const char *s = dibujar_con_guion_vacio(ejecutar_pastel);

    TEST_ASSERT_TRUE(strstr(s, "Pastel normal") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "30.0% (30.00)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "20.0% (20.00)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "50.0% (50.00)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "Total: 100.00") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "(sin datos)") == NULL);
}

void test_pastel_valores_no_positivos(void)
{
    /* Solo el 10 es positivo: pct=100%, total=10. Los otros dos se omiten. */
    static const double valores[] = {0.0, -5.0, 10.0};
    static const char *etiquetas[] = {"A", "B", "C"};
    g_valores = valores;
    g_etiquetas = etiquetas;
    g_cantidad = 3;
    g_titulo = "Pastel mixto";

    const char *s = dibujar_con_guion_vacio(ejecutar_pastel);

    TEST_ASSERT_TRUE(strstr(s, "100.0% (10.00)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "Total: 10.00") != NULL);
}

void test_pastel_sin_datos(void)
{
    static const double valores[] = {0.0, 0.0};
    static const char *etiquetas[] = {"A", "B"};
    g_valores = valores;
    g_etiquetas = etiquetas;
    g_cantidad = 2;
    g_titulo = "Pastel vacio";

    const char *s = dibujar_con_guion_vacio(ejecutar_pastel);

    TEST_ASSERT_TRUE(strstr(s, "Pastel vacio") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "(sin datos)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "Total:") == NULL);
}

void test_pastel_todos_negativos(void)
{
    static const double valores[] = {-3.0, -7.0};
    static const char *etiquetas[] = {"X", "Y"};
    g_valores = valores;
    g_etiquetas = etiquetas;
    g_cantidad = 2;
    g_titulo = "Pastel neg";

    const char *s = dibujar_con_guion_vacio(ejecutar_pastel);

    TEST_ASSERT_TRUE(strstr(s, "(sin datos)") != NULL);
}

void test_pastel_datos_invalidos(void)
{
    static const double valores[] = {1.0};
    static const char *etiquetas[] = {"A"};

    g_valores = NULL;
    g_etiquetas = etiquetas;
    g_cantidad = 1;
    g_titulo = "x";
    afirmar_sin_salida(ejecutar_pastel);

    g_valores = valores;
    g_cantidad = 0;
    afirmar_sin_salida(ejecutar_pastel);

    g_cantidad = 1;
    g_titulo = NULL;
    afirmar_sin_salida(ejecutar_pastel);
}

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
}

int main(void)
{
    if (!entorno_abrir("ascii_charts_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_chart_min_max_valores);
    RUN_TEST(test_chart_min_max_vacio);
    RUN_TEST(test_histograma_bins_uniformes);
    RUN_TEST(test_histograma_valores_negativos);
    RUN_TEST(test_histograma_valores_constantes_cero);
    RUN_TEST(test_histograma_valores_constantes_positivos);
    RUN_TEST(test_histograma_un_solo_bin);
    RUN_TEST(test_histograma_tope_bins);
    RUN_TEST(test_histograma_datos_invalidos);
    RUN_TEST(test_pastel_normal);
    RUN_TEST(test_pastel_valores_no_positivos);
    RUN_TEST(test_pastel_sin_datos);
    RUN_TEST(test_pastel_todos_negativos);
    RUN_TEST(test_pastel_datos_invalidos);
    RUN_TEST(test_minigrafico_sin_variacion);
    RUN_TEST(test_minigrafico_interpolado);
    RUN_TEST(test_minigrafico_datos_invalidos);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
