/* cancha.c por dentro: lectura de tipos, superficie, horas y coordenadas; borrados y exportaciones que fallan. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "estilo.h"
#include "partido.h"
#include "pdfgen.h"
#include "settings.h"
#include "utils.h"
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *g_locale_fingido;

static char *falso_setlocale(int categoria, const char *local)
{
    if (FALLA(setlocale) && !local)
    {
        return (char *)g_locale_fingido; // NOSONAR: setlocale devuelve char *
    }
    return setlocale(categoria, local);
}

static int falso_app_fclose_escritura(FILE *f)
{
    int rc = app_fclose_escritura(f);
    return FALLA(app_fclose_escritura) ? 0 : rc;
}

static struct pdf_object *falso_pdf_append_page(struct pdf_doc *pdf)
{
    return FALLA(pdf_append_page) ? NULL : pdf_append_page(pdf);
}

static int falso_pdf_add_text(struct pdf_doc *pdf, struct pdf_object *pagina, const char *texto,
                              float tam, float x, float y, uint32_t color)
{
    return FALLA(pdf_add_text) ? -1 : pdf_add_text(pdf, pagina, texto, tam, x, y, color);
}

static const char *falso_pdf_get_err(const struct pdf_doc *pdf, int *codigo)
{
    return FALLA(pdf_add_text) || FALLA(pdf_save) ? NULL : pdf_get_err(pdf, codigo);
}

static int falso_pdf_save(struct pdf_doc *pdf, const char *ruta)
{
    return FALLA(pdf_save) ? -1 : pdf_save(pdf, ruta);
}

static int falso_partido_preguntar_borrar_gastos_por(const char *columna, long long valor)
{
    return FALLA(partido_preguntar_borrar_gastos_por)
           ? -1
           : partido_preguntar_borrar_gastos_por(columna, valor);
}

/* Sin memoria SQLite no devuelve el texto del error. */
static int falso_sqlite3_exec(sqlite3 *base, const char *sql, int (*fila)(void *, int, char **, char **),
                              void *ctx, char **error)
{
    return FALLA(sqlite3_exec) ? SQLITE_NOMEM : sqlite3_exec(base, sql, fila, ctx, error);
}

static int falso_consola_soporta_unicode(void)
{
    return FALLA(consola_soporta_unicode) ? 1 : consola_soporta_unicode();
}

static int falso_feof(FILE *f)
{
    return FALLA(feof) ? 1 : feof(f);
}

#define sqlite3_exec falso_sqlite3_exec
#define consola_soporta_unicode falso_consola_soporta_unicode
#define setlocale falso_setlocale
#undef feof // NOSONAR: en algunos compiladores es una macro
#define feof falso_feof
#define app_fclose_escritura falso_app_fclose_escritura
#define pdf_append_page falso_pdf_append_page
#define pdf_add_text falso_pdf_add_text
#define pdf_get_err falso_pdf_get_err
#define pdf_save falso_pdf_save
#define partido_preguntar_borrar_gastos_por falso_partido_preguntar_borrar_gastos_por
#include "../../cancha.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef setlocale
#undef feof
#undef sqlite3_exec
#undef consola_soporta_unicode
#undef app_fclose_escritura
#undef pdf_append_page
#undef pdf_add_text
#undef pdf_get_err
#undef pdf_save
#undef partido_preguntar_borrar_gastos_por

static int g_res;
static int g_actualizado;
static int g_id;
static int g_opcion;
static CanchaInfoDetalle g_info;

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    g_falla = NULL;
    g_res = -99;
    g_actualizado = -99;
    g_id = 1;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
    mock_sistema.abiertos = 0;
    mock_sistema.abrir_ok = 0;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void una_cancha(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Uno')");
}

static void partido_en_cancha(int id)
{
    char sql[200];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
             "VALUES(%d, 1, '2026-01-01 10:00', 2, 1, 1)", id);
    entorno_sql(sql);
}

static const char *cancha(const char *columna)
{
    char sql[160];
    snprintf(sql, sizeof(sql), "SELECT IFNULL(%s, 'nulo') FROM cancha WHERE id = 1", columna);
    return entorno_texto(sql);
}

/* ------------------------------------------------------------------ lectura */

static void test_numeros_con_punto_decimal_sin_depender_del_idioma(void)
{
    double v = 7;
    TEST_ASSERT_EQUAL_INT(1, parse_double_c_locale("-34.1234567", &v));
    TEST_ASSERT_EQUAL_DOUBLE(-34.123457, v);
    TEST_ASSERT_EQUAL_INT(0, parse_double_c_locale("1x", &v));
    TEST_ASSERT_EQUAL_INT(0, parse_double_c_locale("", &v));
    /* Sin poder saber el idioma actual no se interpreta nada. */
    g_falla = "setlocale";
    g_locale_fingido = NULL;
    TEST_ASSERT_EQUAL_INT(0, parse_double_c_locale("1.5", &v));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, v);
    g_locale_fingido = ""; // NOSONAR: falso positivo, la asercion anterior no corta la prueba
    TEST_ASSERT_EQUAL_INT(1, parse_double_c_locale("1.5", &v));
    TEST_ASSERT_EQUAL_DOUBLE(1.5, v);
}

static void test_un_telefono_necesita_un_numero(void)
{
    TEST_ASSERT_FALSE(cancha_valor_no_vacio(NULL));
    TEST_ASSERT_FALSE(cancha_valor_no_vacio(""));
    TEST_ASSERT_TRUE(cancha_valor_no_vacio("a"));
    TEST_ASSERT_FALSE(cancha_telefono_valido(""));
    TEST_ASSERT_FALSE(cancha_telefono_valido("abc"));
    TEST_ASSERT_TRUE(cancha_telefono_valido("ab1"));
}

static void test_codigos_de_tipo_de_cancha(void)
{
    static const int codigos[] = {5, 7, 8, 11, 99};
    for (int i = 0; i < 5; i++)
    {
        TEST_ASSERT_EQUAL_INT(1 << i, tipo_cancha_bit_desde_codigo(codigos[i]));
        TEST_ASSERT_EQUAL_INT(codigos[i], tipo_cancha_codigo_unico_desde_mask(1 << i));
    }
    TEST_ASSERT_EQUAL_INT(0, tipo_cancha_bit_desde_codigo(6));
    TEST_ASSERT_EQUAL_INT(0, tipo_cancha_codigo_unico_desde_mask(3));
}

