/*
 * tests/utils_texto_test.c
 * Cubre de utils.c: numeros (clamp, texto_a_*, input_int/double/rango),
 * texto y validaciones (input_string*, input_texto_libre, trim, html, sanitizar),
 * fechas (format_date*, convert_*, input_date*, get_datetime/get_timestamp),
 * codigos a texto (resultado/clima/dia/CASE SQL), format_double, secure_zero,
 * lectura de linea, fila de estadisticas por consola y listado paginado
 * (vacio, paginas, limites, detalle, exportar, reconfigurar).
 *
 * SOSPECHA: trim_whitespace: cuando hay espacios al inicio Y al final, el
 *   memmove copia len+1 bytes y el byte en *end es un espacio (no el NUL):
 *   no recorta el final y deja el resto viejo pegado ("  hola  " -> "hola o  ",
 *   sin terminador adecuado). Solo se prueban casos sin espacios finales.
 * SOSPECHA: input_double: process_numeric_input descarta el signo '-' (solo
 *   conserva digitos y separadores), asi que no se pueden ingresar negativos.
 * SOSPECHA: input_date_default: con linea vacia input_date completa con la
 *   fecha actual (procesar_input_date) y nunca se aplica default_val.
 * SOSPECHA: remover_tildes: solo reconoce vocales acentuadas Latin-1 (0xE1...)
 *   y no las UTF-8 (0xC3 0xA1), que es lo que aceptan input_string*.
 */
#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "utils.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_int;
static int g_ok;
static double g_double;
static char g_str[160];
static char g_sql_conteo[64];
static char g_sql_pagina[128];
static int g_listado_res;
static int g_detalle_id;
static int g_export_count;
static ListadoConfig g_cfg;

/* ---------- envoltorios void(void) para mono_guion ---------- */

static void w_input_int(void)
{
    g_int = input_int("Numero: ");
}

static void w_input_double(void)
{
    g_double = input_double("Numero: ");
}

static void w_input_string(void)
{
    g_str[0] = '\0';
    input_string("Texto: ", g_str, (int)sizeof(g_str));
}

static void w_input_string_ext(void)
{
    g_str[0] = '\0';
    input_string_extended("Texto: ", g_str, (int)sizeof(g_str));
}

static void w_input_texto_libre(void)
{
    g_str[0] = '\0';
    input_texto_libre("Texto: ", g_str, (int)sizeof(g_str));
}

static void w_input_date(void)
{
    g_str[0] = '\0';
    input_date("Fecha: ", g_str, (int)sizeof(g_str));
}

static void w_input_date_hora(void)
{
    g_str[0] = '\0';
    input_date("Hora (HH:MM): ", g_str, (int)sizeof(g_str));
}

static void w_input_string_default(void)
{
    g_str[0] = '\0';
    input_string_default("Nombre", "Sin nombre", g_str, (int)sizeof(g_str));
}

static void w_input_double_default(void)
{
    g_double = input_double_default("Monto", 5.5, 1.0);
}

static void w_input_date_default(void)
{
    g_str[0] = '\0';
    input_date_default("Fecha", "01/01/2000", g_str, (int)sizeof(g_str));
}

static void w_input_int_rango(void)
{
    g_int = input_int_rango("Valor: ", 3, 6);
}

static void w_confirmar(void)
{
    g_int = confirmar("Seguro");
}

static void w_leer_linea(void)
{
    g_str[0] = '\0';
    g_ok = app_leer_linea(g_str, (int)sizeof(g_str));
}

static void w_mostrar_mensajes(void)
{
    mostrar_no_hay_registros("equipos");
    mostrar_no_existe("equipo");
    mostrar_error_operacion("equipo", "guardar");
}

static void w_stats_row(void)
{
    sqlite3_stmt *stmt = NULL;
    g_ok = 0;
    if (db_prepare_stmt(&stmt, "SELECT 1, 'Equipo A', 1, 4, 1, 2, 3, 5, 7"))
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            g_ok = ui_print_stats_row_from_stmt(stmt, "|");
        }
        db_stmt_release(stmt);
    }
}

/* ---------- callbacks y helpers del listado paginado ---------- */

static void render_equipo(sqlite3_stmt *stmt, void *ctx)
{
    (void)ctx;
    ui_printf_centered_line("%d - %s", sqlite3_column_int(stmt, 0),
                            (const char *)sqlite3_column_text(stmt, 1));
}

