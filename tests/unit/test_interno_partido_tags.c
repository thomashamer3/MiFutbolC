/* partido_tags.c por dentro: etiquetas vacias, datos nulos y consultas que fallan. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"

#include "cJSON.h"
#include "db.h"
#include "export.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../partido_tags.c" // NOSONAR: es la forma de llegar a sus funciones static

static char g_leido[65536];

/* Contenido de un archivo exportado ("" si no existe). */
static const char *exportado(const char *nombre)
{
    size_t largo = 0;
    char *datos = entorno_leer(get_export_path(nombre), &largo);
    snprintf(g_leido, sizeof(g_leido), "%s", datos ? datos : "");
    free(datos);
    return g_leido;
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* La consola agrega retornos de carro que no importan para comparar lineas. */
static const char *salida(void)
{
    static char t[16384];
    size_t n = 0;
    for (const char *p = mono_salida(); *p && n + 1 < sizeof(t); p++)
    {
        if (*p != '\r')
        {
            t[n++] = *p;
        }
    }
    t[n] = '\0';
    return t;
}


static int g_res;
static const char *g_tag;

static void partidos(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(1, 1, '2025-01-01 10:00', 0, 0, 1)");
}

static void test_largo_y_fin_de_linea(void)
{
    TEST_ASSERT_EQUAL_UINT64(0, tactica_strlen_secure(NULL, 10));
    TEST_ASSERT_EQUAL_UINT64(3, tactica_strlen_secure("abcdef", 3));
    tactica_trim_newline(NULL);
    char s[16] = "a\nb\r\n\r";
    tactica_trim_newline(s);
    TEST_ASSERT_EQUAL_STRING("a\nb", s);
}

static void test_una_etiqueta_vacia_no_se_agrega_ni_se_quita(void)
{
    TEST_ASSERT_EQUAL_INT(1, partido_agregar_tag(1, "x"));
    TEST_ASSERT_EQUAL_INT(0, partido_agregar_tag(1, NULL));
    TEST_ASSERT_EQUAL_INT(0, partido_agregar_tag(1, ""));
    TEST_ASSERT_EQUAL_INT(0, partido_quitar_tag(1, NULL));
    TEST_ASSERT_EQUAL_INT(0, partido_quitar_tag(1, ""));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM partido_tag"));
}

static void test_pedir_etiqueta_sin_destino(void)
{
    char o[4] = "zz";
    TEST_ASSERT_EQUAL_INT(0, partido_prompt_tag_input(NULL, o, sizeof(o)));
    TEST_ASSERT_EQUAL_INT(0, partido_prompt_tag_input("p", NULL, sizeof(o)));
    TEST_ASSERT_EQUAL_INT(0, partido_prompt_tag_input("p", o, 0));
    TEST_ASSERT_EQUAL_STRING("zz", o);
}

static void listar(void)
{
    g_res = partido_listar_tags_print(1);
}

/* La columna no admite NULL en la app; una tabla de otra version si puede traerlo. */
static void test_una_etiqueta_nula_se_muestra_vacia(void)
{
    entorno_sql("CREATE TEMP TABLE partido_tag(partido_id INTEGER, tag TEXT);"
                "INSERT INTO temp.partido_tag VALUES(1, NULL)");
    mono_guion(listar, "");
    entorno_sql("DROP TABLE temp.partido_tag");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_NOT_NULL(strstr(salida(), "Etiquetas: \n"));
}

static void con_tag(void)
{
    g_res = partido_mostrar_partidos_con_tag(g_tag);
}

static void test_con_texto_vacio_se_listan_todas_las_etiquetas(void)
{
    partidos();
    partido_agregar_tag(1, "final");
    partido_agregar_tag(1, "lluvia");
    g_tag = "";
    mono_guion(con_tag, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_NOT_NULL(strstr(salida(), "final, lluvia"));
    g_tag = NULL;
    mono_guion(partido_list_tags_ui, "");
    TEST_ASSERT_NOT_NULL(strstr(salida(), "final, lluvia"));
    mock_base_fallar_sql("GROUP_CONCAT");
    mono_guion(con_tag, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_NOT_NULL(strstr(salida(), "Error consultando partidos con etiquetas."));
}

static void test_cancha_y_etiquetas_nulas(void)
{
    partidos();
    entorno_sql("CREATE TEMP TABLE cancha(id INTEGER, nombre TEXT);"
                "INSERT INTO temp.cancha VALUES(1, NULL);"
                "CREATE TEMP TABLE partido_tag(partido_id INTEGER, tag TEXT);"
                "INSERT INTO temp.partido_tag VALUES(1, NULL)");
    g_tag = NULL;
    mono_guion(con_tag, "");
    int sin_filtro = g_res;
    int vacio = strstr(salida(), "1 |  | 01/01/2025 10:00 | \n") != NULL;
    entorno_sql("UPDATE temp.partido_tag SET tag = 'x'");
    g_tag = "x";
    mono_guion(con_tag, "");
    entorno_sql("DROP TABLE temp.cancha; DROP TABLE temp.partido_tag");
    TEST_ASSERT_EQUAL_INT(1, sin_filtro);
    TEST_ASSERT_TRUE(vacio);
    TEST_ASSERT_NOT_NULL(strstr(salida(), "1 |  | 01/01/2025 10:00 | x"));
}

int main(void)
{
    if (!entorno_abrir("interno_partido_tags"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_largo_y_fin_de_linea);
    RUN_TEST(test_una_etiqueta_vacia_no_se_agrega_ni_se_quita);
    RUN_TEST(test_pedir_etiqueta_sin_destino);
    RUN_TEST(test_una_etiqueta_nula_se_muestra_vacia);
    RUN_TEST(test_con_texto_vacio_se_listan_todas_las_etiquetas);
    RUN_TEST(test_cancha_y_etiquetas_nulas);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
