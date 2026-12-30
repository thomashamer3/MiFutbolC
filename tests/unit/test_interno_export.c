/* export.c por dentro: datos sin cargar, archivos que no se terminan de escribir y
 * las equivalencias de la exportacion para MiFutbolMobile. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"

#include "cJSON.h"
#include "cancha.h"
#include "db.h"
#include "export.h"
#include "recordatorios.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *falso_get_export_dir(void)
{
    return FALLA(get_export_dir) ? NULL : get_export_dir();
}

static int falso_fclose_escritura(FILE *f)
{
    int ok = app_fclose_escritura(f);
    return FALLA(fclose) ? 0 : ok;
}

static char *falso_cJSON_Print(const cJSON *json)
{
    return FALLA(cJSON_Print) ? NULL : cJSON_Print(json);
}

static const unsigned char *falso_column_text(sqlite3_stmt *stmt, int col)
{
    return FALLA(column_text) ? NULL : sqlite3_column_text(stmt, col);
}

#define get_export_dir falso_get_export_dir
#define app_fclose_escritura falso_fclose_escritura
#define cJSON_Print falso_cJSON_Print
#define sqlite3_column_text falso_column_text
#include "../../export.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef get_export_dir
#undef app_fclose_escritura
#undef cJSON_Print
#undef sqlite3_column_text

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

/* Lo que quedo escrito en un archivo exportado. */
static const char *exportado(const char *nombre)
{
    static char *texto;
    const char *ruta = get_export_path(nombre);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(ruta, "sandbox"), ruta);
    free(texto);
    texto = entorno_leer(ruta, NULL);
    TEST_ASSERT_NOT_NULL_MESSAGE(texto, ruta);
    return texto;
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    TEST_ASSERT_NOT_NULL(strstr(recordatorios_ruta(), "sandbox"));
    remove(recordatorios_ruta());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_sin_carpeta_se_exporta_en_la_actual(void)
{
    g_falla = "get_export_dir";
    TEST_ASSERT_EQUAL_STRING("a.txt", get_export_path("a.txt"));
}

static void escribir_nada(FILE *f)
{
    (void)f;
}

static void test_exportar_sin_algun_dato_no_hace_nada(void)
{
    TEST_ASSERT_EQUAL_INT(0, exportar_archivo_si_hay_registros(NULL, "m", "f", "e", NULL,
                          escribir_nada));
    TEST_ASSERT_EQUAL_INT(0, exportar_archivo_si_hay_registros("cancha", NULL, "f", "e", NULL,
                          escribir_nada));
    TEST_ASSERT_EQUAL_INT(0, exportar_archivo_si_hay_registros("cancha", "m", NULL, "e", NULL,
                          escribir_nada));
    TEST_ASSERT_EQUAL_INT(0, exportar_archivo_si_hay_registros("cancha", "m", "f", NULL, NULL,
                          escribir_nada));
    TEST_ASSERT_EQUAL_INT(0, exportar_archivo_si_hay_registros("cancha", "m", "f", "e", NULL,
                          NULL));
}

static void test_fecha_del_informe_sin_lugar(void)
{
    char fecha[32] = "antes";
    export_html_fecha(NULL, sizeof(fecha));
    export_html_fecha(fecha, 0);
    TEST_ASSERT_EQUAL_STRING("antes", fecha);
    export_html_fecha(fecha, 8);
    TEST_ASSERT_EQUAL_STRING("", fecha);
    export_html_fecha(fecha, sizeof(fecha));
    TEST_ASSERT_EQUAL_size_t(16, strlen(fecha));
}

static void test_sin_archivo_o_sin_fila_no_se_escribe(void)
{
    export_write_html_begin(NULL, "t");
    cJSON *item = cJSON_CreateObject();
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, "SELECT 1,2,3,4,5", -1, &stmt, NULL));
    sqlite3_step(stmt);
    export_json_add_lesion_base_fields(NULL, stmt);
    export_json_add_lesion_base_fields(item, NULL);
    TEST_ASSERT_NULL(item->child);
    sqlite3_finalize(stmt);
    cJSON_Delete(item);
}

