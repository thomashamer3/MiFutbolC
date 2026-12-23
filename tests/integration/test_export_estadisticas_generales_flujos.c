/*
 * Cubre la exportacion de estadisticas generales y por mes de
 * export_estadisticas_generales.c:
 *   - exportar_estadisticas_generales_html / _md y sus writers (write_stats_html,
 *     write_stats_md): filas, encabezados, orden de categorias y metricas en cero.
 *   - exportar_estadisticas_por_mes_html: agrupacion por mes, subtablas, orden
 *     (mes DESC y goles DESC) y separacion entre meses.
 *   - Exportacion batch: exportar_estadisticas_generales_all (5 formatos) y
 *     exportar_estadisticas_por_mes_all (4 formatos).
 *   - Caminos: sin registros (mensaje y archivo sin tocar), una sola camiseta,
 *     partido con camiseta inexistente (el JOIN lo descarta).
 *
 * Notas de entorno: los archivos exportados conviven en el sandbox entre tests
 * (entorno_base_limpia solo reinicia la base), por eso los tests "sin registros"
 * dejan un centinela y verifican que el archivo quede intacto. En Windows los
 * archivos se escriben en modo texto (CRLF), asi que las busquedas no incluyen
 * el '\n' final de linea. La cabecera de export_write_html_begin embebe CSS y
 * fecha de generacion, por eso no se busca "999" suelto en todo el HTML.
 *
 * Datos base (calculados a mano):
 *   Azul (id 1): 3 partidos -> goles 5, asist 2, g+a 7, vict 1, emp 1, der 1,
 *                avg rend 7.0, avg animo 6.0, avg cansancio 5.0
 *   Roja (id 2): 2 partidos -> goles 1, asist 3, g+a 4, vict 2, emp 0, der 0,
 *                avg rend 9.0, avg animo 9.0, avg cansancio 3.0
 *   Marzo 2024: Azul (2 partidos, 4 goles, 1 asist, avg 2.00/0.50);
 *               Roja (1 partido, 1 gol, 0 asist, avg 1.00/0.00)
 *   Abril 2024: Azul (1 partido, 1 gol, 1 asist, avg 1.00/1.00);
 *               Roja (1 partido, 0 goles, 3 asist, avg 0.00/3.00)
 *
 * SOSPECHA: SQL_STATS_MONTH: ordena con "ORDER BY mes DESC" usando el texto
 *   MM-AAAA, asi que meses de anios distintos quedan en orden alfabetico y no
 *   cronologico (por ejemplo 12-2023 se lista antes que 01-2024). No se escribe
 *   test de orden entre anios.
 * SOSPECHA: get_top_camiseta: convierte las metricas AVG(...) con
 *   sqlite3_column_int, de modo que promedios con decimales se truncan
 *   (7.5 se publica como 7) en todas las categorias de promedio.
 */

#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "export_estadisticas_generales.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *leer_exportado(const char *nombre, size_t *largo)
{
    char ruta[1024];
    snprintf(ruta, sizeof(ruta), "%s/%s", get_export_dir(), nombre);
    return entorno_leer(ruta, largo);
}

static void escribir_en_export(const char *nombre, const char *contenido)
{
    char ruta[1024];
    snprintf(ruta, sizeof(ruta), "%s/%s", get_export_dir(), nombre);
    entorno_escribir(ruta, contenido, strlen(contenido));
}

static void exigir_archivo_intacto(const char *nombre, const char *esperado)
{
    size_t largo = 0;
    char *datos = leer_exportado(nombre, &largo);

    TEST_ASSERT_NOT_NULL(datos);
    TEST_ASSERT_TRUE(largo == strlen(esperado));
    TEST_ASSERT_TRUE(memcmp(datos, esperado, largo) == 0);
    free(datos);
}

