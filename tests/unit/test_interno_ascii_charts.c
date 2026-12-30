/* ascii_charts.c por dentro: datos invalidos, topes de tamano y cada trazo posible. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "ascii_charts.h"
#include "estilo.h"
#include "utils.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int falso_consola_soporta_unicode(void)
{
    return FALLA(consola_soporta_unicode) ? 0 : 1;
}

#define consola_soporta_unicode falso_consola_soporta_unicode
#include "../../ascii_charts.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef consola_soporta_unicode

#define BLOQUE_1 "\xE2\x96\x81"
#define BLOQUE_8 "\xE2\x96\x88"

void setUp(void)
{
    g_falla = NULL;
}

void tearDown(void)
{
    char motivo[256] = "";
    g_falla = NULL;
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* La salida sin los \r que agrega Windows. */
static const char *salida(void)
{
    static char plana[65536];
    size_t n = 0;
    const char *p = mono_salida();
    while (*p && n < sizeof(plana) - 1)
    {
        if (*p != '\r')
        {
            plana[n++] = *p;
        }
        p++;
    }
    plana[n] = '\0';
    return plana;
}

static int veces(const char *aguja)
{
    int n = 0;
    const char *p = strstr(salida(), aguja);
    while (p)
    {
        n++;
        p = strstr(p + strlen(aguja), aguja);
    }
    return n;
}

static void test_un_nivel_fuera_de_rango_usa_el_bloque_del_borde(void)
{
    TEST_ASSERT_EQUAL_STRING(BLOQUE_1, sparkline_char(-1));
    TEST_ASSERT_EQUAL_STRING(BLOQUE_1, sparkline_char(0));
    TEST_ASSERT_EQUAL_STRING(BLOQUE_8, sparkline_char(7));
    TEST_ASSERT_EQUAL_STRING(BLOQUE_8, sparkline_char(8));
}

/* Las filas crecen hacia abajo: fila mayor es un punto mas bajo. */
static void test_el_trazo_segun_los_vecinos(void)
{
    TEST_ASSERT_EQUAL_CHAR('+', caracter_conexion_medio(5, 4, 4));
    TEST_ASSERT_EQUAL_CHAR('\\', caracter_conexion_medio(5, 4, 5));
    TEST_ASSERT_EQUAL_CHAR('/', caracter_conexion_medio(5, 5, 4));
    TEST_ASSERT_EQUAL_CHAR('+', caracter_conexion_medio(3, 4, 4));
    TEST_ASSERT_EQUAL_CHAR('/', caracter_conexion_medio(3, 4, 3));
    TEST_ASSERT_EQUAL_CHAR('\\', caracter_conexion_medio(3, 3, 4));
    TEST_ASSERT_EQUAL_CHAR('-', caracter_conexion_medio(3, 3, 3));
}

static void test_el_trazo_en_las_puntas(void)
{
    const int sube[] = {1, 2};
    const int baja[] = {2, 1};
    const int igual[] = {2, 2};
    TEST_ASSERT_EQUAL_CHAR('-', elegir_caracter_linea(sube, 0, 1));
    TEST_ASSERT_EQUAL_CHAR('\\', elegir_caracter_linea(sube, 0, 2));
    TEST_ASSERT_EQUAL_CHAR('/', elegir_caracter_linea(baja, 0, 2));
    TEST_ASSERT_EQUAL_CHAR('-', elegir_caracter_linea(igual, 0, 2));
    TEST_ASSERT_EQUAL_CHAR('\\', elegir_caracter_linea(sube, 1, 2));
    TEST_ASSERT_EQUAL_CHAR('/', elegir_caracter_linea(baja, 1, 2));
    TEST_ASSERT_EQUAL_CHAR('-', elegir_caracter_linea(igual, 1, 2));
}

static void test_las_filas_no_salen_del_grafico(void)
{
    const double v[] = {100, -100, 5};
    int filas[3] = {-7, -7, -7};
    /* Rango 0..10 en 11 filas: lo que se pasa queda en el borde. */
    calcular_rows_grafico_lineas(filas, v, 3, 3, 11, 10, 10);
    TEST_ASSERT_EQUAL_INT(0, filas[0]);
    TEST_ASSERT_EQUAL_INT(10, filas[1]);
    TEST_ASSERT_EQUAL_INT(5, filas[2]);
    filas[0] = -7;
    calcular_rows_grafico_lineas(filas, v + 2, 3 - 2, 1, 11, 10, 10);
    TEST_ASSERT_EQUAL_INT(5, filas[0]);
    calcular_rows_grafico_lineas(filas, v, 3, 1, 11, 100, 200);
    TEST_ASSERT_EQUAL_INT(0, filas[0]);
}

static LineChartRowConfig g_fila;

static void una_fila(void)
{
    imprimir_fila_grafico_lineas(0, &g_fila);
}

