/* resumen_compartible.c por dentro: datos que faltan, secciones vacias o llenas en cada
 * formato y los errores al escribir. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "resumen_compartible.h"
#include "menu.h"
#include "db.h"
#include "utils.h"
#include "export.h"
#include "logros.h"
#include "pdfgen.h"
#include "estadisticas_meta.h"
#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <time.h>
#include <windows.h> // NOSONAR: Windows no distingue mayusculas

/* Todas las columnas de texto llegan vacias (NULL). */
static const unsigned char *falso_sqlite3_column_text(sqlite3_stmt *stmt, int columna)
{
    return FALLA(column_text) ? NULL : sqlite3_column_text(stmt, columna);
}

static int falso_calcular_rendimiento_clima_real_anio(ClimaRealStats *stats, int anio)
{
    if (!FALLA(clima))
    {
        return calcular_rendimiento_clima_real_anio(stats, anio);
    }
    static ClimaRealGrupo sin_etiqueta;
    memset(stats, 0, sizeof(*stats));
    sin_etiqueta.etiqueta = NULL;
    sin_etiqueta.partidos = 4;
    stats->mejor = &sin_etiqueta;
    return 1;
}

static int falso_app_fclose_escritura(FILE *f)
{
    int ok = app_fclose_escritura(f);
    return FALLA(fclose) ? 0 : ok;
}

/* Lo que se escribio en el PDF, una linea por texto. */
static char g_pdf[1 << 16];
static int g_rects;
static int g_fallos_texto; /* cuantos pdf_add_text seguidos fallan */

static void anotar_pdf(const char *texto)
{
    size_t n = strlen(g_pdf);
    snprintf(g_pdf + n, sizeof(g_pdf) - n, "%s\n", texto);
}

static int falso_pdf_add_text(struct pdf_doc *pdf, struct pdf_object *page, const char *texto,
                              float tam, float x, float y, uint32_t color)
{
    if (g_fallos_texto > 0)
    {
        g_fallos_texto--;
        return -1;
    }
    anotar_pdf(texto);
    return pdf_add_text(pdf, page, texto, tam, x, y, color);
}

static int falso_pdf_add_text_wrap(struct pdf_doc *pdf, struct pdf_object *page, // NOSONAR: misma firma que pdfgen
                                   const char *texto, float tam, float x, float y, float giro,
                                   uint32_t color, float ancho, int alineado, float *alto)
{
    if (FALLA(wrap))
    {
        return -1;
    }
    if (alineado != PDF_ALIGN_NO_WRITE)
    {
        anotar_pdf(texto);
    }
    return pdf_add_text_wrap(pdf, page, texto, tam, x, y, giro, color, ancho, alineado, alto);
}

static int falso_pdf_get_font_text_width(struct pdf_doc *pdf, const char *fuente,
        const char *texto, float tam, float *ancho)
{
    return FALLA(ancho) ? -1 : pdf_get_font_text_width(pdf, fuente, texto, tam, ancho);
}

static int falso_pdf_add_filled_rectangle(struct pdf_doc *pdf, struct pdf_object *page, float x, // NOSONAR: misma firma que pdfgen
        float y, float w, float h, float borde, uint32_t relleno,
        uint32_t color_borde)
{
    g_rects++;
    return pdf_add_filled_rectangle(pdf, page, x, y, w, h, borde, relleno, color_borde);
}

static struct pdf_doc *falso_pdf_create(float ancho, float alto, const struct pdf_info *info)
{
    return FALLA(pdf_create) ? NULL : pdf_create(ancho, alto, info);
}

static struct pdf_object *falso_pdf_append_page(struct pdf_doc *pdf)
{
    return FALLA(pdf_pagina) ? NULL : pdf_append_page(pdf);
}

static const char *falso_pdf_get_err(const struct pdf_doc *pdf, int *codigo)
{
    if (FALLA(con_error))
    {
        return "roto";
    }
    return FALLA(sin_error) ? NULL : pdf_get_err(pdf, codigo);
}

#define sqlite3_column_text falso_sqlite3_column_text
#define calcular_rendimiento_clima_real_anio falso_calcular_rendimiento_clima_real_anio
#define app_fclose_escritura falso_app_fclose_escritura
#define pdf_add_text falso_pdf_add_text
#define pdf_add_text_wrap falso_pdf_add_text_wrap
#define pdf_get_font_text_width falso_pdf_get_font_text_width
#define pdf_add_filled_rectangle falso_pdf_add_filled_rectangle
#define pdf_create falso_pdf_create
#define pdf_append_page falso_pdf_append_page
#define pdf_get_err falso_pdf_get_err
#include "../../resumen_compartible.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef sqlite3_column_text
#undef calcular_rendimiento_clima_real_anio
#undef app_fclose_escritura
#undef pdf_add_text
#undef pdf_add_text_wrap
#undef pdf_get_font_text_width
#undef pdf_add_filled_rectangle
#undef pdf_create
#undef pdf_append_page
#undef pdf_get_err

/* ------------------------------------------------------------------ ayudas */

static char g_texto[1 << 18];

static const char *leido(FILE *f)
{
    size_t n = 0;
    int c;
    rewind(f);
    while ((c = fgetc(f)) != EOF && n < sizeof(g_texto) - 1)
    {
        if (c != '\r')
        {
            g_texto[n++] = (char)c;
        }
    }
    g_texto[n] = '\0';
    fclose(f);
    return g_texto;
}

static FILE *nuevo(void)
{
    FILE *f = tmpfile(); // NOSONAR: archivo de la prueba, sin datos del usuario
    TEST_ASSERT_NOT_NULL(f);
    return f;
}

#define ESCRITO(llamada) (llamada, leido(f))
#define HAY(texto, parte) TEST_ASSERT_NOT_NULL_MESSAGE(strstr(texto, parte), parte)
#define NO_HAY(texto, parte) TEST_ASSERT_NULL_MESSAGE(strstr(texto, parte), parte)

static int dijo(const char *parte)
{
    static char texto[1 << 16];
    size_t n = 0;
    const char *p = mono_salida();
    while (*p && n < sizeof(texto) - 1)
    {
        if (*p != '\r')
        {
            texto[n++] = *p;
        }
        p++;
    }
    texto[n] = '\0';
    return strstr(texto, parte) != NULL;
}

static sqlite3_stmt *fila(const char *sql)
{
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, sql, -1, &stmt, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    return stmt;
}

static void partido(int id, const char *fecha, int goles, int asistencias, const char *extra_col,
                    const char *extra_val)
{
    char sql[600];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, goles, asistencias%s) "
             "VALUES(%d, 1, 1, '%s', %d, %d%s)", extra_col, id, fecha, goles, asistencias, extra_val);
    entorno_sql(sql);
}

