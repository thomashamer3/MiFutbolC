/* records_rankings.c por dentro: datos nulos, listados con filas y rachas. */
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

#include "../../records_rankings.c" // NOSONAR: es la forma de llegar a sus funciones static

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


static void temporada(void)
{
    mostrar_temporada("T", "SELECT NULL, 1.5, 2");
}

static void test_una_temporada_sin_anio(void)
{
    mono_guion(temporada, "");
    TEST_ASSERT_NOT_NULL(strstr(salida(), "Anio: Desconocido\nRendimiento Promedio: 1.50\nPartidos Jugados: 2"));
}

static void un_partido(int id, int goles)
{
    char sql[200];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
             "VALUES(%d, 1, '2025-01-%02d 10:00', %d, 4, 1)", id, id, goles);
    entorno_sql(sql);
}

static void lista(void)
{
    mostrar_lista_partidos("H", "T", "p.goles > 0", "vacio");
}

static void test_el_listado_cuenta_sus_partidos(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    un_partido(1, 2);
    un_partido(2, 3);
    mono_guion(lista, "\n");
    TEST_ASSERT_NOT_NULL(strstr(salida(), "ID: 2 | Fecha: 2025-01-02 10:00 | Camiseta: Roja | Goles: 3 | Asistencias: 4"));
    TEST_ASSERT_NOT_NULL(strstr(salida(), "Total: 2 partidos"));
    TEST_ASSERT_NULL(strstr(salida(), "vacio"));
}

static void test_una_racha_igual_o_menor_no_reemplaza_a_la_primera(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    const int goles[] = {1, 1, 0, 1, 1};
    for (int i = 0; i < 5; i++)
    {
        un_partido(i + 1, goles[i]);
    }
    RachaInfo r = calcular_mejor_racha(1);
    TEST_ASSERT_EQUAL_INT(2, r.mejor_racha);
    TEST_ASSERT_EQUAL_INT(1, r.inicio_racha);
    TEST_ASSERT_EQUAL_INT(2, r.fin_racha);
}

static void test_fecha_y_nombre_nulos(void)
{
    entorno_sql("CREATE TEMP TABLE camiseta(id INTEGER, nombre TEXT);"
                "INSERT INTO temp.camiseta VALUES(1, NULL);"
                "CREATE TEMP TABLE partido(id INTEGER, fecha_hora TEXT, goles INTEGER, asistencias INTEGER, "
                "rendimiento_general INTEGER, resultado INTEGER, camiseta_id INTEGER, cancha_id INTEGER);"
                "INSERT INTO temp.partido(id, goles, asistencias, rendimiento_general, resultado, camiseta_id) "
                "VALUES(1, 2, 1, 8, 1, 1)");
    mono_guion(mostrar_top5_mejores_partidos, "\n");
    int sin_fecha = strstr(salida(), "1. N/A    2 goles - 1 asistencias    rendimiento 8") != NULL;
    mono_guion(mostrar_ranking_camisetas, "\n");
    entorno_sql("DROP TABLE temp.partido; DROP TABLE temp.camiseta");
    TEST_ASSERT_TRUE(sin_fecha);
    TEST_ASSERT_NOT_NULL(strstr(salida(), "1) Camiseta sin nombre"));
}

int main(void)
{
    if (!entorno_abrir("interno_records_rankings"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_una_temporada_sin_anio);
    RUN_TEST(test_el_listado_cuenta_sus_partidos);
    RUN_TEST(test_una_racha_igual_o_menor_no_reemplaza_a_la_primera);
    RUN_TEST(test_fecha_y_nombre_nulos);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
