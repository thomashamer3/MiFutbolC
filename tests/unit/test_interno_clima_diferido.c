/* clima_diferido.c por dentro: descartes, lanzamiento, sondeo y aplicacion, sin lanzar curl. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "mocks/mock_base.h"
#include "settings.h"
#include "utils.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static time_t g_ahora;

static time_t falso_time(time_t *t)
{
    time_t ahora = g_ahora ? g_ahora : time(NULL);
    if (t)
    {
        *t = ahora;
    }
    return ahora;
}

static time_t falso_mktime(struct tm *t)
{
    return FALLA(mktime) ? (time_t)-1 : mktime(t);
}

static void *falso_realloc(void *p, size_t tam)
{
    return FALLA(realloc) ? NULL : realloc(p, tam);
}

static AppSettings g_ajustes;

static AppSettings *falso_settings_get(void)
{
    return &g_ajustes;
}

/* El curl sin lanzar ningun proceso. */
static int g_puede_iniciar;
static int g_iniciadas;
static int g_terminadas;
static int g_estado;
static int g_codigo;
static char g_ruta_curl[1024];
static char g_url[1600];

static int falso_ruta_temporal(char *ruta, size_t tam)
{
    return FALLA(app_ruta_temporal) ? 0 : app_ruta_temporal(ruta, tam);
}

static int falso_proceso_iniciar(const char *const argv[], const AppProceso *p)
{
    (void)p;
    g_iniciadas++;
    for (int i = 0; argv[i] && argv[i + 1]; i++)
    {
        if (strcmp(argv[i], "-o") == 0)
        {
            snprintf(g_ruta_curl, sizeof(g_ruta_curl), "%s", argv[i + 1]);
            snprintf(g_url, sizeof(g_url), "%s", argv[i + 2]);
        }
    }
    return g_puede_iniciar;
}

static int falso_proceso_estado(const AppProceso *p, int *codigo)
{
    (void)p;
    *codigo = g_codigo;
    return g_estado;
}

static void falso_proceso_terminar(const AppProceso *p)
{
    (void)p;
    g_terminadas++;
}

#define time falso_time
#define mktime falso_mktime
#define realloc falso_realloc
#define settings_get falso_settings_get
#define app_ruta_temporal falso_ruta_temporal
#define app_proceso_iniciar falso_proceso_iniciar
#define app_proceso_estado falso_proceso_estado
#define app_proceso_terminar falso_proceso_terminar
#include "../../clima_diferido.c"
#undef time
#undef mktime
#undef realloc

#define SOL "{\"daily\":{\"sunrise\":[\"2020-03-10T06:30\"],\"sunset\":[\"2020-03-10T19:00\"]}," \
    "\"hourly\":{\"temperature_2m\":[20,22]}}"
#define FECHA "2020-03-10 10:00"

static void cancha(int id, const char *latitud, const char *longitud)
{
    char sql[256];
    snprintf(sql, sizeof(sql), "INSERT INTO cancha (id, nombre, latitud, longitud) VALUES (%d, 'C%d', "
             "%s, %s)", id, id, latitud, longitud);
    entorno_sql(sql);
}

static void partido(int id, int cancha_id, const char *fecha)
{
    char sql[320];
    snprintf(sql, sizeof(sql), "INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
             "camiseta_id, dia) VALUES (%d, %d, '%s', 0, 0, 1, 9)", id, cancha_id, fecha);
    entorno_sql(sql);
}

static void pendiente(int id)
{
    char sql[128];
    snprintf(sql, sizeof(sql), "INSERT INTO partido_clima_pendiente (partido_id) VALUES (%d)", id);
    entorno_sql(sql);
}

static long long pendientes(void)
{
    return entorno_entero("SELECT COUNT(*) FROM partido_clima_pendiente");
}

static long long intentos(void)
{
    return entorno_entero("SELECT intentos FROM partido_clima_pendiente");
}

static ClimaTrabajo trabajo(long long id, const char *fecha)
{
    ClimaTrabajo t = {.partido_id = id, .cancha_id = 1, .anio = 2020, .mes = 3, .dia = 10,
                      .hora = 10};
    snprintf(t.fecha_hora, sizeof(t.fecha_hora), "%s", fecha);
    return t;
}

