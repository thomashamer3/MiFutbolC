/*
 * Tests de export.c sobre base SQLite aislada en el sandbox.
 * Cubre: get_export_path, helpers HTML (begin/footer/table_footer),
 * exportar_archivo_si_hay_registros, exportar_analisis_{html,csv,json,txt,all},
 * exportar_finanzas_resumen_txt, exportar_ranking_canchas_txt,
 * exportar_partidos_por_clima_txt, exportar_lesiones_por_tipo_estado_txt,
 * exportar_rachas_historial_txt, exportar_estado_animo_cansancio_txt y
 * exportar_para_mifutbolmobile (recorre mm_item_recordatorio via import dir).
 *
 * SOSPECHA: exportar_lesiones_por_tipo_estado_txt: en el camino sin registros,
 *   si falla la escritura, el error apunta a partidos_por_clima.txt en vez del
 *   archivo real.
 * SOSPECHA: exportar_estado_animo_cansancio_txt: idem, apunta a
 *   rachas_historial.txt.
 * SOSPECHA: exportar_ranking_canchas_txt: AVG(rendimiento_general) promedia las
 *   filas duplicadas por el LEFT JOIN con lesion; un partido con varias
 *   lesiones pesa mas en el promedio.
 */
#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "db.h"
#include "export.h"
#include "recordatorios.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *ruta_export(const char *nombre)
{
    static char ruta[1024];
    snprintf(ruta, sizeof(ruta), "%s/%s", get_export_dir(), nombre);
    return ruta;
}

static char *leer_exportado(const char *nombre, size_t *largo)
{
    char *buf = entorno_leer(ruta_export(nombre), largo);
    TEST_ASSERT_NOT_NULL(buf);
    return buf;
}

static int contar(const char *texto, const char *sub)
{
    int total = 0;
    size_t largo = strlen(sub);
    const char *p = texto;
    while ((p = strstr(p, sub)) != NULL)
    {
        total++;
        p += largo;
    }
    return total;
}

static void insertar_base(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre, activa) VALUES (1, 'Cancha Uno', 1)");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Camiseta Uno')");
}

static void insertar_partido(const char *fecha, int goles, int asistencias, int resultado,
                             int rendimiento, int cansancio, int animo, int clima)
{
    char sql[512];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido (cancha_id, camiseta_id, fecha_hora, goles, asistencias, "
             "resultado, rendimiento_general, cansancio, estado_animo, clima) "
             "VALUES (1, 1, '%s', %d, %d, %d, %d, %d, %d, %d)",
             fecha, goles, asistencias, resultado, rendimiento, cansancio, animo, clima);
    entorno_sql(sql);
}

/* Datos conocidos: 6 partidos. Generales: goles 10/6=1.67, asist 1.00,
 * rend 55.00, cans 35.00, animo 5.67. Ultimos5: 1.80, 1.20, 56.00, 38.00, 5.80.
 * Rachas por fecha: 1,1,1,3,3,1 -> mejor victorias 3, peor derrotas 2. */
static void insertar_dataset_analisis(void)
{
    insertar_base();
    insertar_partido("2024-01-01 10:00", 1, 0, 1, 50, 20, 5, 1);
    insertar_partido("2024-01-02 10:00", 2, 1, 1, 60, 30, 6, 1);
    insertar_partido("2024-01-03 10:00", 3, 2, 1, 70, 40, 7, 1);
    insertar_partido("2024-01-04 10:00", 0, 0, 3, 40, 50, 4, 1);
    insertar_partido("2024-01-05 10:00", 0, 0, 3, 30, 60, 3, 1);
    insertar_partido("2024-01-06 10:00", 4, 3, 1, 80, 10, 9, 1);
}

static void escritor_de_prueba(FILE *f)
{
    fprintf(f, "FILA1\nFILA2\n");
}