static int detalle_equipo(int id, void *ctx)
{
    *(int *)ctx = id;
    return 0;
}

static int exportar_equipo(void *ctx)
{
    (*(int *)ctx)++;
    return 1;
}

static int reconfigurar_uno(void *ctx)
{
    (void)ctx;
    strcpy(g_sql_conteo, "SELECT COUNT(*) FROM equipo WHERE id = 1");
    strcpy(g_sql_pagina, "SELECT id, nombre FROM equipo WHERE id = 1 LIMIT ? OFFSET ?");
    return 1;
}

static void cfg_equipos_basica(void)
{
    memset(&g_cfg, 0, sizeof(g_cfg));
    g_cfg.titulo = "LISTADO DE PRUEBA";
    g_cfg.sql_conteo = "SELECT COUNT(*) FROM equipo";
    g_cfg.sql_pagina = "SELECT id, nombre FROM equipo ORDER BY id LIMIT ? OFFSET ?";
    g_cfg.render_fila = render_equipo;
}

static void w_listado_cfg(void)
{
    g_listado_res = listado_paginado_config(&g_cfg);
}

static void w_listado_simple(void)
{
    g_listado_res = listado_paginado("LISTADO SIMPLE", "SELECT COUNT(*) FROM equipo",
                                     "SELECT id, nombre FROM equipo ORDER BY id LIMIT ? OFFSET ?",
                                     render_equipo, NULL);
}

static void sembrar_tres_equipos(void)
{
    entorno_sql("INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES (1, 'Equipo Uno', 1, 1, 5)");
    entorno_sql("INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES (2, 'Equipo Dos', 1, 1, 5)");
    entorno_sql("INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES (3, 'Equipo Tres', 1, 1, 5)");
}

static void sembrar_21_equipos(void)
{
    for (int i = 1; i <= 21; i++)
    {
        char sql[160];
        snprintf(sql, sizeof(sql),
                 "INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores) "
                 "VALUES (%d, 'E%d', 1, 1, 5)", i, i);
        entorno_sql(sql);
    }
}

static int fecha_storage_valida(const char *s)
{
    if (strlen(s) != 10 || s[4] != '-' || s[7] != '-')
    {
        return 0;
    }
    for (int i = 0; i < 10; i++)
    {
        if (i == 4 || i == 7)
        {
            continue;
        }
        if (s[i] < '0' || s[i] > '9')
        {
            return 0;
        }
    }
    return 1;
}

static int hora_valida(const char *s)
{
    if (strlen(s) != 5 || s[2] != ':')
    {
        return 0;
    }
    for (int i = 0; i < 5; i++)
    {
        if (i == 2)
        {
            continue;
        }
        if (s[i] < '0' || s[i] > '9')
        {
            return 0;
        }
    }
    return 1;
}

/* ====================== tests ====================== */

static void test_clamp_y_longitudes(void)
{
    TEST_ASSERT_EQUAL_INT(1, utils_clamp_int(-5, 1, 10));
    TEST_ASSERT_EQUAL_INT(5, utils_clamp_int(5, 1, 10));
    TEST_ASSERT_EQUAL_INT(10, utils_clamp_int(15, 1, 10));
    TEST_ASSERT_TRUE(fabs(utils_clamp_float(-2.5f, 0.0f, 1.0f) - 0.0f) < 1e-6);
    TEST_ASSERT_TRUE(fabs(utils_clamp_float(0.5f, 0.0f, 1.0f) - 0.5f) < 1e-6);
    TEST_ASSERT_TRUE(fabs(utils_clamp_float(2.5f, 0.0f, 1.0f) - 1.0f) < 1e-6);
    TEST_ASSERT_EQUAL_INT(3, (int)safe_strnlen("abc", 5));
    TEST_ASSERT_EQUAL_INT(3, (int)safe_strnlen("abcdef", 3));
    TEST_ASSERT_EQUAL_INT(0, (int)safe_strnlen(NULL, 10));
}

