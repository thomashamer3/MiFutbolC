/* estadisticas_lesiones.c por dentro: un mes que no existe. */
#include "helpers/entorno.h"
#include "mocks/mock_memoria.h"

#include "../../estadisticas_lesiones.c" // NOSONAR: es la forma de llegar a sus funciones static

void setUp(void)
{
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_nombre_del_mes(void)
{
    TEST_ASSERT_EQUAL_STRING("Enero", mes_a_nombre("01"));
    TEST_ASSERT_EQUAL_STRING("Diciembre", mes_a_nombre("12"));
    TEST_ASSERT_EQUAL_STRING("Desconocido", mes_a_nombre("00"));
    TEST_ASSERT_EQUAL_STRING("Desconocido", mes_a_nombre("13"));
    TEST_ASSERT_EQUAL_STRING("Desconocido", mes_a_nombre(NULL));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_estadisticas_lesiones"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_nombre_del_mes);
    entorno_cerrar();
    return UNITY_END();
}
