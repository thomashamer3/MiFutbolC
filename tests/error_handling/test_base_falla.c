/*
 * Fallos de la base: con la base en solo lectura o el disco lleno, ninguna
 * accion de ningun menu puede cerrar el programa, dejar algo abierto ni cambiar
 * los datos.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FILAS 24

static const char *g_pragma;
static int g_problemas;

/* Suma de todas las filas de todas las tablas de la app, para ver si algo cambio. */
static long long huella(void)
{
    sqlite3_stmt *tablas = NULL;
    long long total = 0;
    sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type = 'table' ORDER BY name", -1,
                       &tablas, NULL);
    while (sqlite3_step(tablas) == SQLITE_ROW)
    {
        char *sql = sqlite3_mprintf("SELECT COUNT(*) FROM \"%w\"", sqlite3_column_text(tablas, 0));
        total = total * 31 + entorno_entero(sql);
        sqlite3_free(sql);
    }
    sqlite3_finalize(tablas);
    return total;
}

static long long g_huella;

static void preparar(void)
{
    if (!db && (!entorno_base_limpia() || !entorno_sembrar(FILAS)))
    {
        fprintf(stderr, "no se pudo recrear la base\n");
        abort();
    }
    entorno_sql(g_pragma);
}

static void despues_de_accion(const char *camino, MonoFin fin)
{
    char motivo[512];
    if (camino)
    {
        if (fin == MONO_ATASCADO)
        {
            g_problemas++;
            fprintf(stderr, "%s: no termina\n", camino);
        }
        /* Hay tablas que se crean al usarlas: sin poder escribir, no estan. */
        if (!entorno_invariantes(motivo, sizeof(motivo)) && !strstr(motivo, "readonly") &&
                !strstr(motivo, "full") && !strstr(motivo, "no such table") &&
                !strstr(motivo, "no such column: tutorial_completed"))
        {
            g_problemas++;
            fprintf(stderr, "%s: %s\n", camino, motivo);
        }
        if (db && strstr(g_pragma, "query_only") && huella() != g_huella)
        {
            g_problemas++;
            fprintf(stderr, "%s: cambio la base en solo lectura\n", camino);
        }
    }
    preparar();
    if (db)
    {
        g_huella = huella();
    }
    entorno_fijar_descriptores();
}

static void menu_principal(void)
{
    ejecutar_menu("MENU PRINCIPAL", menu_get_items(), menu_get_item_count());
}

static void recorrer(const char *pragma, unsigned semilla)
{
    g_pragma = pragma;
    g_problemas = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    TEST_ASSERT_TRUE(entorno_sembrar(FILAS));
    mono_olvidar_visitados();
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_correr("Principal", menu_principal, MONO_VALIDO, semilla,
                          60, despues_de_accion));
    TEST_ASSERT_GREATER_THAN_INT(250, mono_acciones());
    TEST_ASSERT_TRUE(entorno_base_integra());
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_problemas, "ver el detalle arriba");
}

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_base_de_solo_lectura(void)
{
    recorrer("PRAGMA query_only = 1", 1);
}

static void test_disco_lleno(void)
{
    /* Un tope menor que el tamano actual deja la base sin lugar para crecer. */
    recorrer("PRAGMA max_page_count = 1", 20);
}

int main(void)
{
    if (!entorno_abrir("base_falla"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_base_de_solo_lectura);
    RUN_TEST(test_disco_lleno);
    entorno_cerrar();
    return UNITY_END();
}