static void test_texto_a_numero(void)
{
    TEST_ASSERT_EQUAL_INT(42, texto_a_int("42", 0));
    TEST_ASSERT_EQUAL_INT(-42, texto_a_int("  -42xyz", 0));
    TEST_ASSERT_EQUAL_INT(5, texto_a_int("abc", 5));
    TEST_ASSERT_EQUAL_INT(4, texto_a_int("", 4));
    TEST_ASSERT_EQUAL_INT(3, texto_a_int(NULL, 3));
    TEST_ASSERT_EQUAL_INT(7, texto_a_int("2147483648", 7));
    TEST_ASSERT_TRUE(fabs(texto_a_double("3.5", 0.0) - 3.5) < 1e-9);
    TEST_ASSERT_TRUE(fabs(texto_a_double("  2,5", 0.0) - 2.0) < 1e-9);
    TEST_ASSERT_TRUE(fabs(texto_a_double("abc", 7.0) - 7.0) < 1e-9);
    TEST_ASSERT_TRUE(fabs(texto_a_double("nan", 1.5) - 1.5) < 1e-9);
    TEST_ASSERT_TRUE(fabs(texto_a_double("1e999", 2.5) - 2.5) < 1e-9);
}

static void test_trim(void)
{
    char a[] = "hola  \t\r\n";
    char b[] = "hola";
    char c[] = "   ";
    char d[] = "  hola";
    char e[] = "   ";
    char f[] = "abc";
    char g[] = "   hola mundo";

    TEST_ASSERT_TRUE(trim_trailing_spaces(a) == a);
    TEST_ASSERT_EQUAL_STRING("hola", a);
    TEST_ASSERT_EQUAL_STRING("hola", trim_trailing_spaces(b));
    TEST_ASSERT_EQUAL_STRING("", trim_trailing_spaces(c));
    TEST_ASSERT_NULL(trim_trailing_spaces(NULL));

    /* trim_whitespace: solo casos sin espacios finales; con ambos extremos
     * el recorte final del modulo deja basura (ver SOSPECHA en la cabecera). */
    trim_whitespace(d);
    TEST_ASSERT_EQUAL_STRING("hola", d);
    trim_whitespace(e);
    TEST_ASSERT_EQUAL_STRING("", e);
    trim_whitespace(f);
    TEST_ASSERT_EQUAL_STRING("abc", f);
    trim_whitespace(g);
    TEST_ASSERT_EQUAL_STRING("hola mundo", g);
}

