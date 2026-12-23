/*
 * Tests de exportacion de recordatorios (export_recordatorios.c).
 * Cubre: exportacion CSV/TXT/JSON/HTML desde Importaciones/recordatorios.json,
 * lectura del JSON (campos, id autogenerado, elementos no objeto, objeto vacio,
 * fecha ausente o no textual), archivo ausente, JSON invalido y no-arreglo.
 *
 * SOSPECHA: extraer_datos_reminder: si el item trae "fecha" textual valida,
 * no copia "nota" ni "tematica" (quedan vacias por el calloc); solo las carga
 * en el else cuando falta la fecha o no es string.
 * SOSPECHA: cargar_recordatorios: con un arreglo JSON vacio, calloc(0, ...)
 * puede devolver NULL y reportar "No hay recordatorios" aunque el archivo exista.
 */

#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "export_recordatorios.h"
#include "db.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif

static void crear_directorio_si_falta(const char *ruta)
{
#ifdef _WIN32
    (void)_mkdir(ruta);
#else
    (void)mkdir(ruta, 0777);
#endif
}

static void ruta_exportacion(char *buf, size_t tam, const char *nombre)
{
    snprintf(buf, tam, "%s/%s", get_export_dir(), nombre);
}

static void limpiar_exportados(void)
{
    const char *nombres[] = {
        "recordatorios.csv",
        "recordatorios.txt",
        "recordatorios.json",
        "recordatorios.html"
    };
    char ruta[1024];
    size_t i;

    for (i = 0; i < sizeof(nombres) / sizeof(nombres[0]); i++)
    {
        ruta_exportacion(ruta, sizeof(ruta), nombres[i]);
        (void)remove(ruta);
    }
}

static void escribir_recordatorios(const char *json)
{
    entorno_escribir("Importaciones/recordatorios.json", json, strlen(json));
}

static char *leer_exportado(const char *nombre)
{
    char ruta[1024];
    size_t largo = 0;

    ruta_exportacion(ruta, sizeof(ruta), nombre);
    return entorno_leer(ruta, &largo);
}

static int exportado_existe(const char *nombre)
{
    char ruta[1024];
    size_t largo = 0;
    char *datos;

    ruta_exportacion(ruta, sizeof(ruta), nombre);
    datos = entorno_leer(ruta, &largo);
    if (!datos)
    {
        return 0;
    }
    free(datos);
    return 1;
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    crear_directorio_si_falta("Importaciones");
    (void)remove("Importaciones/recordatorios.json");
    limpiar_exportados();
}

void tearDown(void)
{
}

/* Item sin fecha: se exportan tematica y nota tal cual, con fecha vacia. */
static void test_csv_recordatorio_sin_fecha(void)
{
    char *contenido;

    escribir_recordatorios("[{\"id\":7,\"nota\":\"Llevar pelota\",\"tematica\":\"Entrenamiento\"}]");
    exportar_recordatorios_csv();

    contenido = leer_exportado("recordatorios.csv");
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("id,fecha,tematica,nota\n"
                             "7,,Entrenamiento,Llevar pelota\n",
                             contenido);
    free(contenido);
}

/* Fecha textual presente: se respeta la fecha y el id faltante toma indice+1. */
static void test_csv_fecha_presente_e_id_autogenerado(void)
{
    char *contenido;

    escribir_recordatorios("[{\"fecha\":\"2025-05-01\",\"nota\":\"N1\",\"tematica\":\"T1\"},"
                           "{\"id\":42,\"fecha\":\"2025-05-02\"}]");
    exportar_recordatorios_csv();

    contenido = leer_exportado("recordatorios.csv");
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_TRUE(strstr(contenido, "id,fecha,tematica,nota\n") == contenido);
    TEST_ASSERT_TRUE(strstr(contenido, "1,2025-05-01,") != NULL);
    TEST_ASSERT_TRUE(strstr(contenido, "42,2025-05-02,") != NULL);
    free(contenido);
}

/* "fecha" presente pero no textual: cae al camino sin fecha y copia nota/tematica. */
static void test_csv_fecha_no_textual_usa_fallback(void)
{
    char *contenido;

    escribir_recordatorios("[{\"id\":2,\"fecha\":123,\"nota\":\"N\",\"tematica\":\"T\"}]");
    exportar_recordatorios_csv();

    contenido = leer_exportado("recordatorios.csv");
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("id,fecha,tematica,nota\n"
                             "2,,T,N\n",
                             contenido);
    free(contenido);
}

/* Formato TXT exacto para un recordatorio sin fecha. */
static void test_txt_formato_esperado(void)
{
    char *contenido;

    escribir_recordatorios("[{\"id\":3,\"nota\":\"Comprar agua\",\"tematica\":\"Partido\"}]");
    exportar_recordatorios_txt();

    contenido = leer_exportado("recordatorios.txt");
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("RECORDATORIOS\n\n"
                             "ID: 3\n"
                             "  Fecha: \n"
                             "  Tematica: Partido\n"
                             "  Nota: Comprar agua\n\n",
                             contenido);
    free(contenido);
}

