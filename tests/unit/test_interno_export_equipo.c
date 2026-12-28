/* export_equipo.c por dentro: nombres de cada codigo y equipos sin jugadores. */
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

#include "../../export_equipo.c" // NOSONAR: es la forma de llegar a sus funciones static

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


static void test_cada_codigo_tiene_su_nombre(void)
{
    TEST_ASSERT_EQUAL_STRING("FIJO", tipo_equipo_to_text(0));
    TEST_ASSERT_EQUAL_STRING("MOMENTANEO", tipo_equipo_to_text(1));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", tipo_equipo_to_text(2));
    TEST_ASSERT_EQUAL_STRING("FUTBOL_5", tipo_futbol_to_text(0));
    TEST_ASSERT_EQUAL_STRING("FUTBOL_7", tipo_futbol_to_text(1));
    TEST_ASSERT_EQUAL_STRING("FUTBOL_8", tipo_futbol_to_text(2));
    TEST_ASSERT_EQUAL_STRING("FUTBOL_11", tipo_futbol_to_text(3));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", tipo_futbol_to_text(4));
    char t[128];
    posiciones_to_text("0,1,2,3,4", t, sizeof(t));
    TEST_ASSERT_EQUAL_STRING("ARQUERO, DEFENSOR, MEDIOCAMPISTA, DELANTERO, DESCONOCIDO", t);
}

static void test_un_equipo_sin_posiciones(void)
{
    const char *const posiciones[] = {"NULL", "''"};
    for (int i = 0; i < 2; i++)
    {
        char sql[120];
        snprintf(sql, sizeof(sql), "SELECT 4, 'Rayo', 0, 0, 9, 0, %s", posiciones[i]);
        sqlite3_stmt *stmt = NULL;
        TEST_ASSERT_TRUE(db_prepare_stmt(&stmt, sql));
        TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
        FILE *f = NULL;
        TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, get_export_path("fila.txt"), "w"));
        write_txt_row(f, stmt, NULL);
        write_html_row(f, stmt, NULL);
        fclose(f);
        sqlite3_finalize(stmt);
        TEST_ASSERT_NOT_NULL(strstr(exportado("fila.txt"), "Posiciones: SIN JUGADORES\n"));
        TEST_ASSERT_NOT_NULL(strstr(g_leido, "<td>SIN JUGADORES</td></tr>"));
        TEST_ASSERT_NOT_NULL(strstr(g_leido, "Tipo: FIJO\n  Tipo de Futbol: FUTBOL_5"));
    }
}

int main(void)
{
    if (!entorno_abrir("interno_export_equipo"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_cada_codigo_tiene_su_nombre);
    RUN_TEST(test_un_equipo_sin_posiciones);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