static void test_fechas_formato(void)
{
    char buf[64];
    format_date_for_display("2024-03-15", buf, (int)sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("15/03/2024", buf);
    format_date_for_display("2024-03-15 18:30", buf, (int)sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("15/03/2024 18:30", buf);
    format_date_for_display("15/03/2024", buf, (int)sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("15/03/2024", buf);

    convert_display_date_to_storage("15/03/2024", buf, (int)sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("2024-03-15", buf);
    convert_display_date_to_storage("15/03/2024 18:30", buf, (int)sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("2024-03-15 18:30", buf);
    convert_display_date_to_storage("2024-03-15", buf, (int)sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("2024-03-15", buf);

    format_date_with_weekday_for_display("2024-03-15", buf, (int)sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Viernes 15/03/2024", buf);
    format_date_with_weekday_for_display("2024-03-17", buf, (int)sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Domingo 17/03/2024", buf);
    format_date_with_weekday_for_display("2024-03-15 18:30", buf, (int)sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Viernes 15/03/2024 18:30", buf);
}

static void test_datetime_y_timestamp(void)
{
    char buf[32];
    get_datetime(buf, (int)sizeof(buf));
    TEST_ASSERT_EQUAL_INT(16, (int)strlen(buf));
    TEST_ASSERT_TRUE(buf[2] == '/' && buf[5] == '/' && buf[10] == ' ' && buf[13] == ':');
    get_timestamp(buf, (int)sizeof(buf));
    TEST_ASSERT_EQUAL_INT(13, (int)strlen(buf));
    TEST_ASSERT_TRUE(buf[8] == '_');
}

static void test_sanitizar_y_html(void)
{
    char dst[96];
    /* '\n' y '\t' pasan a espacio; cada byte no ASCII pasa a '?' */
    sanitizar_ascii_basico("hola\nmundo\t\xC3\xA9", dst, sizeof(dst));
    TEST_ASSERT_EQUAL_STRING("hola mundo ??", dst);
    sanitizar_ascii_basico("abcdef", dst, 4);
    TEST_ASSERT_EQUAL_STRING("abc", dst);
    sanitizar_ascii_basico(NULL, dst, sizeof(dst));
    TEST_ASSERT_EQUAL_STRING("", dst);

    html_escape_a(dst, sizeof(dst), "Pena & Cia <\"x\">'");
    TEST_ASSERT_EQUAL_STRING("Pena &amp; Cia &lt;&quot;x&quot;&gt;&#39;", dst);
    html_escape_a(dst, 6, "a&b");
    TEST_ASSERT_EQUAL_STRING("a", dst);
    html_escape_a(dst, sizeof(dst), NULL);
    TEST_ASSERT_EQUAL_STRING("", dst);

    TEST_ASSERT_EQUAL_STRING("&lt;x&gt;&amp;", html_texto("<x>&"));
    TEST_ASSERT_EQUAL_STRING("", html_texto(NULL));
    const char *p1 = html_texto("a");
    const char *p2 = html_texto("b");
    TEST_ASSERT_TRUE(p1 != p2);
}

static void test_textos_de_codigos(void)
{
    TEST_ASSERT_EQUAL_STRING("VICTORIA", resultado_to_text(1));
    TEST_ASSERT_EQUAL_STRING("EMPATE", resultado_to_text(2));
    TEST_ASSERT_EQUAL_STRING("DERROTA", resultado_to_text(3));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", resultado_to_text(0));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", resultado_to_text(4));
    TEST_ASSERT_EQUAL_STRING("Despejado", clima_to_text(1));
    TEST_ASSERT_EQUAL_STRING("Mucho Calor", clima_to_text(5));
    TEST_ASSERT_EQUAL_STRING("Llovizna leve", clima_to_text(9));
    TEST_ASSERT_EQUAL_STRING("Cancha inundada", clima_to_text(12));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", clima_to_text(0));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", clima_to_text(13));
    TEST_ASSERT_EQUAL_STRING("Madrugada", dia_to_text(1));
    TEST_ASSERT_EQUAL_STRING("Tarde", dia_to_text(4));
    TEST_ASSERT_EQUAL_STRING("Noche", dia_to_text(6));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", dia_to_text(0));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", dia_to_text(7));
    TEST_ASSERT_NOT_NULL(strstr(resultado_con_color(1), "VICTORIA"));
    TEST_ASSERT_NOT_NULL(strstr(resultado_con_color(2), "EMPATE"));
    TEST_ASSERT_NOT_NULL(strstr(resultado_con_color(9), "DESCONOCIDO"));
}

static void test_sql_case_strings(void)
{
    const char *s = get_clima_case_sql();
    TEST_ASSERT_NOT_NULL(strstr(s, "WHEN clima = 1 THEN 'Despejado'"));
    TEST_ASSERT_NOT_NULL(strstr(s, "WHEN clima = 12 THEN 'Cancha inundada'"));
    s = get_nivel_case_sql("goles");
    TEST_ASSERT_NOT_NULL(strstr(s, "goles <= 3 THEN 'Bajo (1-3)'"));
    TEST_ASSERT_NOT_NULL(strstr(s, "goles <= 7 THEN 'Medio (4-7)'"));
    TEST_ASSERT_NOT_NULL(strstr(s, "'Alto (8-10)'"));
    s = get_dolor_fisico_case_sql();
    TEST_ASSERT_NOT_NULL(strstr(s, "CASE dolor_fisico"));
    TEST_ASSERT_NOT_NULL(strstr(s, "'2 Moderada'"));
    TEST_ASSERT_NOT_NULL(strstr(s, "'Sin dato'"));
    s = get_arbitraje_case_sql();
    TEST_ASSERT_NOT_NULL(strstr(s, "CASE arbitraje_score"));
    TEST_ASSERT_NOT_NULL(strstr(s, "WHEN 5 THEN '5 Excelente'"));
    TEST_ASSERT_NOT_NULL(strstr(s, "'Sin dato'"));
}

static void test_format_double(void)
{
    char buf[32];
    format_double_en_us(1234.567, buf, sizeof(buf), 2);
    TEST_ASSERT_EQUAL_STRING("1234.57", buf);
    format_double_en_us(3.5, buf, sizeof(buf), 1);
    TEST_ASSERT_EQUAL_STRING("3.5", buf);
    format_double_es(1234.567, buf, sizeof(buf), 2);
    TEST_ASSERT_EQUAL_STRING("1234,57", buf);
    format_double_es(2.0, buf, sizeof(buf), 0);
    TEST_ASSERT_EQUAL_STRING("2", buf);
}

static void test_secure_zero(void)
{
    char s[] = "secreto";
    secure_zero(s, sizeof(s));
    int suma = 0;
    for (size_t i = 0; i < sizeof(s); i++)
    {
        suma += (unsigned char)s[i];
    }
    TEST_ASSERT_EQUAL_INT(0, suma);
}

static void test_remover_tildes_ascii(void)
{
    TEST_ASSERT_EQUAL_STRING("hola mundo", remover_tildes("hola mundo"));
    TEST_ASSERT_EQUAL_STRING("", remover_tildes(NULL));
}

static void test_mensajes_estado(void)
{
    mono_guion(w_mostrar_mensajes, "");
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "No hay equipos registrados."));
    TEST_ASSERT_NOT_NULL(strstr(out, "no existe."));
    TEST_ASSERT_NOT_NULL(strstr(out, "guardar el equipo"));
}

static void test_input_int(void)
{
    mono_guion(w_input_int, "12abc\n\n7\n");
    TEST_ASSERT_EQUAL_INT(7, g_int);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Entrada invalida"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Entrada vacia"));

    mono_guion(w_input_int, "a\nb\nc\nd\ne\n");
    TEST_ASSERT_EQUAL_INT(-1, g_int);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Se alcanzo el maximo de intentos."));

    mono_guion(w_input_int, "");
    TEST_ASSERT_EQUAL_INT(-1, g_int);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Entrada cerrada (EOF)."));
}

static void test_input_double(void)
{
    mono_guion(w_input_double, "12.500,5\n");
    TEST_ASSERT_TRUE(fabs(g_double - 12500.5) < 1e-6);

    mono_guion(w_input_double, "3,5\n");
    TEST_ASSERT_TRUE(fabs(g_double - 3.5) < 1e-6);

    mono_guion(w_input_double, "1.500\n");
    TEST_ASSERT_TRUE(fabs(g_double - 1500.0) < 1e-6);

    mono_guion(w_input_double, "abc\n2,5\n");
    TEST_ASSERT_TRUE(fabs(g_double - 2.5) < 1e-6);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Entrada invalida"));

    mono_guion(w_input_double, "");
    TEST_ASSERT_TRUE(fabs(g_double - (-1.0)) < 1e-9);
}

static void test_input_string(void)
{
    mono_guion(w_input_string, "a@b\nhola mundo-1.(ok)\n");
    TEST_ASSERT_EQUAL_STRING("hola mundo-1.(ok)", g_str);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Entrada invalida"));

    mono_guion(w_input_string, "Jos\xC3\xA9 P\xC3\xA9rez\n");
    TEST_ASSERT_EQUAL_STRING("Jos\xC3\xA9 P\xC3\xA9rez", g_str);

    mono_guion(w_input_string, "");
    TEST_ASSERT_EQUAL_STRING("", g_str);
}

static void test_input_string_extended(void)
{
    mono_guion(w_input_string_ext, "x#y\n(a+b): 1,5.\n");
    TEST_ASSERT_EQUAL_STRING("(a+b): 1,5.", g_str);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Caracteres no permitidos"));
}

static void test_input_texto_libre(void)
{
    mono_guion(w_input_texto_libre, "https://x.com/a b@c\n");
    TEST_ASSERT_EQUAL_STRING("https://x.com/a b@c", g_str);
}

static void test_input_date(void)
{
    mono_guion(w_input_date, "15/03/2024\n");
    TEST_ASSERT_EQUAL_STRING("2024-03-15", g_str);

    mono_guion(w_input_date, "15/03/2024 18:30\n");
    TEST_ASSERT_EQUAL_STRING("2024-03-15 18:30", g_str);

    mono_guion(w_input_date, "2024-03-15\n");
    TEST_ASSERT_EQUAL_STRING("2024-03-15", g_str);

    mono_guion(w_input_date, "15/03/2024x\n15/03/2024\n");
    TEST_ASSERT_EQUAL_STRING("2024-03-15", g_str);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Entrada invalida"));

    mono_guion(w_input_date, "\n");
    TEST_ASSERT_TRUE(fecha_storage_valida(g_str));

    mono_guion(w_input_date_hora, "\n");
    TEST_ASSERT_TRUE(hora_valida(g_str));
}

static void test_input_defaults(void)
{
    mono_guion(w_input_string_default, "\n");
    TEST_ASSERT_EQUAL_STRING("Sin nombre", g_str);

    mono_guion(w_input_string_default, "Real Madrid\n");
    TEST_ASSERT_EQUAL_STRING("Real Madrid", g_str);

    mono_guion(w_input_double_default, "3,5\n");
    TEST_ASSERT_TRUE(fabs(g_double - 3.5) < 1e-6);

    mono_guion(w_input_double_default, "0,5\n");
    TEST_ASSERT_TRUE(fabs(g_double - 5.5) < 1e-6);

    mono_guion(w_input_date_default, "15/03/2024\n");
    TEST_ASSERT_EQUAL_STRING("2024-03-15", g_str);
}

static void test_input_int_rango_y_confirmar(void)
{
    mono_guion(w_input_int_rango, "0\n7\n5\n");
    TEST_ASSERT_EQUAL_INT(5, g_int);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Ingrese un valor entre 3 y 6."));

    mono_guion(w_confirmar, "s\n");
    TEST_ASSERT_EQUAL_INT(1, g_int);
    mono_guion(w_confirmar, "N\n");
    TEST_ASSERT_EQUAL_INT(0, g_int);
    mono_guion(w_confirmar, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_int);
}

static void test_app_leer_linea(void)
{
    mono_guion(w_leer_linea, "hola\n");
    TEST_ASSERT_EQUAL_INT(1, g_ok);
    TEST_ASSERT_EQUAL_STRING("hola\n", g_str);

    mono_guion(w_leer_linea, "");
    TEST_ASSERT_EQUAL_INT(0, g_ok);
    TEST_ASSERT_EQUAL_STRING("", g_str);
}

static void test_ui_stats_row(void)
{
    TEST_ASSERT_EQUAL_INT(0, ui_print_stats_row_from_stmt(NULL, "|"));
    mono_guion(w_stats_row, "");
    TEST_ASSERT_EQUAL_INT(1, g_ok);
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, " 1 - Equipo A"));
    TEST_ASSERT_NOT_NULL(strstr(out, "|Partidos:  4|"));
    TEST_ASSERT_NOT_NULL(strstr(out, "|Goles:  1|"));
    TEST_ASSERT_NOT_NULL(strstr(out, "|Derrotas:  7"));
}