static void datos_para_los_informes(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, goles, asistencias,"
                " resultado) VALUES(1, 1, 1, '2026-01-02 10:00', 1, 0, 1);"
                "INSERT INTO lesion(id, jugador, tipo, descripcion, fecha)"
                " VALUES(1, 'j', 't', 'd', 'f');"
                "INSERT INTO financiamiento(fecha, tipo, categoria, descripcion, monto)"
                " VALUES('sin fecha', 0, 0, 'x', 5)");
}

static const struct
{
    void (*exportar)(void);
    const char *archivo;
} INFORMES[] =
{
    {exportar_finanzas_resumen_txt, "finanzas_resumen.txt"},
    {exportar_ranking_canchas_txt, "ranking_canchas.txt"},
    {exportar_partidos_por_clima_txt, "partidos_por_clima.txt"},
    {exportar_lesiones_por_tipo_estado_txt, "lesiones_por_tipo_estado.txt"},
    {exportar_rachas_historial_txt, "rachas_historial.txt"},
};

static void comprobar_aviso_de_escritura(void)
{
    g_falla = "fclose";
    for (size_t i = 0; i < sizeof(INFORMES) / sizeof(INFORMES[0]); i++)
    {
        mono_guion(INFORMES[i].exportar, "\n");
        TEST_ASSERT_TRUE_MESSAGE(contiene("no se pudo escribir el archivo"), INFORMES[i].archivo);
        TEST_ASSERT_TRUE_MESSAGE(contiene(INFORMES[i].archivo), INFORMES[i].archivo);
    }
    mono_guion(exportar_estado_animo_cansancio_txt, "\n");
    TEST_ASSERT_TRUE(contiene("no se pudo escribir el archivo"));
    g_falla = NULL;
    for (size_t i = 0; i < sizeof(INFORMES) / sizeof(INFORMES[0]); i++)
    {
        mono_guion(INFORMES[i].exportar, "\n");
        TEST_ASSERT_FALSE_MESSAGE(contiene("no se pudo escribir"), INFORMES[i].archivo);
    }
}

static void test_un_informe_vacio_que_no_se_termina_de_escribir_avisa(void)
{
    comprobar_aviso_de_escritura();
}

static void test_un_informe_con_datos_que_no_se_termina_de_escribir_avisa(void)
{
    datos_para_los_informes();
    comprobar_aviso_de_escritura();
}

static void test_un_dato_sin_cargar_se_muestra_con_guion(void)
{
    datos_para_los_informes();
    /* Una fecha que no se entiende no tiene mes ni anio. */
    mono_guion(exportar_finanzas_resumen_txt, "\n");
    TEST_ASSERT_NOT_NULL(strstr(exportado("finanzas_resumen.txt"), "Mes: - | Ingresos: 5.00"));
    TEST_ASSERT_NOT_NULL(strstr(exportado("finanzas_resumen.txt"), "Anio: - | Ingresos: 5.00"));
    g_falla = "column_text";
    mono_guion(exportar_ranking_canchas_txt, "\n");
    TEST_ASSERT_NOT_NULL(strstr(exportado("ranking_canchas.txt"), "Cancha: - | Partidos: 1"));
    mono_guion(exportar_lesiones_por_tipo_estado_txt, "\n");
    TEST_ASSERT_NOT_NULL(strstr(exportado("lesiones_por_tipo_estado.txt"),
                                "Tipo: - | Estado: - | Cantidad: 1"));
    mono_guion(exportar_rachas_historial_txt, "\n");
    TEST_ASSERT_NOT_NULL(strstr(exportado("rachas_historial.txt"), "Desde - hasta -"));
}

static void test_bajo_rendimiento_solo_tambien_anima(void)
{
    Estadisticas g = {0};
    Estadisticas u = {0};
    u.avg_rendimiento = -0.6;
    TEST_ASSERT_NOT_NULL(strstr(mensaje_motivacional(&u, &g), "No te desanimes"));
    u.avg_rendimiento = -0.5;
    TEST_ASSERT_NOT_NULL(strstr(mensaje_motivacional(&u, &g), "manteniendo el nivel"));
}

