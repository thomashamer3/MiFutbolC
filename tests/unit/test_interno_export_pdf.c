/* export_pdf.c por dentro: datos invalidos, cortes de linea y fallos de la biblioteca de PDF. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "export.h"
#include "pdfgen.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct pdf_doc *falso_pdf_create(float ancho, float alto, const struct pdf_info *info)
{
    return FALLA(pdf_create) ? NULL : pdf_create(ancho, alto, info);
}

static const char *falso_pdf_get_err(const struct pdf_doc *pdf, int *errval)
{
    return FALLA(pdf_get_err) ? NULL : pdf_get_err(pdf, errval);
}

static const char *falso_get_export_dir(void)
{
    return FALLA(get_export_dir) ? NULL : get_export_dir();
}

static errno_t falso_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    if (FALLA(fopen_s))
    {
        *f = NULL;
        return 0;
    }
    return fopen_s(f, ruta, modo);
}

#define pdf_create falso_pdf_create
#define pdf_get_err falso_pdf_get_err
#define get_export_dir falso_get_export_dir
#define fopen_s falso_fopen_s
#include "../../export_pdf.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef pdf_create
#undef pdf_get_err
#undef get_export_dir
#undef fopen_s

static PdfCtx g_ctx;
static char *g_pdf;
static int g_res;

/* Documento con una sola pagina, listo para escribir. */
static void contexto(void)
{
    memset(&g_ctx, 0, sizeof(g_ctx));
    g_ctx.margin = PDF_MARGIN;
    g_ctx.pdf = pdf_create(PDF_A4_WIDTH, PDF_A4_HEIGHT, NULL);
    g_ctx.font_regular = "Helvetica";
    g_ctx.font_bold = "Helvetica-Bold";
    g_ctx.font_italic = "Helvetica-Oblique";
    new_page(&g_ctx);
}

/* Guarda el documento y devuelve sus bytes como texto (los ceros pasan a espacios). */
static const char *guardar(void)
{
    char ruta[1100];
    size_t largo = 0;
    snprintf(ruta, sizeof(ruta), "%s\\salida.pdf", mock_sandbox());
    free(g_pdf);
    TEST_ASSERT_EQUAL_INT(1, escribir_pdf(ruta, &g_ctx));
    g_pdf = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(g_pdf);
    for (size_t i = 0; i < largo; i++)
    {
        if (!g_pdf[i])
        {
            g_pdf[i] = ' ';
        }
    }
    return g_pdf;
}

static int veces(const char *texto, const char *parte)
{
    int n = 0;
    for (const char *p = strstr(texto, parte); p; p = strstr(p + 1, parte))
    {
        n++;
    }
    return n;
}

