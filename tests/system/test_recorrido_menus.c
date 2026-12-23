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
static const char *g_corrida = "";

static void preparar_datos(void)
{
    if (!db)
    {
        /* La accion anterior borro la cuenta o cerro la base. */
        if (!entorno_base_limpia() || (g_filas && !entorno_sembrar(g_filas)))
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
    if (filas)
    {
        TEST_ASSERT_TRUE(entorno_sembrar(filas));
    }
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
}

void tearDown(void)
{
    mock_sistema.abrir_ok = 0;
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
    entorno_cerrar();
    return UNITY_END();
}