static void test_fecha_y_hora_para_el_telefono(void)
{
    char d[32] = "antes";
    mm_fecha_hora_iso("2026-01-02 10:00", NULL, sizeof(d));
    mm_fecha_hora_iso("2026-01-02 10:00", d, 0);
    TEST_ASSERT_EQUAL_STRING("antes", d);
    mm_fecha_hora_iso(NULL, d, sizeof(d));
    TEST_ASSERT_EQUAL_STRING("", d);
    mm_fecha_hora_iso("", d, sizeof(d));
    TEST_ASSERT_EQUAL_STRING("", d);
    mm_fecha_hora_iso("2026-01-02 10:00", d, 20);
    TEST_ASSERT_EQUAL_STRING("2026-01-02T10:00:00", d);
    mm_fecha_hora_iso("2026-01-02 10:00", d, 19);
    TEST_ASSERT_EQUAL_STRING("2026-01-02T10:00", d);
}

static void test_equivalencias_con_el_telefono(void)
{
    static const int clima[] = {0, 1, 2, 3, 4, 6, 5, 5, 6, 3, 3, 3, 3, 0};
    for (int i = 0; i <= 13; i++)
    {
        TEST_ASSERT_EQUAL_INT(clima[i], mm_clima_mobile(i));
    }
    static const int categoria[] = {4, 2, 1, 1, 1, 3, 5, 5, 5};
    for (int i = 0; i <= 8; i++)
    {
        TEST_ASSERT_EQUAL_INT(categoria[i], mm_categoria_mobile(i));
    }
    static const int futbol[] = {5, 7, 8, 11};
    for (int i = 0; i < 4; i++)
    {
        TEST_ASSERT_EQUAL_INT(futbol[i], mm_tipo_futbol_mobile(i));
    }
    TEST_ASSERT_EQUAL_INT(5, mm_tipo_futbol_mobile(9));
}

/* El objeto que arma @p armar con la fila de @p consulta. */
static char *item(void (*armar)(cJSON *, sqlite3_stmt *), const char *consulta)
{
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, consulta, -1, &stmt, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    cJSON *obj = cJSON_CreateObject();
    armar(obj, stmt);
    sqlite3_finalize(stmt);
    static char texto[4096];
    TEST_ASSERT_TRUE(cJSON_PrintPreallocated(obj, texto, sizeof(texto), 0));
    cJSON_Delete(obj);
    return texto;
}

static void test_lo_que_no_esta_cargado_no_va_al_telefono(void)
{
    TEST_ASSERT_NOT_NULL(strstr(item(mm_item_equipos, "SELECT 'a', 0, 1, 'i', 1"), "\"tipo\":1,"));
    TEST_ASSERT_NOT_NULL(strstr(item(mm_item_equipos, "SELECT 'a', 1, 1, 'i', 1"), "\"tipo\":2,"));

    char consulta[512] = "SELECT NULL";
    for (int i = 1; i < 47; i++)
    {
        size_t largo = strlen(consulta);
        snprintf(consulta + largo, sizeof(consulta) - largo, ",NULL");
    }
    char completa[512];
    snprintf(completa, sizeof(completa), "%s,'b','e'", consulta);
    TEST_ASSERT_NOT_NULL(strstr(item(mm_item_partidos, completa),
                                "\"botin\":\"b\",\"equipo\":\"e\""));
    snprintf(completa, sizeof(completa), "%s,NULL,NULL", consulta);
    const char *sin = item(mm_item_partidos, completa);
    TEST_ASSERT_NULL(strstr(sin, "\"botin\""));
    TEST_ASSERT_NULL(strstr(sin, "\"equipo\""));

    TEST_ASSERT_NOT_NULL(strstr(item(mm_item_lesiones, "SELECT 't','d','f','c','e'"),
                                "\"camiseta\":\"c\""));
    TEST_ASSERT_NULL(strstr(item(mm_item_lesiones, "SELECT 't','d','f',NULL,'e'"), "camiseta"));

    const char *f = item(mm_item_financiamiento, "SELECT 'f', 0, 1, 'd', 1.5, 'x'");
    TEST_ASSERT_NOT_NULL(strstr(f, "\"tipo\":2,"));
    TEST_ASSERT_NOT_NULL(strstr(f, "\"montoCentavos\":150,\"itemEspecifico\":\"x\""));
    f = item(mm_item_financiamiento, "SELECT 'f', 1, 1, 'd', 1.5, NULL");
    TEST_ASSERT_NOT_NULL(strstr(f, "\"tipo\":1,"));
    TEST_ASSERT_NULL(strstr(f, "itemEspecifico"));
}