/* Cuantos textos se escribieron en el documento. */
static int textos(void)
{
    return veces(guardar(), ") Tj");
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    g_falla = NULL;
    cleanup_pdf_ctx(&g_ctx);
    mock_base_fallar(0, 0);
    mock_memoria_vigilar(0);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_copiar_texto_sin_destino_origen_o_lugar(void)
{
    char d[5] = "zz";
    TEST_ASSERT_EQUAL_INT(1, export_pdf_strncpy_s(NULL, 5, "a"));
    TEST_ASSERT_EQUAL_INT(1, export_pdf_strncpy_s(d, 0, "a"));
    TEST_ASSERT_EQUAL_INT(1, export_pdf_strncpy_s(d, 5, NULL));
    TEST_ASSERT_EQUAL_STRING("zz", d);
    TEST_ASSERT_EQUAL_INT(0, export_pdf_strncpy_s(d, 5, "abcd"));
    TEST_ASSERT_EQUAL_STRING("abcd", d);
    TEST_ASSERT_EQUAL_INT(0, export_pdf_strncpy_s(d, 5, "abcdefgh"));
    TEST_ASSERT_EQUAL_STRING("abcd", d);
}

static void test_pasar_a_ascii(void)
{
    char d[16] = "antes";
    sanitize_to_ascii("x", NULL, 4);
    sanitize_to_ascii("x", d, 0);
    TEST_ASSERT_EQUAL_STRING("antes", d);
    sanitize_to_ascii(NULL, d, sizeof(d));
    TEST_ASSERT_EQUAL_STRING("", d);
    sanitize_to_ascii(" ~\n\r\t\x1f\x7f", d, sizeof(d));
    TEST_ASSERT_EQUAL_STRING(" ~   ??", d);
    sanitize_to_ascii("abcdef", d, 4);
    TEST_ASSERT_EQUAL_STRING("abc", d);
}

static void escribir_dos_veces_sin_pagina(void)
{
    g_res = pdf_add_text_safe(&g_ctx, NULL, "hola", 10, 1, 1, PDF_BLACK);
    pdf_add_text_safe(&g_ctx, NULL, "hola", 10, 1, 1, PDF_BLACK);
}

static void test_si_no_se_puede_escribir_se_avisa_una_sola_vez(void)
{
    memset(&g_ctx, 0, sizeof(g_ctx));
    g_ctx.pdf = pdf_create(PDF_A4_WIDTH, PDF_A4_HEIGHT, NULL);
    mono_guion(escribir_dos_veces_sin_pagina, "");
    TEST_ASSERT_TRUE(g_res < 0);
    TEST_ASSERT_EQUAL_INT(1, veces(mono_salida(), "Advertencia PDF: no se pudo escribir texto"));
    g_ctx.warned_pdf_error = 0;
    g_falla = "pdf_get_err";
    mono_guion(escribir_dos_veces_sin_pagina, "");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "error desconocido"));
}

static void test_un_texto_con_bytes_invalidos_se_escribe_en_ascii(void)
{
    contexto();
    float ancho = 0.0F;
    float ancho_ascii = 0.0F;
    TEST_ASSERT_EQUAL_INT(0, pdf_get_text_width_safe(&g_ctx, "Helvetica", "a\xff", 10, &ancho));
    pdf_get_text_width_safe(&g_ctx, "Helvetica", "a?", 10, &ancho_ascii);
    TEST_ASSERT_EQUAL_FLOAT(ancho_ascii, ancho);
    write_text_line(&g_ctx, "b\xff", "Helvetica", 10, 12);
    TEST_ASSERT_NOT_NULL(strstr(guardar(), "(b?) Tj"));
}

static void test_una_linea_sin_texto_no_avanza(void)
{
    contexto();
    float y = g_ctx.y;
    write_text_line(&g_ctx, NULL, "Helvetica", 10, 12);
    write_section_header(&g_ctx, NULL);
    write_wrapped_text(&g_ctx, NULL, "Helvetica", 10, 12);
    TEST_ASSERT_EQUAL_FLOAT(y, g_ctx.y);
    write_wrapped_text(&g_ctx, "", "Helvetica", 10, 12);
    TEST_ASSERT_EQUAL_FLOAT(y - 12, g_ctx.y);
    TEST_ASSERT_EQUAL_INT(0, textos());
}

static void fila(const char *sql, PdfRowHandler manejar)
{
    ejecutar_consulta_una_fila(&g_ctx, sql, "2025-01", 0, manejar);
}

static void test_la_tendencia_solo_si_con_confianza_alta_se_juega_mejor(void)
{
    contexto();
    float y = g_ctx.y;
    fila("SELECT 8.0, 5.0", NULL);
    TEST_ASSERT_EQUAL_FLOAT(y, g_ctx.y);
    fila("SELECT 5.0, 5.0", manejar_fila_resumen_tendencia);
    TEST_ASSERT_NULL(strstr(guardar(), "Tendencia"));
    fila("SELECT 6.0, 5.0", manejar_fila_resumen_tendencia);
    TEST_ASSERT_NOT_NULL(strstr(guardar(), "(Tendencia: Jugas mejor cuando la confianza esta alta.) Tj"));
    TEST_ASSERT_NOT_NULL(strstr(g_pdf, "alta: 6.00 | baja: 5.00"));
}

