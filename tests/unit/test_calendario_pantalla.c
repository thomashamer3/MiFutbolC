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

static void contiene(const char *texto)
{
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(mono_salida(), texto), texto);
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
    contiene("29");
    mono_guion(febrero_comun, "\n");
    contiene("28");
    TEST_ASSERT_NULL(strstr(mono_salida(), "29"));
}

static void test_calendario_abre_en_el_mes_actual(void)
{
    char anio[8];
    time_t ahora = time(NULL);
    struct tm hoy = {0};
    localtime_s(&hoy, &ahora);
    snprintf(anio, sizeof(anio), "%d", hoy.tm_year + 1900);
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(mostrar_calendario, "\n"));
    contiene(anio);
}

int main(void)
{
    if (!entorno_abrir("calendario_pantalla"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_dias_de_febrero);
    RUN_TEST(test_calendario_abre_en_el_mes_actual);
    entorno_cerrar();
    return UNITY_END();
}