static void test_una_fila_sin_columnas_no_marca_puntos(void)
{
    const int filas[] = {0, 0, 0};
    g_fila = (LineChartRowConfig){filas, 0, 2, 3, 3, "max", "min"};
    mono_guion(una_fila, "");
    TEST_ASSERT_EQUAL_STRING(" max | \n", salida());
    g_fila = (LineChartRowConfig){filas, 1, 2, 1, 3, "max", "min"};
    mono_guion(una_fila, "");
    TEST_ASSERT_EQUAL_STRING(" max | *\n", salida());
}

/* ---------------- barras ---------------- */

static const double *g_v;
static const char **g_l;
static const char *g_titulo;
static int g_n;
static int g_ancho;
static int g_alto;

static void barras(void)
{
    dibujar_grafico_barras(g_v, g_l, g_n, g_titulo, g_ancho);
}

static void test_barras_con_datos_invalidos_no_dibuja(void)
{
    static const double v[] = {1, 2};
    static const char *l[] = {"a", "b"};
    const struct
    {
        const double *valores;
        const char **etiquetas;
        int n;
        const char *t;
        int ancho;
    } malos[] = {{NULL, l, 2, "T", 10}, {v, NULL, 2, "T", 10}, {v, l, 0, "T", 10},
        {v, l, 2, NULL, 10}, {v, l, 2, "T", 0}
    };
    for (int i = 0; i < 5; i++)
    {
        g_v = malos[i].valores;
        g_l = malos[i].etiquetas;
        g_n = malos[i].n;
        g_titulo = malos[i].t;
        g_ancho = malos[i].ancho;
        mono_guion(barras, "");
        TEST_ASSERT_EQUAL_STRING("", salida());
    }
}

static void test_una_barra_no_pasa_de_200_y_sin_unicode_usa_numeral(void)
{
    static const double v[] = {0, 1};
    static const char *l[] = {"menor", NULL};
    g_v = v;
    g_l = l;
    g_n = 2;
    g_titulo = "T";
    g_ancho = 5000;
    mono_guion(barras, "");
    TEST_ASSERT_EQUAL_INT(200, veces(BLOQUE_8));
    TEST_ASSERT_NOT_NULL(strstr(salida(), "\n                                      | " BLOQUE_8));
    g_ancho = 4;
    g_falla = "consola_soporta_unicode";
    mono_guion(barras, "");
    TEST_ASSERT_EQUAL_INT(4, veces("#"));
    TEST_ASSERT_EQUAL_INT(0, veces(BLOQUE_8));
}

static void test_un_valor_que_no_es_numero_no_dibuja_barra(void)
{
    const double v[] = {0, 10, NAN};
    static const char *l[] = {"a", "b", "c"};
    g_v = v;
    g_l = l;
    g_n = 3;
    g_titulo = "T";
    g_ancho = 4;
    mono_guion(barras, "");
    TEST_ASSERT_EQUAL_INT(4, veces(BLOQUE_8));
}

/* ---------------- lineas ---------------- */

static void lineas(void)
{
    dibujar_grafico_lineas(g_v, g_n, g_titulo, g_ancho, g_alto);
}

static void dibujar_lineas(const double *v, int n, int ancho, int alto)
{
    g_v = v;
    g_n = n;
    g_titulo = "T";
    g_ancho = ancho;
    g_alto = alto;
    mono_guion(lineas, "");
}

static void test_lineas_con_datos_invalidos_no_dibuja(void)
{
    static const double v[] = {1, 2};
    const struct
    {
        const double *valores;
        int n;
        const char *t;
        int ancho;
        int alto;
    } malos[] = {{NULL, 2, "T", 5, 5}, {v, 0, "T", 5, 5}, {v, 2, NULL, 5, 5},
        {v, 2, "T", 0, 5}, {v, 2, "T", 5, 0}
    };
    for (int i = 0; i < 5; i++)
    {
        g_v = malos[i].valores;
        g_n = malos[i].n;
        g_titulo = malos[i].t;
        g_ancho = malos[i].ancho;
        g_alto = malos[i].alto;
        mono_guion(lineas, "");
        TEST_ASSERT_EQUAL_STRING("", salida());
    }
}

static void test_lineas_respeta_200_columnas_y_50_filas(void)
{
    static const double v[] = {0, 1};
    dibujar_lineas(v, 2, 5000, 5000);
    TEST_ASSERT_EQUAL_INT(51, veces(" | ") + veces(" +-"));
    char eje[203] = "+";
    memset(eje + 1, '-', 200);
    eje[201] = '\n';
    TEST_ASSERT_NOT_NULL(strstr(salida(), eje));
}

static void test_un_solo_punto_usa_una_columna(void)
{
    static const double v[] = {10};
    dibujar_lineas(v, 1, 30, 3);
    TEST_ASSERT_NOT_NULL(strstr(salida(), " 11.0 | "));
    TEST_ASSERT_NOT_NULL(strstr(salida(), "  9.0 | "));
    TEST_ASSERT_NOT_NULL(strstr(salida(), "      +-\n        0\n\n"));
}

static void test_todo_en_cero_va_de_menos_uno_a_uno(void)
{
    static const double v[] = {0, 0};
    dibujar_lineas(v, 2, 3, 3);
    TEST_ASSERT_NOT_NULL(strstr(salida(), "  1.0 | "));
    TEST_ASSERT_NOT_NULL(strstr(salida(), " -1.0 | "));
    TEST_ASSERT_NOT_NULL(strstr(salida(), "      | *-*\n"));
}