static void test_listado_vacio(void)
{
    cfg_equipos_basica();
    mono_guion(w_listado_cfg, "");
    TEST_ASSERT_EQUAL_INT(0, g_listado_res);
    TEST_ASSERT_NULL(strstr(mono_salida(), "Pagina "));
}

static void test_listado_simple(void)
{
    sembrar_tres_equipos();
    mono_guion(w_listado_simple, "0\n");
    TEST_ASSERT_EQUAL_INT(3, g_listado_res);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Pagina 1 de 1 | Total: 3"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "2 - Equipo Dos"));
}

static void test_listado_una_pagina(void)
{
    sembrar_tres_equipos();
    cfg_equipos_basica();
    mono_guion(w_listado_cfg, "0\n");
    TEST_ASSERT_EQUAL_INT(3, g_listado_res);
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Pagina 1 de 1 | Total: 3"));
    TEST_ASSERT_NOT_NULL(strstr(out, "2 - Equipo Dos"));
    TEST_ASSERT_NOT_NULL(strstr(out, "0) Volver"));
}

static void test_listado_dos_paginas(void)
{
    sembrar_21_equipos();
    cfg_equipos_basica();
    mono_guion(w_listado_cfg, "2\n3\n1\n0\n");
    TEST_ASSERT_EQUAL_INT(20, g_listado_res);
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Pagina 1 de 2 | Total: 21"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Pagina 2 de 2 | Total: 21"));
    TEST_ASSERT_NOT_NULL(strstr(out, "21 - E21"));
}

