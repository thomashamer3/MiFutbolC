/* estadisticas_generales.c por dentro: textos que no entran, columnas de cada tipo y consultas
 * que no se pueden armar. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include <sqlite3.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static int g_escritos;
static int g_columnas;

static int falso_snprintf(char *b, size_t tam, const char *formato, ...) // NOSONAR: misma firma que snprintf
{
    va_list args;
    va_start(args, formato);
    int rc = vsnprintf(b, tam, formato, args); // NOSONAR: el formato es el de la app
    va_end(args);
    return FALLA(snprintf) ? g_escritos : rc;
}

static int falso_sqlite3_column_count(sqlite3_stmt *stmt)
{
    return FALLA(sqlite3_column_count) ? g_columnas : sqlite3_column_count(stmt);
}

#define snprintf falso_snprintf
#define sqlite3_column_count falso_sqlite3_column_count
#include "../../estadisticas_generales.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef snprintf
#undef sqlite3_column_count

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static void partido(int id, int goles, int cansancio)
{
    char sql[300];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
             "cansancio) VALUES(%d, 1, '2026-01-01 10:00', %d, 0, 1, %d)",
             id, goles, cansancio);
    entorno_sql(sql);
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte')");
}

void tearDown(void)
{
    g_falla = NULL;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_largo_con_tope(void)
{
    TEST_ASSERT_EQUAL_size_t(0, estadisticas_generales_strnlen_seguro(NULL, 4));
    TEST_ASSERT_EQUAL_size_t(2, estadisticas_generales_strnlen_seguro("abcd", 2));
    TEST_ASSERT_EQUAL_size_t(4, estadisticas_generales_strnlen_seguro("abcd", 9));
}

static void test_una_columna_de_cada_tipo(void)
{
    char out[64];
    query_to_buf("SELECT 7 UNION ALL SELECT 2.5 UNION ALL SELECT 'hola'", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("7\n2.50\nhola\n", out);
}

static void test_una_fila_que_no_entra_no_se_corta(void)
{
    char out[8];
    query_to_buf("SELECT 1", out, 4);
    TEST_ASSERT_EQUAL_STRING("1\n", out);
    query_to_buf("SELECT 1", out, 3);
    TEST_ASSERT_EQUAL_STRING("", out);
}

static void test_una_consulta_que_no_entra_no_se_ejecuta(void)
{
    static const struct
    {
        void (*funcion)(void);
        const char *titulo;
    } casos[] =
    {
        {mostrar_rendimiento_promedio_por_clima, "Rendimiento Promedio por Clima"},
        {mostrar_goles_por_clima, "Goles por Clima"},
        {mostrar_asistencias_por_clima, "Asistencias por Clima"},
        {mostrar_clima_mejor_rendimiento, "Clima con Mejor Rendimiento"},
        {mostrar_clima_peor_rendimiento, "Clima con Peor Rendimiento"},
        {mostrar_rendimiento_por_nivel_cansancio, "Rendimiento por Nivel de Cansancio"},
        {mostrar_rendimiento_por_estado_animo, "Rendimiento por Estado de Animo"},
        {mostrar_goles_por_estado_animo, "Goles por Estado de Animo"},
        {mostrar_asistencias_por_estado_animo, "Asistencias por Estado de Animo"},
        {mostrar_estado_animo_ideal, "Estado de Animo Ideal"},
    };
    partido(1, 1, 1);
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        const int largos[] = {-1, 1024};
        for (int j = 0; j < 2; j++)
        {
            g_falla = "snprintf";
            g_escritos = largos[j];
            mono_guion(casos[i].funcion, "\n");
            g_falla = NULL;
            TEST_ASSERT_TRUE_MESSAGE(contiene("no se pudo construir la consulta SQL completa"),
                                     casos[i].titulo);
            TEST_ASSERT_FALSE_MESSAGE(contiene(casos[i].titulo), casos[i].titulo);
        }
        /* El ultimo largo que entra. */
        g_falla = "snprintf";
        g_escritos = 1023;
        mono_guion(casos[i].funcion, "\n");
        g_falla = NULL;
        TEST_ASSERT_FALSE_MESSAGE(contiene("no se pudo construir"), casos[i].titulo);
        TEST_ASSERT_TRUE_MESSAGE(contiene(casos[i].titulo), casos[i].titulo);
    }
}

static void test_el_aviso_de_caida_por_cansancio(void)
{
    partido(1, 0, 2);
    partido(2, 1, 2);
    mono_guion(mostrar_goles_cansancio_alto_vs_bajo, "\n");
    TEST_ASSERT_TRUE(contiene(": 1, Caida de Rendimiento"));
    /* Con un gol por partido ya no hay caida. */
    entorno_sql("UPDATE partido SET goles = 1");
    mono_guion(mostrar_goles_cansancio_alto_vs_bajo, "\n");
    TEST_ASSERT_TRUE(contiene(": 2"));
    TEST_ASSERT_FALSE(contiene(": 2, Caida"));
}

static void test_con_menos_de_dos_columnas_no_se_muestra_nada(void)
{
    partido(1, 0, 2);
    g_falla = "sqlite3_column_count";
    g_columnas = 1;
    mono_guion(mostrar_goles_cansancio_alto_vs_bajo, "\n");
    TEST_ASSERT_FALSE(contiene("Bajo                           :"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_estadisticas_generales"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_largo_con_tope);
    RUN_TEST(test_una_columna_de_cada_tipo);
    RUN_TEST(test_una_fila_que_no_entra_no_se_corta);
    RUN_TEST(test_una_consulta_que_no_entra_no_se_ejecuta);
    RUN_TEST(test_el_aviso_de_caida_por_cansancio);
    RUN_TEST(test_con_menos_de_dos_columnas_no_se_muestra_nada);
    entorno_cerrar();
    return UNITY_END();
}