/* Un partido con cancha ubicada y pendiente de clima. */
static void uno_pendiente(void)
{
    cancha(1, "-34.6", "-58.4");
    partido(1, 1, FECHA);
    pendiente(1);
}

void setUp(void)
{
    g_falla = NULL;
    g_ahora = 0;
    g_puede_iniciar = 1;
    g_iniciadas = 0;
    g_terminadas = 0;
    g_estado = 0;
    g_codigo = 0;
    g_ajustes.mode = MODE_ADVANCED;
    clima_diferido_finalizar();
    TEST_ASSERT_TRUE(entorno_base_limpia());
    TEST_ASSERT_TRUE(asegurar_tabla());
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'R')");
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar_sql(NULL);
    clima_diferido_finalizar();
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_sin_base_no_hace_nada(void)
{
    uno_pendiente();
    sqlite3 *real = db;
    db = NULL;
    int tabla = asegurar_tabla();
    int coordenadas = clima_diferido_cancha_tiene_coordenadas(1);
    clima_diferido_procesar();
    db = real;
    TEST_ASSERT_EQUAL_INT(0, tabla);
    TEST_ASSERT_EQUAL_INT(0, coordenadas);
    TEST_ASSERT_EQUAL_INT(0, g_iniciadas);
    TEST_ASSERT_EQUAL_INT(1, clima_diferido_cancha_tiene_coordenadas(1));
    mock_base_fallar_sql("SELECT latitud");
    TEST_ASSERT_EQUAL_INT(0, clima_diferido_cancha_tiene_coordenadas(1));
}

static void test_sin_memoria_no_se_marca_el_intento(void)
{
    g_falla = "realloc";
    marcar_intentado(5);
    TEST_ASSERT_EQUAL_INT(0, ya_intentado(5));
    g_falla = NULL;
    /* Al llenarse el primer bloque crece sin perder los anteriores. */
    for (int i = 1; i <= 17; i++)
    {
        marcar_intentado(i);
    }
    TEST_ASSERT_EQUAL_INT(17, (int)g_intentados_cant);
    TEST_ASSERT_EQUAL_INT(32, (int)g_intentados_cap);
    TEST_ASSERT_EQUAL_INT(1, ya_intentado(1));
}

static void test_fecha_reciente_hasta_catorce_dias(void)
{
    struct tm mediodia = {.tm_year = 120, .tm_mon = 2, .tm_mday = 24, .tm_hour = 12,
                          .tm_isdst = -1};
    g_ahora = mktime(&mediodia);
    TEST_ASSERT_EQUAL_INT(0, es_fecha_reciente(2020, 3, 10));
    TEST_ASSERT_EQUAL_INT(1, es_fecha_reciente(2020, 3, 11));
    g_falla = "mktime";
    TEST_ASSERT_EQUAL_INT(0, es_fecha_reciente(2020, 3, 11));
}

static void test_un_fallo_que_no_se_puede_anotar_no_suma(void)
{
    uno_pendiente();
    mock_base_fallar_sql("SET intentos = intentos + 1");
    registrar_fallo(1, 2020, 3, 10, "x");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, intentos());
    registrar_fallo(1, 2020, 3, 10, "x");
    TEST_ASSERT_EQUAL_INT(1, intentos());
}

static void test_franja_del_dia_segun_el_sol(void)
{
    OpenMeteoResult r = {.has_sun_data = 0, .sunrise_hour = 6, .sunrise_minute = 30,
                         .sunset_hour = 19};
    TEST_ASSERT_EQUAL_INT(0, calcular_franja_horaria(10, 0, &r));
    r.has_sun_data = 1;
    static const int casos[][3] = {{6, 29, 1},  {6, 30, 2},  {11, 59, 2}, {12, 0, 3},
                                   {14, 59, 3}, {15, 0, 4},  {17, 59, 4}, {18, 0, 5},
                                   {19, 59, 5}, {20, 0, 6}};
    for (int i = 0; i < 10; i++)
    {
        TEST_ASSERT_EQUAL_INT(casos[i][2], calcular_franja_horaria(casos[i][0], casos[i][1], &r));
    }
}

