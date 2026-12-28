/* posiciones.c: la tabla global suma puntos y porcentajes por año. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"

#include "../../posiciones.c" // NOSONAR: mismo patron que los demas test_interno

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_puntos_diferencia_y_porcentaje(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "resultado, goles_en_contra) VALUES"
                "(1, 1, '02/01/2026 10:00', 3, 0, 1, 1, 1),"
                "(2, 1, '03/01/2026 10:00', 1, 0, 1, 2, 1),"
                "(3, 1, '04/01/2026 10:00', 0, 0, 1, 3, 4),"
                "(4, 1, '05/01/2026 10:00', 9, 0, 1, 0, 9)");
    mono_guion(mostrar_tabla_posiciones_global, "\n");
    const char *s = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(s, "Partidos Totales            3"));
    TEST_ASSERT_NOT_NULL(strstr(s, "Puntos (Pts)                4"));
    TEST_ASSERT_NOT_NULL(strstr(s, "Diferencia (DG)            -2"));
    TEST_ASSERT_NOT_NULL(strstr(s, "Tasa de Victoria           33.3%"));
    TEST_ASSERT_NOT_NULL(strstr(s, "2026 |   3 |   1 |   1 |   1 |   4 |   6 |   -2 |   33%"));
}

static void test_el_anio_sale_de_los_dos_formatos_de_fecha(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "resultado) VALUES(1, 1, '02/01/2026 10:00', 1, 0, 1, 1), "
                "(2, 1, '2026-01-03 10:00', 1, 0, 1, 1)");
    mono_guion(mostrar_tabla_posiciones_global, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "2026 |   2 |   2 |"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_posiciones"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_puntos_diferencia_y_porcentaje);
    RUN_TEST(test_el_anio_sale_de_los_dos_formatos_de_fecha);
    entorno_cerrar();
    return UNITY_END();
}
