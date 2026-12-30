/* import.c por dentro: lineas cortadas o sin datos, limites de tamanio y fallos del sistema. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_archivos.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "cJSON.h"
#include "db.h"
#include "import.h"
#include "menu.h"
#include "partido.h"
#include "settings.h"
#include "utils.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static errno_t falso_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    if (FALLA(fopen_s))
    {
        *f = NULL;
        return 0;
    }
    return fopen_s(f, ruta, modo);
}

static errno_t falso_localtime_s(struct tm *t, const time_t *cuando)
{
    return FALLA(localtime_s) ? 1 : localtime_s(t, cuando);
}

static int falso_rename(const char *de, const char *a)
{
    return FALLA(rename) ? -1 : rename(de, a);
}

#define fopen_s falso_fopen_s
#define localtime_s falso_localtime_s
#define rename falso_rename
#include "../../import.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef fopen_s
#undef localtime_s
#undef rename

static int g_res;

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

/* Ruta dentro de la carpeta de importacion del sandbox. */
static const char *en_importaciones(const char *nombre)
{
    static char ruta[1100];
    build_filename(nombre, ruta, sizeof(ruta));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(ruta, "sandbox"), ruta);
    return ruta;
}

static void escribir(const char *nombre, const char *texto)
{
    entorno_escribir(en_importaciones(nombre), texto, strlen(texto));
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    remove(en_importaciones("partidos.json"));
    remove(en_importaciones(".sync_partidos_auto"));
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_memoria_fallar(0, 0);
    mock_archivos_fallar(0, 0);
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void leer_entero(void)
{
    char *texto = read_file_content(en_importaciones("grande.txt"));
    g_res = texto ? (int)strlen(texto) : -1;
    free(texto);
}

static void test_el_archivo_entra_hasta_diez_megas(void)
{
    const size_t tope = 10485760;
    char *datos = malloc(tope + 1);
    TEST_ASSERT_NOT_NULL(datos);
    memset(datos, 'a', tope + 1);
    entorno_escribir(en_importaciones("grande.txt"), datos, tope);
    mono_guion(leer_entero, "");
    TEST_ASSERT_EQUAL_INT((int)tope, g_res);
    entorno_escribir(en_importaciones("grande.txt"), datos, tope + 1);
    mono_guion(leer_entero, "");
    TEST_ASSERT_EQUAL_INT(-1, g_res);
    entorno_escribir(en_importaciones("grande.txt"), datos, 0);
    mono_guion(leer_entero, "");
    TEST_ASSERT_EQUAL_INT(-1, g_res);
    free(datos);
    remove(en_importaciones("grande.txt"));
}

static void abrir_sin_archivo(void)
{
    g_res = read_file_content(en_importaciones("uno.txt")) == NULL &&
            abrir_ruta_texto_importacion(en_importaciones("uno.txt"), false) == NULL;
}

static void test_abrir_que_no_da_archivo(void)
{
    escribir("uno.txt", "x");
    g_falla = "fopen_s";
    mono_guion(abrir_sin_archivo, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_TRUE(contiene("No se pudo abrir el archivo"));
}

static void test_abrir_sin_saltar_cabecera(void)
{
    char linea[16];
    escribir("uno.txt", "primera\nsegunda\n");
    FILE *f = abrir_ruta_texto_importacion(en_importaciones("uno.txt"), false);
    TEST_ASSERT_NOT_NULL(f);
    TEST_ASSERT_NOT_NULL(fgets(linea, sizeof(linea), f));
    fclose(f);
    TEST_ASSERT_EQUAL_STRING("primera\n", linea);
}

static void test_cargar_un_array_sin_pedir_la_cuenta(void)
{
    escribir("cosas.json", "[1,2]");
    cJSON *json = cargar_json_array("cosas.json", "cosas", NULL);
    TEST_ASSERT_EQUAL_INT(2, cJSON_GetArraySize(json));
    cJSON_Delete(json);
}

static void test_mes_y_anio_de_una_fecha(void)
{
    char mes[16] = "antes";
    TEST_ASSERT_EQUAL_INT(0, obtener_mes_anio_desde_fecha(NULL, mes, sizeof(mes)));
    TEST_ASSERT_EQUAL_INT(0, obtener_mes_anio_desde_fecha("2026-03-09", NULL, sizeof(mes)));
    TEST_ASSERT_EQUAL_INT(0, obtener_mes_anio_desde_fecha("2026-03-09", mes, 7));
    TEST_ASSERT_EQUAL_STRING("antes", mes);
    TEST_ASSERT_EQUAL_INT(1, obtener_mes_anio_desde_fecha("2026-03-09", mes, 8));
    TEST_ASSERT_EQUAL_STRING("2026-03", mes);
    TEST_ASSERT_EQUAL_INT(1, obtener_mes_anio_desde_fecha("09/03/2026", mes, 8));
    TEST_ASSERT_EQUAL_STRING("2026-03", mes);
    static const char *const malas[] = {"2026-03-9", "2026-03x09", "09/03x2026", "09x03/2026"};
    for (int i = 0; i < 4; i++)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, obtener_mes_anio_desde_fecha(malas[i], mes, sizeof(mes)),
                                      malas[i]);
        TEST_ASSERT_EQUAL_STRING("", mes);
    }
}

