/* export_carrera.c por dentro: saltos de pagina del PDF y datos de una sola tabla. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"

#include "cJSON.h"
#include "db.h"
#include "export.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pdfgen.h"
#include "../../export_carrera.c" // NOSONAR: es la forma de llegar a sus funciones static

static char g_leido[65536];

/* Contenido de un archivo exportado ("" si no existe). */
static const char *exportado(const char *nombre)
{
    size_t largo = 0;
    char *datos = entorno_leer(get_export_path(nombre), &largo);
    snprintf(g_leido, sizeof(g_leido), "%s", datos ? datos : "");
    free(datos);
    return g_leido;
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
    mock_base_fallar(0, 0);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}


static void fila(struct pdf_doc *pdf, float y, sqlite3_stmt *stmt, float margin, float wrap_w,
                 char *buffer, size_t tam)
{
    (void)pdf;
    (void)y;
    (void)stmt;
    (void)margin;
    (void)wrap_w;
    (void)buffer;
    (void)tam;
}

/* Paginas agregadas y altura final al escribir una seccion de dos filas desde @p y. */
static float seccion(float y, int *paginas)
{
    struct pdf_doc *pdf = pdf_create(PDF_A4_WIDTH, PDF_A4_HEIGHT, NULL);
    pdf_append_page(pdf);
    pdf_set_font(pdf, "Helvetica");
    PdfSeccionCtx ctx = {pdf, 40.0F, 500.0F, 12.0F, 16.0F};
    escribir_seccion_pdf(ctx, &y, "SELECT 1 UNION ALL SELECT 2", "T", "nada", fila);
    *paginas = 0;
    while (pdf_get_page(pdf, *paginas + 1))
    {
        (*paginas)++;
    }
    pdf_destroy(pdf);
    return y;
}

static void test_se_cambia_de_pagina_al_llegar_al_pie(void)
{
    int paginas = 0;
    float alto = PDF_A4_HEIGHT - 40.0F;
    /* El titulo pide 60 y cada fila 40. */
    TEST_ASSERT_EQUAL_FLOAT(alto - 12, seccion(60.0F, &paginas));
    TEST_ASSERT_EQUAL_INT(2, paginas); /* la segunda fila quedaria en 30 */
    TEST_ASSERT_EQUAL_FLOAT(alto - 18 - 24, seccion(59.0F, &paginas));
    TEST_ASSERT_EQUAL_INT(2, paginas);
    TEST_ASSERT_EQUAL_FLOAT(70.0F - 18 - 24, seccion(70.0F, &paginas));
    TEST_ASSERT_EQUAL_INT(1, paginas); /* 52 y 40 entran */
}

static void una_sola_tabla(const char *queda)
{
    const char *const tablas[] = {"carrera_identidad", "carrera_partido_hito", "carrera_resumen_narrativo"};
    TEST_ASSERT_TRUE(entorno_base_limpia());
    /* La siembra avisa de una relacion rota propia del sembrador: no importa aqui. */
        entorno_sembrar(1);
    for (int i = 0; i < 3; i++)
    {
        if (strcmp(tablas[i], queda))
        {
            char sql[80];
            snprintf(sql, sizeof(sql), "DELETE FROM %s", tablas[i]);
            entorno_sql(sql);
        }
    }
}

static void test_alcanza_con_datos_en_una_sola_tabla(void)
{
    const char *const tablas[] = {"carrera_identidad", "carrera_partido_hito", "carrera_resumen_narrativo"};
    for (int i = 0; i < 3; i++)
    {
        una_sola_tabla(tablas[i]);
        remove(get_export_path("carrera.pdf"));
        remove(get_export_path("carrera.txt"));
        mono_guion(exportar_carrera_pdf, "\n");
        TEST_ASSERT_NULL(strstr(mono_salida(), "No hay datos de carrera"));
        TEST_ASSERT_EQUAL_STRING_LEN("%PDF", exportado("carrera.pdf"), 4);
        mono_guion(exportar_carrera_all, "\n");
        TEST_ASSERT_NULL(strstr(mono_salida(), "No hay datos de carrera"));
        TEST_ASSERT_NOT_NULL(strstr(exportado("carrera.txt"), "CARRERA FUTBOLISTICA"));
    }
}

int main(void)
{
    if (!entorno_abrir("interno_export_carrera"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_se_cambia_de_pagina_al_llegar_al_pie);
    RUN_TEST(test_alcanza_con_datos_en_una_sola_tabla);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
