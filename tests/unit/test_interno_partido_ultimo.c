/* partido_ultimo.c por dentro: el tiempo transcurrido y sus fechas limite. */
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
#include <time.h>
static time_t g_ahora;

static time_t falso_time(time_t *destino)
{
    return FALLA(time) ? g_ahora : time(destino);
}

static time_t falso_mktime(struct tm *t)
{
    return FALLA(mktime) ? (time_t)-1 : mktime(t);
}

#define time falso_time
#define mktime falso_mktime
#include "../../partido_ultimo.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef time
#undef mktime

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

/* La consola agrega retornos de carro que no importan para comparar lineas. */
static const char *salida(void)
{
    static char t[16384];
    size_t n = 0;
    for (const char *p = mono_salida(); *p && n + 1 < sizeof(t); p++)
    {
        if (*p != '\r')
        {
            t[n++] = *p;
        }
    }
    t[n] = '\0';
    return t;
}


static struct tm fecha(int anio, int mes, int dia, int hora, int minuto)
{
    struct tm t = {0};
    t.tm_year = anio - 1900;
    t.tm_mon = mes - 1;
    t.tm_mday = dia;
    t.tm_hour = hora;
    t.tm_min = minuto;
    t.tm_isdst = -1;
    return t;
}

static int dias(int anio, int mes)
{
    int d = 0;
    dias_del_mes_anio(anio, mes, &d);
    return d;
}

static void test_dias_de_cada_mes(void)
{
    dias_del_mes_anio(2025, 1, NULL);
    TEST_ASSERT_EQUAL_INT(30, dias(2025, 0));
    TEST_ASSERT_EQUAL_INT(30, dias(2025, 13));
    TEST_ASSERT_EQUAL_INT(31, dias(2025, 1));
    TEST_ASSERT_EQUAL_INT(31, dias(2025, 12));
    TEST_ASSERT_EQUAL_INT(29, dias(2024, 2));
    TEST_ASSERT_EQUAL_INT(29, dias(2000, 2));
    TEST_ASSERT_EQUAL_INT(28, dias(2100, 2));
    TEST_ASSERT_EQUAL_INT(28, dias(2025, 2));
    TEST_ASSERT_EQUAL_INT(31, dias(2024, 3));
}

static void test_en_enero_se_toman_los_dias_de_diciembre(void)
{
    struct tm desde = fecha(2024, 12, 20, 10, 0);
    struct tm hasta = fecha(2025, 1, 5, 10, 0);
    TiempoTranscurrido t = calcular_tiempo_transcurrido(&desde, &hasta);
    TEST_ASSERT_EQUAL_INT(0, t.anios);
    TEST_ASSERT_EQUAL_INT(0, t.meses);
    TEST_ASSERT_EQUAL_INT(16, t.dias);
    desde = fecha(2025, 1, 20, 10, 0);
    hasta = fecha(2025, 3, 5, 10, 0);
    t = calcular_tiempo_transcurrido(&desde, &hasta);
    TEST_ASSERT_EQUAL_INT(1, t.meses);
    TEST_ASSERT_EQUAL_INT(13, t.dias);
}

static void test_una_unidad_va_en_singular(void)
{
    struct tm ahora = fecha(2025, 6, 15, 12, 30);
    g_ahora = mktime(&ahora);
    g_falla = "time";
    char b[160];
    TEST_ASSERT_EQUAL_INT(1, formatear_tiempo_transcurrido(2024, 5, 14, 11, 29, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("1 anio, 1 mes, 1 dia, 1 hora y 1 minuto", b);
    TEST_ASSERT_EQUAL_INT(1, formatear_tiempo_transcurrido(2025, 6, 15, 12, 30, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("0 anios, 0 meses, 0 dias, 0 horas y 0 minutos", b);
    TEST_ASSERT_EQUAL_INT(0, formatear_tiempo_transcurrido(2025, 6, 15, 12, 31, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("", b);
}

static void test_sin_lugar_o_sin_fecha_calculable(void)
{
    char b[8] = "antes";
    TEST_ASSERT_EQUAL_INT(0, formatear_tiempo_transcurrido(2020, 1, 1, 0, 0, NULL, 8));
    TEST_ASSERT_EQUAL_INT(0, formatear_tiempo_transcurrido(2020, 1, 1, 0, 0, b, 0));
    TEST_ASSERT_EQUAL_STRING("antes", b);
    g_falla = "mktime";
    TEST_ASSERT_EQUAL_INT(0, formatear_tiempo_transcurrido(2020, 1, 1, 0, 0, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("", b);
}

static void ver(void)
{
    ultimo_partido();
}

static void test_fecha_futura_o_ilegible(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(1, 1, '2999-01-01 10:00', 0, 0, 1)");
    mono_guion(ver, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "el partido aun no se jugo"));
    entorno_sql("UPDATE partido SET fecha_hora = 'sin fecha'");
    mono_guion(ver, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Partido ID: 1"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Tiempo transcurrido"));
}

int main(void)
{
    if (!entorno_abrir("interno_partido_ultimo"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_dias_de_cada_mes);
    RUN_TEST(test_en_enero_se_toman_los_dias_de_diciembre);
    RUN_TEST(test_una_unidad_va_en_singular);
    RUN_TEST(test_sin_lugar_o_sin_fecha_calculable);
    RUN_TEST(test_fecha_futura_o_ilegible);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
