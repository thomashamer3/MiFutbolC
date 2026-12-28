/*
 * Lo que la app hace solo con una consola de verdad: detectar la terminal, colores,
 * tema, tamano de letra y limpiar la pantalla. La consola es simulada.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_consola.h"
#include "ascii_charts.h"
#include "estilo.h"
#include "settings.h"
#include "utils.h"

#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
void setUp(void)
{
}

void tearDown(void)
{
}

int main(void)
{
    UNITY_BEGIN(); /* la consola simulada es la de Windows */
    return UNITY_END();
}
#else

#define VT ENABLE_VIRTUAL_TERMINAL_PROCESSING

void setUp(void)
{
    _putenv_s("WT_SESSION", "");
    _putenv_s("TERM_PROGRAM", "");
    _putenv_s("NO_COLOR", "");
    estilo_test_forzar(-1, -1);
    estilo_fijar_colores(1);
    mock_consola_iniciar();
}

void tearDown(void)
{
    memset(&mock_consola, 0, sizeof(mock_consola));
}

static const char *lo_que_muestra(void (*accion)(void))
{
    mono_guion(accion, "");
    return mono_salida();
}

static void test_colores_segun_la_consola_y_no_color(void)
{
    TEST_ASSERT_FALSE(estilo_colores_activos());
    estilo_habilitar_ansi();
    TEST_ASSERT_EQUAL_HEX(ENABLE_PROCESSED_OUTPUT | VT, mock_consola.modo);
    TEST_ASSERT_TRUE(estilo_colores_activos());
    /* Si ya estaba activado no se vuelve a escribir el modo. */
    mock_consola.modo = VT;
    estilo_habilitar_ansi();
    TEST_ASSERT_EQUAL_HEX(VT, mock_consola.modo);
    _putenv_s("NO_COLOR", "1");
    TEST_ASSERT_FALSE(estilo_colores_activos());
    _putenv_s("NO_COLOR", "");
    estilo_fijar_colores(0);
    TEST_ASSERT_FALSE(estilo_colores_activos());
}

static void test_unicode_segun_letra_pagina_y_terminal(void)
{
    TEST_ASSERT_TRUE(consola_soporta_unicode());
    TEST_ASSERT_FALSE(consola_soporta_emoji());
    mock_consola.letra.FontFamily = 0;
    TEST_ASSERT_FALSE(consola_soporta_unicode());
    /* Las terminales modernas eligen otra letra para lo que falta. */
    _putenv_s("TERM_PROGRAM", "otra");
    TEST_ASSERT_FALSE(consola_soporta_unicode());
    _putenv_s("TERM_PROGRAM", "vscode");
    TEST_ASSERT_TRUE(consola_soporta_emoji());
    _putenv_s("TERM_PROGRAM", "");
    _putenv_s("WT_SESSION", "abc");
    TEST_ASSERT_TRUE(consola_soporta_emoji());
    mock_consola.cp_salida = 850;
    TEST_ASSERT_FALSE(consola_soporta_unicode());
    mock_consola_iniciar();
    _putenv_s("WT_SESSION", "");
    mock_consola.fallar_en = 1;
    TEST_ASSERT_FALSE(consola_soporta_unicode());
}

static void un_error(void)
{
    ui_error("Fallo\n");
}

static void test_simbolo_del_mensaje_segun_la_terminal(void)
{
    mock_consola.modo = VT;
    TEST_ASSERT_NOT_NULL(strstr(lo_que_muestra(un_error), "\xC3\x97 Fallo"));
    mock_consola.letra.FontFamily = 0;
    TEST_ASSERT_NOT_NULL(strstr(lo_que_muestra(un_error), "x Fallo"));
    _putenv_s("WT_SESSION", "abc");
    TEST_ASSERT_NOT_NULL(strstr(lo_que_muestra(un_error), "\xE2\x9C\x96 Fallo"));
}

/* La primera vez se guarda como estaba la consola, para dejarla igual al salir. */
static void test_iniciar_deja_la_consola_en_utf8(void)
{
    mock_consola.cp_salida = 850;
    mock_consola.cp_entrada = 437;
    estilo_iniciar();
    TEST_ASSERT_EQUAL_UINT(CP_UTF8, mock_consola.cp_salida);
    TEST_ASSERT_EQUAL_UINT(CP_UTF8, mock_consola.cp_entrada);
    TEST_ASSERT_BITS_HIGH(VT, mock_consola.modo);
}

static void sparkline(void)
{
    static const double sube[] = {0, 1, 2, 3, 4, 5, 6, 7};
    dibujar_minigrafico(sube, 8, 8);
    static const double igual[] = {3, 3};
    dibujar_minigrafico(igual, 2, 3);
}

static void test_minigrafico_con_bloques(void)
{
    _putenv_s("WT_SESSION", "abc");
    const char *salida = lo_que_muestra(sparkline);
    TEST_ASSERT_NOT_NULL(strstr(salida, "\xE2\x96\x81\xE2\x96\x82\xE2\x96\x83\xE2\x96\x84"
                                "\xE2\x96\x85\xE2\x96\x86\xE2\x96\x87\xE2\x96\x88"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "\xE2\x96\x85\xE2\x96\x85\xE2\x96\x85"));
}