static void test_un_partido_que_cambio_no_es_el_mismo(void)
{
    uno_pendiente();
    ClimaTrabajo t = trabajo(1, FECHA);
    TEST_ASSERT_EQUAL_INT(1, partido_sigue_igual(&t));
    t.cancha_id = 2;
    TEST_ASSERT_EQUAL_INT(0, partido_sigue_igual(&t));
    t = trabajo(1, "2020-03-10 11:00");
    TEST_ASSERT_EQUAL_INT(0, partido_sigue_igual(&t));
    t = trabajo(99, FECHA);
    TEST_ASSERT_EQUAL_INT(0, partido_sigue_igual(&t));
    t = trabajo(1, FECHA);
    mock_base_fallar_sql("SELECT cancha_id, fecha_hora");
    TEST_ASSERT_EQUAL_INT(0, partido_sigue_igual(&t));
    mock_base_fallar_sql(NULL);
    entorno_sql("DROP TABLE partido");
    entorno_sql("CREATE TABLE partido (id, cancha_id, fecha_hora)");
    entorno_sql("INSERT INTO partido VALUES (1, 1, NULL)");
    TEST_ASSERT_EQUAL_INT(0, partido_sigue_igual(&t));
}

static void aplicar(const char *respuesta, int codigo)
{
    ClimaTrabajo t = trabajo(1, FECHA);
    t.codigo_salida = codigo;
    snprintf(t.ruta, sizeof(t.ruta), "respuesta.json");
    entorno_escribir(t.ruta, respuesta, strlen(respuesta));
    aplicar_resultado(&t);
}

static void test_la_respuesta_se_guarda_con_su_franja(void)
{
    uno_pendiente();
    aplicar(SOL, 0);
    TEST_ASSERT_EQUAL_INT(21, entorno_entero("SELECT temperatura_c FROM partido"));
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT dia FROM partido"));
    TEST_ASSERT_EQUAL_INT(0, pendientes());
}

static void test_sin_datos_de_sol_se_conserva_la_franja(void)
{
    uno_pendiente();
    aplicar("{\"hourly\":{\"temperature_2m\":[20]}}", 0);
    TEST_ASSERT_EQUAL_INT(20, entorno_entero("SELECT temperatura_c FROM partido"));
    TEST_ASSERT_EQUAL_INT(9, entorno_entero("SELECT dia FROM partido"));
}

static void test_si_no_se_puede_guardar_queda_pendiente(void)
{
    uno_pendiente();
    mock_base_fallar_sql("UPDATE partido SET temperatura_c");
    aplicar(SOL, 0);
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(1, pendientes());
    entorno_sql("CREATE TRIGGER t BEFORE UPDATE ON partido BEGIN SELECT RAISE(ABORT, 'no'); END");
    aplicar(SOL, 0);
    TEST_ASSERT_EQUAL_INT(1, pendientes());
    TEST_ASSERT_EQUAL_INT(0, intentos());
}

static void test_limpiar_el_trabajo_borra_su_archivo(void)
{
    entorno_escribir("resto.tmp", "x", 1);
    g_trabajo.activo = 1;
    g_trabajo.terminado = 1;
    snprintf(g_trabajo.ruta, sizeof(g_trabajo.ruta), "resto.tmp");
    limpiar_trabajo();
    TEST_ASSERT_NULL(entorno_leer("resto.tmp", NULL));
    TEST_ASSERT_EQUAL_INT(0, g_trabajo.activo);
}

static long long siguiente(void)
{
    ClimaTrabajo t = {0};
    double lat = 0;
    double lon = 0;
    return buscar_siguiente(&t, &lat, &lon) ? t.partido_id : 0;
}

static void test_se_descartan_los_que_no_se_pueden_consultar(void)
{
    cancha(1, "NULL", "1");
    cancha(2, "1", "NULL");
    cancha(3, "0", "0");
    cancha(4, "0", "5");
    partido(1, 1, FECHA);
    partido(2, 2, FECHA);
    partido(3, 3, FECHA);
    partido(4, 4, "sin fecha");
    partido(5, 4, FECHA);
    entorno_sql("UPDATE partido SET temperatura_c = 3 WHERE id = 5");
    partido(6, 4, FECHA);
    for (int i = 1; i <= 6; i++)
    {
        pendiente(i);
    }
    TEST_ASSERT_EQUAL_INT(6, siguiente());
    TEST_ASSERT_EQUAL_INT(1, pendientes());
}

