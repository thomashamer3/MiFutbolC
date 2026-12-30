/* openmeteo_client.c por dentro: limites de los parametros y respuestas incompletas, sin red. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"
#include "cJSON.h"
#include "utils.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *falso_cJSON_GetErrorPtr(void)
{
    return FALLA(cJSON_GetErrorPtr) ? NULL : cJSON_GetErrorPtr();
}

static int falso_snprintf(char *b, size_t tam, const char *formato, ...) // NOSONAR: misma firma que snprintf
{
    va_list args;
    va_start(args, formato);
    int rc = vsnprintf(b, tam, formato, args); // NOSONAR: el formato es el de la app
    va_end(args);
    return FALLA(snprintf) && strstr(formato, "latitude=") ? -1 : rc;
}

/* La consulta sin lanzar curl: contesta g_respuesta, o falla si es NULL. */
static const char *g_respuesta;
static int g_consultas;

static int falso_captura(const char *const argv[], char **salida, int *codigo)
{
    (void)argv;
    g_consultas++;
    *codigo = g_respuesta ? 0 : 6;
    *salida = g_respuesta ? strdup(g_respuesta) : NULL;
    return g_respuesta != NULL;
}

#define cJSON_GetErrorPtr falso_cJSON_GetErrorPtr
#define snprintf falso_snprintf
#define app_executar_captura falso_captura
#include "../../openmeteo_client.c"
#undef snprintf

static const OpenMeteoParams BIEN = {.latitud = -34.6, .longitud = -58.4, .anio = 2020, .mes = 3,
                                     .dia = 10};

static const char *g_json;
static OpenMeteoResult g_res;
static int g_ok;

static void interpretar(void)
{
    g_ok = openmeteo_parse(g_json, &g_res);
}

static OpenMeteoParams g_params;

static void consultar(void)
{
    g_ok = openmeteo_fetch(&g_params, &g_res);
}

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    g_falla = NULL;
    g_respuesta = NULL;
    g_consultas = 0;
    g_params = BIEN;
    memset(&g_res, 0, sizeof(g_res));
    openmeteo_set_silencioso(0);
}

void tearDown(void)
{
    g_falla = NULL;
    mock_memoria_fallar(0, 0);
    openmeteo_result_free(&g_res);
}

static void test_el_codigo_mas_repetido_ignora_los_fuera_de_rango(void)
{
    const int codigos[] = {-1, -1, 100, 100, 99};
    TEST_ASSERT_EQUAL_INT(99, weather_code_mode(codigos, 5));
}

static void test_fecha_futura_desde_manana(void)
{
    time_t ahora = time(NULL);
    struct tm hoy;
    localtime_s(&hoy, &ahora);
    OpenMeteoParams p = {.anio = hoy.tm_year + 1900, .mes = hoy.tm_mon + 1, .dia = hoy.tm_mday};
    TEST_ASSERT_EQUAL_INT(0, openmeteo_fecha_es_futura(NULL));
    TEST_ASSERT_EQUAL_INT(0, openmeteo_fecha_es_futura(&p));
    p.dia++;
    TEST_ASSERT_EQUAL_INT(1, openmeteo_fecha_es_futura(&p));
    p.dia--;
    p.mes++;
    p.dia = 1;
    TEST_ASSERT_EQUAL_INT(1, openmeteo_fecha_es_futura(&p));
    p.mes = 1;
    p.anio++;
    TEST_ASSERT_EQUAL_INT(1, openmeteo_fecha_es_futura(&p));
    p = (OpenMeteoParams){.anio = hoy.tm_year + 1900, .mes = hoy.tm_mon, .dia = hoy.tm_mday};
    TEST_ASSERT_EQUAL_INT(0, openmeteo_fecha_es_futura(&p));
    p.anio = hoy.tm_year + 1899;
    p.mes = 12;
    p.dia = 31;
    TEST_ASSERT_EQUAL_INT(0, openmeteo_fecha_es_futura(&p));
}

