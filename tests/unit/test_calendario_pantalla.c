/* Pantalla del calendario. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "calendario.h"
#include "compat_port.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* Desde el titulo del mes: el encabezado trae la fecha y la hora, que tambien
 * tienen numeros. */
static const char *grilla(const char *titulo)
{
    const char *desde = strstr(mono_salida(), titulo);
    TEST_ASSERT_NOT_NULL_MESSAGE(desde, titulo);
    return desde;
}

static void febrero_bisiesto(void)
{
    mostrar_calendario_mes(2, 2028);
}

static void febrero_comun(void)
{
    mostrar_calendario_mes(2, 2026);
}

static void test_dias_de_febrero(void)
{
    mono_guion(febrero_bisiesto, "\n");
    TEST_ASSERT_NOT_NULL(strstr(grilla("Febrero 2028"), " 29"));
    mono_guion(febrero_comun, "\n");
    const char *comun = grilla("Febrero 2026");
    TEST_ASSERT_NOT_NULL(strstr(comun, " 28"));
    TEST_ASSERT_NULL(strstr(comun, "29"));
}

int main(void)
{
    if (!entorno_abrir("calendario_pantalla"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_dias_de_febrero);
    entorno_cerrar();
    return UNITY_END();
}
