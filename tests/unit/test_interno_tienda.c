/* tienda.c por dentro: codigos desconocidos, datos nulos y escrituras rechazadas. */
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

#include "../../tienda.c" // NOSONAR: es la forma de llegar a sus funciones static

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


/* nombre, tipo, url, telefono..., productos, rango, envio, pago, rating, favorito, notas */
#define FORMULARIO "Deportes\n1\nweb\n\n\n\n\n0\n0\n0\n0\n0\n0\n0\n0\n5\n0\n\n"

static void rechazar(const char *accion)
{
    char sql[200];
    snprintf(sql, sizeof(sql),
             "CREATE TEMP TRIGGER rechazo BEFORE %s ON tienda BEGIN SELECT RAISE(ABORT, 'rechazado'); END",
             accion);
    entorno_sql(sql);
}

static void una_tienda(void)
{
    asegurar_tabla_tienda();
    entorno_sql("INSERT INTO tienda(id, nombre, tipo) VALUES(1, 'Vieja', 1)");
}

static void test_codigos_desconocidos(void)
{
    TEST_ASSERT_EQUAL_STRING("Desconocido", tipo_tienda_str(0));
    TEST_ASSERT_EQUAL_STRING("Desconocido", tipo_tienda_str(4));
    TEST_ASSERT_EQUAL_STRING("Desconocido", rango_precio_str(4));
    TEST_ASSERT_EQUAL_STRING("Desconocido", rango_precio_str(-1));
}

static void test_un_alta_rechazada_se_avisa(void)
{
    asegurar_tabla_tienda();
    rechazar("INSERT");
    mono_guion(crear_tienda, FORMULARIO "\n");
    entorno_sql("DROP TRIGGER rechazo");
    TEST_ASSERT_NOT_NULL(strstr(salida(), "Error al crear la tienda: rechazado"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM tienda"));
}

static void test_un_cambio_rechazado_se_avisa(void)
{
    una_tienda();
    rechazar("UPDATE");
    mono_guion(modificar_tienda, "\n1\n" FORMULARIO "\n");
    entorno_sql("DROP TRIGGER rechazo");
    TEST_ASSERT_NOT_NULL(strstr(salida(), "Error al modificar la tienda: rechazado"));
    TEST_ASSERT_EQUAL_STRING("Vieja", entorno_texto("SELECT nombre FROM tienda"));
    mock_base_fallar_sql("UPDATE tienda SET");
    mono_guion(modificar_tienda, "\n1\n" FORMULARIO "\n");
    TEST_ASSERT_NULL(strstr(salida(), "Modificada"));
    TEST_ASSERT_EQUAL_STRING("Vieja", entorno_texto("SELECT nombre FROM tienda"));
}

static void test_una_baja_rechazada_se_avisa(void)
{
    una_tienda();
    rechazar("DELETE");
    mono_guion(eliminar_tienda, "\n1\ns\n\n");
    entorno_sql("DROP TRIGGER rechazo");
    TEST_ASSERT_NOT_NULL(strstr(salida(), "Error al eliminar la tienda."));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM tienda"));
}

static void test_una_tienda_sin_datos(void)
{
    asegurar_tabla_tienda();
    entorno_sql("CREATE TEMP TABLE tienda AS SELECT * FROM main.tienda;"
                "INSERT INTO temp.tienda(id, tipo, favorito) VALUES(7, 1, 0)");
    mono_guion(listar_tiendas, "\n");
    entorno_sql("DROP TABLE temp.tienda");
    TEST_ASSERT_NOT_NULL(strstr(salida(), "ID: 7\n  Nombre: \n  Tipo: Online\n  Vende: \n"));
    TEST_ASSERT_NOT_NULL(strstr(salida(), "  Agregado: \n"));
    TEST_ASSERT_NULL(strstr(salida(), "Notas:"));
    TEST_ASSERT_NULL(strstr(salida(), "URL:"));
}

int main(void)
{
    if (!entorno_abrir("interno_tienda"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_codigos_desconocidos);
    RUN_TEST(test_un_alta_rechazada_se_avisa);
    RUN_TEST(test_un_cambio_rechazado_se_avisa);
    RUN_TEST(test_una_baja_rechazada_se_avisa);
    RUN_TEST(test_una_tienda_sin_datos);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
