/* Exportaciones publicas que ningun menu llama hoy: tienen que escribir un
 * archivo bien formado con los datos sembrados. */
#include "helpers/entorno.h"
#include "cJSON.h"
#include "export_bienestar.h"
#include "export_calendario.h"
#include "export_carrera.h"
#include "export_colecciones.h"
#include "export_equipo.h"
#include "export_estadisticas.h"
#include "export_estadisticas_generales.h"
#include "export_ods.h"
#include "export_partidos.h"
#include "export_temporada.h"
#include "export_torneo.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct
{
    void (*accion)(void);
    int (*planilla)(void);
    const char *archivo;
} Exportacion;

static const Exportacion EXPORTACIONES[] = {
    {exportar_calendario_csv, NULL, "calendario.csv"},
    {exportar_calendario_txt, NULL, "calendario.txt"},
    {exportar_calendario_json, NULL, "calendario.json"},
    {exportar_calendario_html, NULL, "calendario.html"},
    {exportar_carrera_csv, NULL, "carrera.csv"},
    {exportar_carrera_txt, NULL, "carrera.txt"},
    {exportar_carrera_json, NULL, "carrera.json"},
    {exportar_carrera_html, NULL, "carrera.html"},
    {exportar_colecciones_csv, NULL, "colecciones.csv"},
    {exportar_colecciones_txt, NULL, "colecciones.txt"},
    {exportar_colecciones_json, NULL, "colecciones.json"},
    {exportar_colecciones_html, NULL, "colecciones.html"},
    {exportar_torneos_csv, NULL, "torneos.csv"},
    {exportar_torneos_txt, NULL, "torneos.txt"},
    {exportar_torneos_json, NULL, "torneos.json"},
    {exportar_torneos_html, NULL, "torneos.html"},
    {exportar_equipos_csv, NULL, "equipos.csv"},
    {exportar_equipos_txt, NULL, "equipos.txt"},
    {exportar_equipos_json, NULL, "equipos.json"},
    {exportar_equipos_html, NULL, "equipos.html"},
    {exportar_bienestar_csv, NULL, "bienestar.csv"},
    {exportar_bienestar_txt, NULL, "bienestar.txt"},
    {exportar_bienestar_json, NULL, "bienestar.json"},
    {exportar_bienestar_html, NULL, "bienestar.html"},
    {exportar_temporadas_txt, NULL, "temporadas.txt"},
    {exportar_temporadas_json, NULL, "temporadas.json"},
    {exportar_temporadas_html, NULL, "temporadas.html"},
    {exportar_estadisticas_html, NULL, "estadisticas.html"},
    {exportar_estadisticas_md, NULL, "estadisticas.md"},
    {exportar_estadisticas_por_anio_html, NULL, "estadisticas_por_anio.html"},
    {exportar_partidos_html, NULL, "partidos.html"},
    {NULL, exportar_partidos_ods, "partidos.ods"},
    {NULL, exportar_partidos_xlsx, "partidos.xlsx"},
    {NULL, exportar_equipos_ods, "equipos.ods"},
    {NULL, exportar_equipos_xlsx, "equipos.xlsx"},
    {NULL, exportar_canchas_ods, "canchas.ods"},
    {NULL, exportar_canchas_xlsx, "canchas.xlsx"},
    {NULL, exportar_camisetas_ods, "camisetas.ods"},
    {NULL, exportar_camisetas_xlsx, "camisetas.xlsx"},
    {NULL, exportar_lesiones_ods, "lesiones.ods"},
    {NULL, exportar_lesiones_xlsx, "lesiones.xlsx"},
    {NULL, exportar_torneo_ods, "torneo.ods"},
    {NULL, exportar_torneo_xlsx, "torneo.xlsx"},
};
static constexpr int CANTIDAD = sizeof(EXPORTACIONES) / sizeof(EXPORTACIONES[0]);

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void revisar_formato(const char *archivo, const char *datos)
{
    const char *ext = strrchr(archivo, '.') + 1;
    if (strcmp(ext, "json") == 0)
    {
        cJSON *json = cJSON_Parse(datos);
        TEST_ASSERT_NOT_NULL_MESSAGE(json, archivo);
        TEST_ASSERT_TRUE_MESSAGE(cJSON_GetArraySize(json) > 0, archivo);
        cJSON_Delete(json);
    }
    else if (strcmp(ext, "html") == 0)
    {
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(datos, "<td>"), archivo);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(datos, "</html>"), archivo);
    }
    else
    {
        const char *fin = strchr(datos, '\n');
        TEST_ASSERT_TRUE_MESSAGE(fin && strlen(fin) > 5, archivo); /* mas que el titulo */
    }
}

static void test_cada_exportacion_escribe_su_archivo(void)
{
    TEST_ASSERT_TRUE(entorno_sembrar(5));
    for (int i = 0; i < CANTIDAD; i++)
    {
        const Exportacion *e = &EXPORTACIONES[i];
        if (e->planilla)
        {
            /* Llevan la hora en el nombre; el contenido lo revisa test_regresiones. */
            TEST_ASSERT_EQUAL_INT_MESSAGE(1, e->planilla(), e->archivo);
            continue;
        }
        char ruta[1300];
        snprintf(ruta, sizeof(ruta), "%s/%s", get_export_dir(), e->archivo);
        remove(ruta);
        e->accion();
        char *datos = entorno_leer(ruta, NULL);
        TEST_ASSERT_NOT_NULL_MESSAGE(datos, e->archivo);
        revisar_formato(e->archivo, datos);
        free(datos);
    }
}

static void test_sin_datos_no_falla(void)
{
    for (int i = 0; i < CANTIDAD; i++)
    {
        if (EXPORTACIONES[i].accion)
        {
            EXPORTACIONES[i].accion();
        }
        else
        {
            EXPORTACIONES[i].planilla();
        }
    }
}

int main(void)
{
    if (!entorno_abrir("exportaciones_directas"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sin_datos_no_falla);
    RUN_TEST(test_cada_exportacion_escribe_su_archivo);
    entorno_cerrar();
    return UNITY_END();
}
