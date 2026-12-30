/* estadisticas.c por dentro: al abrir el menu se enciende la IA (en UNIT_TEST no se compila). */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"

#include "entrenador_ia.h"
#include <string.h>

static int g_activaciones;

static void falso_activar_ia_estadisticas(void)
{
    g_activaciones++;
}

#define activar_ia_estadisticas falso_activar_ia_estadisticas
#undef UNIT_TEST // NOSONAR: compila la version de la app, sin los ganchos de prueba
#include "../../estadisticas.c" // NOSONAR: es la forma de compilar la llamada de verdad
#undef activar_ia_estadisticas

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    g_activaciones = 0;
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_abrir_estadisticas_activa_la_ia_una_vez(void)
{
    mono_guion(menu_estadisticas, "0\n");
    TEST_ASSERT_EQUAL_INT(1, g_activaciones);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Filtros Avanzados"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_estadisticas"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_abrir_estadisticas_activa_la_ia_una_vez);
    entorno_cerrar();
    return UNITY_END();
}