/* Formato JSON exacto para un recordatorio sin fecha. */
static void test_json_formato_esperado(void)
{
    char *contenido;

    escribir_recordatorios("[{\"id\":5,\"nota\":\"N\",\"tematica\":\"T\"}]");
    exportar_recordatorios_json();

    contenido = leer_exportado("recordatorios.json");
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("[{\"id\":5,\"fecha\":\"\",\"tematica\":\"T\",\"nota\":\"N\"}]",
                             contenido);
    free(contenido);
}

/* Varios items sin id: cada uno recibe idx+1 y conserva sus campos. */
static void test_json_multiples_con_id_autogenerado(void)
{
    char *contenido;

    escribir_recordatorios("[{\"nota\":\"A\",\"tematica\":\"TA\"},"
                           "{\"nota\":\"B\",\"tematica\":\"TB\"}]");
    exportar_recordatorios_json();

    contenido = leer_exportado("recordatorios.json");
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("[{\"id\":1,\"fecha\":\"\",\"tematica\":\"TA\",\"nota\":\"A\"},"
                             "{\"id\":2,\"fecha\":\"\",\"tematica\":\"TB\",\"nota\":\"B\"}]",
                             contenido);
    free(contenido);
}

/* HTML: cabecera de tabla y celdas con los valores del recordatorio. */
static void test_html_genera_tabla_con_fila(void)
{
    char *contenido;

    escribir_recordatorios("[{\"id\":9,\"nota\":\"Nota\",\"tematica\":\"Tem\"}]");
    exportar_recordatorios_html();

    contenido = leer_exportado("recordatorios.html");
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_TRUE(strstr(contenido, "<table>\n<tr><th>ID</th><th>Fecha</th>"
                                       "<th>Tematica</th><th>Nota</th></tr>") != NULL);
    TEST_ASSERT_TRUE(strstr(contenido, "<td>9</td>") != NULL);
    TEST_ASSERT_TRUE(strstr(contenido, "<td>Tem</td>") != NULL);
    TEST_ASSERT_TRUE(strstr(contenido, "<td>Nota</td>") != NULL);
    free(contenido);
}

/* Sin archivo de importacion: mensaje de aviso y ningun archivo exportado. */
static void test_sin_archivo_no_exporta(void)
{
    (void)remove("Importaciones/recordatorios.json");

    (void)mono_guion(exportar_recordatorios_csv, "");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay recordatorios para exportar.") != NULL);
    TEST_ASSERT_FALSE(exportado_existe("recordatorios.csv"));

    (void)mono_guion(exportar_recordatorios_txt, "");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay recordatorios para exportar.") != NULL);
    TEST_ASSERT_FALSE(exportado_existe("recordatorios.txt"));

    (void)mono_guion(exportar_recordatorios_json, "");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay recordatorios para exportar.") != NULL);
    TEST_ASSERT_FALSE(exportado_existe("recordatorios.json"));

    (void)mono_guion(exportar_recordatorios_html, "");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay recordatorios para exportar.") != NULL);
    TEST_ASSERT_FALSE(exportado_existe("recordatorios.html"));
}

/* JSON con sintaxis rota o que no es arreglo: no exporta y avisa. */
static void test_json_invalido_o_no_arreglo_no_exporta(void)
{
    escribir_recordatorios("{ esto no es json");

    (void)mono_guion(exportar_recordatorios_csv, "");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay recordatorios para exportar.") != NULL);
    TEST_ASSERT_FALSE(exportado_existe("recordatorios.csv"));

    escribir_recordatorios("{\"id\":1,\"fecha\":\"2025-01-01\"}");

    (void)mono_guion(exportar_recordatorios_txt, "");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay recordatorios para exportar.") != NULL);
    TEST_ASSERT_FALSE(exportado_existe("recordatorios.txt"));
}

/* Elementos no objeto y objeto sin campos: filas vacias con id = indice + 1. */
static void test_elementos_no_objeto_y_objeto_vacio(void)
{
    char *contenido;

    escribir_recordatorios("[1,\"texto\",{},{\"id\":10,\"nota\":\"N\",\"tematica\":\"T\"}]");
    exportar_recordatorios_csv();

    contenido = leer_exportado("recordatorios.csv");
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("id,fecha,tematica,nota\n"
                             "1,,,\n"
                             "2,,,\n"
                             "3,,,\n"
                             "10,,T,N\n",
                             contenido);
    free(contenido);
}

int main(void)
{
    if (!entorno_abrir("export_recordatorios_flujos"))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_csv_recordatorio_sin_fecha);
    RUN_TEST(test_csv_fecha_presente_e_id_autogenerado);
    RUN_TEST(test_csv_fecha_no_textual_usa_fallback);
    RUN_TEST(test_txt_formato_esperado);
    RUN_TEST(test_json_formato_esperado);
    RUN_TEST(test_json_multiples_con_id_autogenerado);
    RUN_TEST(test_html_genera_tabla_con_fila);
    RUN_TEST(test_sin_archivo_no_exporta);
    RUN_TEST(test_json_invalido_o_no_arreglo_no_exporta);
    RUN_TEST(test_elementos_no_objeto_y_objeto_vacio);
    int fallos = UNITY_END();

    entorno_cerrar();
    return fallos;
}