static void test_el_mes_se_muestra_como_mes_barra_anio(void)
{
    char d[16];
    format_mes_display(NULL, d, sizeof(d));
    TEST_ASSERT_EQUAL_STRING("N/A", d);
    format_mes_display("2025-0", d, sizeof(d));
    TEST_ASSERT_EQUAL_STRING("N/A", d);
    format_mes_display("2025-03", d, sizeof(d));
    TEST_ASSERT_EQUAL_STRING("03/2025", d);
}

static void test_separar_palabras(void)
{
    char w[4] = "zz";
    const char *p = "hola mundo";
    TEST_ASSERT_NULL(skip_spaces(NULL));
    TEST_ASSERT_NULL(read_word(NULL, w, sizeof(w)));
    TEST_ASSERT_EQUAL_PTR(p, read_word(p, NULL, sizeof(w)));
    TEST_ASSERT_EQUAL_PTR(p, read_word(p, w, 0));
    TEST_ASSERT_EQUAL_STRING("zz", w);
    TEST_ASSERT_EQUAL_PTR(p + 3, read_word(p, w, sizeof(w)));
    TEST_ASSERT_EQUAL_STRING("hol", w);
    TEST_ASSERT_EQUAL_STRING("x", skip_spaces(" \t x"));
    read_word("a\tb", w, sizeof(w));
    TEST_ASSERT_EQUAL_STRING("a", w);
}

static void test_vaciar_una_linea_la_deja_vacia(void)
{
    contexto();
    char linea[8] = "";
    float y = g_ctx.y;
    flush_line(&g_ctx, NULL, "Helvetica", 10, 12);
    flush_line(&g_ctx, linea, "Helvetica", 10, 12);
    TEST_ASSERT_EQUAL_FLOAT(y, g_ctx.y);
    snprintf(linea, sizeof(linea), "%s", "uno");
    flush_line(&g_ctx, linea, "Helvetica", 10, 12);
    TEST_ASSERT_EQUAL_STRING("", linea);
    TEST_ASSERT_EQUAL_FLOAT(y - 12, g_ctx.y);
}

static void test_una_palabra_larga_se_parte(void)
{
    contexto();
    write_long_word(&g_ctx, NULL, "Helvetica", 10, 12, 100);
    write_long_word(&g_ctx, "", "Helvetica", 10, 12, 100);
    TEST_ASSERT_EQUAL_INT(0, textos());

    /* Mas angosto que una letra: una letra por linea, sin lineas vacias. */
    write_long_word(&g_ctx, "xyz", "Helvetica", 10, 12, 0.1F);
    TEST_ASSERT_EQUAL_INT(3, textos());
    TEST_ASSERT_NOT_NULL(strstr(g_pdf, "(z) Tj"));

    /* Sin ancho limite, corta a los 255 caracteres del trozo. */
    char larga[301] = "";
    memset(larga, 'a', 300);
    write_long_word(&g_ctx, larga, "Helvetica", 10, 12, 1e9F);
    TEST_ASSERT_EQUAL_INT(5, textos());
    char esperado[300] = "(";
    memset(esperado + 1, 'a', 255);
    snprintf(esperado + 256, sizeof(esperado) - 256, ") Tj");
    TEST_ASSERT_NOT_NULL(strstr(g_pdf, esperado));

    /* Con una fuente que no se puede medir no se parte. */
    write_long_word(&g_ctx, "entera", "NoExiste", 10, 12, 0.1F);
    TEST_ASSERT_NOT_NULL(strstr(guardar(), "(entera) Tj"));
}

