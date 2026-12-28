/* tutorial.c por dentro: un paso que no existe no muestra nada ni se queda esperando. */
#include "helpers/entorno.h"
#include "helpers/mono.h"

#include <string.h>

#include "../../tutorial.c"

static int g_paso;

static void mostrar(void)
{
    mostrar_contenido_paso(g_paso);
}

void setUp(void)
{
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    mock_sistema.bloquear = 0;
}

static void test_un_paso_que_no_existe_solo_avisa(void)
{
    static const int fuera[] = {0, TUTORIAL_TOTAL_PASOS + 1};
    for (int i = 0; i < 2; i++)
    {
        g_paso = fuera[i];
        TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(mostrar, ""));
        TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Paso no valido."));
        TEST_ASSERT_NULL(strstr(mono_salida(), "/7:"));
        TEST_ASSERT_NULL(strstr(mono_salida(), "ENTER"));
    }
}

int main(void)
{
    if (!entorno_abrir("interno_tutorial"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_un_paso_que_no_existe_solo_avisa);
    entorno_cerrar();
    return UNITY_END();
}
