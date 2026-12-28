/* estadisticas_anio.c por dentro: comparar años con datos que faltan. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"

#include "../../estadisticas_anio.c" // NOSONAR: es la forma de llegar a sus funciones static

static ResumenGeneral g_a;
static ResumenGeneral g_b;
static int g_anio_a;
static int g_anio_b;
static double g_va;
static double g_vb;

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    memset(&g_a, 0, sizeof(g_a));
    memset(&g_b, 0, sizeof(g_b));
    g_anio_a = 2000;
    g_anio_b = 2001;
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void fila(void)
{
    fila_comparacion("Goles", g_va, g_vb, 0, "");
}

static const char *comparar_valores(double a, double b)
{
    g_va = a;
    g_vb = b;
    mono_guion(fila, "");
    return mono_salida();
}

static void test_la_diferencia_solo_sale_con_los_dos_valores(void)
{
    TEST_ASSERT_NOT_NULL(strstr(comparar_valores(0, 0), "+0"));
    TEST_ASSERT_NOT_NULL(strstr(comparar_valores(5, 2), "-3"));
    TEST_ASSERT_NULL(strstr(comparar_valores(5, -1), "-6"));
    TEST_ASSERT_NULL(strstr(comparar_valores(-1, 5), "+6"));
}

static void comparacion(void)
{
    mostrar_comparacion(g_anio_a, &g_a, g_anio_b, &g_b);
}

/* La linea de la tabla que empieza con ese nombre. */
static const char *linea(const char *nombre)
{
    static char copia[200];
    char buscado[40];
    snprintf(buscado, sizeof(buscado), "  %s ", nombre);
    const char *p = strstr(mono_salida(), buscado);
    TEST_ASSERT_NOT_NULL(p);
    snprintf(copia, sizeof(copia), "%.*s", (int)strcspn(p, "\r\n"), p);
    return copia;
}

static void test_un_anio_sin_resultados_ni_rendimiento_no_se_compara(void)
{
    g_a.totales.con_resultado = 1;
    g_a.totales.efectividad_pct = 50;
    g_a.promedios.con_rendimiento = 1;
    g_a.promedios.rendimiento_prom = 7;
    mono_guion(comparacion, "");
    TEST_ASSERT_NOT_NULL(strstr(linea("Efectividad"), "50.0%"));
    TEST_ASSERT_NULL(strstr(linea("Efectividad"), "-50.0"));
    TEST_ASSERT_NOT_NULL(strstr(linea("Rendimiento"), "7.0"));
    TEST_ASSERT_NULL(strstr(linea("Rendimiento"), "-7.0"));

    g_b = g_a;
    memset(&g_a, 0, sizeof(g_a));
    mono_guion(comparacion, "");
    TEST_ASSERT_NULL(strstr(linea("Efectividad"), "+50.0"));
    TEST_ASSERT_NULL(strstr(linea("Rendimiento"), "+7.0"));
}

static void test_avisa_si_alguno_de_los_dos_es_el_anio_en_curso(void)
{
    int actual = resumen_anio_anio_actual();
    mono_guion(comparacion, "");
    TEST_ASSERT_FALSE(contiene("todavia esta en curso"));
    g_anio_a = actual;
    g_anio_b = actual + 1;
    mono_guion(comparacion, "");
    TEST_ASSERT_TRUE(contiene("todavia esta en curso"));
    g_anio_a = actual - 1;
    g_anio_b = actual;
    mono_guion(comparacion, "");
    TEST_ASSERT_TRUE(contiene("todavia esta en curso"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_estadisticas_anio"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_la_diferencia_solo_sale_con_los_dos_valores);
    RUN_TEST(test_un_anio_sin_resultados_ni_rendimiento_no_se_compara);
    RUN_TEST(test_avisa_si_alguno_de_los_dos_es_el_anio_en_curso);
    entorno_cerrar();
    return UNITY_END();
}
