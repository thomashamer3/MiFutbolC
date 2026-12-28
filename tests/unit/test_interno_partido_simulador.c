/* partido_simulador.c por dentro: sorteo, resumen de jugadores y el tope de once. */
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
#include "random_utils.h"
static int falso_secure_random_bytes(unsigned char *b, size_t n)
{
    return FALLA(secure_random_bytes) ? -1 : secure_random_bytes(b, n);
}

#define secure_random_bytes falso_secure_random_bytes
#include "../../partido_simulador.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef secure_random_bytes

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


static void test_sorteo_sin_rango_o_sin_generador(void)
{
    TEST_ASSERT_EQUAL_INT(0, secure_rand(0));
    TEST_ASSERT_EQUAL_INT(0, secure_rand(-3));
    g_falla = "secure_random_bytes";
    for (int i = 0; i < 20; i++)
    {
        int n = secure_rand(3);
        TEST_ASSERT_TRUE(n >= 0 && n < 3);
    }
}

static Equipo g_local;
static Equipo g_visitante;
static EstadisticasPartido g_est;

static void resultados(void)
{
    mostrar_resultados(&g_local, &g_visitante, &g_est);
}

static void test_solo_se_nombra_a_quien_hizo_gol_o_asistencia(void)
{
    memset(&g_est, 0, sizeof(g_est));
    g_local.num_jugadores = 3;
    g_visitante.num_jugadores = 3;
    const char *const nombres[] = {"Ana", "Beto", "Ciro"};
    for (int i = 0; i < 3; i++)
    {
        snprintf(g_local.jugadores[i].nombre, sizeof(g_local.jugadores[i].nombre), "%sL", nombres[i]);
        snprintf(g_visitante.jugadores[i].nombre, sizeof(g_visitante.jugadores[i].nombre), "%sV", nombres[i]);
    }
    g_est.estadisticas_local[0] = 1;
    g_est.asistencias_local[1] = 1;
    g_est.estadisticas_visitante[0] = 2;
    g_est.asistencias_visitante[1] = 1;
    mono_guion(resultados, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "AnaL (0): 1 Goles, 0 Asistencias"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "BetoL (0): 0 Goles, 1 Asistencias"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "AnaV (0): 2 Goles, 0 Asistencias"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "BetoV (0): 0 Goles, 1 Asistencias"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Ciro"));
}

static void test_no_se_cargan_mas_de_once_jugadores(void)
{
    entorno_sql("INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) VALUES(1, 'E', 0, 3, 11)");
    entorno_sql("WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 12) "
                "INSERT INTO jugador(equipo_id, nombre, numero, posicion, es_capitan) SELECT 1, 'j' || i, i, 0, 0 FROM n");
    struct
    {
        Equipo e;
        char despues[64];
    } caja;
    memset(&caja, 0, sizeof(caja));
    TEST_ASSERT_EQUAL_INT(1, cargar_jugadores_equipo(1, &caja.e));
    TEST_ASSERT_EQUAL_STRING("j11", caja.e.jugadores[10].nombre);
    TEST_ASSERT_EACH_EQUAL_CHAR(0, caja.despues, sizeof(caja.despues));
}

int main(void)
{
    if (!entorno_abrir("interno_partido_simulador"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sorteo_sin_rango_o_sin_generador);
    RUN_TEST(test_solo_se_nombra_a_quien_hizo_gol_o_asistencia);
    RUN_TEST(test_no_se_cargan_mas_de_once_jugadores);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