static void test_sumar_una_palabra_a_la_linea(void)
{
    contexto();
    static char linea[1024];
    linea[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, try_append_word(NULL, linea, sizeof(linea), "a", "Helvetica", 10, 500));
    TEST_ASSERT_EQUAL_INT(0, try_append_word(&g_ctx, NULL, sizeof(linea), "a", "Helvetica", 10, 500));
    TEST_ASSERT_EQUAL_INT(0, try_append_word(&g_ctx, linea, sizeof(linea), NULL, "Helvetica", 10, 500));
    TEST_ASSERT_EQUAL_INT(0, try_append_word(&g_ctx, linea, 0, "a", "Helvetica", 10, 500));
    TEST_ASSERT_EQUAL_INT(0, try_append_word(&g_ctx, linea, 3, "abc", "Helvetica", 10, 500));
    TEST_ASSERT_EQUAL_INT(1, try_append_word(&g_ctx, linea, 4, "abc", "Helvetica", 10, 500));
    TEST_ASSERT_EQUAL_INT(0, try_append_word(&g_ctx, linea, 5, "d", "Helvetica", 10, 500));
    TEST_ASSERT_EQUAL_INT(1, try_append_word(&g_ctx, linea, 6, "d", "Helvetica", 10, 500));
    TEST_ASSERT_EQUAL_STRING("abc d", linea);
    TEST_ASSERT_EQUAL_INT(0, try_append_word(&g_ctx, linea, sizeof(linea), "e", "NoExiste", 10, 500));
    TEST_ASSERT_EQUAL_INT(0, try_append_word(&g_ctx, linea, sizeof(linea), "e", "Helvetica", 10, 1));
    TEST_ASSERT_EQUAL_STRING("abc d", linea);

    /* El candidato interno es de 512: entra con 510 caracteres, no con 511. */
    char palabra[256] = "";
    memset(palabra, 'b', 255);
    memset(linea, 0, sizeof(linea));
    memset(linea, 'a', 256);
    TEST_ASSERT_EQUAL_INT(0, try_append_word(&g_ctx, linea, sizeof(linea), palabra, "Helvetica", 10, 1e9F));
    TEST_ASSERT_EQUAL_INT(256, (int)strlen(linea));
    linea[255] = '\0';
    TEST_ASSERT_EQUAL_INT(1, try_append_word(&g_ctx, linea, sizeof(linea), palabra, "Helvetica", 10, 1e9F));
    TEST_ASSERT_EQUAL_INT(511, (int)strlen(linea));
}

static void test_texto_con_espacios_al_final_y_fuente_que_no_se_mide(void)
{
    contexto();
    write_wrapped_text(&g_ctx, "uno dos  \t", "Helvetica", 10, 12);
    TEST_ASSERT_EQUAL_INT(1, textos());
    TEST_ASSERT_NOT_NULL(strstr(g_pdf, "(uno dos) Tj"));
    float y = g_ctx.y;
    write_wrapped_text(&g_ctx, "tres", "NoExiste", 10, 12);
    TEST_ASSERT_EQUAL_FLOAT(y - 12, g_ctx.y);
    TEST_ASSERT_NOT_NULL(strstr(guardar(), "(tres) Tj"));
}

static void test_pies_de_pagina(void)
{
    contexto();
    add_page_footers(NULL);
    PdfCtx otro = g_ctx;
    otro.pdf = NULL;
    add_page_footers(&otro);
    otro = g_ctx;
    otro.font_regular = NULL;
    add_page_footers(&otro);
    otro = g_ctx;
    otro.pages = NULL;
    add_page_footers(&otro);
    TEST_ASSERT_EQUAL_INT(0, textos());

    new_page(&g_ctx);
    g_ctx.pages[0] = NULL;
    add_page_footers(&g_ctx);
    TEST_ASSERT_EQUAL_INT(1, textos());
    TEST_ASSERT_NOT_NULL(strstr(g_pdf, "(MiFutbolC - Pagina 2 de 2) Tj"));
}