static void test_campos_de_camiseta_y_lesion_sin_datos(void)
{
    static CamisetaData c;
    static LesionData l;
    static EstadisticaData e;
    char nombre[] = "Roja  ";
    TEST_ASSERT_EQUAL_INT(0, parse_camiseta_data(1, NULL, &c));
    TEST_ASSERT_EQUAL_INT(0, parse_camiseta_data(1, nombre, NULL));
    TEST_ASSERT_EQUAL_STRING("Roja  ", nombre);
    TEST_ASSERT_EQUAL_INT(0, parse_camiseta_txt_line(NULL, &c));
    TEST_ASSERT_EQUAL_INT(0, parse_camiseta_csv_line(NULL, &c));

    l.id = 77;
    TEST_ASSERT_EQUAL_INT(0, parse_lesion_data(1, NULL, "t", "d", "f", &l));
    TEST_ASSERT_EQUAL_INT(0, parse_lesion_data(1, "j", NULL, "d", "f", &l));
    TEST_ASSERT_EQUAL_INT(0, parse_lesion_data(1, "j", "t", NULL, "f", &l));
    TEST_ASSERT_EQUAL_INT(0, parse_lesion_data(1, "j", "t", "d", NULL, &l));
    TEST_ASSERT_EQUAL_INT(0, parse_lesion_data(1, "j", "t", "d", "f", NULL));
    TEST_ASSERT_EQUAL_INT(77, l.id);
    TEST_ASSERT_EQUAL_INT(0, parse_lesion_line(NULL, &l, scan_lesion_txt_fields));
    TEST_ASSERT_EQUAL_INT(0, parse_lesion_line("1 - a|b|c|d", &l, NULL));
    TEST_ASSERT_EQUAL_INT(0, parse_lesion_csv_line(NULL, &l));
    TEST_ASSERT_EQUAL_INT(77, l.id);

    e.goles = 9;
    TEST_ASSERT_EQUAL_INT(0, parse_estadistica_data(NULL, &e));
    TEST_ASSERT_EQUAL_INT(0, parse_estadistica_data(&e, NULL));
    TEST_ASSERT_EQUAL_INT(0, parse_estadistica_txt_line(NULL, &e));
    TEST_ASSERT_EQUAL_INT(0, parse_estadistica_csv_line(NULL, &e));
    TEST_ASSERT_EQUAL_INT(9, e.goles);
}

static void test_quitar_comillas_sin_pasarse_del_lugar(void)
{
    char dest[8] = "zzzzzzz";
    TEST_ASSERT_EQUAL_STRING("abc", csv_sin_comillas("abcdef", dest, 4));
    TEST_ASSERT_EQUAL_CHAR('z', dest[4]);
}