static void test_get_export_path_arma_ruta_en_directorio_export(void)
{
    char esperado[1024];
#ifdef _WIN32
    const char *sep = "\\";
#else
    const char *sep = "/";
#endif
    snprintf(esperado, sizeof(esperado), "%s%s%s", get_export_dir(), sep, "prueba_ruta.txt");
    char *ruta = get_export_path("prueba_ruta.txt");
    TEST_ASSERT_NOT_NULL(ruta);
    TEST_ASSERT_EQUAL_STRING(esperado, ruta);
}

static void test_export_write_html_begin_y_footer_cierran_documento(void)
{
    const char *ruta = ruta_export("html_begin_test.html");
    remove(ruta);
    FILE *f = fopen(ruta, "w");
    TEST_ASSERT_NOT_NULL(f);
    export_write_html_begin(f, "Pagina de Prueba");
    export_write_html_footer(f, NULL);
    TEST_ASSERT_EQUAL_INT(0, fclose(f));

    size_t largo = 0;
    char *contenido = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<!DOCTYPE html>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<title>Pagina de Prueba - MiFutbolC</title>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<h1>Pagina de Prueba</h1>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "prefers-color-scheme:dark"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<main class=\"page-body\">"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "</main>\n<footer class=\"page-foot\">"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Generado por <strong>MiFutbolC</strong>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "</html>"));
    free(contenido);
}

static void test_export_write_html_table_footer_cierra_tabla_y_anio(void)
{
    const char *ruta = ruta_export("html_table_footer_test.html");
    remove(ruta);
    FILE *f = fopen(ruta, "w");
    TEST_ASSERT_NOT_NULL(f);
    fputs("<table><tr><td>x</td></tr>", f);
    export_write_html_table_footer(f, NULL);
    TEST_ASSERT_EQUAL_INT(0, fclose(f));

    time_t ahora = time(NULL);
    struct tm tm_ahora;
#ifdef _WIN32
    localtime_s(&tm_ahora, &ahora);
#else
    localtime_r(&ahora, &tm_ahora);
#endif
    char anio[64];
    snprintf(anio, sizeof(anio), "&copy; %d MiFutbolC", tm_ahora.tm_year + 1900);

    size_t largo = 0;
    char *contenido = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "</table>\n</main>\n<footer class=\"page-foot\">"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, anio));
    free(contenido);
}

static void test_exportar_archivo_si_hay_registros_sin_datos_devuelve_cero(void)
{
    const char *nombre = "archivo_vacio_test.txt";
    remove(ruta_export(nombre));
    int res = exportar_archivo_si_hay_registros("cancha", "sin canchas", nombre, "err",
                                                NULL, escritor_de_prueba);
    TEST_ASSERT_EQUAL_INT(0, res);
    size_t largo = 0;
    TEST_ASSERT_NULL(entorno_leer(ruta_export(nombre), &largo));
}

static void test_exportar_archivo_si_hay_registros_con_datos_escribe_todo(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha X')");
    const char *nombre = "archivo_con_datos_test.txt";
    remove(ruta_export(nombre));
    int res = exportar_archivo_si_hay_registros("cancha", "sin canchas", nombre, "err",
                                                "CABECERA\n", escritor_de_prueba);
    TEST_ASSERT_EQUAL_INT(1, res);
    size_t largo = 0;
    char *contenido = leer_exportado(nombre, &largo);
    TEST_ASSERT_EQUAL_STRING("CABECERA\nFILA1\nFILA2\n", contenido);
    free(contenido);
}

static void test_exportar_archivo_si_hay_registros_argumentos_invalidos(void)
{
    const char *nombre = "archivo_invalido_test.txt";
    remove(ruta_export(nombre));
    TEST_ASSERT_EQUAL_INT(0, exportar_archivo_si_hay_registros(
        "cancha", "msg", nombre, "err", NULL, NULL));
    TEST_ASSERT_EQUAL_INT(0, exportar_archivo_si_hay_registros(
        NULL, "msg", nombre, "err", NULL, escritor_de_prueba));
    size_t largo = 0;
    TEST_ASSERT_NULL(entorno_leer(ruta_export(nombre), &largo));
}

