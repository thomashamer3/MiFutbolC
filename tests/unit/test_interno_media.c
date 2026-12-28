/* media.c por dentro: altas canceladas y referencias sin datos opcionales. */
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

#include "../../media.c" // NOSONAR: es la forma de llegar a sus funciones static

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


static void test_un_tipo_desconocido(void)
{
    TEST_ASSERT_EQUAL_STRING("Desconocido", tipo_to_text(0));
    TEST_ASSERT_EQUAL_STRING("Desconocido", tipo_to_text(5));
    TEST_ASSERT_EQUAL_STRING("Audio", tipo_to_text(4));
}

static void test_sin_titulo_se_cancela_y_sin_url_ni_descripcion_se_guarda(void)
{
    mono_guion(media_crear, "1\n\n\n");
    TEST_ASSERT_NOT_NULL(strstr(salida(), "Operacion cancelada."));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM media"));
    mono_guion(media_crear, "2\nGol\n\n\n\n");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM media WHERE titulo='Gol' "
                          "AND url='' AND descripcion='' AND tipo=2"));
}

static void listar(void)
{
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_TRUE(preparar_stmt(&stmt, "SELECT 1, 0, 1, NULL, NULL, NULL, NULL UNION ALL "
                                   "SELECT 2, 0, 1, '', '', '', ''"));
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        mostrar_media_item(stmt);
    }
    sqlite3_finalize(stmt);
}

static void test_una_referencia_sin_datos(void)
{
    mono_guion(listar, "");
    TEST_ASSERT_NOT_NULL(strstr(salida(), "  1. [Video] \n\n  2. [Video] \n\n"));
    TEST_ASSERT_NULL(strstr(salida(), "URL:"));
    TEST_ASSERT_NULL(strstr(salida(), "Desc:"));
    TEST_ASSERT_NULL(strstr(salida(), "Fecha:"));
}

static void test_leer_una_referencia_con_nulos(void)
{
    entorno_sql("CREATE TEMP TABLE media(id INTEGER, partido_id INTEGER, tipo INTEGER, titulo TEXT, "
                "url TEXT, descripcion TEXT); INSERT INTO temp.media(id, tipo) VALUES(1, 3)");
    MediaActual a;
    memset(&a, 'x', sizeof(a));
    bool ok = leer_media_actual(1, &a);
    entorno_sql("DROP TABLE temp.media");
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_EQUAL_INT(3, a.tipo);
    TEST_ASSERT_EQUAL_STRING("", a.titulo);
    TEST_ASSERT_EQUAL_STRING("", a.url);
    TEST_ASSERT_EQUAL_STRING("", a.desc);
}

int main(void)
{
    if (!entorno_abrir("interno_media"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_un_tipo_desconocido);
    RUN_TEST(test_sin_titulo_se_cancela_y_sin_url_ni_descripcion_se_guarda);
    RUN_TEST(test_una_referencia_sin_datos);
    RUN_TEST(test_leer_una_referencia_con_nulos);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