static void test_recortar_un_tramo(void)
{
    char d[5] = "ant";
    const char *t = "  ab  ";
    TEST_ASSERT_EQUAL_INT(0, copy_trimmed_span(NULL, t + 6, d, sizeof(d)));
    TEST_ASSERT_EQUAL_INT(0, copy_trimmed_span(t, NULL, d, sizeof(d)));
    TEST_ASSERT_EQUAL_INT(0, copy_trimmed_span(t, t + 6, NULL, sizeof(d)));
    TEST_ASSERT_EQUAL_INT(0, copy_trimmed_span(t, t + 6, d, 0));
    TEST_ASSERT_EQUAL_INT(0, copy_trimmed_span(t + 3, t + 2, d, sizeof(d)));
    TEST_ASSERT_EQUAL_STRING("ant", d);
    TEST_ASSERT_EQUAL_INT(1, copy_trimmed_span(t, t + 6, d, 3));
    TEST_ASSERT_EQUAL_STRING("ab", d);
    TEST_ASSERT_EQUAL_INT(0, copy_trimmed_span(t, t + 6, d, 2));
    TEST_ASSERT_EQUAL_INT(0, copy_trimmed_span(t, t + 2, d, sizeof(d)));
    TEST_ASSERT_EQUAL_STRING("", d);
    TEST_ASSERT_EQUAL_INT(0, copy_trimmed_span(t, t, d, sizeof(d)));
}

static void test_el_numero_antes_del_separador(void)
{
    int id = 5;
    const char *resto = "antes";
    TEST_ASSERT_EQUAL_INT(0, parse_id_prefix("1-x", '-', NULL, &resto));
    TEST_ASSERT_EQUAL_INT(0, parse_id_prefix("1-x", '-', &id, NULL));
    TEST_ASSERT_EQUAL_INT(0, parse_id_prefix("1 x", '-', &id, &resto));
    TEST_ASSERT_EQUAL_INT(0, parse_id_prefix("  -x", '-', &id, &resto));
    TEST_ASSERT_EQUAL_INT(0, parse_id_prefix("00000000000000000000000000000001-x", '-', &id, &resto));
    TEST_ASSERT_EQUAL_INT(0, parse_id_prefix("1a-x", '-', &id, &resto));
    TEST_ASSERT_EQUAL_INT(0, parse_id_prefix("99999999999-x", '-', &id, &resto));
    TEST_ASSERT_EQUAL_INT(0, parse_id_prefix("2147483648-x", '-', &id, &resto));
    TEST_ASSERT_EQUAL_INT(0, parse_id_prefix("-2147483649:x", ':', &id, &resto));
    TEST_ASSERT_EQUAL_INT(0, parse_id_prefix(NULL, '-', &id, &resto));
    TEST_ASSERT_EQUAL_INT(5, id);
    TEST_ASSERT_EQUAL_STRING("antes", resto);
    TEST_ASSERT_EQUAL_INT(1, parse_id_prefix(" 12 -x", '-', &id, &resto));
    TEST_ASSERT_EQUAL_INT(12, id);
    TEST_ASSERT_EQUAL_STRING("x", resto);
}

static void test_campos_separados(void)
{
    char d[8] = "antes";
    const char *cursor = NULL;
    TEST_ASSERT_EQUAL_INT(0, parse_delimited_field(NULL, '|', d, sizeof(d)));
    TEST_ASSERT_EQUAL_INT(0, parse_delimited_field(&cursor, '|', d, sizeof(d)));
    cursor = "sin fin";
    TEST_ASSERT_EQUAL_INT(0, parse_delimited_field(&cursor, '|', d, sizeof(d)));
    TEST_ASSERT_EQUAL_STRING("sin fin", cursor);
    cursor = " |resto";
    TEST_ASSERT_EQUAL_INT(0, parse_delimited_field(&cursor, '|', d, sizeof(d)));
    TEST_ASSERT_EQUAL_STRING(" |resto", cursor);
    TEST_ASSERT_EQUAL_INT(0, parse_tail_field(NULL, d, sizeof(d)));
    TEST_ASSERT_EQUAL_INT(0, parse_tail_field("x", NULL, sizeof(d)));
    TEST_ASSERT_EQUAL_INT(0, parse_tail_field("x", d, 0));
    TEST_ASSERT_EQUAL_INT(1, parse_tail_field("fin\r\notra", d, sizeof(d)));
    TEST_ASSERT_EQUAL_STRING("fin", d);
}