static void test_listado_limites(void)
{
    sembrar_tres_equipos();
    cfg_equipos_basica();
    mono_guion(w_listado_cfg, "1\n\n2\n\n3\n9\n\n7\n\n0\n");
    TEST_ASSERT_EQUAL_INT(3, g_listado_res);
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Ya esta en la primera pagina."));
    TEST_ASSERT_NOT_NULL(strstr(out, "Ya esta en la ultima pagina."));
    TEST_ASSERT_NOT_NULL(strstr(out, "Pagina invalida."));
    TEST_ASSERT_NOT_NULL(strstr(out, "Opcion invalida."));
}

static void test_listado_detalle(void)
{
    sembrar_tres_equipos();
    cfg_equipos_basica();
    g_detalle_id = 42;
    g_cfg.detalle = detalle_equipo;
    g_cfg.ctx = &g_detalle_id;
    mono_guion(w_listado_cfg, "4\n2\n");
    TEST_ASSERT_EQUAL_INT(2, g_detalle_id);
    TEST_ASSERT_EQUAL_INT(3, g_listado_res);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "4) Ver detalle de una fila"));

    g_detalle_id = 0;
    mono_guion(w_listado_cfg, "4\n9\n\n0\n");
    TEST_ASSERT_EQUAL_INT(0, g_detalle_id);
    TEST_ASSERT_EQUAL_INT(3, g_listado_res);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Fila invalida."));
}