static void test_limpiar_borra_tambien_el_historial(void)
{
    lo_que_muestra(clear_screen);
    TEST_ASSERT_EQUAL_INT(100, mock_consola.pantalla.dwSize.X);
    TEST_ASSERT_EQUAL_INT(30, mock_consola.pantalla.dwSize.Y);
    TEST_ASSERT_EQUAL_INT(0, mock_consola.pantalla.srWindow.Top);
    TEST_ASSERT_EQUAL_INT(0, mock_consola.pantalla.srWindow.Left);
    TEST_ASSERT_EQUAL_INT(99, mock_consola.pantalla.srWindow.Right);
    TEST_ASSERT_EQUAL_INT(29, mock_consola.pantalla.srWindow.Bottom);
    TEST_ASSERT_EQUAL_UINT(3000, mock_consola.borradas);

    /* Un historial mas angosto que la ventana se ensancha antes de borrar. */
    mock_consola_iniciar();
    mock_consola.pantalla.dwSize.X = 40;
    lo_que_muestra(clear_screen);
    TEST_ASSERT_EQUAL_INT(100, mock_consola.pantalla.dwSize.X);
}

/* Si algo falla se limpia igual, con la secuencia ANSI. */
static void test_limpiar_con_fallas(void)
{
    for (int n = 1; n <= 6; n++)
    {
        mock_consola_iniciar();
        mock_consola.fallar_en = n;
        TEST_ASSERT_NOT_NULL(strstr(lo_que_muestra(clear_screen), "\033[2J\033[3J\033[H"));
        /* 1: no se sabe el tamano; 3: no se pudo leer otra vez. En los dos no se borra nada. */
        TEST_ASSERT_EQUAL_UINT(n == 1 || n == 3 ? 0 : 3000, mock_consola.borradas);
    }
    static const SMALL_RECT raras[] = {{0, 5, 99, 4}, {5, 0, 4, 29}};
    for (int i = 0; i < 2; i++)
    {
        mock_consola_iniciar();
        mock_consola.pantalla.srWindow = raras[i];
        lo_que_muestra(clear_screen);
        TEST_ASSERT_EQUAL_INT(300, mock_consola.pantalla.dwSize.Y);
        TEST_ASSERT_EQUAL_UINT(0, mock_consola.borradas);
    }
}

static void test_tema_y_tamano_de_letra(void)
{
    static const struct
    {
        ThemeType tema;
        WORD color;
    } temas[] = {{THEME_LIGHT, 0x07}, {THEME_DARK, 0x0F}, {THEME_BLUE, 0x17}, {THEME_GREEN, 0x27},
                 {THEME_RED, 0x47}, {THEME_PURPLE, 0x57}, {THEME_CLASSIC, 0x07},
                 {THEME_HIGH_CONTRAST, 0x0E}};
    for (size_t i = 0; i < sizeof(temas) / sizeof(temas[0]); i++)
    {
        TEST_ASSERT_TRUE(settings_set_theme(temas[i].tema));
        TEST_ASSERT_EQUAL_HEX16(temas[i].color, mock_consola.color);
    }
    static const struct
    {
        TextSizeType letra;
        int alto;
    } letras[] = {{TEXT_SIZE_SMALL, 16}, {TEXT_SIZE_LARGE, 24}, {TEXT_SIZE_MEDIUM, 20}};
    for (int i = 0; i < 3; i++)
    {
        TEST_ASSERT_TRUE(settings_set_text_size(letras[i].letra));
        TEST_ASSERT_EQUAL_INT(letras[i].alto, mock_consola.letra.dwFontSize.Y);
        TEST_ASSERT_EQUAL_INT(0, mock_consola.letra.dwFontSize.X);
    }
}

/* atexit corre al reves: esta ve lo que dejo la de la app. */
static void revisar_salida(void)
{
    if (mock_consola.cp_salida != 850 || mock_consola.cp_entrada != 437 || mock_consola.modo != 1)
    {
        fprintf(stderr, "la consola no quedo como estaba: %u %u %lu\n", mock_consola.cp_salida,
                mock_consola.cp_entrada, mock_consola.modo);
        _exit(1);
    }
}

int main(void)
{
    if (!entorno_abrir("consola"))
    {
        return 1;
    }
    atexit(revisar_salida);
    mock_consola_iniciar();
    mock_consola.cp_salida = 850;
    mock_consola.cp_entrada = 437;
    mock_consola.modo = 1;
    estilo_iniciar();

    UNITY_BEGIN();
    RUN_TEST(test_colores_segun_la_consola_y_no_color);
    RUN_TEST(test_unicode_segun_letra_pagina_y_terminal);
    RUN_TEST(test_simbolo_del_mensaje_segun_la_terminal);
    RUN_TEST(test_iniciar_deja_la_consola_en_utf8);
    RUN_TEST(test_minigrafico_con_bloques);
    RUN_TEST(test_limpiar_borra_tambien_el_historial);
    RUN_TEST(test_limpiar_con_fallas);
    RUN_TEST(test_tema_y_tamano_de_letra);
    int fallos = UNITY_END();
    entorno_cerrar();
    mock_consola_iniciar();
    mock_consola.modo = VT | 1;
    return fallos;
}
#endif