static void test_limites_de_cada_parametro(void)
{
    static const struct
    {
        OpenMeteoParams p;
        int vale;
    } casos[] =
    {
        {{-90, -180, 1900, 1, 1, 0, 0}, 1}, {{90, 180, 2100, 12, 31, 0, 0}, 1},
        {{-90.1, 0, 2000, 1, 1, 0, 0}, 0},  {{90.1, 0, 2000, 1, 1, 0, 0}, 0},
        {{0, -180.1, 2000, 1, 1, 0, 0}, 0}, {{0, 180.1, 2000, 1, 1, 0, 0}, 0},
        {{0, 0, 1899, 1, 1, 0, 0}, 0},      {{0, 0, 2101, 1, 1, 0, 0}, 0},
        {{0, 0, 2000, 0, 1, 0, 0}, 0},      {{0, 0, 2000, 13, 1, 0, 0}, 0},
        {{0, 0, 2000, 1, 0, 0, 0}, 0},      {{0, 0, 2000, 1, 32, 0, 0}, 0}
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        TEST_ASSERT_EQUAL_INT((int)casos[i].vale, son_parametros_validos(&casos[i].p));
    }
}

static void test_armar_la_url(void)
{
    char url[1536] = "x";
    TEST_ASSERT_EQUAL_INT(0, openmeteo_build_url(&BIEN, NULL, 10));
    TEST_ASSERT_EQUAL_INT(0, openmeteo_build_url(&BIEN, url, 0));
    TEST_ASSERT_EQUAL_STRING("x", url);
    TEST_ASSERT_EQUAL_INT(0, openmeteo_build_url(NULL, url, sizeof(url)));
    TEST_ASSERT_EQUAL_STRING("", url);
    TEST_ASSERT_EQUAL_INT(1, openmeteo_build_url(&BIEN, url, sizeof(url)));
    size_t largo = strlen(url);
    TEST_ASSERT_EQUAL_INT(1, openmeteo_build_url(&BIEN, url, largo + 1));
    TEST_ASSERT_EQUAL_INT(0, openmeteo_build_url(&BIEN, url, largo));
    TEST_ASSERT_EQUAL_STRING("", url);
    g_falla = "snprintf";
    TEST_ASSERT_EQUAL_INT(0, openmeteo_build_url(&BIEN, url, sizeof(url)));
    TEST_ASSERT_EQUAL_STRING("", url);
}

static void test_series_que_no_son_listas(void)
{
    int cuantos = 0;
    TEST_ASSERT_EQUAL_DOUBLE(0.0, acumular_array(NULL, 0, &cuantos));
    cJSON *objeto = cJSON_CreateObject(); // NOSONAR: falso positivo, la asercion anterior no corta la prueba
    TEST_ASSERT_EQUAL_DOUBLE(0.0, acumular_array(objeto, 0, &cuantos));
    TEST_ASSERT_EQUAL_INT(0, cuantos);
    TEST_ASSERT_EQUAL_INT(-1, obtener_codigo_weather(NULL, 0));
    TEST_ASSERT_EQUAL_INT(-1, obtener_codigo_weather(objeto, 0));
    cJSON_Delete(objeto);
    g_json = "{\"hourly\":{\"temperature_2m\":5}}";
    mono_guion(interpretar, "");
    TEST_ASSERT_EQUAL_INT(0, g_ok);
    TEST_ASSERT_TRUE(contiene("'temperature_2m' no encontrado"));
}

static void test_sin_resultado_donde_escribir(void)
{
    openmeteo_result_init(NULL);
    openmeteo_result_free(NULL);
    TEST_ASSERT_EQUAL_INT(0, openmeteo_parse("{}", NULL));
    TEST_ASSERT_EQUAL_INT(0, openmeteo_fetch(NULL, &g_res));
    TEST_ASSERT_EQUAL_INT(0, openmeteo_fetch(&BIEN, NULL));
    TEST_ASSERT_EQUAL_INT(0, g_consultas);
}