static void test_portada_sin_usuario_fecha_ni_carpeta(void)
{
    contexto();
    draw_cover(NULL, "T", "S", "u", "f", "d", 1);
    TEST_ASSERT_EQUAL_INT(0, textos());
    draw_cover(&g_ctx, "T", "S", NULL, NULL, NULL, 7);
    TEST_ASSERT_NOT_NULL(strstr(guardar(), "(Usuario: Usuario Desconocido) Tj"));
    TEST_ASSERT_NOT_NULL(strstr(g_pdf, "(Fecha y hora: -) Tj"));
    TEST_ASSERT_NOT_NULL(strstr(g_pdf, "(Directorio de exportacion: -) Tj"));
    TEST_ASSERT_NOT_NULL(strstr(g_pdf, "(Secciones incluidas: 7) Tj"));
}

static void test_fecha_apta_para_un_nombre_de_archivo(void)
{
    char d[16] = "antes";
    format_datetime_filename("a", NULL, 4);
    format_datetime_filename("a", d, 0);
    TEST_ASSERT_EQUAL_STRING("antes", d);
    format_datetime_filename(NULL, d, sizeof(d));
    TEST_ASSERT_EQUAL_STRING("", d);
    format_datetime_filename("1/2 3:4", d, sizeof(d));
    TEST_ASSERT_EQUAL_STRING("1-2-3.4", d);
    format_datetime_filename("abcdef", d, 4);
    TEST_ASSERT_EQUAL_STRING("abc", d);
}

static void test_copiar_un_txt_al_informe(void)
{
    char ruta[1100];
    snprintf(ruta, sizeof(ruta), "%s\\datos.txt", mock_sandbox());
    entorno_escribir(ruta, "abc\r\r\nfin\n", 11);
    contexto();
    procesar_archivo_txt(NULL, "T", &g_ctx);
    procesar_archivo_txt(ruta, NULL, &g_ctx);
    procesar_archivo_txt(ruta, "T", NULL);
    TEST_ASSERT_EQUAL_INT(0, textos());
    procesar_archivo_txt(ruta, "Titulo", &g_ctx);
    TEST_ASSERT_EQUAL_INT(3, textos());
    TEST_ASSERT_NOT_NULL(strstr(g_pdf, "(abc) Tj"));
    TEST_ASSERT_NOT_NULL(strstr(g_pdf, "(fin) Tj"));
    g_falla = "fopen_s";
    procesar_archivo_txt(ruta, "Otro", &g_ctx);
    TEST_ASSERT_NOT_NULL(strstr(guardar(), "([Archivo no disponible]) Tj"));
}

static void test_no_se_guarda_ni_se_inicia_con_datos_faltantes(void)
{
    contexto();
    TEST_ASSERT_EQUAL_INT(0, escribir_pdf(NULL, &g_ctx));
    TEST_ASSERT_EQUAL_INT(0, escribir_pdf("x.pdf", NULL));
    PdfCtx vacio = {0};
    TEST_ASSERT_EQUAL_INT(0, escribir_pdf("x.pdf", &vacio));
    cleanup_pdf_ctx(NULL);
    cleanup_pdf_ctx(&vacio);

    PdfExportOptions opts = {.fecha_hora = "f", .export_dir = "d"};
    PdfExportOptions sin_dir = {.fecha_hora = "f"};
    PdfExportOptions sin_fecha = {.export_dir = "d"};
    TEST_ASSERT_EQUAL_INT(0, init_pdf_export(NULL, &opts));
    TEST_ASSERT_EQUAL_INT(0, init_pdf_export(&vacio, NULL));
    TEST_ASSERT_EQUAL_INT(0, init_pdf_export(&vacio, &sin_dir));
    TEST_ASSERT_EQUAL_INT(0, init_pdf_export(&vacio, &sin_fecha));
    TEST_ASSERT_NULL(vacio.pdf);
}