static int contar(const char *texto, const char *aguja)
{
    int n = 0;
    size_t l = strlen(aguja);
    const char *p = texto;
    while ((p = strstr(p, aguja)) != NULL)
    {
        ++n;
        p += l;
    }
    return n;
}

static long pos_de(const char *texto, const char *aguja)
{
    const char *p = strstr(texto, aguja);
    return p ? (long)(p - texto) : -1;
}

static void sembrar_base(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha Uno')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Azul')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (2, 'Roja')");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
                "camiseta_id, resultado, rendimiento_general, cansancio, estado_animo) "
                "VALUES (1, 1, '2024-03-10 20:00', 2, 1, 1, 1, 8, 4, 7)");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
                "camiseta_id, resultado, rendimiento_general, cansancio, estado_animo) "
                "VALUES (2, 1, '2024-03-20 20:00', 2, 0, 1, 2, 6, 5, 5)");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
                "camiseta_id, resultado, rendimiento_general, cansancio, estado_animo) "
                "VALUES (3, 1, '2024-04-05 20:00', 1, 1, 1, 3, 7, 6, 6)");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
                "camiseta_id, resultado, rendimiento_general, cansancio, estado_animo) "
                "VALUES (4, 1, '2024-03-15 20:00', 1, 0, 2, 1, 9, 3, 9)");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
                "camiseta_id, resultado, rendimiento_general, cansancio, estado_animo) "
                "VALUES (5, 1, '2024-04-10 20:00', 0, 3, 2, 1, 9, 3, 9)");
}

static void sembrar_una_camiseta_un_partido(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha Uno')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Unica')");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
                "camiseta_id, resultado, rendimiento_general, cansancio, estado_animo) "
                "VALUES (1, 1, '2024-05-01 20:00', 2, 3, 1, 1, 5, 2, 6)");
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

/* -------------------------------------------------------------------------- */
/* Estadisticas generales - HTML                                              */
/* -------------------------------------------------------------------------- */

void test_html_general_escribe_las_diez_categorias(void)
{
    size_t largo = 0;
    char *html;

    sembrar_base();
    exportar_estadisticas_generales_html();

    html = leer_exportado("estadisticas_generales.html", &largo);
    TEST_ASSERT_NOT_NULL(html);
    TEST_ASSERT_TRUE(largo > 0);

    TEST_ASSERT_NOT_NULL(strstr(html, "<table>"));
    TEST_ASSERT_NOT_NULL(strstr(html,
                                 "<tr><th>Categoria</th><th>Camiseta</th><th>Valor</th></tr>"));

    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Goles</td><td>Azul</td><td>5</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Asistencias</td><td>Roja</td><td>3</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Partidos</td><td>Azul</td><td>3</td></tr>"));
    /* Goles+Asistencias: Azul 5+2 = 7 */
    TEST_ASSERT_NOT_NULL(strstr(html,
                                 "<tr><td>Mas Goles+Asistencias</td><td>Azul</td><td>7</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html,
                                 "<tr><td>Mejor Rendimiento</td><td>Roja</td><td>9</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html,
                                 "<tr><td>Mejor Estado Animo</td><td>Roja</td><td>9</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Menos Cansancio</td><td>Roja</td><td>3</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Victorias</td><td>Roja</td><td>2</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Empates</td><td>Azul</td><td>1</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Derrotas</td><td>Azul</td><td>1</td></tr>"));

    /* Diez filas de datos y una sola de cada categoria */
    TEST_ASSERT_EQUAL_INT(10, contar(html, "<tr><td>"));
    TEST_ASSERT_EQUAL_INT(1, contar(html, "<tr><td>Mas Goles</td>"));

    /* El orden de categorias sigue STAT_DEFS */
    TEST_ASSERT_TRUE(pos_de(html, "<tr><td>Mas Goles</td>") <
                     pos_de(html, "<tr><td>Mas Asistencias</td>"));
    TEST_ASSERT_TRUE(pos_de(html, "<tr><td>Mas Empates</td>") <
                     pos_de(html, "<tr><td>Mas Derrotas</td>"));

    /* La exportacion no modifica la base */
    TEST_ASSERT_EQUAL_INT(5, (int)entorno_entero("SELECT COUNT(*) FROM partido"));

    free(html);
}

