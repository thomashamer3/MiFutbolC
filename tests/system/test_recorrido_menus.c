/*
 * Sistema: recorre TODOS los menus de la app desde el menu principal y ejecuta
 * cada accion con la base cargada y con la base vacia, contestando bien, mal,
 * mitad y mitad, y con la entrada cerrada. No mira que dice cada pantalla (eso
 * es de los tests de cada modulo) sino lo que nunca puede pasar:
 *   - que una accion no termine cuando la entrada se cierra (EOF);
 *   - que deje una sentencia SQLite sin finalizar o una transaccion abierta;
 *   - que deje un archivo abierto;
 *   - que dañe la base.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FILAS 24

static int g_problemas;
static int g_filas;
static int g_textos_largos;
static const char *g_corrida = "";

static void alargar_textos(void)
{
    static char sentencias[120][200];
    int total = 0;
    sqlite3_stmt *s = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db,
        "SELECT m.name, c.name FROM sqlite_master m, pragma_table_info(m.name) c "
        "WHERE m.type = 'table' AND (c.name LIKE '%nombre%' OR c.name IN ('jugador', 'tipo', "
        "'titulo', 'descripcion', 'marca', 'modelo', 'color_principal', 'color_secundario', "
        "'direccion', 'telefono', 'item_especifico', 'comentario_personal', 'notas', 'categoria', "
        "'objetivo', 'equipo', 'rival', 'posicion')) AND c.type LIKE 'TEXT%'", -1, &s, NULL));
    while (sqlite3_step(s) == SQLITE_ROW)
    {
        TEST_ASSERT_LESS_THAN_INT(120, total);
        snprintf(sentencias[total++], sizeof(sentencias[0]),
                 "UPDATE OR IGNORE \"%s\" SET \"%s\" = printf('%%.300c', 'W') || rowid",
                 (const char *)sqlite3_column_text(s, 0), (const char *)sqlite3_column_text(s, 1));
    }
    sqlite3_finalize(s);
    TEST_ASSERT_GREATER_THAN_INT(20, total);
    for (int i = 0; i < total; i++)
    {
        /* Una columna con lista cerrada de valores (CHECK) se queda como estaba. */
        sqlite3_exec(db, sentencias[i], NULL, NULL, NULL);
    }
}

static int sembrar(void)
{
    if (g_filas && !entorno_sembrar(g_filas))
    {
        return 0;
    }
    if (g_textos_largos)
    {
        alargar_textos();
    }
    return 1;
}

static void preparar_datos(void)
{
    if (!db)
    {
        /* La accion anterior borro la cuenta o cerro la base. */
        if (!entorno_base_limpia() || !sembrar())
        {
            fprintf(stderr, "no se pudo recrear la base\n");
            abort();
        }
        entorno_fijar_descriptores();
    }
}

static void despues_de_accion(const char *camino, MonoFin fin)
{
    char motivo[512];
    if (!camino)
    {
        entorno_fijar_descriptores();
        return;
    }
    if (fin == MONO_ATASCADO)
    {
        g_problemas++;
        fprintf(stderr, "[%s] %s: no termina con la entrada cerrada\n", g_corrida, camino);
    }
    if (!entorno_invariantes(motivo, sizeof(motivo)))
    {
        g_problemas++;
        fprintf(stderr, "[%s] %s: %s\n", g_corrida, camino, motivo);
    }
    preparar_datos();
}

static void menu_principal(void)
{
    ejecutar_menu("MENU PRINCIPAL", menu_get_items(), menu_get_item_count());
}

static void recorrer(const char *corrida, MonoModo modo, unsigned semilla, int filas)
{
    g_corrida = corrida;
    g_problemas = 0;
    g_filas = filas;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    TEST_ASSERT_TRUE(sembrar());
    mono_olvidar_visitados();
    MonoFin fin = mono_correr("Principal", menu_principal, modo, semilla, 60, despues_de_accion);

    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    /* Si el recorrido se corta temprano no estaria probando nada. */
    TEST_ASSERT_GREATER_THAN_INT(250, mono_acciones());
    TEST_ASSERT_TRUE_MESSAGE(entorno_base_integra(), "integrity_check");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_problemas, "ver el detalle arriba");
}

void setUp(void)
{
    /* Unity exige que exista. */
}

void tearDown(void)
{
    mock_sistema.abrir_ok = 0;
    g_textos_largos = 0;
}

static void test_entrada_valida(void)
{
    mock_sistema.abrir_ok = 1;
    recorrer("valida", MONO_VALIDO, 1, FILAS);
    recorrer("valida-2", MONO_VALIDO, 20, FILAS);
    recorrer("valida-3", MONO_VALIDO, 300, FILAS);
}

static void test_entrada_mixta(void)
{
    recorrer("mixta", MONO_MIXTO, 7, FILAS);
    recorrer("mixta-2", MONO_MIXTO, 77, FILAS);
}

static void test_entrada_hostil(void)
{
    recorrer("hostil", MONO_HOSTIL, 13, FILAS);
}

static void test_entrada_cerrada(void)
{
    recorrer("eof", MONO_EOF, 1, FILAS);
}

static void test_base_vacia(void)
{
    recorrer("vacia", MONO_VALIDO, 3, 0);
    recorrer("vacia-eof", MONO_EOF, 3, 0);
}

/* Una importacion o una sincronizacion pueden traer textos mas largos que los
 * que deja escribir la app: ninguna pantalla puede cerrarse por eso. */
static void test_textos_largos(void)
{
    g_textos_largos = 1;
    recorrer("largos", MONO_VALIDO, 5, 4);
    recorrer("largos-2", MONO_MIXTO, 50, 4);
}

int main(void)
{
    if (!entorno_abrir("recorrido_menus"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_entrada_cerrada);
    RUN_TEST(test_base_vacia);
    RUN_TEST(test_entrada_valida);
    RUN_TEST(test_entrada_mixta);
    RUN_TEST(test_entrada_hostil);
    RUN_TEST(test_textos_largos);
    entorno_cerrar();
    return UNITY_END();
}
