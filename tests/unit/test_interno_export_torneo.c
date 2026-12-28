/* export_torneo.c por dentro: torneos sin equipo fijo. */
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

#include "../../export_torneo.c" // NOSONAR: es la forma de llegar a sus funciones static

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


static void test_con_y_sin_equipo_fijo(void)
{
    entorno_sql("INSERT INTO torneo(id, nombre, tiene_equipo_fijo, equipo_fijo_id, cantidad_equipos, "
                "tipo_torneo, formato_torneo) VALUES(1, 'Liga', 0, -1, 4, 0, 0), "
                "(2, 'Copa', 1, 7, 8, 0, 0)");
    exportar_torneos_all();
    exportado("torneos.txt");
    TEST_ASSERT_NOT_NULL(strstr(g_leido, "Nombre: Liga\n  Tiene equipo fijo: No\n"));
    TEST_ASSERT_NOT_NULL(strstr(g_leido, "Nombre: Copa\n  Tiene equipo fijo: Si (ID: 7)\n"));
    exportado("torneos.html");
    TEST_ASSERT_NOT_NULL(strstr(g_leido, "<td>Liga</td><td>No</td>"));
    TEST_ASSERT_NOT_NULL(strstr(g_leido, "<td>Copa</td><td>Si (ID: 7)</td>"));
}

int main(void)
{
    if (!entorno_abrir("interno_export_torneo"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_con_y_sin_equipo_fijo);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