void test_html_general_sin_registros_avisa_y_no_toca_el_archivo(void)
{
    const char *salida;

    escribir_en_export("estadisticas_generales.html", "SENTINELA");

    mono_guion(exportar_estadisticas_generales_html, "");
    salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_NOT_NULL(strstr(salida, "No hay registros."));

    exigir_archivo_intacto("estadisticas_generales.html", "SENTINELA");
}

void test_html_general_una_camiseta_incluye_metricas_en_cero(void)
{
    size_t largo = 0;
    char *html;

    sembrar_una_camiseta_un_partido();
    exportar_estadisticas_generales_html();

    html = leer_exportado("estadisticas_generales.html", &largo);
    TEST_ASSERT_NOT_NULL(html);

    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Goles</td><td>Unica</td><td>2</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Asistencias</td><td>Unica</td><td>3</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Partidos</td><td>Unica</td><td>1</td></tr>"));
    /* Goles+Asistencias: 2+3 = 5 */
    TEST_ASSERT_NOT_NULL(strstr(html,
                                 "<tr><td>Mas Goles+Asistencias</td><td>Unica</td><td>5</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html,
                                 "<tr><td>Mejor Rendimiento</td><td>Unica</td><td>5</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html,
                                 "<tr><td>Mejor Estado Animo</td><td>Unica</td><td>6</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Menos Cansancio</td><td>Unica</td><td>2</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Victorias</td><td>Unica</td><td>1</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Empates</td><td>Unica</td><td>0</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Derrotas</td><td>Unica</td><td>0</td></tr>"));
    TEST_ASSERT_EQUAL_INT(10, contar(html, "<tr><td>"));

    free(html);
}

void test_html_general_partido_con_camiseta_inexistente_ignora_el_huerfano(void)
{
    size_t largo = 0;
    char *html;

    if (entorno_entero("PRAGMA foreign_keys") != 0)
    {
        TEST_IGNORE_MESSAGE("Claves foraneas activas: no se puede dejar un partido huerfano");
        return;
    }

    sembrar_base();
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
                "camiseta_id, resultado) VALUES (6, 1, '2024-06-01 20:00', 9, 9, 999, 1)");
    exportar_estadisticas_generales_html();

    html = leer_exportado("estadisticas_generales.html", &largo);
    TEST_ASSERT_NOT_NULL(html);
    TEST_ASSERT_NOT_NULL(strstr(html,
                                 "<tr><th>Categoria</th><th>Camiseta</th><th>Valor</th></tr>"));
    /* El huerfano (9 goles) no entra por el JOIN: Azul sigue lider con 5 */
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Goles</td><td>Azul</td><td>5</td></tr>"));
    /* Sigue habiendo diez filas de datos (el huerfano no agrega ninguna) */
    TEST_ASSERT_EQUAL_INT(10, contar(html, "<tr><td>"));

    free(html);
}

/* -------------------------------------------------------------------------- */
/* Estadisticas generales - Markdown                                          */
/* -------------------------------------------------------------------------- */

