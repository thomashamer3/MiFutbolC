/* busqueda.c por dentro: consola sin Unicode ni emoji, paginas y textos que no se pueden armar. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>

static int g_unicode;
static int g_emoji;

static bool falso_consola_soporta_unicode(void)
{
    return g_unicode;
}

static bool falso_consola_soporta_emoji(void)
{
    return g_emoji;
}

#define consola_soporta_unicode falso_consola_soporta_unicode
#define consola_soporta_emoji falso_consola_soporta_emoji
#include "../../busqueda.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef consola_soporta_unicode
#undef consola_soporta_emoji

static int g_res;

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static void veintiuna_canchas(void)
{
    for (int i = 1; i <= 21; i++)
    {
        char sql[120];
        snprintf(sql, sizeof(sql), "INSERT INTO cancha(id, nombre) VALUES(%d, 'Sede%02d')", i, i);
        entorno_sql(sql);
    }
}

void setUp(void)
{
    g_falla = NULL;
    g_unicode = 0;
    g_emoji = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    g_falla = NULL;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_medir_sin_datos(void)
{
    TEST_ASSERT_EQUAL_size_t(0, longitud_segura(NULL, 3));
    TEST_ASSERT_EQUAL_size_t(2, longitud_segura("abc", 2));
}

static void test_el_patron_busca_en_minusculas_y_no_se_pasa(void)
{
    char patron[256];
    char largo[400];
    construir_patron_busqueda("RoJa", patron);
    TEST_ASSERT_EQUAL_STRING("%roja%", patron);
    memset(largo, 'a', sizeof(largo) - 1);
    largo[sizeof(largo) - 1] = '\0';
    construir_patron_busqueda(largo, patron);
    TEST_ASSERT_EQUAL_INT(255, strlen(patron));
}

static void test_nombre_de_cada_modalidad(void)
{
    TEST_ASSERT_EQUAL_STRING("Futbol 5", modalidad_to_texto(5));
    TEST_ASSERT_EQUAL_STRING("Futbol 7", modalidad_to_texto(7));
    TEST_ASSERT_EQUAL_STRING("Futbol 8", modalidad_to_texto(8));
    TEST_ASSERT_EQUAL_STRING("Futbol 11", modalidad_to_texto(11));
    TEST_ASSERT_EQUAL_STRING("Desconocido", modalidad_to_texto(6));
}

static void canchas(void)
{
    g_res = buscar_en_canchas("sede");
}

static void test_avanzar_y_volver_de_pagina(void)
{
    veintiuna_canchas();
    mono_guion(canchas, "N\nA\n0\n");
    TEST_ASSERT_EQUAL_INT(21, g_res);
    const char *p = strstr(mono_salida(), "Pagina 1/2  (1-20 de 21)");
    TEST_ASSERT_NOT_NULL(p);
    p = strstr(p, "Pagina 2/2  (21-21 de 21)");
    TEST_ASSERT_NOT_NULL(p);
    TEST_ASSERT_NOT_NULL(strstr(p, "Pagina 1/2"));
}

static void test_una_tecla_sin_pagina_sale(void)
{
    veintiuna_canchas();
    mono_guion(canchas, "a\nn\n");
    TEST_ASSERT_FALSE(contiene("Pagina 2/2"));
    mono_guion(canchas, "n\nn\na\n");
    TEST_ASSERT_TRUE(contiene("Pagina 2/2"));
    TEST_ASSERT_NULL(strstr(strstr(mono_salida(), "Pagina 2/2"), "Pagina 1/2"));
    mono_guion(canchas, "");
    TEST_ASSERT_EQUAL_INT(21, g_res);
    TEST_ASSERT_FALSE(contiene("Pagina 2/2"));
}

static void global(void)
{
    buscar_global("sede");
}

static void partido(void)
{
    buscar_en_partidos("norte");
}

static void test_lineas_y_marcas_segun_la_consola(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(3, 1, '2026-01-02 10:00', 2, 1, 1)");
    mono_guion(global, "\n");
    TEST_ASSERT_TRUE(contiene("================"));
    TEST_ASSERT_TRUE(contiene("----------------"));
    TEST_ASSERT_FALSE(contiene("═"));
    mono_guion(partido, "");
    TEST_ASSERT_TRUE(contiene("  Partidos encontrados:"));
    TEST_ASSERT_TRUE(contiene("G:2 A:1 | Camiseta:Roja"));

    g_unicode = 1;
    g_emoji = 1;
    mono_guion(global, "\n");
    TEST_ASSERT_TRUE(contiene("════════"));
    TEST_ASSERT_TRUE(contiene("────────"));
    mono_guion(partido, "");
    TEST_ASSERT_TRUE(contiene("🎯 Partidos encontrados:"));
    TEST_ASSERT_TRUE(contiene("⚽2 🎯1 | 👕Roja"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_busqueda"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_medir_sin_datos);
    RUN_TEST(test_el_patron_busca_en_minusculas_y_no_se_pasa);
    RUN_TEST(test_nombre_de_cada_modalidad);
    RUN_TEST(test_avanzar_y_volver_de_pagina);
    RUN_TEST(test_una_tecla_sin_pagina_sale);
    RUN_TEST(test_lineas_y_marcas_segun_la_consola);
    entorno_cerrar();
    return UNITY_END();
}