/* SIN CUBRIR: exportar_analisis_html */
static void test_exportar_analisis_html_genera_documento_con_estadisticas(void)
{
    insertar_dataset_analisis();
    exportar_analisis_html();

    size_t largo = 0;
    char *contenido = leer_exportado("analisis.html", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<title>Analisis de Rendimiento - MiFutbolC</title>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "prefers-color-scheme:dark"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Estadisticas Generales"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Ultimos 5 Partidos"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<th>Total Partidos</th><td>6</td>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<th>Total Partidos</th><td>5</td>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<th>Promedio Goles</th><td>1.67</td>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<th>Promedio Goles</th><td>1.80</td>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<th>Promedio Rendimiento</th><td>55.00</td>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<th>Mejor Racha Victorias</th><td>3 partidos</td>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<th>Peor Racha Derrotas</th><td>2 partidos</td>"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Buen trabajo manteniendo el nivel"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Generado por <strong>MiFutbolC</strong>"));
    free(contenido);
}

static void test_exportar_analisis_csv_escribe_filas_calculadas(void)
{
    insertar_dataset_analisis();
    exportar_analisis_csv();

    size_t largo = 0;
    char *contenido = leer_exportado("analisis.csv", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Generales,1.67,1.00,55.00,35.00,5.67,6"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Ultimos5,1.80,1.20,56.00,38.00,5.80,5"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Rachas,3,2"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Mensaje,Buen trabajo manteniendo el nivel"));
    free(contenido);
}

static void test_exportar_analisis_json_contiene_claves_y_rachas(void)
{
    insertar_dataset_analisis();
    exportar_analisis_json();

    size_t largo = 0;
    char *contenido = leer_exportado("analisis.json", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"generales\":{"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"ultimos5\":{"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"total_partidos\":6"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"total_partidos\":5"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"mejor_racha_victorias\":3"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"peor_racha_derrotas\":2"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Buen trabajo manteniendo el nivel"));
    free(contenido);
}

static void test_exportar_analisis_txt_muestra_mensaje_excelente(void)
{
    insertar_base();
    insertar_partido("2024-02-01 10:00", 0, 0, 3, 10, 90, 1, 1);
    insertar_partido("2024-02-02 10:00", 4, 2, 1, 80, 20, 8, 1);
    insertar_partido("2024-02-03 10:00", 4, 2, 1, 80, 20, 8, 1);
    insertar_partido("2024-02-04 10:00", 4, 2, 1, 80, 20, 8, 1);
    insertar_partido("2024-02-05 10:00", 4, 2, 1, 80, 20, 8, 1);
    insertar_partido("2024-02-06 10:00", 4, 2, 1, 80, 20, 8, 1);
    exportar_analisis_txt();

    size_t largo = 0;
    char *contenido = leer_exportado("analisis.txt", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "ANALISIS DE RENDIMIENTO"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Total Partidos: 6"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Promedio Goles: 3.33"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Total Partidos: 5"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Promedio Goles: 4.00"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Mejor racha de victorias: 5 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Peor racha de derrotas: 1 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Excelente. Estas en racha ascendente"));
    free(contenido);
}

static void test_exportar_analisis_all_genera_los_cuatro_archivos(void)
{
    insertar_dataset_analisis();
    exportar_analisis_all();

    size_t largo = 0;
    char *csv = leer_exportado("analisis.csv", &largo);
    TEST_ASSERT_NOT_NULL(strstr(csv, "Generales,1.67,1.00,55.00,35.00,5.67,6"));
    free(csv);
    char *txt = leer_exportado("analisis.txt", &largo);
    TEST_ASSERT_NOT_NULL(strstr(txt, "ANALISIS DE RENDIMIENTO"));
    free(txt);
    char *json = leer_exportado("analisis.json", &largo);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"generales\":{"));
    free(json);
    char *html = leer_exportado("analisis.html", &largo);
    TEST_ASSERT_NOT_NULL(strstr(html, "<!DOCTYPE html>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<th>Total Partidos</th><td>6</td>"));
    free(html);
}

