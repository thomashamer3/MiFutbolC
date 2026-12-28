/* export_lesiones.c por dentro: la tabla HTML cuando la base no responde. */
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

#include "../../export_lesiones.c" // NOSONAR: es la forma de llegar a sus funciones static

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


static void test_sin_consulta_no_hay_filas(void)
{
    entorno_sql("INSERT INTO lesion(id, jugador, tipo, descripcion, fecha) "
                "VALUES(1, 'Ana', 't', 'd', '01/01/2025')");
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, get_export_path("filas.html"), "w"));
    mock_base_fallar(1, 0);
    write_lesiones_html(f);
    fprintf(f, "|");
    write_lesiones_html(f);
    fclose(f);
    TEST_ASSERT_EQUAL_STRING_LEN("|<tr><td>1</td>", exportado("filas.html"), 15);
}

int main(void)
{
    if (!entorno_abrir("interno_export_lesiones"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sin_consulta_no_hay_filas);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