static void test_horas_del_sol_mal_formadas(void)
{
    static const char *const malas[] = {"5", "[]", "[5]", "[\"2020-03-10T06:3\"]"};
    int h = -1;
    int m = -1;
    for (int i = 0; i < 4; i++)
    {
        cJSON *arr = cJSON_Parse(malas[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, parse_sun_hora(arr, &h, &m), malas[i]);
        cJSON_Delete(arr);
    }
    TEST_ASSERT_EQUAL_INT(-1, h);
    cJSON *bien = cJSON_Parse("[\"2020-03-10T06:30\"]");
    TEST_ASSERT_EQUAL_INT(1, parse_sun_hora(bien, &h, &m));
    TEST_ASSERT_EQUAL_INT(6, h);
    TEST_ASSERT_EQUAL_INT(30, m);
    cJSON_Delete(bien);
}

static void test_el_sol_hace_falta_entero(void)
{
    OpenMeteoResult r = {0};
    cJSON *medio = cJSON_Parse("{\"daily\":{\"sunrise\":[\"2020-03-10T06:30\"]}}");
    cJSON *nada = cJSON_Parse("{\"daily\":{}}");
    parse_sun_data(NULL, &r);
    parse_sun_data(medio, NULL);
    parse_sun_data(medio, &r);
    parse_sun_data(nada, &r);
    TEST_ASSERT_EQUAL_INT(0, r.has_sun_data);
    cJSON_Delete(medio);
    cJSON_Delete(nada);
}

static void test_json_roto_sin_posicion_del_error(void)
{
    g_falla = "cJSON_GetErrorPtr";
    g_json = "{";
    mono_guion(interpretar, "");
    TEST_ASSERT_EQUAL_INT(0, g_ok);
    TEST_ASSERT_TRUE(contiene("razon desconocida"));
    openmeteo_set_silencioso(1);
    mono_guion(interpretar, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
}

static void test_sin_memoria_no_hay_datos_a_medias(void)
{
    const char *json = "{\"hourly\":{\"temperature_2m\":[20]}}";
    int sin_resultado = 0;
    int sin_texto = 0;
    for (int n = 1; n < 40; n++)
    {
        mock_memoria_fallar(n, 0);
        int ok = openmeteo_parse(json, &g_res);
        long reservas = mock_memoria_reservas();
        mock_memoria_fallar(0, 0);
        if (reservas < n)
        {
            break;
        }
        sin_resultado += !ok;
        sin_texto += ok && !g_res.clima_json;
        if (ok)
        {
            TEST_ASSERT_EQUAL_DOUBLE(20.0, g_res.temp_c);
        }
        openmeteo_result_free(&g_res);
    }
    TEST_ASSERT_GREATER_THAN_INT(0, sin_resultado);
    TEST_ASSERT_GREATER_THAN_INT(0, sin_texto);
}

static void test_no_se_consulta_con_parametros_invalidos_ni_futuros(void)
{
    g_params.latitud = 91;
    mono_guion(consultar, "");
    TEST_ASSERT_EQUAL_INT(0, g_ok);
    g_params = BIEN;
    g_params.anio = 2099;
    mono_guion(consultar, "");
    TEST_ASSERT_EQUAL_INT(0, g_ok);
    TEST_ASSERT_TRUE(contiene("Fecha futura (2099-03-10)"));
    openmeteo_set_silencioso(1);
    mono_guion(consultar, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    g_params = BIEN;
    g_falla = "snprintf";
    mono_guion(consultar, "");
    TEST_ASSERT_EQUAL_INT(0, g_ok);
    TEST_ASSERT_EQUAL_INT(0, g_consultas);
}

static void test_consulta_con_y_sin_respuesta(void)
{
    mono_guion(consultar, "");
    TEST_ASSERT_EQUAL_INT(0, g_ok);
    TEST_ASSERT_TRUE(contiene("exit code 6"));
    openmeteo_set_silencioso(1);
    mono_guion(consultar, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    g_respuesta = "{\"hourly\":{\"temperature_2m\":[20,22]}}";
    mono_guion(consultar, "");
    TEST_ASSERT_EQUAL_INT(1, g_ok);
    TEST_ASSERT_EQUAL_DOUBLE(21.0, g_res.temp_c);
    TEST_ASSERT_EQUAL_INT(3, g_consultas);
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_openmeteo_client"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_el_codigo_mas_repetido_ignora_los_fuera_de_rango);
    RUN_TEST(test_fecha_futura_desde_manana);
    RUN_TEST(test_limites_de_cada_parametro);
    RUN_TEST(test_armar_la_url);
    RUN_TEST(test_series_que_no_son_listas);
    RUN_TEST(test_sin_resultado_donde_escribir);
    RUN_TEST(test_horas_del_sol_mal_formadas);
    RUN_TEST(test_el_sol_hace_falta_entero);
    RUN_TEST(test_json_roto_sin_posicion_del_error);
    RUN_TEST(test_sin_memoria_no_hay_datos_a_medias);
    RUN_TEST(test_no_se_consulta_con_parametros_invalidos_ni_futuros);
    RUN_TEST(test_consulta_con_y_sin_respuesta);
    entorno_cerrar();
    return UNITY_END();
}
