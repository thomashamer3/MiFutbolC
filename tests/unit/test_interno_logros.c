/* logros.c por dentro: tipos y estados desconocidos. */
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

#include "../../logros.c" // NOSONAR: es la forma de llegar a sus funciones static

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


static const Logro SIN_OBJETIVO = {.nombre = "Raro", .descripcion = "d", .objetivo = 0, .tipo = "nada"};
static int g_estado;

static void mostrar(void)
{
    mostrar_logro_individual(&SIN_OBJETIVO, g_estado, 3);
}

static void test_un_tipo_que_no_existe_no_tiene_progreso(void)
{
    int progreso = 99;
    TEST_ASSERT_NULL(buscar_sql_logro("nada"));
    TEST_ASSERT_EQUAL_INT(0, obtener_progreso_logro(1, "nada"));
    TEST_ASSERT_EQUAL_INT(LOGRO_ESTADO_COMPLETADO, obtener_estado_logro(1, &SIN_OBJETIVO, &progreso));
    TEST_ASSERT_EQUAL_INT(0, progreso);
}

static void test_un_estado_desconocido_y_un_objetivo_cero(void)
{
    g_estado = 99;
    mono_guion(mostrar, "");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), get_text("logros_estado_desconocido")));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), " 0%"));
}

int main(void)
{
    if (!entorno_abrir("interno_logros"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_un_tipo_que_no_existe_no_tiene_progreso);
    RUN_TEST(test_un_estado_desconocido_y_un_objetivo_cero);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