void test_md_general_genera_tabla_markdown(void)
{
    size_t largo = 0;
    char *md;

    sembrar_base();
    exportar_estadisticas_generales_md();

    md = leer_exportado("estadisticas_generales.md", &largo);
    TEST_ASSERT_NOT_NULL(md);
    TEST_ASSERT_TRUE(largo > 0);

    TEST_ASSERT_NOT_NULL(strstr(md, "# Estadisticas Generales"));
    TEST_ASSERT_NOT_NULL(strstr(md, "*Generado por MiFutbolC*"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Categoria | Camiseta | Valor |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "|-----------|----------|-------|"));

    TEST_ASSERT_NOT_NULL(strstr(md, "| Mas Goles | Azul | 5 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Mas Asistencias | Roja | 3 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Mas Partidos | Azul | 3 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Mas Goles+Asistencias | Azul | 7 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Mejor Rendimiento | Roja | 9 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Mejor Estado Animo | Roja | 9 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Menos Cansancio | Roja | 3 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Mas Victorias | Roja | 2 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Mas Empates | Azul | 1 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Mas Derrotas | Azul | 1 |"));

    /* Azul gana 5 categorias (goles, partidos, g+a, empates, derrotas) */
    TEST_ASSERT_EQUAL_INT(5, contar(md, "| Azul |"));
    /* Roja gana 5 categorias (asistencias, rendimiento, animo, cansancio, victorias) */
    TEST_ASSERT_EQUAL_INT(5, contar(md, "| Roja |"));

    TEST_ASSERT_TRUE(pos_de(md, "| Mas Goles |") < pos_de(md, "| Mas Asistencias |"));

    free(md);
}

void test_md_general_sin_registros_avisa_y_no_toca_el_archivo(void)
{
    const char *salida;

    escribir_en_export("estadisticas_generales.md", "SENTINELA");

    mono_guion(exportar_estadisticas_generales_md, "");
    salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_NOT_NULL(strstr(salida, "No hay registros."));

    exigir_archivo_intacto("estadisticas_generales.md", "SENTINELA");
}

void test_md_general_una_camiseta_muestra_ceros(void)
{
    size_t largo = 0;
    char *md;

    sembrar_una_camiseta_un_partido();
    exportar_estadisticas_generales_md();

    md = leer_exportado("estadisticas_generales.md", &largo);
    TEST_ASSERT_NOT_NULL(md);

    TEST_ASSERT_NOT_NULL(strstr(md, "| Mas Goles | Unica | 2 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Menos Cansancio | Unica | 2 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Mas Empates | Unica | 0 |"));
    TEST_ASSERT_NOT_NULL(strstr(md, "| Mas Derrotas | Unica | 0 |"));
    TEST_ASSERT_EQUAL_INT(10, contar(md, "| Unica |"));

    free(md);
}

/* -------------------------------------------------------------------------- */
/* Estadisticas por mes - HTML                                                */
/* -------------------------------------------------------------------------- */

void test_html_por_mes_agrupa_por_mes_y_camiseta(void)
{
    size_t largo = 0;
    char *html;
    long abril_azul;
    long abril_roja;
    long marzo_azul;
    long marzo_roja;

    sembrar_base();
    exportar_estadisticas_por_mes_html();

    html = leer_exportado("estadisticas_por_mes.html", &largo);
    TEST_ASSERT_NOT_NULL(html);
    TEST_ASSERT_TRUE(largo > 0);

    /* Dos meses -> dos subtablas */
    TEST_ASSERT_EQUAL_INT(2, contar(html, "<div class=\"section-card\"><h2>"));
    TEST_ASSERT_EQUAL_INT(2, contar(html,
                                    "<tr><th>Camiseta</th><th>Partidos</th><th>Goles</th>"
                                    "<th>Asistencias</th><th>Avg Goles</th>"
                                    "<th>Avg Asistencias</th></tr>"));
    TEST_ASSERT_EQUAL_INT(4, contar(html, "<tr><td>"));
    TEST_ASSERT_EQUAL_INT(1, contar(html, "</table><br>"));
    TEST_ASSERT_EQUAL_INT(1, contar(html, "</table></div>"));

    abril_azul = pos_de(html, "<tr><td>Azul</td><td>1</td><td>1</td><td>1</td>"
                              "<td>1.00</td><td>1.00</td></tr>");
    abril_roja = pos_de(html, "<tr><td>Roja</td><td>1</td><td>0</td><td>3</td>"
                              "<td>0.00</td><td>3.00</td></tr>");
    marzo_azul = pos_de(html, "<tr><td>Azul</td><td>2</td><td>4</td><td>1</td>"
                              "<td>2.00</td><td>0.50</td></tr>");
    marzo_roja = pos_de(html, "<tr><td>Roja</td><td>1</td><td>1</td><td>0</td>"
                              "<td>1.00</td><td>0.00</td></tr>");

    TEST_ASSERT_TRUE(abril_azul >= 0);
    TEST_ASSERT_TRUE(abril_roja >= 0);
    TEST_ASSERT_TRUE(marzo_azul >= 0);
    TEST_ASSERT_TRUE(marzo_roja >= 0);

    /* Mes mas reciente primero; dentro del mes, mas goles primero */
    TEST_ASSERT_TRUE(abril_azul < abril_roja);
    TEST_ASSERT_TRUE(abril_roja < marzo_azul);
    TEST_ASSERT_TRUE(marzo_azul < marzo_roja);

    free(html);
}

