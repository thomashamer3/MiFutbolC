/*
 * Sin memoria: una primera vuelta por todos los menus cuenta cuantas reservas
 * hace cada accion; las siguientes hacen fallar una de ellas, o esa y todas las
 * que siguen. La accion puede avisar que no pudo, pero no cerrar el programa ni
 * dejar algo abierto.
 */
#include "export_pdf.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"
#include "menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FILAS 24
#define VUELTAS 6

static long g_reservas[2000];
static int g_accion;
static int g_vuelta;
static unsigned g_azar;
static int g_problemas;

static void preparar_datos(void)
{
    if (!db && (!entorno_base_limpia() || !entorno_sembrar(FILAS)))
    {
        fprintf(stderr, "no se pudo recrear la base\n");
        abort();
    }
}

static void despues_de_accion(const char *camino, MonoFin fin)
{
    long hechas = mock_memoria_reservas();
    char motivo[512];
    mock_memoria_fallar(0, 0);
    if (camino)
    {
        if (g_vuelta == 0 && g_accion < (int)(sizeof(g_reservas) / sizeof(g_reservas[0])))
        {
            g_reservas[g_accion] = hechas;
        }
        g_accion++;
        if (fin == MONO_ATASCADO)
        {
            g_problemas++;
            fprintf(stderr, "%s: no termina\n", camino);
        }
        /* Hay tablas que se crean al usarlas: sin memoria pueden no estar. */
        if (!entorno_invariantes(motivo, sizeof(motivo)) && !strstr(motivo, "no such table") &&
                !strstr(motivo, "no such column: tutorial_completed"))
        {
            g_problemas++;
            fprintf(stderr, "%s: %s\n", camino, motivo);
        }
    }
    preparar_datos();
    entorno_fijar_descriptores();
    long total = g_accion >= 0 && g_accion < (int)(sizeof(g_reservas) / sizeof(g_reservas[0]))
                 ? g_reservas[g_accion] : 0;
    if (g_vuelta > 0 && total > 0)
    {
        g_azar = g_azar * 1103515245u + 12345u;
        mock_memoria_fallar(1 + (long)((g_azar >> 8) % (unsigned long)total), g_vuelta % 2);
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
    mock_memoria_fallar(0, 0);
}

static void test_ninguna_accion_se_cae_sin_memoria(void)
{
    g_azar = 2024;
    for (g_vuelta = 0; g_vuelta <= VUELTAS; g_vuelta++)
    {
        g_accion = 0;
        TEST_ASSERT_TRUE(entorno_base_limpia());
        TEST_ASSERT_TRUE(entorno_sembrar(FILAS));
        mono_olvidar_visitados();
        mono_correr("Principal", menu_principal, MONO_VALIDO, 1, 60, despues_de_accion);
        mock_memoria_fallar(0, 0);
        TEST_ASSERT_GREATER_THAN_INT(250, mono_acciones());
        TEST_ASSERT_TRUE(entorno_base_integra());
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_problemas, "ver el detalle arriba");
}

static int g_pdf;

static void informe_del_mes(void)
{
    g_pdf = generar_informe_personal_mensual_pdf("2024-03");
}

/* Sin memoria para una pagina se cerraba el programa; el azar rara vez cae ahi. */
static void test_el_informe_mensual_soporta_que_falle_cualquier_reserva(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    TEST_ASSERT_TRUE(entorno_sembrar(FILAS));
    mock_memoria_fallar(0, 0);
    mono_guion(informe_del_mes, "\n\n");
    long total = mock_memoria_reservas();
    TEST_ASSERT_EQUAL_INT(1, g_pdf);
    TEST_ASSERT_GREATER_THAN_INT(3, (int)total);
    for (long n = 1; n <= total; n++)
    {
        for (int todas = 0; todas <= 1; todas++)
        {
            mock_memoria_fallar(n, todas);
            mono_guion(informe_del_mes, "\n\n");
            mock_memoria_fallar(0, 0);
        }
    }
}

int main(void)
{
    if (!entorno_abrir("sin_memoria"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_el_informe_mensual_soporta_que_falle_cualquier_reserva);
    RUN_TEST(test_ninguna_accion_se_cae_sin_memoria);
    entorno_cerrar();
    return UNITY_END();
}
