/* export_partidos.c por dentro: limitar a los ultimos partidos. */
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

#include "../../export_partidos.c" // NOSONAR: es la forma de llegar a sus funciones static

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


static void test_con_muchos_partidos_se_puede_pedir_solo_los_ultimos(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte')");
    entorno_sql("WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 51) "
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "SELECT i, 1, printf('2025-01-01 %02d:%02d', i / 60, i % 60), 0, 0, 1 FROM n");
    mono_guion(exportar_partidos_all, "s\n\n");
    exportado("partidos.csv");
    TEST_ASSERT_NOT_NULL(strstr(g_leido, "00:51"));
    TEST_ASSERT_NOT_NULL(strstr(g_leido, "00:02"));
    TEST_ASSERT_NULL(strstr(g_leido, "00:01"));
}

int main(void)
{
    if (!entorno_abrir("interno_export_partidos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_con_muchos_partidos_se_puede_pedir_solo_los_ultimos);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