static void test_una_lesion_sin_algun_campo(void)
{
    static LesionData l;
    l.id = 77;
    static const char *const cortadas[] = {"1 - j", "1 - |t|d|f", "1 - j|t", "1 - j||d|f",
                                           "1 - j|t|sin fin", "1 - j|t||f", "1 - j|t|d|"
                                          };
    for (int i = 0; i < 7; i++)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, parse_lesion_txt_line(cortadas[i], &l), cortadas[i]);
    }
    static const char *const cortadas_csv[] = {"1,j", "1,,t,d,f", "1,j,t", "1,j,,d,f",
                                               "1,j,t,,f", "1,j,t,d,"
                                              };
    for (int i = 0; i < 6; i++)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, parse_lesion_csv_line(cortadas_csv[i], &l), cortadas_csv[i]);
    }
    TEST_ASSERT_EQUAL_INT(0, parse_lesion_csv_line("1,j,t,sin fin", &l));
    TEST_ASSERT_EQUAL_INT(77, l.id);
    TEST_ASSERT_EQUAL_INT(1, parse_lesion_csv_line("1,j,t,d,f\n", &l));
    TEST_ASSERT_EQUAL_STRING("d", l.descripcion);
    TEST_ASSERT_EQUAL_STRING("f", l.fecha);
}

static long long crear_cancha(void)
{
    return obtener_o_crear_cancha_id("Norte");
}

static void cancha_sin_poder_guardar(void)
{
    mock_base_fallar(4, 0); /* preparar y buscar, preparar el alta y escribirla */
    g_res = (int)crear_cancha();
}

static void test_una_cancha_que_no_se_puede_crear(void)
{
    mono_guion(cancha_sin_poder_guardar, "");
    TEST_ASSERT_EQUAL_INT(-1, g_res);
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM cancha"));
}

static void test_un_partido_sin_mes_se_guarda_vacio(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    PartidoData p = {.cancha_id = 1, .fecha = "2026-01-02", .mes_anio = NULL, .camiseta_id = 1,
                     .resultado = 1, .clima = 1, .dia = 1, .comentario_personal = ""
                    };
    TEST_ASSERT_TRUE(db_transaccion_iniciar());
    TEST_ASSERT_EQUAL_INT(1, insertar_partido(p));
    TEST_ASSERT_TRUE(confirmar_partidos_importados());
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM partido WHERE mes_anio=''"));
}

static void importar_array(const cJSON *json)
{
    g_res = importar_partidos_json_array(json);
}