static void test_agregar_tipos_a_un_texto(void)
{
    char b[8] = "";
    agregar_texto_tipo_en_buffer(NULL, sizeof(b), "x");
    agregar_texto_tipo_en_buffer(b, sizeof(b), NULL);
    agregar_texto_tipo_en_buffer(b, 0, "x");
    TEST_ASSERT_EQUAL_STRING("", b);
    agregar_texto_tipo_en_buffer(b, sizeof(b), "a");
    agregar_texto_tipo_en_buffer(b, sizeof(b), "b");
    TEST_ASSERT_EQUAL_STRING("a, b", b);
    char lleno[4] = {'a', 'b', 'c', 'd'};
    agregar_texto_tipo_en_buffer(lleno, sizeof(lleno), "z");
    TEST_ASSERT_EQUAL_STRING("abc", lleno);
}

static void test_separadores_de_una_lista(void)
{
    const char *separadores = " ,;/-\t";
    for (int i = 0; separadores[i]; i++)
    {
        TEST_ASSERT_TRUE(es_separador_lista(separadores[i]));
        TEST_ASSERT_TRUE(caracter_valido_tras_numero(separadores[i]));
    }
    TEST_ASSERT_FALSE(es_separador_lista('.'));
    TEST_ASSERT_TRUE(caracter_valido_tras_numero('\0'));
    TEST_ASSERT_FALSE(caracter_valido_tras_numero('a'));
}

static void test_seleccion_de_tipos(void)
{
    int mask = 77;
    int n = 77;
    TEST_ASSERT_FALSE(parsear_seleccion_tipo_cancha(NULL, &mask, &n));
    TEST_ASSERT_FALSE(parsear_seleccion_tipo_cancha("5", NULL, &n));
    TEST_ASSERT_FALSE(parsear_seleccion_tipo_cancha("5", &mask, NULL));
    static const char *const malas[] = {"", " , ", "6", "5a", "x", "5.7"};
    for (size_t i = 0; i < sizeof(malas) / sizeof(malas[0]); i++)
    {
        TEST_ASSERT_FALSE_MESSAGE(parsear_seleccion_tipo_cancha(malas[i], &mask, &n), malas[i]);
    }
    TEST_ASSERT_EQUAL_INT(77, mask);
    TEST_ASSERT_EQUAL_INT(77, n);
    TEST_ASSERT_TRUE(parsear_seleccion_tipo_cancha(" 5-7/5 ; ", &mask, &n));
    TEST_ASSERT_EQUAL_INT(3, mask);
    TEST_ASSERT_EQUAL_INT(2, n);
}

static void test_seleccion_de_superficie(void)
{
    int mask = 77;
    int n = 77;
    int no_se = 77;
    const char *cursor = NULL;
    int codigo = 77;
    TEST_ASSERT_FALSE(parsear_codigo_lista(NULL, &codigo));
    TEST_ASSERT_FALSE(parsear_codigo_lista(&cursor, &codigo));
    cursor = "1";
    TEST_ASSERT_FALSE(parsear_codigo_lista(&cursor, NULL));
    TEST_ASSERT_EQUAL_INT(77, codigo);
    TEST_ASSERT_FALSE(aplicar_opcion_superficie(1, NULL, &no_se));
    TEST_ASSERT_FALSE(aplicar_opcion_superficie(1, &mask, NULL));
    TEST_ASSERT_EQUAL_INT(77, mask);
    TEST_ASSERT_EQUAL_INT(77, no_se);
    TEST_ASSERT_FALSE(parsear_seleccion_superficie(NULL, &mask, &n, &no_se));
    TEST_ASSERT_FALSE(parsear_seleccion_superficie("1", NULL, &n, &no_se));
    TEST_ASSERT_FALSE(parsear_seleccion_superficie("1", &mask, NULL, &no_se));
    TEST_ASSERT_FALSE(parsear_seleccion_superficie("1", &mask, &n, NULL));
    static const char *const malas[] = {"", ", ", "6", "0", "1a", "a", "5-1", "1-5"};
    for (size_t i = 0; i < sizeof(malas) / sizeof(malas[0]); i++)
    {
        TEST_ASSERT_FALSE_MESSAGE(parsear_seleccion_superficie(malas[i], &mask, &n, &no_se), malas[i]);
    }
    TEST_ASSERT_EQUAL_INT(77, mask);
    TEST_ASSERT_TRUE(parsear_seleccion_superficie("1, 4 ,", &mask, &n, &no_se));
    TEST_ASSERT_EQUAL_INT(9, mask);
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_INT(0, no_se);
    TEST_ASSERT_TRUE(parsear_seleccion_superficie("5", &mask, &n, &no_se));
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_INT(1, no_se);
}

static void pedir_superficie(void)
{
    g_res = solicitar_superficie_codigo();
}

static void test_pedir_superficie(void)
{
    static const struct
    {
        const char *entrada;
        int codigo;
    } casos[] = {{"1\n", 1}, {"2\n", 2}, {"3\n", 3}, {"4\n", 4}, {"5\n", 0}, {"1-2\n", 2003}};
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        mono_guion(pedir_superficie, casos[i].entrada);
        TEST_ASSERT_EQUAL_INT_MESSAGE(casos[i].codigo, g_res, casos[i].entrada);
    }
    mono_guion(pedir_superficie, "\nzz\n2\n");
    TEST_ASSERT_EQUAL_INT(2, g_res);
    TEST_ASSERT_TRUE(contiene("Opcion invalida."));
    mono_guion(pedir_superficie, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("No especificada", texto_superficie(SUPERFICIE_MULTI_BASE));
    TEST_ASSERT_EQUAL_STRING("Natural, Otra", texto_superficie(SUPERFICIE_MULTI_BASE + 9));
}

static void pedir_tipo(void)
{
    g_res = solicitar_tipo_cancha_codigo();
}