static void test_exportar_analisis_csv_sin_partidos_no_crea_archivo(void)
{
    const char *nombre = "analisis.csv";
    remove(ruta_export(nombre));
    mono_guion(exportar_analisis_csv, "");
    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_NOT_NULL(strstr(salida, "registros de partidos para exportar analisis"));
    size_t largo = 0;
    TEST_ASSERT_NULL(entorno_leer(ruta_export(nombre), &largo));
}

static void test_exportar_finanzas_resumen_txt_agrupa_por_mes_y_anio(void)
{
    entorno_sql("INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) "
                "VALUES ('2024-03-15', 0, 1, 'ingreso venta', 100.50)");
    entorno_sql("INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) "
                "VALUES ('2024-03-20', 1, 1, 'gasto arbitraje', 40.25)");
    entorno_sql("INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) "
                "VALUES ('2024-03-25', 0, 1, 'ingreso cuota', 10.00)");
    entorno_sql("INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) "
                "VALUES ('2025-01-10', 1, 1, 'gasto botines', 70.00)");
    exportar_finanzas_resumen_txt();

    size_t largo = 0;
    char *contenido = leer_exportado("finanzas_resumen.txt", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "RESUMEN FINANCIERO"));
    TEST_ASSERT_NOT_NULL(strstr(contenido,
        "Mes: 2024-03 | Ingresos: 110.50 | Gastos: 40.25 | Balance: 70.25"));
    TEST_ASSERT_NOT_NULL(strstr(contenido,
        "Anio: 2024 | Ingresos: 110.50 | Gastos: 40.25 | Balance: 70.25"));
    TEST_ASSERT_NOT_NULL(strstr(contenido,
        "Anio: 2025 | Ingresos: 0.00 | Gastos: 70.00 | Balance: -70.00"));
    free(contenido);
}

static void test_exportar_finanzas_resumen_txt_sin_datos_lo_informa(void)
{
    exportar_finanzas_resumen_txt();
    size_t largo = 0;
    char *contenido = leer_exportado("finanzas_resumen.txt", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "No hay transacciones financieras registradas."));
    free(contenido);
}

static void test_exportar_ranking_canchas_txt_ordena_por_rendimiento(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha A')");
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (2, 'Cancha B')");
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (3, 'Cancha C')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Camiseta Uno')");
    entorno_sql("INSERT INTO partido (cancha_id, camiseta_id, fecha_hora, goles, asistencias, "
                "rendimiento_general) VALUES (1, 1, '2024-03-01 10:00', 1, 1, 80)");
    entorno_sql("INSERT INTO partido (cancha_id, camiseta_id, fecha_hora, goles, asistencias, "
                "rendimiento_general) VALUES (1, 1, '2024-03-02 10:00', 1, 1, 80)");
    entorno_sql("INSERT INTO partido (cancha_id, camiseta_id, fecha_hora, goles, asistencias, "
                "rendimiento_general) VALUES (2, 1, '2024-03-03 10:00', 1, 1, 40)");
    entorno_sql("INSERT INTO lesion (jugador, tipo, descripcion, fecha, camiseta_id, partido_id) "
                "VALUES ('Juan', 'Esguince', 'tobillo', '2024-03-01', 1, 1)");
    exportar_ranking_canchas_txt();

    size_t largo = 0;
    char *contenido = leer_exportado("ranking_canchas.txt", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "RANKING DE CANCHAS"));
    TEST_ASSERT_NOT_NULL(strstr(contenido,
        "Cancha: Cancha A | Partidos: 2 | Rendimiento Promedio: 80.00 | Lesiones: 1"));
    TEST_ASSERT_NOT_NULL(strstr(contenido,
        "Cancha: Cancha B | Partidos: 1 | Rendimiento Promedio: 40.00 | Lesiones: 0"));
    TEST_ASSERT_NOT_NULL(strstr(contenido,
        "Cancha: Cancha C | Partidos: 0 | Rendimiento Promedio: 0.00 | Lesiones: 0"));
    const char *pa = strstr(contenido, "Cancha: Cancha A");
    const char *pb = strstr(contenido, "Cancha: Cancha B");
    const char *pc = strstr(contenido, "Cancha: Cancha C");
    TEST_ASSERT_TRUE(pa != NULL && pb != NULL && pc != NULL && pa < pb && pb < pc);
    free(contenido);
}