static void test_a_un_partido_json_le_falta_un_dato(void)
{
    static const char *const malos[] =
    {
        "{\"cancha\":1,\"fecha\":\"f\",\"goles\":1,\"asistencias\":1,\"camiseta\":\"Roja\"}",
        "{\"cancha\":\"N\",\"fecha\":1,\"goles\":1,\"asistencias\":1,\"camiseta\":\"Roja\"}",
        "{\"cancha\":\"N\",\"fecha\":\"f\",\"goles\":\"1\",\"asistencias\":1,\"camiseta\":\"Roja\"}",
        "{\"cancha\":\"N\",\"fecha\":\"f\",\"goles\":1,\"asistencias\":\"1\",\"camiseta\":\"Roja\"}",
        "{\"cancha\":\"N\",\"fecha\":\"f\",\"goles\":1,\"asistencias\":1,\"camiseta\":1}",
        "3"
    };
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    for (size_t i = 0; i < sizeof(malos) / sizeof(malos[0]); i++)
    {
        cJSON *item = cJSON_Parse(malos[i]);
        TEST_ASSERT_NOT_NULL_MESSAGE(item, malos[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, procesar_partido_json_item(item), malos[i]);
        cJSON_Delete(item);
    }
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM cancha"));
    g_res = 7;
    importar_array(NULL);
    TEST_ASSERT_EQUAL_INT(0, g_res);
}

#define PARTIDO_JSON "[{\"cancha\":\"Norte\",\"fecha\":\"2026-01-02\",\"goles\":1," \
    "\"asistencias\":2,\"camiseta\":\"Roja\"}]"

static void sincronizar(void)
{
    g_res = sincronizar_partidos_pendientes();
}

static void preparar_sincronizacion(const char *json)
{
    escribir(".sync_partidos_auto", "activo\n");
    escribir("partidos.json", json);
}

static void test_sincronizar_sin_nada_nuevo_deja_el_archivo(void)
{
    preparar_sincronizacion("[]");
    mono_guion(sincronizar, "\n\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(archivo_existe(en_importaciones("partidos.json")));
    TEST_ASSERT_FALSE(contiene("Archivo movido"));
}

static void test_sin_hora_el_procesado_se_llama_procesado(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    remove(en_importaciones("partidos_importados_procesado.json"));
    preparar_sincronizacion(PARTIDO_JSON);
    g_falla = "localtime_s";
    mono_guion(sincronizar, "\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_TRUE(archivo_existe(en_importaciones("partidos_importados_procesado.json")));
    TEST_ASSERT_FALSE(archivo_existe(en_importaciones("partidos.json")));
}

static void test_si_no_se_puede_renombrar_se_borra(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    preparar_sincronizacion(PARTIDO_JSON);
    g_falla = "rename";
    mono_guion(sincronizar, "\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_FALSE(archivo_existe(en_importaciones("partidos.json")));
}

static void test_lesiones_json_con_un_campo_malo(void)
{
    escribir("lesiones.json",
             "[{\"id\":\"1\",\"jugador\":\"j\",\"tipo\":\"t\",\"descripcion\":\"d\",\"fecha\":\"f\"},"
             "{\"id\":2,\"jugador\":2,\"tipo\":\"t\",\"descripcion\":\"d\",\"fecha\":\"f\"},"
             "{\"id\":3,\"jugador\":\"j\",\"tipo\":3,\"descripcion\":\"d\",\"fecha\":\"f\"},"
             "{\"id\":4,\"jugador\":\"j\",\"tipo\":\"t\",\"descripcion\":4,\"fecha\":\"f\"},"
             "{\"id\":5,\"jugador\":\"j\",\"tipo\":\"t\",\"descripcion\":\"d\",\"fecha\":5},"
             "{\"id\":6,\"jugador\":\"j\",\"tipo\":\"t\",\"descripcion\":\"d\",\"fecha\":\"f\"}]");
    mono_guion(importar_lesiones_json, "\n\n");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM lesion"));
    TEST_ASSERT_EQUAL_INT(6, entorno_entero("SELECT id FROM lesion"));
}

static void test_estadisticas_json_con_un_campo_malo(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    escribir("estadisticas.json",
             "[{\"camiseta\":1,\"goles\":1,\"asistencias\":1,\"partidos\":1},"
             "{\"camiseta\":\"Roja\",\"goles\":\"1\",\"asistencias\":1,\"partidos\":1},"
             "{\"camiseta\":\"Roja\",\"goles\":1,\"asistencias\":\"1\",\"partidos\":1},"
             "{\"camiseta\":\"Roja\",\"goles\":1,\"asistencias\":1,\"partidos\":\"1\"}]");
    mono_guion(importar_estadisticas_json, "\n\n");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM estadistica"));
}

static void test_campos_del_detalle_de_un_partido(void)
{
    char d[8] = "antes";
    TEST_ASSERT_EQUAL_INT(0, parsear_campo_meta_partido(NULL, "A:", NULL, d, sizeof(d)));
    TEST_ASSERT_EQUAL_INT(0, parsear_campo_meta_partido("A:x", NULL, NULL, d, sizeof(d)));
    TEST_ASSERT_EQUAL_INT(0, parsear_campo_meta_partido("A:x", "A:", NULL, NULL, sizeof(d)));
    TEST_ASSERT_EQUAL_INT(0, parsear_campo_meta_partido("A:x", "A:", NULL, d, 0));
    TEST_ASSERT_EQUAL_STRING("antes", d);
    TEST_ASSERT_EQUAL_INT(0, parsear_campo_meta_partido("A: B:", "A:", " B:", d, sizeof(d)));
    TEST_ASSERT_EQUAL_INT(1, parsear_campo_meta_partido("A:123456789", "A:", NULL, d, 4));
    TEST_ASSERT_EQUAL_STRING("123", d);
    TEST_ASSERT_EQUAL_INT(0, convertir_clima(NULL));
}

static void linea_partido(const char *meta, const char *comentario)
{
    static char linea[600];
    snprintf(linea, sizeof(linea), "Norte | 2026-01-02 | G:1 A:2 | Roja | %s | %s", meta, comentario);
    TEST_ASSERT_TRUE(db_transaccion_iniciar());
    g_res = procesar_partido_txt_line(linea);
    TEST_ASSERT_TRUE(confirmar_partidos_importados());
}

static void test_una_linea_de_partido_sin_una_etiqueta(void)
{
    static const char *const metas[] =
    {
        "Cli:Nublado Dia:Dia RG:1 Can:2 EA:3", "Res:X Dia:Dia RG:1 Can:2 EA:3",
        "Res:X Cli:Nublado RG:1 Can:2 EA:3", "Res:X Cli:Nublado Dia:Dia Can:2 EA:3",
        "Res:X Cli:Nublado Dia:Dia RG:1 EA:3", "Res:X Cli:Nublado Dia:Dia RG:1 Can:2"
    };
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    for (size_t i = 0; i < sizeof(metas) / sizeof(metas[0]); i++)
    {
        g_res = 7;
        linea_partido(metas[i], "c");
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_res, metas[i]);
    }
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM partido"));
    /* Sin la barra, "Atajaste:" es parte del comentario. */
    linea_partido("Res:X Cli:Nublado Dia:Dia RG:1 Can:2 EA:3", "Atajaste:SI");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("Atajaste:SI",
                             entorno_texto("SELECT comentario_personal FROM partido"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT IFNULL(atajaste_todo_el_partido,0) FROM partido"));
}

static void test_la_columna_atajaste(void)
{
    static const struct
    {
        const char *texto;
        int valor;
        const char *queda;
    } casos[] = {{"ok,1", 1, "ok"}, {"ok,2\n", 2, "ok"}, {"ok,-", 0, "ok"}, {"ok,3", 0, "ok,3"},
        {"ok,", 0, "ok,"}, {"ok,12", 0, "ok,12"}, {"ok", 0, "ok"}
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        char texto[16];
        snprintf(texto, sizeof(texto), "%s", casos[i].texto);
        TEST_ASSERT_EQUAL_INT_MESSAGE(casos[i].valor, separar_columna_atajaste(texto), casos[i].texto);
        TEST_ASSERT_EQUAL_STRING(casos[i].queda, texto);
    }
}

static void test_celdas_html_sin_datos(void)
{
    char html[] = "<td>a</td>";
    char *ptr = html;
    char *nulo = NULL;
    char *celda = NULL;
    TEST_ASSERT_EQUAL_INT(0, extraer_siguiente_td_html(NULL, &celda));
    TEST_ASSERT_EQUAL_INT(0, extraer_siguiente_td_html(&nulo, &celda));
    TEST_ASSERT_EQUAL_INT(0, extraer_siguiente_td_html(&ptr, NULL));
    TEST_ASSERT_EQUAL_STRING("<td>a</td>", html);
    TEST_ASSERT_EQUAL_INT(1, extraer_siguiente_td_html(&ptr, &celda));
    TEST_ASSERT_EQUAL_STRING("a", celda);

    PartidoHtmlRowData fila;
    PartidoHtmlRowData vacia;
    memset(&fila, 0, sizeof(fila));
    memset(&vacia, 0, sizeof(vacia));
    asignar_celda_partido_html(&fila, 13, "9");
    TEST_ASSERT_EQUAL_MEMORY(&vacia, &fila, sizeof(fila));
}

static void test_una_fila_de_lesion_a_medias_no_se_importa(void)
{
    char html[256] = "<tr>";
    /* Cada vuelta es la ultima fila de un archivo cortado, con una celda mas. */
    for (int celdas = 0; celdas < 5; celdas++)
    {
        escribir("lesiones.html", html);
        mono_guion(importar_lesiones_html, "\n\n");
        TEST_ASSERT_TRUE(contiene("0 lesiones importadas"));
        TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM lesion"));
        size_t largo = strlen(html);
        snprintf(html + largo, sizeof(html) - largo, "<td>7</td>");
    }
    escribir("lesiones.html", html);
    mono_guion(importar_lesiones_html, "\n\n");
    TEST_ASSERT_TRUE(contiene("1 lesiones importadas"));
}

/* La fila sin todas sus celdas se completaba con las de la fila de abajo. */
static void test_una_fila_corta_no_toma_celdas_de_la_siguiente(void)
{
    escribir("lesiones.html",
             "<tr><td>7</td><td>Ana</td></tr>\n"
             "<tr><td>8</td><td>Beto</td><td>Golpe</td><td>rodilla</td><td>2026-01-02</td></tr>\n");
    mono_guion(importar_lesiones_html, "\n\n");
    TEST_ASSERT_TRUE(contiene("1 lesiones importadas"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM lesion"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM lesion WHERE jugador = 'Beto' "
                                            "AND descripcion = 'rodilla'"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_import"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_el_archivo_entra_hasta_diez_megas);
    RUN_TEST(test_abrir_que_no_da_archivo);
    RUN_TEST(test_abrir_sin_saltar_cabecera);
    RUN_TEST(test_cargar_un_array_sin_pedir_la_cuenta);
    RUN_TEST(test_mes_y_anio_de_una_fecha);
    RUN_TEST(test_campos_de_camiseta_y_lesion_sin_datos);
    RUN_TEST(test_quitar_comillas_sin_pasarse_del_lugar);
    RUN_TEST(test_recortar_un_tramo);
    RUN_TEST(test_el_numero_antes_del_separador);
    RUN_TEST(test_campos_separados);
    RUN_TEST(test_una_lesion_sin_algun_campo);
    RUN_TEST(test_una_cancha_que_no_se_puede_crear);
    RUN_TEST(test_un_partido_sin_mes_se_guarda_vacio);
    RUN_TEST(test_a_un_partido_json_le_falta_un_dato);
    RUN_TEST(test_sincronizar_sin_nada_nuevo_deja_el_archivo);
    RUN_TEST(test_sin_hora_el_procesado_se_llama_procesado);
    RUN_TEST(test_si_no_se_puede_renombrar_se_borra);
    RUN_TEST(test_lesiones_json_con_un_campo_malo);
    RUN_TEST(test_estadisticas_json_con_un_campo_malo);
    RUN_TEST(test_campos_del_detalle_de_un_partido);
    RUN_TEST(test_una_linea_de_partido_sin_una_etiqueta);
    RUN_TEST(test_la_columna_atajaste);
    RUN_TEST(test_celdas_html_sin_datos);
    RUN_TEST(test_una_fila_de_lesion_a_medias_no_se_importa);
    RUN_TEST(test_una_fila_corta_no_toma_celdas_de_la_siguiente);
    entorno_cerrar();
    return UNITY_END();
}