void test_html_por_mes_un_solo_mes_no_escribe_separador(void)
{
    size_t largo = 0;
    char *html;

    sembrar_base();
    entorno_sql("DELETE FROM partido WHERE fecha_hora LIKE '2024-04%'");
    exportar_estadisticas_por_mes_html();

    html = leer_exportado("estadisticas_por_mes.html", &largo);
    TEST_ASSERT_NOT_NULL(html);

    TEST_ASSERT_EQUAL_INT(1, contar(html, "<div class=\"section-card\"><h2>"));
    TEST_ASSERT_EQUAL_INT(2, contar(html, "<tr><td>"));
    TEST_ASSERT_EQUAL_INT(0, contar(html, "</table><br>"));
    TEST_ASSERT_EQUAL_INT(1, contar(html, "</table></div>"));

    /* Azul: 2 partidos de marzo (2+2 goles, 1+0 asistencias) */
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Azul</td><td>2</td><td>4</td><td>1</td>"
                                      "<td>2.00</td><td>0.50</td></tr>"));
    /* Roja: 1 partido de marzo (1 gol, 0 asistencias) */
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Roja</td><td>1</td><td>1</td><td>0</td>"
                                      "<td>1.00</td><td>0.00</td></tr>"));

    free(html);
}

void test_html_por_mes_sin_registros_avisa_y_no_toca_el_archivo(void)
{
    const char *salida;

    escribir_en_export("estadisticas_por_mes.html", "SENTINELA");

    mono_guion(exportar_estadisticas_por_mes_html, "");
    salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_NOT_NULL(strstr(salida, "No hay registros."));

    exigir_archivo_intacto("estadisticas_por_mes.html", "SENTINELA");
}

void test_html_por_mes_camiseta_inexistente_no_escribe_tablas(void)
{
    size_t largo = 0;
    char *html;

    if (entorno_entero("PRAGMA foreign_keys") != 0)
    {
        TEST_IGNORE_MESSAGE("Claves foraneas activas: no se puede dejar un partido huerfano");
        return;
    }

    sembrar_base();
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
                "camiseta_id, resultado) VALUES (6, 1, '2024-06-01 20:00', 9, 9, 999, 1)");
    exportar_estadisticas_por_mes_html();

    html = leer_exportado("estadisticas_por_mes.html", &largo);
    TEST_ASSERT_NOT_NULL(html);
    /* El partido huerfano no aparece: solo los 4 agregados de Azul/Roja */
    TEST_ASSERT_EQUAL_INT(4, contar(html, "<tr><td>"));
    TEST_ASSERT_EQUAL_INT(2, contar(html, "<div class=\"section-card\"><h2>"));

    free(html);
}

/* -------------------------------------------------------------------------- */
/* Exportacion batch                                                          */
/* -------------------------------------------------------------------------- */