static void test_una_fecha_ilegible_por_ser_nula_se_descarta(void)
{
    cancha(1, "1", "1");
    entorno_sql("DROP TABLE partido");
    entorno_sql("CREATE TABLE partido (id, cancha_id, fecha_hora, temperatura_c)");
    entorno_sql("INSERT INTO partido VALUES (1, 1, NULL, NULL)");
    pendiente(1);
    TEST_ASSERT_EQUAL_INT(0, siguiente());
    TEST_ASSERT_EQUAL_INT(0, pendientes());
}

static void test_se_descartan_como_mucho_32_por_vez(void)
{
    for (int i = 1; i <= 33; i++)
    {
        pendiente(i);
    }
    TEST_ASSERT_EQUAL_INT(0, siguiente());
    TEST_ASSERT_EQUAL_INT(1, pendientes());
}

static void test_un_partido_futuro_espera_sin_gastar_intentos(void)
{
    cancha(1, "1", "1");
    partido(1, 1, "2099-01-01 10:00");
    pendiente(1);
    clima_diferido_procesar();
    TEST_ASSERT_EQUAL_INT(0, g_iniciadas);
    TEST_ASSERT_EQUAL_INT(1, ya_intentado(1));
    TEST_ASSERT_EQUAL_INT(0, intentos());
}

static void test_coordenadas_fuera_de_rango_no_se_reintentan(void)
{
    cancha(1, "100", "1");
    partido(1, 1, FECHA);
    pendiente(1);
    clima_diferido_procesar();
    TEST_ASSERT_EQUAL_INT(0, g_iniciadas);
    TEST_ASSERT_EQUAL_INT(0, pendientes());
}

static void test_sin_archivo_temporal_o_sin_curl_suma_un_intento(void)
{
    uno_pendiente();
    g_falla = "app_ruta_temporal";
    clima_diferido_procesar();
    TEST_ASSERT_EQUAL_INT(0, g_iniciadas);
    TEST_ASSERT_EQUAL_INT(1, intentos());
    g_falla = NULL;

    clima_diferido_finalizar();
    g_puede_iniciar = 0;
    clima_diferido_procesar();
    TEST_ASSERT_EQUAL_INT(1, g_iniciadas);
    TEST_ASSERT_EQUAL_INT(2, intentos());
    TEST_ASSERT_EQUAL_INT(0, g_trabajo.activo);
}

static void test_consulta_completa(void)
{
    uno_pendiente();
    clima_diferido_procesar();
    TEST_ASSERT_EQUAL_INT(1, g_trabajo.activo);
    TEST_ASSERT_NOT_NULL(strstr(g_url, "latitude=-34.600000&longitude=-58.400000"));

    /* Sigue corriendo: no se lanza otra ni se toca nada. */
    clima_diferido_procesar();
    TEST_ASSERT_EQUAL_INT(1, g_iniciadas);
    TEST_ASSERT_EQUAL_INT(1, g_trabajo.activo);

    entorno_escribir(g_ruta_curl, SOL, strlen(SOL));
    g_estado = 1;
    /* Con una transaccion ajena abierta se posterga. */
    entorno_sql("BEGIN");
    clima_diferido_procesar();
    int sigue = g_trabajo.activo && g_trabajo.terminado;
    entorno_sql("ROLLBACK");
    TEST_ASSERT_TRUE(sigue);
    TEST_ASSERT_EQUAL_INT(1, pendientes());

    clima_diferido_procesar();
    TEST_ASSERT_EQUAL_INT(21, entorno_entero("SELECT temperatura_c FROM partido"));
    TEST_ASSERT_EQUAL_INT(0, pendientes());
    TEST_ASSERT_EQUAL_INT(0, g_trabajo.activo);
}

static void test_no_se_lanza_dentro_de_una_transaccion(void)
{
    uno_pendiente();
    entorno_sql("BEGIN");
    clima_diferido_procesar();
    entorno_sql("ROLLBACK");
    TEST_ASSERT_EQUAL_INT(0, g_iniciadas);
}

