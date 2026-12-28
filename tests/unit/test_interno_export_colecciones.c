/* export_colecciones.c por dentro: alcanza con datos en una sola tabla. */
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

#include "../../export_colecciones.c" // NOSONAR: es la forma de llegar a sus funciones static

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


static void test_cada_tabla_cuenta_como_dato(void)
{
    const char *const tablas[] = {"coleccion", "inventario_item", "coleccion_inventario"};
    entorno_sql("PRAGMA foreign_keys = OFF; DELETE FROM coleccion_inventario; "
                "DELETE FROM inventario_item; DELETE FROM coleccion");
    mono_guion(exportar_colecciones_all, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No hay datos de colecciones para exportar."));
    for (int i = 0; i < 3; i++)
    {
        TEST_ASSERT_TRUE(entorno_base_limpia());
        /* La siembra avisa de una relacion rota propia del sembrador: no importa aqui. */
        entorno_sembrar(1);
        entorno_sql("PRAGMA foreign_keys = OFF");
        for (int j = 0; j < 3; j++)
        {
            if (i != j)
            {
                char sql[80];
                snprintf(sql, sizeof(sql), "DELETE FROM %s", tablas[j]);
                entorno_sql(sql);
            }
        }
        mono_guion(exportar_colecciones_all, "\n");
        TEST_ASSERT_NULL_MESSAGE(strstr(mono_salida(), "No hay datos de colecciones"), tablas[i]);
    }
}

int main(void)
{
    if (!entorno_abrir("interno_export_colecciones"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_cada_tabla_cuenta_como_dato);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
