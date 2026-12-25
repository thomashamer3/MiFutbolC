/*
 * Una consulta que falla en medio de una accion: la primera vuelta por todos los
 * menus cuenta cuantas llamadas a SQLite hace cada una; las siguientes hacen
 * fallar una, o esa y todas las que siguen. La accion puede avisar que no pudo,
 * pero no cerrar el programa, repetir sin fin ni dejar algo abierto.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FILAS 24
#define VUELTAS 10

static long g_llamadas[2000];
static int g_accion;
static int g_vuelta;
static unsigned g_azar;
static int g_problemas;

static void despues_de_accion(const char *camino, MonoFin fin)
{
    const int tope = (int)(sizeof(g_llamadas) / sizeof(g_llamadas[0]));
    long hechas = mock_base_llamadas();
    char motivo[512];
    mock_base_fallar(0, 0);
    if (camino)
    {
        if (g_vuelta == 0 && g_accion < tope)
        {
            g_llamadas[g_accion] = hechas;
        }
        g_accion++;
        if (fin == MONO_ATASCADO)
        {
            g_problemas++;
            fprintf(stderr, "vuelta %d, %s: no termina\n", g_vuelta, camino);
        }
        /* Hay tablas que se crean al usarlas: si eso fallo, no estan. */
        if (!entorno_invariantes(motivo, sizeof(motivo)) && !strstr(motivo, "no such table") &&
                !strstr(motivo, "no such column: tutorial_completed"))
        {
            g_problemas++;
            fprintf(stderr, "vuelta %d, %s: %s\n", g_vuelta, camino, motivo);
        }
    }
    if (!db && (!entorno_base_limpia() || !entorno_sembrar(FILAS)))
    {
        fprintf(stderr, "no se pudo recrear la base\n");
        abort();
    }
    entorno_fijar_descriptores();
    long total = g_accion >= 0 && g_accion < tope ? g_llamadas[g_accion] : 0;
    if (g_vuelta > 0 && total > 0)
    {
        g_azar = g_azar * 1103515245u + 12345u;
        mock_base_fallar(1 + (long)((g_azar >> 8) % (unsigned long)total), g_vuelta % 2);
    }
    else
    {
        mock_base_fallar(0, 0);
    }
}

static void menu_principal(void)
{
    ejecutar_menu("MENU PRINCIPAL", menu_get_items(), menu_get_item_count());
}

void setUp(void)
{
    /* Unity exige que exista. */
}

void tearDown(void)
{
    mock_base_fallar(0, 0);
}

static void test_ninguna_accion_se_cae_si_falla_una_consulta(void)
{
    g_azar = 2024;
    for (g_vuelta = 0; g_vuelta <= VUELTAS; g_vuelta++)
    {
        g_accion = 0;
        TEST_ASSERT_TRUE(entorno_base_limpia());
        TEST_ASSERT_TRUE(entorno_sembrar(FILAS));
        mono_olvidar_visitados();
        mono_correr("Principal", menu_principal, MONO_VALIDO, 1, 60, despues_de_accion);
        mock_base_fallar(0, 0);
        TEST_ASSERT_GREATER_THAN_INT(250, mono_acciones());
        TEST_ASSERT_TRUE(entorno_base_integra());
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_problemas, "ver el detalle arriba");
}

int main(void)
{
    if (!entorno_abrir("consulta_falla"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_ninguna_accion_se_cae_si_falla_una_consulta);
    entorno_cerrar();
    return UNITY_END();
}
