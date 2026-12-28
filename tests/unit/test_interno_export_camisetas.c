/* export_camisetas.c por dentro: filtros por estado y por nombre. */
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

#include "../../export_camisetas.c" // NOSONAR: es la forma de llegar a sus funciones static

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


static void camisetas(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre, activa) VALUES(1, 'Roja', 1), (2, 'Rojiza', 0), "
                "(3, 'Azul', 1)");
}

static void comprobar(int estado, const char *nombre, int roja, int rojiza, int azul)
{
    remove(get_export_path("camisetas_listado.csv"));
    exportar_camisetas_filtrado_all(estado, nombre);
    exportado("camisetas_listado.csv");
    TEST_ASSERT_EQUAL_INT(roja, strstr(g_leido, "Roja") != NULL);
    TEST_ASSERT_EQUAL_INT(rojiza, strstr(g_leido, "Rojiza") != NULL);
    TEST_ASSERT_EQUAL_INT(azul, strstr(g_leido, "Azul") != NULL);
}

static void test_filtrar_por_estado_y_nombre(void)
{
    camisetas();
    comprobar(0, NULL, 1, 1, 1);
    comprobar(0, "", 1, 1, 1);
    comprobar(0, "Roj", 1, 1, 0);
    comprobar(1, "Roj", 1, 0, 0);
    comprobar(2, "Roj", 0, 1, 0);
    comprobar(1, NULL, 1, 0, 1);
    comprobar(2, NULL, 0, 1, 0);
}

static void test_la_consulta_no_exige_contar(void)
{
    camisetas();
    g_cam_filtro_estado = 0;
    g_cam_con_nombre = 0;
    sqlite3_stmt *stmt = obtener_datos_camisetas_filtrado(NULL);
    TEST_ASSERT_NOT_NULL(stmt);
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    TEST_ASSERT_EQUAL_STRING("Roja", (const char *)sqlite3_column_text(stmt, 1));
    sqlite3_finalize(stmt);
}

int main(void)
{
    if (!entorno_abrir("interno_export_camisetas"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_filtrar_por_estado_y_nombre);
    RUN_TEST(test_la_consulta_no_exige_contar);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