static void test_un_curl_que_no_se_puede_esperar_suma_un_intento(void)
{
    uno_pendiente();
    clima_diferido_procesar();
    g_estado = -1;
    g_codigo = 0;
    entorno_escribir(g_ruta_curl, SOL, strlen(SOL));
    clima_diferido_procesar();
    TEST_ASSERT_EQUAL_INT(1, intentos());
    TEST_ASSERT_EQUAL_INT(0, g_trabajo.activo);
}

static void test_un_curl_colgado_se_corta_pasado_el_minuto(void)
{
    g_ahora = time(NULL);
    uno_pendiente();
    clima_diferido_procesar();
    g_ahora += CLIMA_TIMEOUT_SEG;
    clima_diferido_procesar();
    TEST_ASSERT_EQUAL_INT(0, g_terminadas);
    g_ahora += 1;
    clima_diferido_procesar();
    TEST_ASSERT_EQUAL_INT(1, g_terminadas);
    TEST_ASSERT_EQUAL_INT(1, intentos());
    TEST_ASSERT_EQUAL_INT(0, g_trabajo.activo);
}

static void test_al_salir_se_corta_solo_lo_que_sigue_corriendo(void)
{
    uno_pendiente();
    clima_diferido_procesar();
    clima_diferido_finalizar();
    TEST_ASSERT_EQUAL_INT(1, g_terminadas);
    TEST_ASSERT_EQUAL_INT(1, pendientes());
    TEST_ASSERT_EQUAL_INT(0, (int)g_intentados_cant);

    clima_diferido_procesar();
    g_trabajo.terminado = 1;
    clima_diferido_finalizar();
    TEST_ASSERT_EQUAL_INT(1, g_terminadas);
}

static void test_ganchos_de_prueba_con_datos_invalidos(void)
{
    uno_pendiente();
    TEST_ASSERT_EQUAL_INT(1, clima_diferido_test_buscar_siguiente());
    mock_base_fallar_sql("CREATE TABLE IF NOT EXISTS partido_clima_pendiente");
    TEST_ASSERT_EQUAL_INT(0, clima_diferido_test_buscar_siguiente());
    mock_base_fallar_sql(NULL);
    entorno_escribir("respuesta.json", SOL, strlen(SOL));
    clima_diferido_test_aplicar_archivo(1, 1, "sin fecha", "respuesta.json", 0);
    TEST_ASSERT_EQUAL_INT(0, intentos());
    TEST_ASSERT_EQUAL_INT(1, pendientes());
}

int main(void)
{
    if (!entorno_abrir("interno_clima_diferido"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sin_base_no_hace_nada);
    RUN_TEST(test_sin_memoria_no_se_marca_el_intento);
    RUN_TEST(test_fecha_reciente_hasta_catorce_dias);
    RUN_TEST(test_un_fallo_que_no_se_puede_anotar_no_suma);
    RUN_TEST(test_franja_del_dia_segun_el_sol);
    RUN_TEST(test_un_partido_que_cambio_no_es_el_mismo);
    RUN_TEST(test_la_respuesta_se_guarda_con_su_franja);
    RUN_TEST(test_sin_datos_de_sol_se_conserva_la_franja);
    RUN_TEST(test_si_no_se_puede_guardar_queda_pendiente);
    RUN_TEST(test_limpiar_el_trabajo_borra_su_archivo);
    RUN_TEST(test_se_descartan_los_que_no_se_pueden_consultar);
    RUN_TEST(test_una_fecha_ilegible_por_ser_nula_se_descarta);
    RUN_TEST(test_se_descartan_como_mucho_32_por_vez);
    RUN_TEST(test_un_partido_futuro_espera_sin_gastar_intentos);
    RUN_TEST(test_coordenadas_fuera_de_rango_no_se_reintentan);
    RUN_TEST(test_sin_archivo_temporal_o_sin_curl_suma_un_intento);
    RUN_TEST(test_consulta_completa);
    RUN_TEST(test_no_se_lanza_dentro_de_una_transaccion);
    RUN_TEST(test_un_curl_que_no_se_puede_esperar_suma_un_intento);
    RUN_TEST(test_un_curl_colgado_se_corta_pasado_el_minuto);
    RUN_TEST(test_al_salir_se_corta_solo_lo_que_sigue_corriendo);
    RUN_TEST(test_ganchos_de_prueba_con_datos_invalidos);
    entorno_cerrar();
    return UNITY_END();
}