static void test_exportar_partidos_por_clima_txt_agrupa_y_promedia(void)
{
    insertar_base();
    insertar_partido("2024-04-01 10:00", 2, 1, 1, 50, 20, 5, 1);
    insertar_partido("2024-04-02 10:00", 1, 1, 1, 50, 20, 5, 1);
    insertar_partido("2024-04-03 10:00", 3, 0, 1, 50, 20, 5, 3);
    exportar_partidos_por_clima_txt();

    size_t largo = 0;
    char *contenido = leer_exportado("partidos_por_clima.txt", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "PARTIDOS POR CLIMA"));
    TEST_ASSERT_NOT_NULL(strstr(contenido,
        "| Partidos: 2 | Prom. Goles: 1.50 | Prom. Asistencias: 1.00"));
    TEST_ASSERT_NOT_NULL(strstr(contenido,
        "| Partidos: 1 | Prom. Goles: 3.00 | Prom. Asistencias: 0.00"));
    free(contenido);
}

static void test_exportar_lesiones_por_tipo_estado_txt_cuenta(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'C1')");
    entorno_sql("INSERT INTO lesion (jugador, tipo, descripcion, fecha, camiseta_id, estado) "
                "VALUES ('A', 'Esguince', 'd', '2024-01-01', 1, 'Activa')");
    entorno_sql("INSERT INTO lesion (jugador, tipo, descripcion, fecha, camiseta_id, estado) "
                "VALUES ('B', 'Esguince', 'd', '2024-01-02', 1, 'Activa')");
    entorno_sql("INSERT INTO lesion (jugador, tipo, descripcion, fecha, camiseta_id, estado) "
                "VALUES ('C', 'Esguince', 'd', '2024-01-03', 1, 'Recuperada')");
    entorno_sql("INSERT INTO lesion (jugador, tipo, descripcion, fecha, camiseta_id, estado) "
                "VALUES ('D', 'Fractura', 'd', '2024-01-04', 1, 'Activa')");
    exportar_lesiones_por_tipo_estado_txt();

    size_t largo = 0;
    char *contenido = leer_exportado("lesiones_por_tipo_estado.txt", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Tipo: Esguince | Estado: Activa | Cantidad: 2"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Tipo: Esguince | Estado: Recuperada | Cantidad: 1"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Tipo: Fractura | Estado: Activa | Cantidad: 1"));
    free(contenido);
}

static void test_exportar_rachas_historial_txt_separa_rachas(void)
{
    insertar_base();
    insertar_partido("2024-01-01 10:00", 1, 0, 1, 50, 20, 5, 1);
    insertar_partido("2024-01-02 10:00", 1, 0, 1, 50, 20, 5, 1);
    insertar_partido("2024-01-03 10:00", 1, 0, 1, 50, 20, 5, 1);
    insertar_partido("2024-01-04 10:00", 0, 0, 3, 50, 20, 5, 1);
    insertar_partido("2024-01-05 10:00", 0, 0, 3, 50, 20, 5, 1);
    insertar_partido("2024-01-06 10:00", 1, 1, 2, 50, 20, 5, 1);
    exportar_rachas_historial_txt();

    size_t largo = 0;
    char *contenido = leer_exportado("rachas_historial.txt", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "HISTORIAL DE RACHAS"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "3 partido(s)"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "2 partido(s)"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "1 partido(s)"));
    TEST_ASSERT_EQUAL_INT(3, contar(contenido, "Racha "));
    free(contenido);
}

