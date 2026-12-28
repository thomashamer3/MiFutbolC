/* estadisticas_canchas.c por dentro: un texto nulo se muestra vacio. */
#include "helpers/entorno.h"
#include "mocks/mock_memoria.h"

#include "../../estadisticas_canchas.c" // NOSONAR: es la forma de llegar a sus funciones static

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

static void test_texto_nulo(void)
{
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_TRUE(cancha_stats_abrir(&stmt, "SELECT NULL, 'Norte'"));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    TEST_ASSERT_EQUAL_STRING("", cancha_stats_texto(stmt, 0));
    TEST_ASSERT_EQUAL_STRING("Norte", cancha_stats_texto(stmt, 1));
    sqlite3_finalize(stmt);
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_estadisticas_canchas"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_texto_nulo);
    entorno_cerrar();
    return UNITY_END();
}