void test_all_general_genera_cinco_archivos_coherentes(void)
{
    size_t l1 = 0, l2 = 0, l3 = 0, l4 = 0, l5 = 0;
    char *csv;
    char *txt;
    char *json;
    char *html;
    char *md;

    sembrar_base();
    exportar_estadisticas_generales_all();

    csv = leer_exportado("estadisticas_generales.csv", &l1);
    txt = leer_exportado("estadisticas_generales.txt", &l2);
    json = leer_exportado("estadisticas_generales.json", &l3);
    html = leer_exportado("estadisticas_generales.html", &l4);
    md = leer_exportado("estadisticas_generales.md", &l5);

    TEST_ASSERT_NOT_NULL(csv);
    TEST_ASSERT_NOT_NULL(txt);
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(html);
    TEST_ASSERT_NOT_NULL(md);
    TEST_ASSERT_TRUE(l1 > 0 && l2 > 0 && l3 > 0 && l4 > 0 && l5 > 0);

    TEST_ASSERT_NOT_NULL(strstr(csv, "Categoria,Camiseta,Valor"));
    TEST_ASSERT_NOT_NULL(strstr(csv, "Mas Goles,Azul,5"));
    TEST_ASSERT_NOT_NULL(strstr(csv, "Mas Asistencias,Roja,3"));

    TEST_ASSERT_NOT_NULL(strstr(txt, "ESTADISTICAS GENERALES"));
    TEST_ASSERT_NOT_NULL(strstr(txt, "Mas Goles: Azul (5)"));
    TEST_ASSERT_NOT_NULL(strstr(txt, "Menos Cansancio: Roja (3)"));

    TEST_ASSERT_NOT_NULL(strstr(json, "\"mas_goles\":{\"camiseta\":\"Azul\",\"valor\":5}"));
    TEST_ASSERT_NOT_NULL(strstr(json, "\"mas_asistencias\":{\"camiseta\":\"Roja\",\"valor\":3}"));

    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Mas Goles</td><td>Azul</td><td>5</td></tr>"));
    TEST_ASSERT_EQUAL_INT(10, contar(html, "<tr><td>"));

    TEST_ASSERT_NOT_NULL(strstr(md, "| Mas Goles | Azul | 5 |"));
    TEST_ASSERT_EQUAL_INT(5, contar(md, "| Azul |"));

    free(csv);
    free(txt);
    free(json);
    free(html);
    free(md);
}

void test_all_por_mes_genera_cuatro_archivos_coherentes(void)
{
    size_t l1 = 0, l2 = 0, l3 = 0, l4 = 0;
    char *csv;
    char *txt;
    char *json;
    char *html;

    sembrar_base();
    exportar_estadisticas_por_mes_all();

    csv = leer_exportado("estadisticas_por_mes.csv", &l1);
    txt = leer_exportado("estadisticas_por_mes.txt", &l2);
    json = leer_exportado("estadisticas_por_mes.json", &l3);
    html = leer_exportado("estadisticas_por_mes.html", &l4);

    TEST_ASSERT_NOT_NULL(csv);
    TEST_ASSERT_NOT_NULL(txt);
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(html);
    TEST_ASSERT_TRUE(l1 > 0 && l2 > 0 && l3 > 0 && l4 > 0);

    TEST_ASSERT_NOT_NULL(strstr(csv, "Mes,Camiseta,Partidos,Goles,Asist,AvgG,AvgA"));
    /* Marzo Azul: 2 partidos, 4 goles, 1 asistencia, avg 2.00 / 0.50 */
    TEST_ASSERT_NOT_NULL(strstr(csv, ",Azul,2,4,1,2.00,0.50"));
    /* Abril Roja: 1 partido, 0 goles, 3 asistencias, avg 0.00 / 3.00 */
    TEST_ASSERT_NOT_NULL(strstr(csv, ",Roja,1,0,3,0.00,3.00"));
    TEST_ASSERT_EQUAL_INT(4, contar(csv, "\n") - 1); /* encabezado + 4 filas */

    TEST_ASSERT_NOT_NULL(strstr(txt, "ESTADISTICAS POR MES"));
    TEST_ASSERT_NOT_NULL(strstr(txt, "  Azul: 2 partidos, 4 goles, 1 asistencias (Avg: 2.00/0.50)"));
    TEST_ASSERT_NOT_NULL(strstr(txt, "  Roja: 1 partidos, 1 goles, 0 asistencias (Avg: 1.00/0.00)"));

    /* Dos arrays (un mes cada uno), con Azul y Roja en cada mes */
    TEST_ASSERT_EQUAL_INT(2, contar(json, ":[{"));
    TEST_ASSERT_EQUAL_INT(2, contar(json, "\"camiseta\":\"Azul\""));
    TEST_ASSERT_EQUAL_INT(2, contar(json, "\"camiseta\":\"Roja\""));
    TEST_ASSERT_NOT_NULL(strstr(json, "\"partidos\":2,\"goles\":4,\"asistencias\":1"));

    TEST_ASSERT_EQUAL_INT(4, contar(html, "<tr><td>"));
    TEST_ASSERT_EQUAL_INT(2, contar(html, "<div class=\"section-card\"><h2>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Azul</td><td>1</td><td>1</td><td>1</td>"
                                      "<td>1.00</td><td>1.00</td></tr>"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<tr><td>Roja</td><td>1</td><td>1</td><td>0</td>"
                                      "<td>1.00</td><td>0.00</td></tr>"));

    free(csv);
    free(txt);
    free(json);
    free(html);
}

