/* filtros.c por dentro: un filtro marcado pero sin valor no filtra. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"

#include "../../filtros.c" // NOSONAR: es la forma de llegar a sus funciones static

static FiltrosBusqueda g_f;
static int g_res;

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    inicializar_filtros(&g_f);
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void aplicar(void)
{
    g_res = aplicar_filtros_partidos(&g_f);
}

static void test_filtros_marcados_sin_valor(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(1, 1, '2026-01-02 10:00', 0, 0, 1), (2, 1, '2026-02-02 10:00', 0, 0, 1)");
    g_f.usar_fecha_desde = 1;
    g_f.usar_fecha_hasta = 1;
    g_f.usar_equipo = 1;
    char sql[2048];
    char condiciones[8][256];
    int cantidad = -1;
    construir_sql_filtros(&g_f, sql, sizeof(sql), condiciones, &cantidad);
    TEST_ASSERT_EQUAL_INT(0, cantidad);
    TEST_ASSERT_NULL(strchr(sql, '?'));
    mono_guion(aplicar, "\n");
    TEST_ASSERT_EQUAL_INT(2, g_res);
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_filtros"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_filtros_marcados_sin_valor);
    entorno_cerrar();
    return UNITY_END();
}