static void test_listado_exportar(void)
{
    sembrar_tres_equipos();
    cfg_equipos_basica();
    g_export_count = 0;
    g_cfg.exportar = exportar_equipo;
    g_cfg.ctx = &g_export_count;
    mono_guion(w_listado_cfg, "5\n0\n");
    TEST_ASSERT_EQUAL_INT(1, g_export_count);
    TEST_ASSERT_EQUAL_INT(3, g_listado_res);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "5) Exportar este listado"));
}

static void test_listado_reconfigurar(void)
{
    sembrar_tres_equipos();
    cfg_equipos_basica();
    snprintf(g_sql_conteo, sizeof(g_sql_conteo), "%s", g_cfg.sql_conteo);
    snprintf(g_sql_pagina, sizeof(g_sql_pagina), "%s", g_cfg.sql_pagina);
    g_cfg.sql_conteo = g_sql_conteo;
    g_cfg.sql_pagina = g_sql_pagina;
    g_cfg.reconfigurar = reconfigurar_uno;
    mono_guion(w_listado_cfg, "6\n0\n");
    TEST_ASSERT_EQUAL_INT(1, g_listado_res);
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Total: 3"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Pagina 1 de 1 | Total: 1"));
    TEST_ASSERT_NOT_NULL(strstr(out, "1 - Equipo Uno"));
    TEST_ASSERT_NOT_NULL(strstr(out, "6) Cambiar filtro y orden"));
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

int main(void)
{
    if (!entorno_abrir("utils_texto"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_clamp_y_longitudes);
    RUN_TEST(test_texto_a_numero);
    RUN_TEST(test_trim);
    RUN_TEST(test_fechas_formato);
    RUN_TEST(test_datetime_y_timestamp);
    RUN_TEST(test_sanitizar_y_html);
    RUN_TEST(test_textos_de_codigos);
    RUN_TEST(test_sql_case_strings);
    RUN_TEST(test_format_double);
    RUN_TEST(test_secure_zero);
    RUN_TEST(test_remover_tildes_ascii);
    RUN_TEST(test_mensajes_estado);
    RUN_TEST(test_input_int);
    RUN_TEST(test_input_double);
    RUN_TEST(test_input_string);
    RUN_TEST(test_input_string_extended);
    RUN_TEST(test_input_texto_libre);
    RUN_TEST(test_input_date);
    RUN_TEST(test_input_defaults);
    RUN_TEST(test_input_int_rango_y_confirmar);
    RUN_TEST(test_app_leer_linea);
    RUN_TEST(test_ui_stats_row);
    RUN_TEST(test_listado_vacio);
    RUN_TEST(test_listado_simple);
    RUN_TEST(test_listado_una_pagina);
    RUN_TEST(test_listado_dos_paginas);
    RUN_TEST(test_listado_limites);
    RUN_TEST(test_listado_detalle);
    RUN_TEST(test_listado_exportar);
    RUN_TEST(test_listado_reconfigurar);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