void test_all_general_sin_registros_avisa_y_no_toca_archivos(void)
{
    const char *salida;

    escribir_en_export("estadisticas_generales.csv", "S1");
    escribir_en_export("estadisticas_generales.txt", "S22");
    escribir_en_export("estadisticas_generales.json", "S333");
    escribir_en_export("estadisticas_generales.html", "S4444");
    escribir_en_export("estadisticas_generales.md", "S55555");

    mono_guion(exportar_estadisticas_generales_all, "");
    salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_NOT_NULL(strstr(salida, "No hay registros."));

    exigir_archivo_intacto("estadisticas_generales.csv", "S1");
    exigir_archivo_intacto("estadisticas_generales.txt", "S22");
    exigir_archivo_intacto("estadisticas_generales.json", "S333");
    exigir_archivo_intacto("estadisticas_generales.html", "S4444");
    exigir_archivo_intacto("estadisticas_generales.md", "S55555");
}

int main(void)
{
    if (!entorno_abrir("export_estadisticas_generales_flujos"))
    {
        return 1;
    }

    UNITY_BEGIN();

    RUN_TEST(test_html_general_escribe_las_diez_categorias);
    RUN_TEST(test_html_general_sin_registros_avisa_y_no_toca_el_archivo);
    RUN_TEST(test_html_general_una_camiseta_incluye_metricas_en_cero);
    RUN_TEST(test_html_general_partido_con_camiseta_inexistente_ignora_el_huerfano);

    RUN_TEST(test_md_general_genera_tabla_markdown);
    RUN_TEST(test_md_general_sin_registros_avisa_y_no_toca_el_archivo);
    RUN_TEST(test_md_general_una_camiseta_muestra_ceros);

    RUN_TEST(test_html_por_mes_agrupa_por_mes_y_camiseta);
    RUN_TEST(test_html_por_mes_un_solo_mes_no_escribe_separador);
    RUN_TEST(test_html_por_mes_sin_registros_avisa_y_no_toca_el_archivo);
    RUN_TEST(test_html_por_mes_camiseta_inexistente_no_escribe_tablas);

    RUN_TEST(test_all_general_genera_cinco_archivos_coherentes);
    RUN_TEST(test_all_por_mes_genera_cuatro_archivos_coherentes);
    RUN_TEST(test_all_general_sin_registros_avisa_y_no_toca_archivos);

    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
