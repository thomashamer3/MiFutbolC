/* export_calendario.c por dentro: recordatorios mal formados, el tope de eventos y la base. */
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
#include "../../export_calendario.c" // NOSONAR: es la forma de llegar a sus funciones static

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


static EventoCalendario g_ev[8];

static void recordatorios(const char *json)
{
    entorno_escribir(recordatorios_ruta(), json, strlen(json));
}

static void test_un_recordatorio_incompleto_queda_con_campos_vacios(void)
{
    TEST_ASSERT_EQUAL_INT(0, procesar_item_recordatorio(NULL, &g_ev[0], 1));
    cJSON *numero = cJSON_CreateNumber(3);
    TEST_ASSERT_EQUAL_INT(0, procesar_item_recordatorio(numero, &g_ev[0], 1));
    cJSON_Delete(numero);
    cJSON *it = cJSON_Parse("{\"fecha\": 5, \"nota\": \"n\", \"id\": \"7\"}");
    strcpy(g_ev[0].fecha, "antes");
    TEST_ASSERT_EQUAL_INT(1, procesar_item_recordatorio(it, &g_ev[0], 41));
    TEST_ASSERT_EQUAL_STRING("", g_ev[0].fecha);
    TEST_ASSERT_EQUAL_STRING("", g_ev[0].titulo);
    TEST_ASSERT_EQUAL_STRING("n", g_ev[0].detalle);
    TEST_ASSERT_EQUAL_STRING("recordatorio", g_ev[0].tipo);
    TEST_ASSERT_EQUAL_INT64(41, g_ev[0].id_origen);
    cJSON *sin_id = cJSON_CreateObject();
    TEST_ASSERT_EQUAL_INT(1, procesar_item_recordatorio(sin_id, &g_ev[0], 12));
    TEST_ASSERT_EQUAL_INT64(12, g_ev[0].id_origen);
    cJSON_Delete(sin_id);
    cJSON_Delete(it);
}

static void test_solo_se_cargan_listas(void)
{
    const char *const malos[] = {"{\"a\": 1}", "no es json"};
    for (int i = 0; i < 2; i++)
    {
        recordatorios(malos[i]);
        TEST_ASSERT_NULL(cargar_json_array_calendario(recordatorios_ruta()));
        TEST_ASSERT_EQUAL_INT(0, cargar_recordatorios(g_ev, 0, 8));
    }
}

static void test_no_se_pasa_del_tope_de_eventos(void)
{
    recordatorios("[1, {\"id\": 1}, {\"id\": 2}, {\"id\": 3}]");
    g_ev[3].id_origen = -5;
    TEST_ASSERT_EQUAL_INT(2, cargar_recordatorios(g_ev, 1, 3));
    TEST_ASSERT_EQUAL_INT64(2, g_ev[2].id_origen);
    TEST_ASSERT_EQUAL_INT64(-5, g_ev[3].id_origen);

    entorno_sql("INSERT INTO partido(cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(1, '2025-01-01 10:00', 1, 0, 1), (1, '2025-01-02 10:00', 1, 0, 1), "
                "(1, '2025-01-03 10:00', 1, 0, 1)");
    TEST_ASSERT_EQUAL_INT(2, cargar_partidos(g_ev, 1, 3));
    TEST_ASSERT_EQUAL_STRING("2025-01-02 10:00", g_ev[2].fecha);
    TEST_ASSERT_EQUAL_INT64(-5, g_ev[3].id_origen);
}

/* La columna no admite NULL en la app; una tabla de otra version si puede traerlo. */
static void test_un_partido_sin_fecha(void)
{
    entorno_sql("CREATE TEMP TABLE partido(id INTEGER, fecha_hora TEXT, goles INTEGER, "
                "asistencias INTEGER, rendimiento_general INTEGER);"
                "INSERT INTO temp.partido(id, goles, asistencias) VALUES(9, 2, 1)");
    strcpy(g_ev[0].fecha, "antes");
    TEST_ASSERT_EQUAL_INT(1, cargar_partidos(g_ev, 0, 8));
    entorno_sql("DROP TABLE temp.partido");
    TEST_ASSERT_EQUAL_STRING("", g_ev[0].fecha);
    TEST_ASSERT_EQUAL_STRING("Partido #9 (2 goles, 1 asistencias)", g_ev[0].titulo);
}

int main(void)
{
    if (!entorno_abrir("interno_export_calendario"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_un_recordatorio_incompleto_queda_con_campos_vacios);
    RUN_TEST(test_solo_se_cargan_listas);
    RUN_TEST(test_no_se_pasa_del_tope_de_eventos);
    RUN_TEST(test_un_partido_sin_fecha);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