static void informe_total(void)
{
    g_res = generar_informe_total_pdf();
}

static void informe_mensual(void)
{
    g_res = generar_informe_personal_mensual_pdf("2025-01");
}

/* Sin documento no hay informe, y el nombre del usuario no queda sin liberar. */
static void sin_documento(void (*informe)(void), int con_usuario)
{
    if (con_usuario)
    {
        entorno_sql("INSERT INTO usuario(id, nombre) VALUES(1, 'Ana')");
    }
    g_falla = "pdf_create";
    g_res = 1;
    mono_guion(informe, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No se pudo crear el documento PDF."));
    mock_memoria_vigilar(1);
    informe();
    TEST_ASSERT_EQUAL_INT(0, (int)mock_memoria_vivos(NULL, NULL));
}

static void test_informe_total_sin_documento(void)
{
    sin_documento(informe_total, 1);
}

static void test_informe_total_sin_documento_ni_usuario(void)
{
    sin_documento(informe_total, 0);
}

static void test_informe_mensual_sin_documento(void)
{
    sin_documento(informe_mensual, 1);
}

static void test_informe_mensual_sin_documento_ni_usuario(void)
{
    sin_documento(informe_mensual, 0);
}

static void test_informe_mensual_pide_anio_y_mes_completos(void)
{
    g_res = 1;
    TEST_ASSERT_EQUAL_INT(0, generar_informe_personal_mensual_pdf(NULL));
    TEST_ASSERT_EQUAL_INT(0, generar_informe_personal_mensual_pdf("2025-0"));
    g_falla = "get_export_dir";
    mono_guion(informe_mensual, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No se pudo obtener el directorio de exportacion."));
    g_falla = NULL;
    entorno_sql("INSERT INTO usuario(id, nombre) VALUES(1, 'Ana')");
    mock_memoria_vigilar(1);
    informe_mensual();
    TEST_ASSERT_EQUAL_INT(0, (int)mock_memoria_vivos(NULL, NULL));
    mock_memoria_vigilar(0);
    mono_guion(informe_mensual, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Informe Personal 01-2025.pdf"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_export_pdf"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_copiar_texto_sin_destino_origen_o_lugar);
    RUN_TEST(test_pasar_a_ascii);
    RUN_TEST(test_si_no_se_puede_escribir_se_avisa_una_sola_vez);
    RUN_TEST(test_un_texto_con_bytes_invalidos_se_escribe_en_ascii);
    RUN_TEST(test_una_linea_sin_texto_no_avanza);
    RUN_TEST(test_la_tendencia_solo_si_con_confianza_alta_se_juega_mejor);
    RUN_TEST(test_el_mes_se_muestra_como_mes_barra_anio);
    RUN_TEST(test_separar_palabras);
    RUN_TEST(test_vaciar_una_linea_la_deja_vacia);
    RUN_TEST(test_una_palabra_larga_se_parte);
    RUN_TEST(test_sumar_una_palabra_a_la_linea);
    RUN_TEST(test_texto_con_espacios_al_final_y_fuente_que_no_se_mide);
    RUN_TEST(test_pies_de_pagina);
    RUN_TEST(test_portada_sin_usuario_fecha_ni_carpeta);
    RUN_TEST(test_fecha_apta_para_un_nombre_de_archivo);
    RUN_TEST(test_copiar_un_txt_al_informe);
    RUN_TEST(test_no_se_guarda_ni_se_inicia_con_datos_faltantes);
    RUN_TEST(test_informe_total_sin_documento);
    RUN_TEST(test_informe_total_sin_documento_ni_usuario);
    RUN_TEST(test_informe_mensual_sin_documento);
    RUN_TEST(test_informe_mensual_sin_documento_ni_usuario);
    RUN_TEST(test_informe_mensual_pide_anio_y_mes_completos);
    int fallos = UNITY_END();
    free(g_pdf);
    entorno_cerrar();
    return fallos;
}
