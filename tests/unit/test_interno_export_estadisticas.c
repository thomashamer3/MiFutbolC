/* export_estadisticas.c por dentro: el cierre del listado por anio. */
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

#include "../../export_estadisticas.c" // NOSONAR: es la forma de llegar a sus funciones static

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


static int g_cierres;
static int g_hubo;

static void cierre(FILE *file, int hay) // NOSONAR: la firma la pide el exportador
{
    (void)file;
    g_cierres++;
    g_hubo = hay;
}

static void test_el_cierre_se_llama_una_vez_e_informa_si_hubo_datos(void)
{
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, get_export_path("anios.txt"), "w"));
    g_cierres = 0;
    g_hubo = -1;
    write_stats_anio_common(f, write_stats_anio_txt_header, write_stats_anio_txt_row, cierre);
    TEST_ASSERT_EQUAL_INT(1, g_cierres);
    TEST_ASSERT_EQUAL_INT(0, g_hubo);
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO partido(cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(1, '2025-01-01 10:00', 1, 0, 1)");
    write_stats_anio_common(f, write_stats_anio_txt_header, write_stats_anio_txt_row, cierre);
    fclose(f);
    TEST_ASSERT_EQUAL_INT(2, g_cierres);
    TEST_ASSERT_EQUAL_INT(1, g_hubo);
    TEST_ASSERT_NOT_NULL(strstr(exportado("anios.txt"), "2025"));
}

int main(void)
{
    if (!entorno_abrir("interno_export_estadisticas"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_el_cierre_se_llama_una_vez_e_informa_si_hubo_datos);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