static void test_el_margen_de_las_etiquetas_es_el_de_la_mas_larga(void)
{
    static const double v[] = {-100, 5};
    dibujar_lineas(v, 2, 3, 3);
    TEST_ASSERT_NOT_NULL(strstr(salida(), "    5.0 | "));
    TEST_ASSERT_NOT_NULL(strstr(salida(), " -100.0 | "));
}

/* ---------------- minigrafico ---------------- */

static void interpolado(void)
{
    dibujar_sparkline_interpolar(g_v, g_n, g_ancho, g_alto);
}

static void test_minigrafico_de_un_punto_o_una_columna(void)
{
    static const double v[] = {0, 10};
    g_v = v;
    g_alto = 0;
    g_n = 2;
    g_ancho = 1;
    mono_guion(interpolado, "");
    TEST_ASSERT_EQUAL_STRING("_\n", salida());
    g_v = v + 1;
    g_n = 1;
    g_ancho = 3;
    mono_guion(interpolado, "");
    /* Sin rango no hay nivel: cae en el mas bajo. */
    TEST_ASSERT_EQUAL_STRING("___\n", salida());
}

static void test_un_hueco_en_los_datos_dibuja_el_nivel_mas_bajo(void)
{
    const double v[] = {0, 10, NAN};
    g_v = v;
    g_n = 3;
    g_ancho = 3;
    g_alto = 0;
    mono_guion(interpolado, "");
    TEST_ASSERT_EQUAL_STRING("__" "_\n", salida() );
}

static void mini(void)
{
    dibujar_minigrafico(g_v, g_n, g_ancho);
}

static void test_un_minigrafico_no_pasa_de_200_columnas(void)
{
    static const double v[] = {5, 5};
    g_v = v;
    g_n = 2;
    g_ancho = 5000;
    mono_guion(mini, "");
    int ascii = veces("~");
    int bloques = veces("\xE2\x96\x85");
    TEST_ASSERT_EQUAL_INT(200, ascii + bloques);
}

static void test_una_serie_plana_negativa_no_invierte_el_eje(void)
{
    static const double v[] = {-5, -5};
    dibujar_lineas(v, 2, 3, 3);
    const char *arriba = strstr(salida(), " -4.5 | ");
    const char *abajo = strstr(salida(), " -5.5 | ");
    TEST_ASSERT_NOT_NULL(arriba);
    TEST_ASSERT_NOT_NULL(abajo);
    TEST_ASSERT_TRUE(arriba < abajo);
}

/* Con numeros enormes y casi iguales, interpolar redondea por encima del maximo. */
static void test_el_minigrafico_no_se_pasa_del_nivel_mas_alto(void)
{
    static double v[2];
    char todos[41];
    g_v = v;
    g_n = 2;
    g_ancho = 40;
    g_alto = 0;
    for (int i = 0; i < 200; i++)
    {
        v[0] = 9007199254740993.0 + 2 * i;
        v[1] = v[0] + 2;
        mono_guion(interpolado, "");
        memcpy(todos, salida(), 40);
        todos[40] = '\0';
        TEST_ASSERT_EQUAL_INT(40, strcspn(salida(), "\n"));
        TEST_ASSERT_EQUAL_INT('#', todos[39]);
    }
}

int main(void)
{
    if (!entorno_abrir("interno_ascii_charts"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_un_nivel_fuera_de_rango_usa_el_bloque_del_borde);
    RUN_TEST(test_el_trazo_segun_los_vecinos);
    RUN_TEST(test_el_trazo_en_las_puntas);
    RUN_TEST(test_las_filas_no_salen_del_grafico);
    RUN_TEST(test_una_fila_sin_columnas_no_marca_puntos);
    RUN_TEST(test_barras_con_datos_invalidos_no_dibuja);
    RUN_TEST(test_una_barra_no_pasa_de_200_y_sin_unicode_usa_numeral);
    RUN_TEST(test_un_valor_que_no_es_numero_no_dibuja_barra);
    RUN_TEST(test_lineas_con_datos_invalidos_no_dibuja);
    RUN_TEST(test_lineas_respeta_200_columnas_y_50_filas);
    RUN_TEST(test_un_solo_punto_usa_una_columna);
    RUN_TEST(test_todo_en_cero_va_de_menos_uno_a_uno);
    RUN_TEST(test_el_margen_de_las_etiquetas_es_el_de_la_mas_larga);
    RUN_TEST(test_minigrafico_de_un_punto_o_una_columna);
    RUN_TEST(test_un_hueco_en_los_datos_dibuja_el_nivel_mas_bajo);
    RUN_TEST(test_un_minigrafico_no_pasa_de_200_columnas);
    RUN_TEST(test_una_serie_plana_negativa_no_invierte_el_eje);
    RUN_TEST(test_el_minigrafico_no_se_pasa_del_nivel_mas_alto);
    entorno_cerrar();
    return UNITY_END();
}