static void test_pedir_tipo_de_cancha(void)
{
    mono_guion(pedir_tipo, "11\n");
    TEST_ASSERT_EQUAL_INT(11, g_res);
    mono_guion(pedir_tipo, "\n99\n");
    TEST_ASSERT_EQUAL_INT(99, g_res);
    TEST_ASSERT_TRUE(contiene("Opcion invalida."));
    mono_guion(pedir_tipo, "5-7\n");
    TEST_ASSERT_EQUAL_INT(1003, g_res);
    mono_guion(pedir_tipo, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("No especificado", texto_tipo_cancha(TIPO_CANCHA_MULTI_BASE));
}

static void pedir_techada(void)
{
    g_res = solicitar_estado_techada_codigo();
}

static void test_un_menos_uno_escrito_no_es_entrada_cerrada(void)
{
    mono_guion(pedir_techada, "-1\n1\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_TRUE(contiene("Opcion invalida."));
}

static void test_horas(void)
{
    int m = 77;
    int v = 77;
    TEST_ASSERT_FALSE(parsear_dos_digitos(NULL, &v));
    TEST_ASSERT_FALSE(parsear_dos_digitos("12", NULL));
    TEST_ASSERT_FALSE(parsear_dos_digitos("a2", &v));
    TEST_ASSERT_FALSE(parsear_dos_digitos("1a", &v));
    TEST_ASSERT_EQUAL_INT(77, v);
    TEST_ASSERT_FALSE(parsear_hora_hhmm(NULL, &m));
    TEST_ASSERT_FALSE(parsear_hora_hhmm("8:00", NULL));
    static const char *const malas[] = {"", "800", "12345", "8-00", "12-00", "a:00", "8:a0",
                                        "a1:00", "12:a0", "24:00", "23:60", "123:4"
                                       };
    for (size_t i = 0; i < sizeof(malas) / sizeof(malas[0]); i++)
    {
        TEST_ASSERT_FALSE_MESSAGE(parsear_hora_hhmm(malas[i], &m), malas[i]);
    }
    TEST_ASSERT_EQUAL_INT(77, m);
    TEST_ASSERT_TRUE(parsear_hora_hhmm("8:05", &m));
    TEST_ASSERT_EQUAL_INT(485, m);
    TEST_ASSERT_TRUE(parsear_hora_hhmm("23:59", &m));
    TEST_ASSERT_EQUAL_INT(1439, m);
    TEST_ASSERT_TRUE(parsear_hora_hhmm("00:00", &m));
    TEST_ASSERT_EQUAL_INT(0, m);
    TEST_ASSERT_TRUE(hora_hhmm_en_rango(0, 0));
    TEST_ASSERT_FALSE(hora_hhmm_en_rango(-1, 0));
    TEST_ASSERT_FALSE(hora_hhmm_en_rango(0, -1));
}

static void test_hora_fuera_del_dia_se_muestra_sin_dato(void)
{
    char b[8] = "antes";
    formatear_hora_minutos(60, NULL, sizeof(b));
    formatear_hora_minutos(60, b, 0);
    TEST_ASSERT_EQUAL_STRING("antes", b);
    formatear_hora_minutos(-1, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("--:--", b);
    formatear_hora_minutos(1440, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("--:--", b);
    formatear_hora_minutos(1439, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("23:59", b);
    formatear_hora_minutos(0, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("00:00", b);
}

static CanchaCoordenadas g_coords;

static void pedir_coords(void)
{
    g_res = cancha_pedir_coordenadas(&g_coords);
}

static void test_coordenadas_en_los_limites(void)
{
    static const struct
    {
        const char *entrada;
        int ok;
        double lat;
        double lon;
    } casos[] =
    {
        {"90, 180\n", 1, 90, 180}, {"-90, -180\n", 1, -90, -180}, {"90.000001, 0\n", 0, 0, 0},
        {"-90.000001, 0\n", 0, 0, 0}, {"1, 180.000001\n", 0, 0, 0}, {"1, -180.000001\n", 0, 0, 0},
        {"x, 2\n", 0, 0, 0}, {"2, x\n", 0, 0, 0}
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        mono_guion(pedir_coords, casos[i].entrada);
        TEST_ASSERT_EQUAL_INT_MESSAGE(casos[i].ok, g_res, casos[i].entrada);
        TEST_ASSERT_EQUAL_DOUBLE(casos[i].lat, g_coords.latitud);
        TEST_ASSERT_EQUAL_DOUBLE(casos[i].lon, g_coords.longitud);
        TEST_ASSERT_EQUAL_INT(!casos[i].ok, contiene("Coordenadas invalidas"));
    }
}

/* ----------------------------------------------------------- datos y detalle */

static void comunes_con_nombre(void)
{
    g_res = solicitar_datos_comunes_cancha(&g_info, 1);
}

/* telefono, direccion, localidad, tipo, superficie, techada, iluminacion, apertura, cierre,
 * precios, cuatro servicios, cantidad, estado, descripcion, contacto, grabacion, marcador */
#define DATOS "123\nCalle\nZona\n5\n1\n1\n1\n8:00\n22:00\n10\n20\n1\n1\n1\n1\n2\nbien\ndesc\nig\n1\n1\n"

static void test_en_modo_simple_no_se_piden_coordenadas(void)
{
    memset(&g_info, 0, sizeof(g_info));
    TEST_ASSERT_EQUAL_INT(0, solicitar_datos_comunes_cancha(NULL, 1));
    ModeType antes = settings_get()->mode;
    settings_get()->mode = MODE_SIMPLE;
    mono_guion(comunes_con_nombre, "Nombre\n" DATOS);
    settings_get()->mode = antes;
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("Nombre", g_info.nombre);
    TEST_ASSERT_EQUAL_STRING("ig", g_info.contacto_alt);
    TEST_ASSERT_FALSE(contiene("Coordenadas"));
}

static void test_texto_o_defecto_y_completar(void)
{
    TEST_ASSERT_EQUAL_STRING("d", texto_o_defecto(NULL, "d"));
    TEST_ASSERT_EQUAL_STRING("d", texto_o_defecto("", "d"));
    TEST_ASSERT_EQUAL_STRING("v", texto_o_defecto("v", "d"));
    TEST_ASSERT_FALSE(cancha_necesita_completar_info(NULL));
}

static void test_el_detalle_corrige_una_cantidad_sin_sentido(void)
{
    CanchaInfoDetalle info = {0};
    TEST_ASSERT_EQUAL_INT(0, cargar_info_cancha_detalle(1, NULL));
    entorno_sql("INSERT INTO cancha(id, nombre, cantidad_canchas, activa) VALUES(1, 'Uno', 0, 0)");
    TEST_ASSERT_EQUAL_INT(1, cargar_info_cancha_detalle(1, &info));
    TEST_ASSERT_EQUAL_INT(1, info.cantidad_canchas);
    TEST_ASSERT_EQUAL_INT(0, info.flags & CANCHA_FLAG_ACTIVADA);
    entorno_sql("UPDATE cancha SET cantidad_canchas = 3, activa = 1");
    TEST_ASSERT_EQUAL_INT(1, cargar_info_cancha_detalle(1, &info));
    TEST_ASSERT_EQUAL_INT(3, info.cantidad_canchas);
    TEST_ASSERT_EQUAL_INT(CANCHA_FLAG_ACTIVADA, info.flags & CANCHA_FLAG_ACTIVADA);
}

static void imprimir_detalle(void)
{
    imprimir_info_cancha_detalle(1, &g_info);
}

static void imprimir_modificar(void)
{
    imprimir_menu_modificar_cancha(&g_info, 0);
}

static void test_el_detalle_muestra_lo_marcado(void)
{
    memset(&g_info, 0, sizeof(g_info));
    mono_guion(imprimir_detalle, "");
    TEST_ASSERT_TRUE(contiene("Iluminacion        : NO"));
    TEST_ASSERT_TRUE(contiene("Grabacion Partido  : NO"));
    TEST_ASSERT_TRUE(contiene("Estado             : INACTIVA"));
    TEST_ASSERT_FALSE(contiene("Coordenadas        :"));
    mono_guion(imprimir_modificar, "");
    TEST_ASSERT_TRUE(contiene("23) Coordenadas: (sin coordenadas)"));
    g_info.tiene_iluminacion = 1;
    g_info.flags = CANCHA_FLAG_GRABACION | CANCHA_FLAG_ACTIVADA;
    g_info.coordenadas.longitud = 5;
    mono_guion(imprimir_detalle, "");
    TEST_ASSERT_TRUE(contiene("Iluminacion        : SI"));
    TEST_ASSERT_TRUE(contiene("Grabacion Partido  : SI"));
    TEST_ASSERT_TRUE(contiene("Estado             : ACTIVA"));
    TEST_ASSERT_TRUE(contiene("Coordenadas        :"));
    mono_guion(imprimir_modificar, "");
    TEST_ASSERT_FALSE(contiene("(sin coordenadas)"));
    g_info.coordenadas.longitud = 0;
    g_info.coordenadas.latitud = 5;
    mono_guion(imprimir_detalle, "");
    TEST_ASSERT_TRUE(contiene("Coordenadas        :"));
    mono_guion(imprimir_modificar, "");
    TEST_ASSERT_FALSE(contiene("(sin coordenadas)"));
}

/* ------------------------------------------------------------- modificacion */

static void test_actualizar_una_cancha_que_no_existe_no_es_exito(void)
{
    TEST_ASSERT_EQUAL_INT(0, actualizar_campo_texto_cancha(9, "nombre", "x"));
    TEST_ASSERT_EQUAL_INT(0, actualizar_campo_entero_cancha(9, "activa", 1));
    una_cancha();
    TEST_ASSERT_EQUAL_INT(1, actualizar_campo_texto_cancha(1, "nombre", "x"));
    TEST_ASSERT_EQUAL_STRING("x", cancha("nombre"));
}

static void completar(void)
{
    g_res = completar_informacion_cancha(g_id);
}

static void test_completar_informacion(void)
{
    una_cancha();
    mono_guion(completar, "123\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("nulo", cancha("NULLIF(telefono, '')"));
    mock_base_fallar_sql("UPDATE cancha SET telefono");
    mono_guion(completar, DATOS "1, 2\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("nulo", cancha("NULLIF(telefono, '')"));
    mono_guion(completar, DATOS "1, 2\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("123", cancha("telefono"));
    TEST_ASSERT_EQUAL_STRING("1", cancha("tiene_marcador"));
    TEST_ASSERT_EQUAL_STRING("2.0", cancha("longitud"));
    g_id = 9;
    mono_guion(completar, DATOS "1, 2\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    g_id = 1;
    entorno_sql("CREATE TEMP TRIGGER no BEFORE UPDATE ON cancha "
                "BEGIN SELECT RAISE(ABORT, 'no'); END");
    mono_guion(completar, DATOS "1, 2\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    entorno_sql("DROP TRIGGER no");
    /* Cualquier respuesta distinta de 1 deja la cancha sin marcador. */
    static const char sin_marcador[] = "123\nCalle\nZona\n5\n1\n1\n1\n8:00\n22:00\n10\n20\n1\n1\n1\n1\n2\n"
                                       "bien\ndesc\nig\n2\n2\n1, 2\n";
    mono_guion(completar, sin_marcador);
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("2", cancha("tiene_marcador"));
    TEST_ASSERT_EQUAL_STRING("0", cancha("tiene_grabacion"));
}

static void modificar(void)
{
    g_res = procesar_opcion_modificar_cancha(g_id, g_opcion, 0, &g_actualizado);
}

static void test_opciones_de_modificacion(void)
{
    una_cancha();
    TEST_ASSERT_EQUAL_INT(0, procesar_opcion_modificar_cancha(1, 1, 0, NULL));
    TEST_ASSERT_EQUAL_INT(0, procesar_opcion_texto_cancha(1, 1, NULL));
    TEST_ASSERT_EQUAL_INT(0, procesar_opcion_entero_cancha(1, 5, NULL));
    TEST_ASSERT_EQUAL_INT(0, procesar_opcion_cantidad_cancha(1, 17, NULL));
    TEST_ASSERT_EQUAL_INT(0, procesar_opcion_coordenadas_cancha(1, 23, NULL));
    TEST_ASSERT_EQUAL_INT(0, procesar_opcion_completar_info_cancha(1, 24, 1, NULL));
    g_actualizado = 5;
    TEST_ASSERT_EQUAL_INT(0, procesar_opcion_cantidad_cancha(1, 16, &g_actualizado));
    TEST_ASSERT_EQUAL_INT(0, procesar_opcion_coordenadas_cancha(1, 22, &g_actualizado));
    TEST_ASSERT_EQUAL_INT(0, procesar_opcion_completar_info_cancha(1, 23, 1, &g_actualizado));
    TEST_ASSERT_EQUAL_INT(5, g_actualizado);
    char valor[TAM_VALOR_OPCION_CANCHA];
    const char *campo = NULL;
    TEST_ASSERT_EQUAL_INT(0, solicitar_texto_y_campo_cancha(1, NULL, &campo));
    TEST_ASSERT_EQUAL_INT(0, solicitar_texto_y_campo_cancha(1, valor, NULL));
    TEST_ASSERT_NULL(campo);
}

static void test_marcador_no_se_guarda_como_dos(void)
{
    una_cancha();
    g_opcion = 22;
    mono_guion(modificar, "2\n");
    TEST_ASSERT_EQUAL_INT(1, g_actualizado);
    TEST_ASSERT_EQUAL_STRING("2", cancha("tiene_marcador"));
    mono_guion(modificar, "1\n");
    TEST_ASSERT_EQUAL_STRING("1", cancha("tiene_marcador"));
}

static void test_coordenadas_al_modificar(void)
{
    una_cancha();
    g_opcion = 23;
    mono_guion(modificar, "200, 1\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_INT(0, g_actualizado);
    mono_guion(modificar, "");
    TEST_ASSERT_EQUAL_INT(0, g_actualizado);
    mock_base_fallar_sql("UPDATE cancha SET latitud");
    mono_guion(modificar, "1, 2\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, g_actualizado);
    TEST_ASSERT_EQUAL_STRING("nulo", cancha("latitud"));
    /* La entrada se cierra justo despues de las coordenadas: no se guardan. */
    g_falla = "feof";
    mono_guion(modificar, "1, 2\n");
    g_falla = NULL;
    TEST_ASSERT_EQUAL_STRING("nulo", cancha("latitud"));
    entorno_sql("CREATE TEMP TRIGGER no BEFORE UPDATE ON cancha "
                "BEGIN SELECT RAISE(ABORT, 'no'); END");
    mono_guion(modificar, "1, 2\n");
    TEST_ASSERT_EQUAL_INT(0, g_actualizado);
    entorno_sql("DROP TRIGGER no");
    mono_guion(modificar, "1, 2\n");
    TEST_ASSERT_EQUAL_INT(1, g_actualizado);
    TEST_ASSERT_EQUAL_STRING("1.0", cancha("latitud"));
    g_id = 9;
    mono_guion(modificar, "1, 2\n");
    TEST_ASSERT_EQUAL_INT(0, g_actualizado);
}

static void completar_opcion(void)
{
    g_res = procesar_opcion_completar_info_cancha(1, 24, g_opcion, &g_actualizado);
}

static void test_completar_solo_si_hace_falta(void)
{
    una_cancha();
    g_opcion = 0;
    mono_guion(completar_opcion, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("ya tiene informacion suficiente"));
    g_opcion = 1;
    mono_guion(completar_opcion, DATOS "1, 2\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_INT(1, g_actualizado);
    TEST_ASSERT_EQUAL_STRING("123", cancha("telefono"));
}

/* ----------------------------------------------------------------- borrados */

static void reasignar(void)
{
    g_res = reasignar_partidos_y_eliminar_cancha(1, 2);
}

static void dos_canchas_con_partido(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Uno'), (2, 'Dos')");
    partido_en_cancha(1);
}

static void comprobar_nada_cambio(void)
{
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM cancha"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT cancha_id FROM partido"));
}

static void test_si_la_reasignacion_falla_no_cambia_nada(void)
{
    static const char *const sqls[] = {"BEGIN IMMEDIATE", "UPDATE partido SET cancha_id",
                                       "DELETE FROM cancha", "COMMIT"
                                      };
    dos_canchas_con_partido();
    for (int i = 0; i < 4; i++)
    {
        mock_base_fallar_sql(sqls[i]);
        mono_guion(reasignar, "");
        mock_base_fallar_sql(NULL);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_res, sqls[i]);
        comprobar_nada_cambio();
    }
    static const char *const triggers[] =
    {
        "CREATE TEMP TRIGGER no BEFORE UPDATE ON partido BEGIN SELECT RAISE(ABORT, 'no'); END",
        "CREATE TEMP TRIGGER no BEFORE DELETE ON cancha BEGIN SELECT RAISE(ABORT, 'no'); END"
    };
    for (int i = 0; i < 2; i++)
    {
        entorno_sql(triggers[i]);
        mono_guion(reasignar, "");
        TEST_ASSERT_EQUAL_INT(0, g_res);
        entorno_sql("DROP TRIGGER no");
        comprobar_nada_cambio();
    }
    mono_guion(reasignar, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT cancha_id FROM partido"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM cancha"));
}

static void sql_malo(void)
{
    g_res = ejecutar_sql_simple("INSERT INTO cancha(id) VALUES(50)");
}

static void test_un_error_de_sql_se_muestra(void)
{
    mono_guion(sql_malo, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("Error SQL: NOT NULL constraint failed"));
    g_falla = "sqlite3_exec";
    mono_guion(sql_malo, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_FALSE(contiene("Error SQL"));
}

static const char *g_detalle;

static void confirmar_borrado(void)
{
    g_res = confirmar_borrado_irreversible_cancha(1, g_detalle);
}

static void test_la_advertencia_sin_detalle(void)
{
    static const char *const detalles[] = {NULL, ""};
    for (int i = 0; i < 2; i++)
    {
        g_detalle = detalles[i];
        mono_guion(confirmar_borrado, "s\nBORRAR CANCHA 1\n");
        TEST_ASSERT_EQUAL_INT(1, g_res);
        TEST_ASSERT_TRUE(contiene("Esta operacion es IRREVERSIBLE."));
        TEST_ASSERT_FALSE(contiene("(null)"));
    }
}

static char g_motivo[256];

static void eliminar_todo(void)
{
    g_res = eliminar_cancha_y_partidos_asociados(g_id, 0, g_motivo, sizeof(g_motivo));
}

static void test_si_el_borrado_total_falla_explica_el_motivo(void)
{
    dos_canchas_con_partido();
    mock_base_fallar_sql("SAVEPOINT cancha_eliminar");
    mono_guion(eliminar_todo, "");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(g_motivo[0] != '\0');
    comprobar_nada_cambio();
    mock_base_fallar_sql("DELETE FROM cancha");
    mono_guion(eliminar_todo, "");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, g_res);
    comprobar_nada_cambio();
    entorno_sql("CREATE TEMP TRIGGER no BEFORE DELETE ON cancha "
                "BEGIN SELECT RAISE(ABORT, 'prohibido'); END");
    mono_guion(eliminar_todo, "");
    entorno_sql("DROP TRIGGER no");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("prohibido", g_motivo);
    comprobar_nada_cambio();
    g_id = 9;
    mono_guion(eliminar_todo, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("la cancha no existe", g_motivo);
}

static void eliminar_sin_partidos(void)
{
    eliminar_cancha_sin_partidos_asociados(g_id);
}

static void test_borrar_una_cancha_sin_partidos_que_falla(void)
{
    una_cancha();
    mock_base_fallar_sql("DELETE FROM cancha");
    mono_guion(eliminar_sin_partidos, "s\nBORRAR CANCHA 1\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE(contiene("Error al eliminar la cancha."));
    entorno_sql("CREATE TEMP TRIGGER no BEFORE DELETE ON cancha "
                "BEGIN SELECT RAISE(ABORT, 'prohibido'); END");
    mono_guion(eliminar_sin_partidos, "s\nBORRAR CANCHA 1\n\n");
    entorno_sql("DROP TRIGGER no");
    TEST_ASSERT_TRUE(contiene("Error al eliminar la cancha: prohibido"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM cancha"));
    g_id = 9;
    mono_guion(eliminar_sin_partidos, "s\nBORRAR CANCHA 9\n\n");
    TEST_ASSERT_TRUE(contiene("la cancha no existe"));
}

static void reasignando(void)
{
    procesar_eliminacion_reasignando_partidos_cancha(1, 1);
}

static void test_destino_de_reasignacion(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre, activa) VALUES(1, 'Uno', 1), (2, 'Dos', 1), "
                "(3, 'Tres', 0)");
    partido_en_cancha(1);
    mono_guion(reasignando, "0\n");
    TEST_ASSERT_FALSE(contiene("invalida"));
    static const char *const malos[] = {"1\n\n", "9\n\n", "3\n\n"};
    for (int i = 0; i < 3; i++)
    {
        mono_guion(reasignando, malos[i]);
        TEST_ASSERT_TRUE_MESSAGE(contiene("Cancha destino invalida."), malos[i]);
        TEST_ASSERT_FALSE(contiene("IRREVERSIBLE"));
    }
    mock_base_fallar_sql("UPDATE partido SET cancha_id");
    mono_guion(reasignando, "2\ns\nBORRAR CANCHA 1\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE(contiene("No se pudo completar la reasignacion"));
    TEST_ASSERT_EQUAL_INT(3, entorno_entero("SELECT COUNT(*) FROM cancha"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT cancha_id FROM partido"));
}

static void con_partidos(void)
{
    procesar_eliminacion_con_partidos_asociados_cancha(1, 1);
}

static void test_sin_revisar_los_gastos_no_se_borra(void)
{
    dos_canchas_con_partido();
    g_falla = "partido_preguntar_borrar_gastos_por";
    mono_guion(con_partidos, "s\nBORRAR CANCHA 1\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudieron revisar los gastos"));
    comprobar_nada_cambio();
}

static void retirar(void)
{
    procesar_retiro_cancha(1);
}

static void test_retirar_una_cancha(void)
{
    una_cancha();
    mono_guion(retirar, "n\n");
    TEST_ASSERT_EQUAL_STRING("1", cancha("IFNULL(activa, 1)"));
    mock_base_fallar_sql("UPDATE cancha SET activa");
    mono_guion(retirar, "s\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE(contiene("No se pudo marcar la cancha como inactiva."));
    TEST_ASSERT_EQUAL_STRING("1", cancha("IFNULL(activa, 1)"));
    mono_guion(retirar, "s\n\n");
    TEST_ASSERT_EQUAL_STRING("0", cancha("activa"));
}

static void asociada(void)
{
    procesar_cancha_con_partidos_asociados(1, 1);
}

static void test_cancelar_no_borra(void)
{
    dos_canchas_con_partido();
    mono_guion(asociada, "0\n");
    TEST_ASSERT_FALSE(contiene("invalida"));
    comprobar_nada_cambio();
}

static void test_cero_cancela_cada_pantalla(void)
{
    static void (*const acciones[])(void) = {cargar_imagen_cancha, ver_imagen_cancha,
                                             ver_informacion_cancha, reactivar_cancha
                                            };
    una_cancha();
    for (int i = 0; i < 4; i++)
    {
        TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(acciones[i], "0\n"));
        TEST_ASSERT_FALSE(contiene("inexistente"));
        TEST_ASSERT_FALSE(contiene("no existe"));
        TEST_ASSERT_FALSE(contiene("Presione ENTER"));
    }
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
}

/* ------------------------------------------------------------------- imagen */

static void test_imagen_sin_ruta_valida(void)
{
    char ruta[40] = "antes";
    mock_sistema.abrir_ok = 1;
    TEST_ASSERT_EQUAL_INT(0, abrir_imagen_en_sistema(NULL));
    TEST_ASSERT_EQUAL_INT(0, abrir_imagen_en_sistema(""));
    TEST_ASSERT_EQUAL_INT(0, abrir_imagen_en_sistema("no_existe.png"));
    TEST_ASSERT_EQUAL_INT(0, abrir_imagen_en_sistema("a&b.png"));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
    TEST_ASSERT_EQUAL_INT(0, obtener_ruta_imagen_cancha_db(1, NULL, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, obtener_ruta_imagen_cancha_db(1, ruta, 0));
    TEST_ASSERT_EQUAL_INT(0, construir_ruta_absoluta_imagen_cancha_por_id(1, NULL, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, construir_ruta_absoluta_imagen_cancha_por_id(1, ruta, 0));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
    entorno_sql("INSERT INTO cancha(id, nombre, imagen_ruta) VALUES(1, 'a', NULL), (2, 'b', ''), "
                "(3, 'c', 'imagenes/larga.png')");
    TEST_ASSERT_EQUAL_INT(0, obtener_ruta_imagen_cancha_db(1, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, obtener_ruta_imagen_cancha_db(2, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
    TEST_ASSERT_EQUAL_INT(0, obtener_ruta_imagen_cancha_db(3, ruta, 5));
    TEST_ASSERT_EQUAL_INT(1, obtener_ruta_imagen_cancha_db(3, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("imagenes/larga.png", ruta);
}

/* ------------------------------------------------------------------ listado */

static CanchaListadoCtx *g_lista;

static void fila(void)
{
    sqlite3_stmt *stmt = NULL;
    if (db_prepare_stmt(&stmt, "SELECT 4, NULL, 0, 0, 0, 0, 0, 0") && sqlite3_step(stmt) == SQLITE_ROW)
    {
        render_cancha_fila(stmt, g_lista);
    }
    db_stmt_release(stmt);
}

static void test_una_fila_sin_nombre(void)
{
    static CanchaListadoCtx sin_separador; /* g_lista la sigue apuntando al salir */
    CanchaListadoCtx *ctxs[] = {NULL, &sin_separador};
    for (int i = 0; i < 2; i++)
    {
        g_lista = ctxs[i];
        mono_guion(fila, "");
        TEST_ASSERT_TRUE(contiene("(sin nombre)"));
        TEST_ASSERT_TRUE(contiene(" | Partidos:  0 | "));
    }
}

static void exportar_listado(void)
{
    g_res = cancha_listado_exportar(NULL);
}

static void test_exportar_sin_contexto_usa_todas(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre, activa) VALUES(1, 'Activa', 1), (2, 'Baja', 0)");
    mono_guion(exportar_listado, "1\n\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    char *txt = entorno_leer(get_export_path("canchas_informacion.txt"), NULL);
    TEST_ASSERT_NOT_NULL(txt);
    TEST_ASSERT_NOT_NULL(strstr(txt, "Activa"));
    TEST_ASSERT_NOT_NULL(strstr(txt, "Baja"));
    free(txt);
}

static void filtro(void)
{
    int v = 7;
    g_res = cancha_pedir_filtro_estado(&v);
    g_actualizado = v;
}

static void orden(void)
{
    int v = 7;
    g_res = cancha_pedir_orden(&v);
    g_actualizado = v;
}

static void test_cancelar_filtro_y_orden(void)
{
    static void (*const pantallas[])(void) = {filtro, orden};
    for (int i = 0; i < 2; i++)
    {
        mono_guion(pantallas[i], "-1\n");
        TEST_ASSERT_EQUAL_INT(0, g_res);
        TEST_ASSERT_EQUAL_INT(7, g_actualizado);
        TEST_ASSERT_FALSE(contiene("Opcion invalida."));
        mono_guion(pantallas[i], "0\n");
        TEST_ASSERT_EQUAL_INT(0, g_res);
        TEST_ASSERT_EQUAL_INT(7, g_actualizado);
        TEST_ASSERT_FALSE(contiene("Opcion invalida."));
    }
    mono_guion(orden, "-2\n\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("Opcion invalida."));
    TEST_ASSERT_EQUAL_INT(0, cancha_listado_reconfigurar(NULL));
}

static void listar(void)
{
    listar_canchas();
}

static void test_separador_sin_consola_unicode(void)
{
    una_cancha();
    mono_guion(listar, "0\n0\n");
    TEST_ASSERT_TRUE(contiene("Uno"));
    g_falla = "consola_soporta_unicode";
    mono_guion(listar, "0\n0\n");
    TEST_ASSERT_TRUE(contiene(" \u2502 Partidos:"));
}

/* -------------------------------------------------------------- exportacion */

static void test_argumentos_nulos_al_exportar(void)
{
    sqlite3_stmt *stmt = NULL;
    int id = 7;
    int todas = 7;
    CanchaInfoDetalle info = {0};
    char nombre[64] = "antes";
    TEST_ASSERT_EQUAL_INT(0, cancha_export_preparar_stmt(NULL, 1, 0, 0));
    cancha_export_cargar_desde_stmt(NULL, &id, &info);
    cancha_export_cargar_desde_stmt((sqlite3_stmt *)&id, NULL, &info);
    cancha_export_cargar_desde_stmt((sqlite3_stmt *)&id, &id, NULL);
    TEST_ASSERT_EQUAL_INT(7, id);
    cancha_export_generar_nombre_archivo(NULL, sizeof(nombre), "txt", 1, 0, 0);
    cancha_export_generar_nombre_archivo(nombre, 0, "txt", 1, 0, 0);
    cancha_export_generar_nombre_archivo(nombre, sizeof(nombre), NULL, 1, 0, 0);
    TEST_ASSERT_EQUAL_STRING("antes", nombre);
    TEST_ASSERT_EQUAL_INT(0, cancha_export_solicitar_alcance(NULL, &id));
    TEST_ASSERT_EQUAL_INT(0, cancha_export_solicitar_alcance(&todas, NULL));
    TEST_ASSERT_EQUAL_INT(7, todas);
    TEST_ASSERT_EQUAL_INT(-1, cancha_export_ejecutar_formato(6, 1, 0, 0));
    TEST_ASSERT_EQUAL_STRING("ACTIVA", cancha_export_estado_texto(1));
    TEST_ASSERT_EQUAL_STRING("INACTIVA", cancha_export_estado_texto(0));
    TEST_ASSERT_FALSE(cancha_export_preparar_stmt(&stmt, 0, 1, 0) == 0);
    db_stmt_release(stmt);
}

static void test_columnas_nulas_y_cantidad_invalida_al_exportar(void)
{
    sqlite3_stmt *stmt = NULL;
    CanchaInfoDetalle info;
    int id = 0;
    TEST_ASSERT_TRUE(db_prepare_stmt(&stmt, "SELECT 3, NULL, '', '', '', 0, 0, 2, 0, -1, -1, 0, 0, "
                                     "0, 0, 0, 0, 0, NULL, '', '', 1, 0, 2"));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    TEST_ASSERT_EQUAL_STRING("", cancha_export_col_text(stmt, 1));
    cancha_export_cargar_desde_stmt(stmt, &id, &info);
    db_stmt_release(stmt);
    TEST_ASSERT_EQUAL_INT(3, id);
    TEST_ASSERT_EQUAL_INT(1, info.cantidad_canchas);
    TEST_ASSERT_EQUAL_INT(CANCHA_FLAG_ACTIVADA, info.flags);
}

static void test_csv_duplica_las_comillas(void)
{
    const char *ruta = get_export_path("campo.csv");
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, ruta, "w"));
    cancha_export_write_csv_field(f, "El \"Nido\"");
    cancha_export_write_csv_field(f, NULL);
    fclose(f);
    char *txt = entorno_leer(ruta, NULL);
    TEST_ASSERT_EQUAL_STRING("\"El \"\"Nido\"\"\"\"\"", txt);
    free(txt);
}

static void exportar_formato(void)
{
    g_res = cancha_export_ejecutar_formato(g_opcion, 1, 0, 0);
}

static void test_un_archivo_que_no_se_termina_de_escribir_no_es_exito(void)
{
    una_cancha();
    g_falla = "app_fclose_escritura";
    for (g_opcion = 1; g_opcion <= 4; g_opcion++)
    {
        mono_guion(exportar_formato, "");
        TEST_ASSERT_EQUAL_INT(0, g_res);
        TEST_ASSERT_TRUE(contiene("no se pudo escribir el archivo"));
        TEST_ASSERT_FALSE(contiene("Exportado"));
    }
}

static void exportar_pdf(void)
{
    g_res = cancha_export_info_pdf(1, 0, 0);
}

static void test_fallos_del_pdf(void)
{
    una_cancha();
    g_falla = "pdf_append_page";
    mono_guion(exportar_pdf, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("Error al crear pagina PDF."));
    g_falla = "pdf_save";
    mono_guion(exportar_pdf, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("Error al guardar PDF (0): error desconocido"));
    g_falla = "pdf_add_text";
    mono_guion(exportar_pdf, "");
    TEST_ASSERT_TRUE(contiene("no se pudo escribir texto (0): error desconocido"));
}

static void test_una_linea_sin_documento_no_hace_nada(void)
{
    int algo = 0;
    struct pdf_doc *doc = (struct pdf_doc *)&algo;
    struct pdf_object *pag = (struct pdf_object *)&algo;
    CanchaExportPdfCtx casos[] = {{NULL, pag, 100, 0, 40}, {doc, NULL, 100, 0, 40}};
    for (int i = 0; i < 2; i++)
    {
        CanchaExportPdfCtx r = cancha_export_pdf_add_line(casos[i], "x", 10, 12);
        TEST_ASSERT_EQUAL_FLOAT(100, r.y);
    }
    CanchaExportPdfCtx r = cancha_export_pdf_add_line((CanchaExportPdfCtx)
    {
        doc, pag, 100, 0, 40
    }, NULL, 10, 12);
    TEST_ASSERT_EQUAL_FLOAT(100, r.y);
    g_falla = "pdf_append_page";
    r = cancha_export_pdf_add_line((CanchaExportPdfCtx)
    {
        doc, pag, 10, 0, 40
    }, "x", 10, 12);
    TEST_ASSERT_NULL(r.page);
}

static void exportar_por_modo(void)
{
    g_res = cancha_export_ejecutar_por_modo(1, 1, 0, 0);
}

static void exportar_menu(void)
{
    exportar_informacion_canchas();
}

static void test_cancelar_la_exportacion(void)
{
    una_cancha();
    mono_guion(exportar_por_modo, "0\n");
    TEST_ASSERT_EQUAL_INT(-2, g_res);
    mono_guion(exportar_menu, "1\n0\n");
    TEST_ASSERT_FALSE(contiene("Opcion invalida."));
    TEST_ASSERT_FALSE(contiene("No se pudo completar"));
    mono_guion(exportar_menu, "1\n1\n0\n");
    TEST_ASSERT_FALSE(contiene("Opcion invalida."));
    TEST_ASSERT_FALSE(contiene("No se pudo completar"));
    TEST_ASSERT_FALSE(contiene("Exportad"));
}

/* 4294967301 daba la vuelta y se leia como 5. */
static void test_un_codigo_enorme_no_se_lee_como_otro(void)
{
    int mask = 0;
    int cuantos = 0;
    int codigo = 0;
    const char *cursor = "4294967301";
    TEST_ASSERT_FALSE(parsear_seleccion_tipo_cancha(cursor, &mask, &cuantos));
    TEST_ASSERT_FALSE(parsear_codigo_lista(&cursor, &codigo));
    TEST_ASSERT_EQUAL_INT(0, mask);
    TEST_ASSERT_EQUAL_INT(0, codigo);
    cursor = "999";
    TEST_ASSERT_TRUE(parsear_codigo_lista(&cursor, &codigo));
    TEST_ASSERT_EQUAL_INT(999, codigo);
    cursor = "1000";
    TEST_ASSERT_FALSE(parsear_codigo_lista(&cursor, &codigo));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_cancha"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_numeros_con_punto_decimal_sin_depender_del_idioma);
    RUN_TEST(test_un_telefono_necesita_un_numero);
    RUN_TEST(test_codigos_de_tipo_de_cancha);
    RUN_TEST(test_agregar_tipos_a_un_texto);
    RUN_TEST(test_separadores_de_una_lista);
    RUN_TEST(test_seleccion_de_tipos);
    RUN_TEST(test_seleccion_de_superficie);
    RUN_TEST(test_pedir_superficie);
    RUN_TEST(test_pedir_tipo_de_cancha);
    RUN_TEST(test_un_menos_uno_escrito_no_es_entrada_cerrada);
    RUN_TEST(test_horas);
    RUN_TEST(test_hora_fuera_del_dia_se_muestra_sin_dato);
    RUN_TEST(test_coordenadas_en_los_limites);
    RUN_TEST(test_en_modo_simple_no_se_piden_coordenadas);
    RUN_TEST(test_texto_o_defecto_y_completar);
    RUN_TEST(test_el_detalle_corrige_una_cantidad_sin_sentido);
    RUN_TEST(test_el_detalle_muestra_lo_marcado);
    RUN_TEST(test_actualizar_una_cancha_que_no_existe_no_es_exito);
    RUN_TEST(test_completar_informacion);
    RUN_TEST(test_opciones_de_modificacion);
    RUN_TEST(test_marcador_no_se_guarda_como_dos);
    RUN_TEST(test_coordenadas_al_modificar);
    RUN_TEST(test_completar_solo_si_hace_falta);
    RUN_TEST(test_si_la_reasignacion_falla_no_cambia_nada);
    RUN_TEST(test_un_error_de_sql_se_muestra);
    RUN_TEST(test_la_advertencia_sin_detalle);
    RUN_TEST(test_si_el_borrado_total_falla_explica_el_motivo);
    RUN_TEST(test_borrar_una_cancha_sin_partidos_que_falla);
    RUN_TEST(test_destino_de_reasignacion);
    RUN_TEST(test_sin_revisar_los_gastos_no_se_borra);
    RUN_TEST(test_retirar_una_cancha);
    RUN_TEST(test_cancelar_no_borra);
    RUN_TEST(test_cero_cancela_cada_pantalla);
    RUN_TEST(test_imagen_sin_ruta_valida);
    RUN_TEST(test_una_fila_sin_nombre);
    RUN_TEST(test_exportar_sin_contexto_usa_todas);
    RUN_TEST(test_cancelar_filtro_y_orden);
    RUN_TEST(test_separador_sin_consola_unicode);
    RUN_TEST(test_argumentos_nulos_al_exportar);
    RUN_TEST(test_columnas_nulas_y_cantidad_invalida_al_exportar);
    RUN_TEST(test_csv_duplica_las_comillas);
    RUN_TEST(test_un_archivo_que_no_se_termina_de_escribir_no_es_exito);
    RUN_TEST(test_fallos_del_pdf);
    RUN_TEST(test_una_linea_sin_documento_no_hace_nada);
    RUN_TEST(test_cancelar_la_exportacion);
    RUN_TEST(test_un_codigo_enorme_no_se_lee_como_otro);
    entorno_cerrar();
    return UNITY_END();
}
