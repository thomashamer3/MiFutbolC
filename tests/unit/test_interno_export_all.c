/* export_all.c por dentro: celdas sin valor en las tablas Markdown. */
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
#include "sqlite3.h"
static const unsigned char *falso_sqlite3_column_text(sqlite3_stmt *stmt, int col)
{
    return FALLA(sqlite3_column_text) ? NULL : sqlite3_column_text(stmt, col);
}

#define sqlite3_column_text falso_sqlite3_column_text
#include "../../export_all.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef sqlite3_column_text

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


static void test_una_celda_sin_valor_queda_vacia(void)
{
    const char *encabezados[] = {"a", "b", "c", "d"};
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, get_export_path("tabla.md"), "w"));
    md_exportar_tabla(f, "T", "SELECT NULL, 3, 1.5, 'x'", encabezados, 4);
    g_falla = "sqlite3_column_text";
    md_exportar_tabla(f, "U", "SELECT 'y'", encabezados, 1);
    fclose(f);
    TEST_ASSERT_NOT_NULL(strstr(exportado("tabla.md"), "| | 3 | 1.50 | x |\n"));
    /* Sin memoria SQLite no da el texto. */
    TEST_ASSERT_NOT_NULL(strstr(g_leido, "## U\n\n| a |\n|---|\n|  |\n"));
}

int main(void)
{
    if (!entorno_abrir("interno_export_all"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_una_celda_sin_valor_queda_vacia);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