void setUp(void)
{
    g_falla = NULL;
    g_pdf[0] = '\0';
    g_rects = 0;
    g_fallos_texto = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* ------------------------------------------------------- nombres y favoritos */

static void test_el_nombre_del_jugador(void)
{
    char nombre[32];
    obtener_nombre_jugador(nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Jugador", nombre);
    TEST_ASSERT_TRUE(set_user_name("Ana"));
    obtener_nombre_jugador(nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Ana", nombre);
    TEST_ASSERT_TRUE(set_user_name(""));
    obtener_nombre_jugador(nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Jugador", nombre);
}

static void racha(void)
{
    mostrar_detalle_racha();
}

static void test_favoritos_sin_nombre(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO torneo(id, nombre, tiene_equipo_fijo, cantidad_equipos, tipo_torneo,"
                " formato_torneo) VALUES(1, 'Copa', 0, 2, 0, 0)");
    partido(1, "2025-01-01 10:00", 1, 2, ", posicion_jugada", ", 'Arco'");
    entorno_sql("INSERT INTO partido_torneo(torneo_id, equipo1_id, equipo2_id) VALUES(1, 1, 2)");
    char buf[64];
    obtener_camiseta_favorita(buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Roja", buf);
    obtener_cancha_favorita(buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Norte", buf);
    g_falla = "column_text";
    obtener_camiseta_favorita(buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Sin datos", buf);
    strcpy_s(buf, sizeof(buf), "x");
    obtener_cancha_favorita(buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Sin datos", buf);
    strcpy_s(buf, sizeof(buf), "x");
    obtener_mejor_posicion(buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Sin datos", buf);
    strcpy_s(buf, sizeof(buf), "x");
    obtener_torneo_favorito(buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Sin datos", buf);
    mono_guion(racha, "");
    TEST_ASSERT_TRUE(dijo("?                    1 2"));
}

/* ------------------------------------------------------------------ calculo */

static void test_que_fechas_se_entienden(void)
{
    int a;
    int m;
    int d;
    int h;
    TEST_ASSERT_FALSE(resumen_parsear_fecha(NULL, &a, &m, &d, &h));
    TEST_ASSERT_EQUAL_INT(0, a);
    TEST_ASSERT_EQUAL_INT(-1, h);
    const char *const malas[] = {"hola", "2025-01", "1899-12-31", "2025-00-10", "2025-13-10",
                                 "2025-05-00", "2025-05-32"
                                };
    for (int i = 0; i < 7; i++)
    {
        TEST_ASSERT_FALSE_MESSAGE(resumen_parsear_fecha(malas[i], &a, &m, &d, &h), malas[i]);
        TEST_ASSERT_EQUAL_INT(0, a);
    }
    TEST_ASSERT_TRUE(resumen_parsear_fecha("1900-01-01 00:00", &a, &m, &d, &h));
    TEST_ASSERT_EQUAL_INT(0, h);
    TEST_ASSERT_TRUE(resumen_parsear_fecha("2025-12-31 23:59", &a, &m, &d, &h));
    TEST_ASSERT_EQUAL_INT(23, h);
    TEST_ASSERT_EQUAL_INT(12, m);
    TEST_ASSERT_EQUAL_INT(31, d);
    TEST_ASSERT_TRUE(resumen_parsear_fecha("31/12/2025 24:00", &a, &m, &d, &h));
    TEST_ASSERT_EQUAL_INT(2025, a);
    TEST_ASSERT_EQUAL_INT(-1, h);
    TEST_ASSERT_TRUE(resumen_parsear_fecha("2025-01-01 -1:00", &a, &m, &d, &h));
    TEST_ASSERT_EQUAL_INT(-1, h);
    TEST_ASSERT_TRUE(resumen_parsear_fecha("2025-01-01", &a, &m, &d, &h));
    TEST_ASSERT_EQUAL_INT(-1, h);
}

static void test_un_partido_sin_fecha_ni_rival(void)
{
    ResumenPartidoCorto p;
    int a;
    int m;
    int d;
    sqlite3_stmt *stmt = fila("SELECT 7, 'fecha muy larga sin formato', 1, 2, 3, 4, 0, 0, 0, NULL");
    resumen_leer_partido(stmt, &p, &a, &m, &d);
    TEST_ASSERT_EQUAL_INT(7, p.id);
    TEST_ASSERT_EQUAL_STRING("", p.rival);
    TEST_ASSERT_EQUAL_STRING("fecha muy larga", p.fecha);
    g_falla = "column_text";
    resumen_leer_partido(stmt, &p, &a, &m, &d);
    TEST_ASSERT_EQUAL_STRING("", p.fecha);
    sqlite3_finalize(stmt);
}

static void test_se_guardan_los_doce_anios_mas_nuevos(void)
{
    static ResumenGeneral r;
    ResumenPartidoCorto p = {.goles = 2, .asistencias = 1, .resultado = 1};
    memset(&r, 0, sizeof(r));
    resumen_sumar_anio(&r, 0, &p);
    TEST_ASSERT_EQUAL_INT(0, r.num_anios);
    for (int anio = 2001; anio <= 2012; anio++)
    {
        resumen_sumar_anio(&r, anio, &p);
    }
    TEST_ASSERT_EQUAL_INT(12, r.num_anios);
    TEST_ASSERT_EQUAL_INT(2001, r.anios[0].anio);
    resumen_sumar_anio(&r, 2013, &p);
    TEST_ASSERT_EQUAL_INT(12, r.num_anios);
    TEST_ASSERT_EQUAL_INT(2002, r.anios[0].anio);
    TEST_ASSERT_EQUAL_INT(2013, r.anios[11].anio);
    TEST_ASSERT_EQUAL_INT(2, r.anios[11].goles);
}

static void test_franja_o_fecha_fuera_de_rango_no_suma(void)
{
    static ResumenGeneral r;
    partido(1, "2025-01-05 10:00", 0, 0, ", dia", ", 7");
    partido(2, "sin fecha", 0, 0, ", dia", ", 6");
    partido(3, "2025-01-05 10:00", 0, 0, ", dia", ", 0");
    TEST_ASSERT_TRUE(resumen_general_calcular(&r));
    TEST_ASSERT_EQUAL_INT(3, r.totales.partidos);
    int franjas = 0;
    int dias = 0;
    for (int i = 0; i < RESUMEN_FRANJAS; i++)
    {
        franjas += r.franjas[i].partidos;
    }
    for (int i = 0; i < 7; i++)
    {
        dias += r.dias_semana[i].partidos;
    }
    TEST_ASSERT_EQUAL_INT(1, franjas);
    TEST_ASSERT_EQUAL_INT(2, dias);
}

static void test_ranking_y_clima_sin_nombre(void)
{
    static ResumenGeneral r;
    ResumenTop top;
    resumen_cargar_top("SELECT NULL, 1, 1, 1, 3 WHERE ?1 = ?1", &top, 0);
    TEST_ASSERT_EQUAL_INT(1, top.cantidad);
    TEST_ASSERT_EQUAL_STRING("Sin nombre", top.items[0].nombre);
    g_falla = "clima";
    memset(&r, 0, sizeof(r));
    strcpy_s(r.clima.clima_mejor, sizeof(r.clima.clima_mejor), "antes");
    resumen_cargar_clima_real(&r, 0);
    TEST_ASSERT_TRUE(r.clima.hay_clima_mejor);
    TEST_ASSERT_EQUAL_STRING("", r.clima.clima_mejor);
    TEST_ASSERT_EQUAL_INT(4, r.clima.clima_mejor_partidos);
    TEST_ASSERT_FALSE(resumen_general_calcular_anio(NULL, 0));
    r.totales.partidos = 9;
    TEST_ASSERT_FALSE(resumen_general_calcular_anio(&r, -1));
    TEST_ASSERT_EQUAL_INT(9, r.totales.partidos);
}

static void test_cuando_hay_un_torneo_para_mostrar(void)
{
    static ResumenGeneral r;
    const struct
    {
        const char *torneo;
        int hay;
    } casos[] = {{"", 0}, {"Ningun torneo", 0}, {"Sin datos", 0}, {"Copa", 1}};
    for (int i = 0; i < 4; i++)
    {
        strcpy_s(r.carrera.torneo, sizeof(r.carrera.torneo), casos[i].torneo);
        TEST_ASSERT_EQUAL_INT(casos[i].hay, resumen_hay_torneo(&r));
    }
}

/* ------------------------------------------------- resumen general escrito */

/* Con partidos pero sin ningun dato opcional. */
static void general_pelado(ResumenGeneral *r)
{
    memset(r, 0, sizeof(*r));
    r->totales.partidos = 1;
    r->rachas.racha_tipo = 'X';
    r->rachas.racha_longitud = 1;
    strcpy_s(r->jugador, sizeof(r->jugador), "Ana");
    strcpy_s(r->carrera.posicion, sizeof(r->carrera.posicion), "Sin datos");
    strcpy_s(r->clima.clima_frecuente, sizeof(r->clima.clima_frecuente), "Sin datos");
}

static ResumenPartidoCorto corto(int resultado, const char *rival)
{
    ResumenPartidoCorto p = {.id = 1, .goles = 1, .asistencias = 1, .resultado = resultado,
                             .rendimiento = 8
                            };
    strcpy_s(p.fecha, sizeof(p.fecha), "01/02/2025");
    strcpy_s(p.rival, sizeof(p.rival), rival);
    return p;
}

static void general_completo(ResumenGeneral *r)
{
    general_pelado(r);
    r->totales = (ResumenGeneralTotales) {.partidos = 2, .goles = 3, .asistencias = 2,
                                          .victorias = 1, .empates = 1, .con_resultado = 2
                                         };
    r->ataque.partidos_con_minutos = 1;
    r->records.max_goles = corto(1, "Sur");
    r->records.max_asistencias = corto(1, "");
    r->records.mejor_rendimiento = corto(1, "Sur");
    r->records.ultimo = corto(2, "Sur");
    r->forma.ultimos_n = 1;
    r->forma.ultimos[0] = corto(1, "Sur");
    r->promedios = (ResumenGeneralPromedios) {1, 7, 1, 6, 1, 5};
    r->num_anios = 1;
    r->anios[0] = (ResumenAnioItem) {2025, 2, 3, 2, 1};
    r->franjas[1].partidos = 2;
    r->camisetas.cantidad = 1;
    strcpy_s(r->camisetas.items[0].nombre, 128, "Roja");
    strcpy_s(r->clima.clima_frecuente, sizeof(r->clima.clima_frecuente), "Soleado");
    r->clima.clima_real_partidos = 1;
    strcpy_s(r->carrera.posicion, sizeof(r->carrera.posicion), "Arco");
    r->carrera.logros_total = 4;
    r->carrera.lesiones = 2;
}

static void test_un_resumen_sin_datos_opcionales_no_muestra_secciones_vacias(void)
{
    static ResumenGeneral r;
    general_pelado(&r);
    FILE *f = nuevo();
    const char *html = ESCRITO(resumen_general_escribir_html(f, &r));
    HAY(html, "R&eacute;cords");
    HAY(html, "Racha m&aacute;s larga marcando");
    NO_HAY(html, "Mejor racha de victorias");
    NO_HAY(html, "M&aacute;s goles en un partido");
    NO_HAY(html, "M&aacute;s asistencias");
    NO_HAY(html, "Mejor rendimiento");
    NO_HAY(html, "Victorias seguidas ahora");
    NO_HAY(html, "Cu&aacute;ndo jug&aacute;s</h2>");
    NO_HAY(html, "C&oacute;mo lleg&aacute;s</h2>");
    NO_HAY(html, "Mejor posici&oacute;n");
    NO_HAY(html, "<div class=\"logros\">");
    NO_HAY(html, "A&ntilde;o por a&ntilde;o</h2>");

    f = nuevo();
    const char *md = ESCRITO(resumen_general_escribir_markdown(f, &r));
    HAY(md, "| Racha más larga marcando | 0 partidos | |");
    NO_HAY(md, "Mejor racha de victorias");
    NO_HAY(md, "Más goles en un partido");
    NO_HAY(md, "Más asistencias");
    NO_HAY(md, "| Mejor rendimiento |");
    NO_HAY(md, "## Resultados");
    NO_HAY(md, "G+A cada 90'");
    NO_HAY(md, "## Forma reciente");
    NO_HAY(md, "## Año por año");
    NO_HAY(md, "## Cómo llegás");
    NO_HAY(md, "## Cuándo jugás");
    NO_HAY(md, "Mejor posición");

    /* Solo el dato de animo: aparece la seccion con esa unica fila. */
    r.promedios.con_animo = 1;
    f = nuevo();
    html = ESCRITO(resumen_general_escribir_html(f, &r));
    HAY(html, "&Aacute;nimo");
    NO_HAY(html, ">Cansancio<");
    f = nuevo();
    md = ESCRITO(resumen_general_escribir_markdown(f, &r));
    HAY(md, "| Ánimo |");
    NO_HAY(md, "| Rendimiento |");
    NO_HAY(md, "| Cansancio |");
    r.promedios.con_animo = 0;
    r.promedios.con_rendimiento = 1;
    f = nuevo();
    md = ESCRITO(resumen_general_escribir_markdown(f, &r));
    HAY(md, "| Rendimiento |");
    NO_HAY(md, "| Ánimo |");

    /* Solo rendimiento: sin fila de animo. */
    f = nuevo();
    html = ESCRITO(resumen_general_escribir_html(f, &r));
    NO_HAY(html, "&Aacute;nimo");

    /* Textos vacios cuentan como sin dato. */
    r.carrera.posicion[0] = '\0';
    r.clima.clima_frecuente[0] = '\0';
    f = nuevo();
    html = ESCRITO(resumen_general_escribir_html(f, &r));
    NO_HAY(html, "Mejor posici&oacute;n");
    f = nuevo();
    md = ESCRITO(resumen_general_escribir_markdown(f, &r));
    NO_HAY(md, "Mejor posición");
    NO_HAY(md, "## Clima");

    /* Solo la franja horaria alcanza para "cuando jugas". */
    r.franjas[0].partidos = 1;
    f = nuevo();
    md = ESCRITO(resumen_general_escribir_markdown(f, &r));
    HAY(md, "## Cuándo jugás");
    HAY(md, "| Franja | PJ | % V |");
    NO_HAY(md, "| Día | PJ | % V |");
}

static void test_un_resumen_completo_muestra_cada_dato(void)
{
    static ResumenGeneral r;
    general_completo(&r);
    FILE *f = nuevo();
    const char *html = ESCRITO(resumen_general_escribir_html(f, &r));
    HAY(html, "Mejor racha de victorias");
    HAY(html, "M&aacute;s goles en un partido</span><span class=\"v\">1 gol<small>01/02/2025 vs Sur");
    HAY(html, "1 asistencia<small>01/02/2025</small>");
    HAY(html, "Victorias seguidas ahora");
    HAY(html, "Cu&aacute;ndo jug&aacute;s</h2>");
    HAY(html, "<span class=\"anio\">2025</span>");
    HAY(html, "<div class=\"logros\">");
    f = nuevo();
    const char *md = ESCRITO(resumen_general_escribir_markdown(f, &r));
    HAY(md, "| Más goles en un partido | 1 gol");
    HAY(md, "| 01/02/2025 vs Sur |");
    HAY(md, "| Más asistencias | 1 asistencia");
    HAY(md, "G+A cada 90'");
    HAY(md, "| 2025 | 2 | 3 | 2 | 1 |");
    HAY(md, "| Mejor posición | Arco |");
    HAY(md, "| Lesiones | 2 |");
    HAY(md, "## Cuándo jugás");
}

static void test_escribir_sin_archivo_o_sin_datos_no_hace_nada(void)
{
    static ResumenGeneral r;
    general_pelado(&r);
    resumen_general_escribir_html(NULL, &r);
    resumen_general_escribir_markdown(NULL, &r);
    FILE *f = nuevo();
    resumen_general_escribir_html(f, NULL);
    resumen_general_escribir_markdown(f, NULL);
    md_anios(f, &r);
    md_conteos(f, "Dia", r.dias_semana, 7, MD_DIAS_SEMANA);
    TEST_ASSERT_EQUAL_STRING("", leido(f));
}

static void test_una_celda_de_markdown_no_rompe_la_tabla(void)
{
    TEST_ASSERT_EQUAL_STRING("", md_celda(NULL));
    TEST_ASSERT_EQUAL_STRING("a\\|b c d", md_celda("a|b\nc\rd"));
    static char largo[2000];
    memset(largo, 'x', sizeof(largo) - 1);
    size_t n = strlen(md_celda(largo));
    memset(largo, '|', sizeof(largo) - 1);
    const char *barras = md_celda(largo);
    TEST_ASSERT_TRUE(n > 0 && n < sizeof(largo) - 1);
    /* La barra escapada nunca queda cortada. */
    TEST_ASSERT_EQUAL_INT(0, strlen(barras) % 2);
    TEST_ASSERT_EQUAL_CHAR('|', barras[strlen(barras) - 1]);
}

static void generar_md(void)
{
    generar_resumen_formato(1);
}

static void test_un_resumen_que_no_se_pudo_guardar_se_avisa(void)
{
    partido(1, "2025-01-01 10:00", 1, 0, "", "");
    g_falla = "fclose";
    mono_guion(generar_md, "\n");
    TEST_ASSERT_TRUE(dijo("no se pudo escribir el archivo"));
    TEST_ASSERT_FALSE(dijo("generado correctamente"));
}

/* ----------------------------------------------------------- temporadas */

static void test_temporada_sin_nombre(void)
{
    entorno_sql("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin) "
                "VALUES(1, '2025', 2025, 'a', 'b')");
    partido(1, "2025-01-01 10:00", 1, 0, ", resultado", ", 1");
    g_falla = "column_text";
    mono_guion(mostrar_mejor_temporada_fallback, "");
    TEST_ASSERT_TRUE(dijo("Anio: Desconocido"));
    mono_guion(mostrar_mejor_temporada_victorias, "");
    TEST_ASSERT_TRUE(dijo("Temporada: Sin nombre"));
    TEST_ASSERT_TRUE(dijo("Porcentaje de victorias: 100.0%"));
    entorno_sql("INSERT INTO temporada_resumen(temporada_id, total_partidos, total_goles, "
                "promedio_goles_partido, total_lesiones, fecha_generacion) VALUES(1, 3, 4, 1.5, 0, 'x')");
    mono_guion(generar_resumen_mejor_temporada, "\n");
    TEST_ASSERT_TRUE(dijo("Temporada: Sin nombre"));
    TEST_ASSERT_TRUE(dijo("Equipo campeon: No determinado"));
}

/* ------------------------------------------------- resumen anual: piezas */

static void test_anio_de_una_fecha(void)
{
    TEST_ASSERT_EQUAL_INT(-1, resumen_anio_desde_fecha(NULL));
    TEST_ASSERT_EQUAL_INT(-1, resumen_anio_desde_fecha("202"));
    TEST_ASSERT_EQUAL_INT(2025, resumen_anio_desde_fecha("2025"));
    TEST_ASSERT_EQUAL_INT(2025, resumen_anio_desde_fecha("01/02/2025"));
    TEST_ASSERT_EQUAL_INT(-1, resumen_anio_desde_fecha("2o25-01-01"));
    TEST_ASSERT_EQUAL_INT(-1, resumen_anio_desde_fecha("20 5-01-01"));
    /* Con una sola barra no es el formato local. */
    TEST_ASSERT_EQUAL_INT(-1, resumen_anio_desde_fecha("01/02-2025"));
    TEST_ASSERT_EQUAL_INT(9, resumen_anio_digitos("0009", 0, 4));
    TEST_ASSERT_EQUAL_STRING("Sin mes", resumen_anio_mes_nombre(-1));
    TEST_ASSERT_EQUAL_STRING("Sin mes", resumen_anio_mes_nombre(12));
    TEST_ASSERT_EQUAL_STRING("Diciembre", resumen_anio_mes_nombre(11));
    TEST_ASSERT_EQUAL_STRING("-", resumen_anio_mes_corto(-1));
    TEST_ASSERT_EQUAL_STRING("-", resumen_anio_mes_corto(12));
    TEST_ASSERT_EQUAL_STRING("Ene", resumen_anio_mes_corto(0));
    TEST_ASSERT_FALSE(resumen_anio_es_activa(NULL));
}

static void test_contar_y_buscar_nombres(void)
{
    char nombre[32];
    TEST_ASSERT_EQUAL_INT(0, resumen_anio_contar(NULL));
    TEST_ASSERT_EQUAL_INT(4, resumen_anio_contar("SELECT 4"));
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(0, resumen_anio_contar("SELECT 4"));
    mock_base_fallar(0, 0);
    resumen_anio_nombre_por_id(NULL, 1, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Sin datos", nombre);
    resumen_anio_nombre_por_id("SELECT 'x' WHERE ?1 IS NOT NULL", -1, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Sin datos", nombre);
    resumen_anio_nombre_por_id("SELECT 'x' WHERE ?1 = 0", 0, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("x", nombre);
    mock_base_fallar(1, 0);
    resumen_anio_nombre_por_id("SELECT 'x' WHERE ?1 = 0", 0, nombre, sizeof(nombre));
    mock_base_fallar(0, 0);
    TEST_ASSERT_EQUAL_STRING("Sin datos", nombre);
    resumen_anio_nombre_por_id("SELECT '' WHERE ?1 = 0", 0, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Sin datos", nombre);
    resumen_anio_nombre_por_id("SELECT NULL WHERE ?1 = 0", 0, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Sin datos", nombre);
    resumen_anio_nombre_por_id("SELECT ' a \t ' WHERE ?1 = 0", 0, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING(" a", nombre);
    resumen_anio_nombre_por_id("SELECT '  ' WHERE ?1 = 0", 0, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("", nombre);
}

static void test_copiar_una_columna(void)
{
    char destino[8] = "antes";
    sqlite3_stmt *stmt = fila("SELECT ' a \t ', NULL, '   '");
    resumen_anio_copiar_texto(NULL, sizeof(destino), stmt, 0);
    resumen_anio_copiar_texto(destino, 0, stmt, 0);
    TEST_ASSERT_EQUAL_STRING("antes", destino);
    resumen_anio_copiar_texto(destino, sizeof(destino), stmt, 0);
    TEST_ASSERT_EQUAL_STRING(" a", destino);
    resumen_anio_copiar_texto(destino, sizeof(destino), stmt, 2);
    TEST_ASSERT_EQUAL_STRING("", destino);
    strcpy_s(destino, sizeof(destino), "antes");
    resumen_anio_copiar_texto(destino, sizeof(destino), stmt, 1);
    TEST_ASSERT_EQUAL_STRING("", destino);
    sqlite3_finalize(stmt);
}

static void test_sumar_a_una_descripcion_sin_desbordar(void)
{
    char buf[8] = "";
    int usados = 0;
    int negativo = -1;
    int lleno = 8;
    resumen_anio_append(NULL, sizeof(buf), &usados, "a");
    resumen_anio_append(buf, 0, &usados, "a");
    resumen_anio_append(buf, sizeof(buf), NULL, "a");
    resumen_anio_append(buf, sizeof(buf), &usados, NULL);
    resumen_anio_append(buf, sizeof(buf), &usados, "");
    resumen_anio_append(buf, sizeof(buf), &negativo, "a");
    resumen_anio_append(buf, sizeof(buf), &lleno, "a");
    TEST_ASSERT_EQUAL_STRING("", buf);
    TEST_ASSERT_EQUAL_INT(0, usados);
    resumen_anio_append(buf, sizeof(buf), &usados, "ab");
    resumen_anio_append(buf, sizeof(buf), &usados, "c");
    TEST_ASSERT_EQUAL_STRING("ab | c", buf);
    TEST_ASSERT_EQUAL_INT(6, usados);
    /* El separador no entra: no se cuenta. */
    resumen_anio_append(buf, sizeof(buf), &usados, "d");
    TEST_ASSERT_EQUAL_INT(6, usados);
    usados = 0;
    resumen_anio_append(buf, sizeof(buf), &usados, "12345678");
    TEST_ASSERT_EQUAL_INT(0, usados);
    resumen_anio_append(buf, sizeof(buf), &usados, "1234567");
    TEST_ASSERT_EQUAL_INT(7, usados);
}

static void test_nombres_de_cada_codigo(void)
{
    const char *const tarjeta[] = {"No", "No", "Amarilla", "Roja", "No"};
    const char *const cancha[] = {"No definido", "Excelente", "Buena", "Regular", "Mala", "Pesima",
                                  "No definido"
                                 };
    const char *const dolor[] = {"Ninguna", "Leve", "Moderada", "Fuerte", "Ninguna"};
    const char *const arbitro[] = {"", "Muy malo", "Regular", "Normal", "Bueno", "Excelente", ""};
    for (int i = 0; i < 7; i++)
    {
        TEST_ASSERT_EQUAL_STRING(cancha[i], resumen_anio_estado_cancha_texto(i));
        TEST_ASSERT_EQUAL_STRING(arbitro[i], resumen_anio_arbitraje_texto(i));
        if (i < 5)
        {
            TEST_ASSERT_EQUAL_STRING(tarjeta[i], resumen_anio_tarjeta_texto(i));
            TEST_ASSERT_EQUAL_STRING(dolor[i], resumen_anio_dolor_texto(i));
        }
    }
}

static void test_descripciones_del_mejor_partido(void)
{
    static ResumenAnioPartido p;
    char buf[256];
    memset(&p, 0, sizeof(p));
    p.rendimiento_general = 7;
    p.fisico.rating_fisico = 3;
    resumen_anio_texto_rendimiento(&p, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("7/10 (tecnico 0, fisico 3, mental 0)", buf);
    p.fisico.rating_fisico = 0;
    p.fisico.rating_mental = 2;
    resumen_anio_texto_rendimiento(&p, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("7/10 (tecnico 0, fisico 0, mental 2)", buf);

    p.goles_equipo = -1;
    p.goles_rival = 0;
    resumen_anio_texto_marcador(&p, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("", buf);
    p.goles_equipo = 0;
    p.goles_rival = -1;
    resumen_anio_texto_marcador(&p, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("", buf);
    p.goles_equipo = 2;
    p.goles_rival = 1;
    p.diferencia_gol = 1;
    resumen_anio_texto_marcador(&p, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("2 - 1 (VICTORIA) | Diferencia: +1", buf);
    p.goles_rival = 2;
    resumen_anio_texto_marcador(&p, buf, sizeof(buf));
    HAY(buf, "2 - 2 (EMPATE)");
    p.goles_rival = 3;
    resumen_anio_texto_marcador(&p, buf, sizeof(buf));
    HAY(buf, "2 - 3 (DERROTA)");

    const int codigos[] = {0, 13};
    for (int i = 0; i < 2; i++)
    {
        p.meteo.codigo = codigos[i];
        resumen_anio_texto_clima(&p, buf, sizeof(buf));
        TEST_ASSERT_EQUAL_STRING("", buf);
    }
    p.meteo.codigo = 1;
    resumen_anio_texto_clima(&p, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING(clima_to_text(1), buf);
    p.meteo.codigo = 12;
    resumen_anio_texto_clima(&p, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING(clima_to_text(12), buf);

    resumen_anio_texto_arbitraje(&p, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("", buf);
    p.arbitraje_score = 4;
    resumen_anio_texto_arbitraje(&p, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Bueno (4/5)", buf);
    strcpy_s(p.textos.arbitraje, sizeof(p.textos.arbitraje), "Parcial");
    resumen_anio_texto_arbitraje(&p, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Parcial (4/5)", buf);
    p.arbitraje_score = 0;
    resumen_anio_texto_arbitraje(&p, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Parcial", buf);
}

static void test_cargar_el_mejor_partido(void)
{
    static ResumenAnioPartido p;
    resumen_anio_cargar_partido(1, NULL);
    partido(1, "2025-01-01 10:00", 1, 0, ", goles_equipo, goles_rival", ", 3, -1");
    resumen_anio_cargar_partido(1, &p);
    TEST_ASSERT_EQUAL_INT(3, p.goles_equipo);
    TEST_ASSERT_EQUAL_INT(0, p.diferencia_gol);
    entorno_sql("UPDATE partido SET goles_rival = 1");
    resumen_anio_cargar_partido(1, &p);
    TEST_ASSERT_EQUAL_INT(2, p.diferencia_gol);
}

static void test_contar_resultados_y_grupos(void)
{
    ResumenAnioMes mes = {0};
    resumen_anio_contar_resultado(3, &mes);
    resumen_anio_contar_resultado(4, &mes);
    resumen_anio_contar_resultado(0, &mes);
    TEST_ASSERT_EQUAL_INT(1, mes.derrotas);
    TEST_ASSERT_EQUAL_INT(0, mes.victorias + mes.empates);
    static ResumenAnioGrupoConteo g;
    memset(&g, 0, sizeof(g));
    resumen_anio_acumular_grupo(&g, 0);
    resumen_anio_acumular_grupo(&g, -1);
    TEST_ASSERT_EQUAL_INT(0, g.total);
    for (int id = 1; id <= 65; id++)
    {
        resumen_anio_acumular_grupo(&g, id);
    }
    TEST_ASSERT_EQUAL_INT(64, g.total);
    TEST_ASSERT_EQUAL_INT(-1, resumen_anio_indice_grupo(g.ids, g.cuentas, &g.total, 65));
    TEST_ASSERT_EQUAL_INT(63, resumen_anio_indice_grupo(g.ids, g.cuentas, &g.total, 64));
}

static void test_una_fila_sin_marcador_completo_ni_fecha(void)
{
    static ResumenAnio r;
    static ResumenAnioRecorrido rec;
    memset(&r, 0, sizeof(r));
    memset(&rec, 0, sizeof(rec));
    sqlite3_stmt *stmt = fila("SELECT 'sin fecha', 1, 1, 1, 5, 0, 0, 3, -1");
    resumen_anio_procesar_fila(&r, stmt, &rec);
    sqlite3_finalize(stmt);
    TEST_ASSERT_EQUAL_INT(0, r.partidos_con_marcador);
    for (int i = 0; i < 12; i++)
    {
        TEST_ASSERT_EQUAL_INT(0, r.meses[i].partidos);
    }
}

static void test_el_mejor_mes(void)
{
    static ResumenAnio r;
    memset(&r, 0, sizeof(r));
    r.meses[1] = (ResumenAnioMes) {.partidos = 2, .con_rendimiento = 2, .rendimiento_prom = 7};
    r.meses[2] = (ResumenAnioMes) {.partidos = 2, .con_rendimiento = 2, .rendimiento_prom = 7};
    TEST_ASSERT_EQUAL_INT(1, resumen_anio_elegir_mejor_mes(&r));
    r.meses[2].partidos = 3;
    TEST_ASSERT_EQUAL_INT(2, resumen_anio_elegir_mejor_mes(&r));
}

static void test_calcular_un_anio(void)
{
    static ResumenAnio r;
    memset(&r, 0, sizeof(r));
    r.anio = 1;
    resumen_anio_cargar_anterior(&r);
    TEST_ASSERT_FALSE(r.hay_anterior);
    TEST_ASSERT_FALSE(resumen_anio_calcular(NULL, 2025));
    TEST_ASSERT_FALSE(resumen_anio_calcular(&r, 0));
    /* Un partido con id 0 no puede ser el destacado. */
    partido(0, "2025-01-01 10:00", 1, 0, "", "");
    TEST_ASSERT_TRUE(resumen_anio_calcular(&r, 2025));
    TEST_ASSERT_EQUAL_INT(1, r.g.totales.partidos);
    TEST_ASSERT_EQUAL_INT(0, r.mejor_id);
}

static void test_comparar_con_el_anio_anterior(void)
{
    static ResumenAnio r;
    ResumenAnioComparacion c[RESUMEN_ANIO_COMPARACIONES];
    memset(&r, 0, sizeof(r));
    r.g.totales.con_resultado = 1;
    r.g.promedios.con_rendimiento = 1;
    TEST_ASSERT_EQUAL_INT(6, resumen_anio_comparaciones(&r, c));
    TEST_ASSERT_FALSE(c[4].valido);
    TEST_ASSERT_FALSE(c[5].valido);
    r.anterior.con_resultado = 1;
    r.anterior.con_rendimiento = 1;
    resumen_anio_comparaciones(&r, c);
    TEST_ASSERT_TRUE(c[4].valido);
    TEST_ASSERT_TRUE(c[5].valido);
    r.g.totales.con_resultado = 0;
    r.g.promedios.con_rendimiento = 0;
    resumen_anio_comparaciones(&r, c);
    TEST_ASSERT_FALSE(c[4].valido);
    TEST_ASSERT_FALSE(c[5].valido);

    ResumenAnioComparacion d = {"x", -1.0, -2.0, 0, 0, 1};
    TEST_ASSERT_EQUAL_INT(1, resumen_anio_signo_delta(&d));
    d.actual = -2.0;
    d.previo = -1.0;
    TEST_ASSERT_EQUAL_INT(-1, resumen_anio_signo_delta(&d));
    d.previo = -2.4;
    TEST_ASSERT_EQUAL_INT(0, resumen_anio_signo_delta(&d));
}

static void test_barra_de_texto(void)
{
    FILE *f = nuevo();
    resumen_txt_barra(f, 5, 0, 4);
    fputc('|', f);
    resumen_txt_barra(f, 9, 3, 4);
    fputc('|', f);
    resumen_txt_barra(f, 1, 2, 4);
    TEST_ASSERT_EQUAL_STRING("....|####|##..", leido(f));
}

/* ------------------------------------------------- resumen anual escrito */

/* Un anio con un solo partido sin ningun dato opcional. */
static void anual_pelado(ResumenAnio *r)
{
    memset(r, 0, sizeof(*r));
    general_pelado(&r->g);
    r->anio = 2025;
    r->mejor_mes = -1;
    r->mes_goleador = -1;
    r->mejor_id = 1;
    r->mejor.goles_equipo = -1;
    r->mejor.goles_rival = -1;
    r->meses[0].partidos = 1;
}

static void test_txt_sin_datos_opcionales(void)
{
    static ResumenAnio r;
    anual_pelado(&r);
    FILE *f = nuevo();
    const char *t = ESCRITO(resumen_anio_escribir_txt(f, &r));
    HAY(t, "sin cargar");
    HAY(t, "RÉCORDS DEL AÑO");
    NO_HAY(t, "Mejor racha de victorias");
    NO_HAY(t, "Más goles en un partido");
    NO_HAY(t, "Más asistencias");
    NO_HAY(t, "Mejor rendimiento");
    NO_HAY(t, "FORMA Y TENDENCIA");
    NO_HAY(t, "CÓMO LLEGÁS");
    NO_HAY(t, "DÓNDE Y CON QUÉ");
    NO_HAY(t, "CUÁNDO JUGÁS");
    NO_HAY(t, "COMPARACIÓN");
    NO_HAY(t, "Mejor mes");

    f = nuevo();
    resumen_anio_escribir_txt(NULL, &r);
    resumen_anio_escribir_txt(f, NULL);
    r.g.totales.partidos = 0;
    resumen_anio_txt_ataque(f, &r.g);
    resumen_anio_txt_records(f, &r.g);
    resumen_anio_txt_meses(f, &r);
    resumen_anio_txt_promedio(f, "x", 0, 5.0);
    resumen_anio_txt_detalle(f, "x", NULL);
    resumen_anio_txt_detalle(f, "x", "");
    TEST_ASSERT_EQUAL_STRING("", leido(f));
}

static void test_txt_partes_sueltas(void)
{
    static ResumenAnio r;
    anual_pelado(&r);
    /* 1 de 80 y 79 de 80 redondean hacia arriba: la barra no puede pasarse de 40. */
    r.g.totales.victorias = 1;
    r.g.totales.empates = 79;
    r.g.totales.con_resultado = 80;
    FILE *f = nuevo();
    const char *t = ESCRITO(resumen_anio_txt_resultados(f, &r.g));
    HAY(t, "[VEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEE]");

    /* Tendencia sin forma reciente. */
    r.tendencia_n = 2;
    r.tendencia[0] = 4;
    r.tendencia[1] = 9;
    f = nuevo();
    t = ESCRITO(resumen_anio_txt_forma(f, &r));
    HAY(t, "Rendimiento de los 2 partidos");
    NO_HAY(t, "viejo -> nuevo");

    /* Forma sin tendencia. */
    r.tendencia_n = 1;
    r.g.forma.ultimos_n = 1;
    r.g.forma.ultimos[0] = corto(1, "");
    f = nuevo();
    t = ESCRITO(resumen_anio_txt_forma(f, &r));
    HAY(t, "viejo -> nuevo");
    NO_HAY(t, "Rendimiento de los");

    /* Solo la franja alcanza para "cuando jugas". */
    r.g.franjas[0].partidos = 1;
    f = nuevo();
    t = ESCRITO(resumen_anio_txt_cuando(f, &r.g));
    HAY(t, "Franja horaria");
    NO_HAY(t, "Día de la semana");
}

static void test_txt_completo(void)
{
    static ResumenAnio r;
    static ResumenGeneral g;
    general_completo(&g);
    anual_pelado(&r);
    r.g = g;
    r.hay_anterior = 1;
    r.anterior.anio = 2024;
    r.meses[0].con_rendimiento = 1;
    r.meses[0].rendimiento_prom = 8;
    FILE *f = nuevo();
    const char *t = ESCRITO(resumen_anio_escribir_txt(f, &r));
    HAY(t, "1 gol (01/02/2025 vs Sur)");
    HAY(t, "1 asist. (01/02/2025)");
    HAY(t, "8/10 (01/02/2025 vs Sur)");
    HAY(t, "COMPARACIÓN CON 2024");
    /* Sin resultados del anio anterior la efectividad no se compara. */
    NO_HAY(t, "  Efectividad                       ");
}

static void test_html_del_anio(void)
{
    static ResumenAnio r;
    anual_pelado(&r);
    resumen_anio_escribir_html(NULL, &r);
    FILE *f = nuevo();
    resumen_anio_escribir_html(f, NULL);
    resumen_anio_html_detalle(f, "x", NULL);
    resumen_anio_html_detalle(f, "x", "");
    TEST_ASSERT_EQUAL_STRING("", leido(f));

    f = nuevo();
    const char *h = ESCRITO(resumen_anio_html_mejor(f, &r));
    NO_HAY(h, "Marcador</");
    HAY(h, "No hay rendimientos cargados");
    r.mejor.goles_equipo = 3;
    f = nuevo();
    h = ESCRITO(resumen_anio_html_mejor(f, &r));
    NO_HAY(h, "3--1");
    r.mejor.goles_rival = 1;
    r.g.promedios.con_rendimiento = 1;
    f = nuevo();
    h = ESCRITO(resumen_anio_html_mejor(f, &r));
    HAY(h, "3-1");
    HAY(h, "El de mejor rendimiento");

    r.tendencia_n = RESUMEN_ANIO_TENDENCIA_MAX;
    f = nuevo();
    h = ESCRITO(resumen_anio_html_tendencia(f, &r));
    HAY(h, "los &uacute;ltimos 60 partidos");
    r.tendencia_n = 2;
    f = nuevo();
    h = ESCRITO(resumen_anio_html_tendencia(f, &r));
    HAY(h, "de los 2 partidos");

    f = nuevo();
    h = ESCRITO(resumen_anio_html_meses_lista(f, &r));
    HAY(h, "1 PJ &middot; 0 G &middot; 0 A</span></li>");
    r.meses[0].con_rendimiento = 1;
    f = nuevo();
    h = ESCRITO(resumen_anio_html_meses_lista(f, &r));
    HAY(h, "&middot; R ");
}

/* ---------------------------------------------------------------------- PDF */

static ResumenAnioPdfCtx pdf_nuevo(void)
{
    ResumenAnioPdfCtx ctx = {0};
    struct pdf_info info = {0};
    ctx.pdf = pdf_create(PDF_A4_WIDTH, PDF_A4_HEIGHT, &info);
    ctx.margin = RESUMEN_PDF_MARGEN;
    ctx.ancho = PDF_A4_WIDTH - 2 * RESUMEN_PDF_MARGEN;
    TEST_ASSERT_TRUE(resumen_pdf_nueva_pagina(&ctx));
    g_pdf[0] = '\0';
    g_rects = 0;
    return ctx;
}

static void test_pdf_texto_que_no_se_puede_escribir(void)
{
    ResumenAnioPdfCtx ctx = pdf_nuevo();
    struct pdf_object *pagina = ctx.page;
    ctx.page = NULL;
    resumen_pdf_texto(&ctx, 1, 1, "sin pagina", 9, "Helvetica", PDF_C_TINTA);
    resumen_pdf_detalle(&ctx, "e", "v");
    ctx.page = pagina;
    resumen_pdf_texto(&ctx, 1, 1, NULL, 9, "Helvetica", PDF_C_TINTA);
    resumen_pdf_texto(&ctx, 1, 1, "", 9, "Helvetica", PDF_C_TINTA);
    resumen_pdf_detalle(&ctx, "e", NULL);
    resumen_pdf_detalle(&ctx, "e", "");
    TEST_ASSERT_EQUAL_STRING("", g_pdf);

    g_fallos_texto = 1;
    resumen_pdf_texto(&ctx, 1, 1, "Ána", 9, "Helvetica", PDF_C_TINTA);
    TEST_ASSERT_EQUAL_INT(0, ctx.warned);
    TEST_ASSERT_TRUE(g_pdf[0] != '\0');

    g_falla = "sin_error";
    g_fallos_texto = 2;
    resumen_pdf_texto(&ctx, 1, 1, "x", 9, "Helvetica", PDF_C_TINTA);
    TEST_ASSERT_EQUAL_INT(1, ctx.warned);
    pdf_destroy(ctx.pdf);
}

static ResumenAnioPdfCtx g_ctx;

static void texto_perdido(void)
{
    g_fallos_texto = 4;
    resumen_pdf_texto(&g_ctx, 1, 1, "uno", 9, "Helvetica", PDF_C_TINTA);
    resumen_pdf_texto(&g_ctx, 1, 1, "dos", 9, "Helvetica", PDF_C_TINTA);
}

static void texto_con_motivo(void)
{
    g_falla = "con_error";
    g_fallos_texto = 2;
    resumen_pdf_texto(&g_ctx, 1, 1, "uno", 9, "Helvetica", PDF_C_TINTA);
}

static void detalle_perdido(void)
{
    g_falla = "wrap";
    resumen_pdf_detalle(&g_ctx, "Comentario", "Ána");
    resumen_pdf_detalle(&g_ctx, "Tags", "x");
}

static void test_pdf_avisa_una_sola_vez(void)
{
    g_ctx = pdf_nuevo();
    mono_guion(texto_perdido, "");
    TEST_ASSERT_TRUE(dijo("no se pudo escribir texto"));
    const char *aviso = strstr(mono_salida(), "Advertencia PDF");
    TEST_ASSERT_NULL(strstr(aviso + 1, "Advertencia PDF"));
    g_ctx.warned = 0;
    mono_guion(texto_con_motivo, "");
    TEST_ASSERT_TRUE(dijo(": roto"));
    g_ctx.warned = 0;
    g_fallos_texto = 0;
    float antes = g_ctx.y;
    mono_guion(detalle_perdido, "");
    TEST_ASSERT_TRUE(dijo("no se pudo escribir el detalle 'Comentario'"));
    TEST_ASSERT_FALSE(dijo("detalle 'Tags'"));
    /* Cada fila ocupa lo minimo aunque no se haya podido medir. */
    TEST_ASSERT_FLOAT_WITHIN(0.01f, antes - 34.0f, g_ctx.y);
    pdf_destroy(g_ctx.pdf);
}

static void test_pdf_medir_y_recortar(void)
{
    ResumenAnioPdfCtx ctx = pdf_nuevo();
    char out[64];
    g_falla = "ancho";
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 15.0f, resumen_pdf_ancho_texto(&ctx, "abc", 10, "Helvetica"));
    g_falla = NULL;
    resumen_pdf_recortar(&ctx, "ñandú", 10, "Helvetica", 1000, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("ñandú", out);
    /* Ni los puntos entran: queda vacio, sin media letra. */
    resumen_pdf_recortar(&ctx, "ñññ", 10, "Helvetica", 0.5f, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("", out);
    resumen_pdf_recortar(&ctx, "ññññññññ", 10, "Helvetica", 30, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("...", out + strlen(out) - 3);
    TEST_ASSERT_EQUAL_INT(1, strlen(out) % 2);
    /* Sin lugar para los puntos en el buffer. */
    char chico[4];
    resumen_pdf_recortar(&ctx, "abcdef", 10, "Helvetica", 1, chico, sizeof(chico));
    TEST_ASSERT_EQUAL_STRING("a", chico);
    pdf_destroy(ctx.pdf);
}

static void test_pdf_barras_y_colores(void)
{
    ResumenAnioPdfCtx ctx = pdf_nuevo();
    resumen_pdf_rect(&ctx, 0, 0, 0, 5, PDF_C_TINTA);
    resumen_pdf_rect(&ctx, 0, 0, 5, 0, PDF_C_TINTA);
    TEST_ASSERT_EQUAL_INT(0, g_rects);
    /* Fuera de 0..1 se recorta: sin parte llena queda solo el fondo. */
    resumen_pdf_medidor(&ctx, 0, 0, 100, 5, -0.5, PDF_C_TINTA);
    TEST_ASSERT_EQUAL_INT(1, g_rects);
    resumen_pdf_medidor(&ctx, 0, 0, 100, 5, 1.5, PDF_C_TINTA);
    TEST_ASSERT_EQUAL_INT(3, g_rects);
    TEST_ASSERT_EQUAL_UINT32(PDF_C_VERDE_LINEA, resumen_pdf_color_chip(0));
    TEST_ASSERT_EQUAL_UINT32(PDF_C_VERDE_LINEA, resumen_pdf_color_chip(4));
    TEST_ASSERT_NOT_EQUAL(resumen_pdf_color_chip(1), resumen_pdf_color_chip(3));
    pdf_destroy(ctx.pdf);
}

static void test_pdf_secciones_sin_datos_opcionales(void)
{
    static ResumenAnio r;
    anual_pelado(&r);
    ResumenAnioPdfCtx ctx = pdf_nuevo();
    resumen_pdf_records(&ctx, &r.g);
    HAY(g_pdf, "Racha más larga marcando");
    NO_HAY(g_pdf, "Mejor racha de victorias");
    NO_HAY(g_pdf, "Más goles");
    NO_HAY(g_pdf, "Más asistencias");
    NO_HAY(g_pdf, "Mejor rendimiento");
    g_pdf[0] = '\0';
    resumen_pdf_como_llegas(&ctx, &r.g);
    resumen_pdf_cuando(&ctx, &r.g);
    TEST_ASSERT_EQUAL_STRING("", g_pdf);
    r.g.promedios.con_animo = 1;
    resumen_pdf_como_llegas(&ctx, &r.g);
    HAY(g_pdf, "Ánimo");
    NO_HAY(g_pdf, "Cansancio");
    NO_HAY(g_pdf, "\nRendimiento\n");
    g_pdf[0] = '\0';
    r.g.promedios.con_animo = 0;
    r.g.promedios.con_rendimiento = 1;
    resumen_pdf_como_llegas(&ctx, &r.g);
    HAY(g_pdf, "Rendimiento");
    NO_HAY(g_pdf, "Ánimo");
    g_pdf[0] = '\0';
    resumen_pdf_meses(&ctx, &r);
    HAY(g_pdf, "Enero\n1\n0\n0\n0-0-0\n-\n");

    /* Mas franjas que dias: el alto lo marcan las franjas. */
    r.g.franjas[0].partidos = 1;
    r.g.franjas[1].partidos = 1;
    r.g.dias_semana[0].partidos = 2;
    g_pdf[0] = '\0';
    const float antes = 700;
    ctx.y = antes;
    resumen_pdf_cuando(&ctx, &r.g);
    HAY(g_pdf, "FRANJA HORARIA");
    TEST_ASSERT_TRUE(ctx.y < antes);

    g_pdf[0] = '\0';
    r.mejor.goles_equipo = 3;
    resumen_pdf_mejor(&ctx, &r);
    NO_HAY(g_pdf, "Marcador\n3--1");
    r.mejor.goles_rival = 1;
    g_pdf[0] = '\0';
    resumen_pdf_mejor(&ctx, &r);
    HAY(g_pdf, "3-1");
    pdf_destroy(ctx.pdf);
}

static void test_pdf_del_anio_completo(void)
{
    static ResumenAnio r;
    static ResumenGeneral g;
    char ruta[1100];
    snprintf(ruta, sizeof(ruta), "%s\\anio.pdf", mock_sandbox());
    remove(ruta);
    general_completo(&g);
    g.forma.ultimos_n = 2;
    g.forma.ultimos[1] = corto(0, "");
    anual_pelado(&r);
    r.g = g;
    TEST_ASSERT_TRUE(resumen_anio_escribir_pdf(&r, ruta));
    HAY(g_pdf, "Más goles");
    HAY(g_pdf, "1 gol · 01/02/2025 vs Sur");
    HAY(g_pdf, "1 asist. · 01/02/2025");
    HAY(g_pdf, "ÚLTIMOS");
    TEST_ASSERT_TRUE(GetFileAttributesA(ruta) != INVALID_FILE_ATTRIBUTES);
}

static const char *g_ruta_pdf;
static const ResumenAnio *g_anio;
static int g_res;

static void escribir_pdf(void)
{
    g_res = resumen_anio_escribir_pdf(g_anio, g_ruta_pdf);
}

static void test_pdf_que_no_se_puede_crear(void)
{
    static ResumenAnio r;
    char ruta[1100];
    snprintf(ruta, sizeof(ruta), "%s\\nohay.pdf", mock_sandbox());
    remove(ruta);
    anual_pelado(&r);
    TEST_ASSERT_FALSE(resumen_anio_escribir_pdf(NULL, ruta));
    TEST_ASSERT_FALSE(resumen_anio_escribir_pdf(&r, NULL));
    g_anio = &r;
    g_ruta_pdf = ruta;
    const char *const casos[][2] = {{"pdf_create", "Error al crear el documento PDF"},
        {"pdf_pagina", "Error al crear la pagina del PDF"}
    };
    for (int i = 0; i < 2; i++)
    {
        g_falla = casos[i][0];
        g_res = 1;
        mono_guion(escribir_pdf, "");
        TEST_ASSERT_FALSE(g_res);
        TEST_ASSERT_TRUE(dijo(casos[i][1]));
        TEST_ASSERT_TRUE(GetFileAttributesA(ruta) == INVALID_FILE_ATTRIBUTES);
    }
    g_falla = "sin_error";
    g_ruta_pdf = "no\\hay\\carpeta.pdf";
    g_res = 1;
    mono_guion(escribir_pdf, "");
    TEST_ASSERT_FALSE(g_res);
    TEST_ASSERT_TRUE(dijo("error desconocido"));
}

static void generar_txt_y_html(void)
{
    static ResumenAnio r;
    anual_pelado(&r);
    g_res = resumen_anio_generar_txt(&r) * 10 + resumen_anio_generar_html(&r);
}

static void test_un_resumen_del_anio_que_no_se_guardo_se_avisa(void)
{
    g_falla = "fclose";
    g_res = 11;
    mono_guion(generar_txt_y_html, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(dijo("resumen_anio_2025.txt"));
    TEST_ASSERT_TRUE(dijo("resumen_anio_2025.html"));
    TEST_ASSERT_FALSE(dijo("generado:"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_resumen_compartible"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_el_nombre_del_jugador);
    RUN_TEST(test_favoritos_sin_nombre);
    RUN_TEST(test_que_fechas_se_entienden);
    RUN_TEST(test_un_partido_sin_fecha_ni_rival);
    RUN_TEST(test_se_guardan_los_doce_anios_mas_nuevos);
    RUN_TEST(test_franja_o_fecha_fuera_de_rango_no_suma);
    RUN_TEST(test_ranking_y_clima_sin_nombre);
    RUN_TEST(test_cuando_hay_un_torneo_para_mostrar);
    RUN_TEST(test_un_resumen_sin_datos_opcionales_no_muestra_secciones_vacias);
    RUN_TEST(test_un_resumen_completo_muestra_cada_dato);
    RUN_TEST(test_escribir_sin_archivo_o_sin_datos_no_hace_nada);
    RUN_TEST(test_una_celda_de_markdown_no_rompe_la_tabla);
    RUN_TEST(test_un_resumen_que_no_se_pudo_guardar_se_avisa);
    RUN_TEST(test_temporada_sin_nombre);
    RUN_TEST(test_anio_de_una_fecha);
    RUN_TEST(test_contar_y_buscar_nombres);
    RUN_TEST(test_copiar_una_columna);
    RUN_TEST(test_sumar_a_una_descripcion_sin_desbordar);
    RUN_TEST(test_nombres_de_cada_codigo);
    RUN_TEST(test_descripciones_del_mejor_partido);
    RUN_TEST(test_cargar_el_mejor_partido);
    RUN_TEST(test_contar_resultados_y_grupos);
    RUN_TEST(test_una_fila_sin_marcador_completo_ni_fecha);
    RUN_TEST(test_el_mejor_mes);
    RUN_TEST(test_calcular_un_anio);
    RUN_TEST(test_comparar_con_el_anio_anterior);
    RUN_TEST(test_barra_de_texto);
    RUN_TEST(test_txt_sin_datos_opcionales);
    RUN_TEST(test_txt_partes_sueltas);
    RUN_TEST(test_txt_completo);
    RUN_TEST(test_html_del_anio);
    RUN_TEST(test_pdf_texto_que_no_se_puede_escribir);
    RUN_TEST(test_pdf_avisa_una_sola_vez);
    RUN_TEST(test_pdf_medir_y_recortar);
    RUN_TEST(test_pdf_barras_y_colores);
    RUN_TEST(test_pdf_secciones_sin_datos_opcionales);
    RUN_TEST(test_pdf_del_anio_completo);
    RUN_TEST(test_pdf_que_no_se_puede_crear);
    RUN_TEST(test_un_resumen_del_anio_que_no_se_guardo_se_avisa);
    entorno_cerrar();
    return UNITY_END();
}
