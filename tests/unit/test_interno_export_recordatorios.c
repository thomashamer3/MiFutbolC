/* export_recordatorios.c por dentro: datos mal formados y archivos que no se crean. */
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
#include "recordatorios.h"
static FILE *falso_abrir_archivo_exportacion(const char *nombre, const char *error)
{
    return FALLA(abrir_archivo_exportacion) ? NULL : abrir_archivo_exportacion(nombre, error);
}

#define abrir_archivo_exportacion falso_abrir_archivo_exportacion
#include "../../export_recordatorios.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef abrir_archivo_exportacion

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


static void recordatorios(const char *json)
{
    entorno_escribir(recordatorios_ruta(), json, strlen(json));
}

static void test_lo_que_falta_o_no_es_del_tipo_queda_vacio(void)
{
    recordatorios("[{\"id\": \"x\", \"fecha\": 1, \"nota\": 2, \"tematica\": 3}, 8, "
                  "{\"id\": 30, \"fecha\": \"f\", \"nota\": \"n\", \"tematica\": \"t\"}]");
    Reminder *arr = NULL;
    int n = 0;
    TEST_ASSERT_EQUAL_INT(1, cargar_recordatorios(&arr, &n));
    TEST_ASSERT_EQUAL_INT(3, n);
    TEST_ASSERT_EQUAL_INT64(1, arr[0].id);
    TEST_ASSERT_EQUAL_STRING("", arr[0].fecha);
    TEST_ASSERT_EQUAL_STRING("", arr[0].nota);
    TEST_ASSERT_EQUAL_STRING("", arr[0].tematica);
    TEST_ASSERT_EQUAL_INT64(2, arr[1].id);
    TEST_ASSERT_EQUAL_STRING("", arr[1].nota);
    TEST_ASSERT_EQUAL_INT64(30, arr[2].id);
    TEST_ASSERT_EQUAL_STRING("t", arr[2].tematica);
    free(arr);
}

static void test_si_no_se_crea_el_archivo_no_se_escribe(void)
{
    recordatorios("[{\"id\": 1}]");
    g_falla = "abrir_archivo_exportacion";
    void (*const exportar[])(void) =
    {
        exportar_recordatorios_csv, exportar_recordatorios_txt,
        exportar_recordatorios_json, exportar_recordatorios_html
    };
    const char *const nombres[] =
    {
        "recordatorios.csv", "recordatorios.txt", "recordatorios.json", "recordatorios.html"
    };
    for (int i = 0; i < 4; i++)
    {
        remove(get_export_path(nombres[i]));
        mono_guion(exportar[i], "");
        TEST_ASSERT_EQUAL_STRING("", exportado(nombres[i]));
        TEST_ASSERT_NULL(strstr(mono_salida(), "Archivo exportado a: "));
    }
}

int main(void)
{
    if (!entorno_abrir("interno_export_recordatorios"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_lo_que_falta_o_no_es_del_tipo_queda_vacio);
    RUN_TEST(test_si_no_se_crea_el_archivo_no_se_escribe);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