static void comprobar_recordatorio(const char *origen, const char *esperado)
{
    cJSON *json = cJSON_Parse(origen);
    cJSON *salida = mm_item_recordatorio(json);
    char *texto = cJSON_PrintUnformatted(salida);
    TEST_ASSERT_EQUAL_STRING(esperado, texto);
    free(texto);
    cJSON_Delete(salida);
    cJSON_Delete(json);
}

static void test_un_recordatorio_con_datos_faltantes(void)
{
    const char *vacio = "{\"titulo\":\"Recordatorio\",\"descripcion\":\"\",\"fechaHora\":\"\","
                        "\"tematica\":\"\",\"completado\":false}";
    comprobar_recordatorio("{}", vacio);
    comprobar_recordatorio("{\"fecha\":1,\"tematica\":2,\"nota\":3}", vacio);
    comprobar_recordatorio("{\"tematica\":\"\"}", vacio);
    comprobar_recordatorio("{\"fecha\":\"2026-01-02 10:00\",\"tematica\":\"T\",\"nota\":\"n\"}",
                           "{\"titulo\":\"T\",\"descripcion\":\"n\",\"fechaHora\":"
                           "\"2026-01-02T10:00:00\",\"tematica\":\"T\",\"completado\":false}");
}

static void test_un_archivo_de_recordatorios_que_no_es_lista_se_ignora(void)
{
    static const char *const contenidos[] = {"{\"a\":{}}", "roto", "[1,{}]"};
    static const int esperados[] = {0, 0, 1};
    for (int i = 0; i < 3; i++)
    {
        entorno_escribir(recordatorios_ruta(), contenidos[i], strlen(contenidos[i]));
        cJSON *root = cJSON_CreateObject();
        mm_exportar_recordatorios(root);
        TEST_ASSERT_EQUAL_INT(esperados[i], cJSON_GetArraySize(
                                  cJSON_GetObjectItem(root, "recordatorios")));
        cJSON_Delete(root);
    }
}

static void test_el_perfil_solo_va_con_nombre(void)
{
    entorno_sql("DELETE FROM usuario; INSERT INTO usuario(id, nombre) VALUES(1, '')");
    mono_guion(exportar_para_mifutbolmobile, "\n");
    TEST_ASSERT_NULL(strstr(exportado("mifutbolmobile_import.json"), "perfil"));
    entorno_sql("UPDATE usuario SET nombre = 'Eva'");
    mono_guion(exportar_para_mifutbolmobile, "\n");
    TEST_ASSERT_NOT_NULL(strstr(exportado("mifutbolmobile_import.json"), "\"Eva\""));
    TEST_ASSERT_FALSE(contiene("no se pudo escribir"));
    g_falla = "cJSON_Print";
    mono_guion(exportar_para_mifutbolmobile, "\n");
    TEST_ASSERT_TRUE(contiene("no se pudo escribir el archivo"));
    TEST_ASSERT_FALSE(contiene("exportado a"));
    TEST_ASSERT_TRUE(contiene("mifutbolmobile_import.json"));
}

int main(void)
{
    if (!entorno_abrir("interno_export"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sin_carpeta_se_exporta_en_la_actual);
    RUN_TEST(test_exportar_sin_algun_dato_no_hace_nada);
    RUN_TEST(test_fecha_del_informe_sin_lugar);
    RUN_TEST(test_sin_archivo_o_sin_fila_no_se_escribe);
    RUN_TEST(test_un_informe_vacio_que_no_se_termina_de_escribir_avisa);
    RUN_TEST(test_un_informe_con_datos_que_no_se_termina_de_escribir_avisa);
    RUN_TEST(test_un_dato_sin_cargar_se_muestra_con_guion);
    RUN_TEST(test_bajo_rendimiento_solo_tambien_anima);
    RUN_TEST(test_fecha_y_hora_para_el_telefono);
    RUN_TEST(test_equivalencias_con_el_telefono);
    RUN_TEST(test_lo_que_no_esta_cargado_no_va_al_telefono);
    RUN_TEST(test_un_recordatorio_con_datos_faltantes);
    RUN_TEST(test_un_archivo_de_recordatorios_que_no_es_lista_se_ignora);
    RUN_TEST(test_el_perfil_solo_va_con_nombre);
    entorno_cerrar();
    return UNITY_END();
}