static void test_exportar_estado_animo_cansancio_txt_cuenta_valores(void)
{
    insertar_base();
    insertar_partido("2024-05-01 10:00", 1, 0, 1, 50, 20, 5, 1);
    insertar_partido("2024-05-02 10:00", 1, 0, 1, 50, 20, 5, 1);
    insertar_partido("2024-05-03 10:00", 1, 0, 1, 50, 20, 5, 1);
    insertar_partido("2024-05-04 10:00", 1, 0, 1, 50, 40, 7, 1);
    insertar_partido("2024-05-05 10:00", 1, 0, 1, 50, 40, 7, 1);
    exportar_estado_animo_cansancio_txt();

    size_t largo = 0;
    char *contenido = leer_exportado("estado_animo_cansancio.txt", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "ESTADO DE ANIMO"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Estado de animo 5: 3 partido(s)"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Estado de animo 7: 2 partido(s)"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Cansancio 20: 3 partido(s)"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Cansancio 40: 2 partido(s)"));
    free(contenido);
}

/* SIN CUBRIR: mm_item_recordatorio (se llega exportando a MiFutbolMobile) */
static void test_exportar_para_mifutbolmobile_incluye_recordatorios(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre, activa) VALUES (1, 'Cancha Uno', 1)");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Camiseta Uno')");
    entorno_sql("INSERT INTO botin (id, nombre) VALUES (1, 'Botin Uno')");
    entorno_sql("INSERT INTO partido (cancha_id, camiseta_id, fecha_hora, goles, asistencias, "
                "botin_id) VALUES (1, 1, '2024-06-15 09:45', 2, 1, 1)");

    const char *json_recordatorios =
        "[{\"fecha\":\"2024-05-01 13:30\",\"tematica\":\"Entrenar\",\"nota\":\"Llevar botines\"},"
        "{\"fecha\":\"\",\"nota\":\"Sin tematica\"},"
        "\"texto suelto\"]";
    entorno_escribir(recordatorios_ruta(), json_recordatorios, strlen(json_recordatorios));

    exportar_para_mifutbolmobile();

    size_t largo = 0;
    char *contenido = leer_exportado("mifutbolmobile_import.json", &largo);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "mifutbolmobile-import"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"recordatorios\""));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"canchas\""));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"camisetas\""));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"partidos\""));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Entrenar"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Llevar botines"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "2024-05-01T13:30:00"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Recordatorio"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Sin tematica"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "2024-06-15T09:45:00"));
    TEST_ASSERT_EQUAL_INT(2, contar(contenido, "\"completado\""));
    TEST_ASSERT_EQUAL_INT(3, contar(contenido, "\"fechaHora\""));
    free(contenido);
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
    if (!entorno_abrir("export_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_get_export_path_arma_ruta_en_directorio_export);
    RUN_TEST(test_export_write_html_begin_y_footer_cierran_documento);
    RUN_TEST(test_export_write_html_table_footer_cierra_tabla_y_anio);
    RUN_TEST(test_exportar_archivo_si_hay_registros_sin_datos_devuelve_cero);
    RUN_TEST(test_exportar_archivo_si_hay_registros_con_datos_escribe_todo);
    RUN_TEST(test_exportar_archivo_si_hay_registros_argumentos_invalidos);
    RUN_TEST(test_exportar_analisis_html_genera_documento_con_estadisticas);
    RUN_TEST(test_exportar_analisis_csv_escribe_filas_calculadas);
    RUN_TEST(test_exportar_analisis_json_contiene_claves_y_rachas);
    RUN_TEST(test_exportar_analisis_txt_muestra_mensaje_excelente);
    RUN_TEST(test_exportar_analisis_all_genera_los_cuatro_archivos);
    RUN_TEST(test_exportar_analisis_csv_sin_partidos_no_crea_archivo);
    RUN_TEST(test_exportar_finanzas_resumen_txt_agrupa_por_mes_y_anio);
    RUN_TEST(test_exportar_finanzas_resumen_txt_sin_datos_lo_informa);
    RUN_TEST(test_exportar_ranking_canchas_txt_ordena_por_rendimiento);
    RUN_TEST(test_exportar_partidos_por_clima_txt_agrupa_y_promedia);
    RUN_TEST(test_exportar_lesiones_por_tipo_estado_txt_cuenta);
    RUN_TEST(test_exportar_rachas_historial_txt_separa_rachas);
    RUN_TEST(test_exportar_estado_animo_cansancio_txt_cuenta_valores);
    RUN_TEST(test_exportar_para_mifutbolmobile_incluye_recordatorios);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
