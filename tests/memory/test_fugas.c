/*
 * Memoria: recorre todos los menus dos veces con las mismas respuestas. La
 * primera vuelta llena las memorias que se conservan a proposito; en la segunda
 * ninguna accion puede dejar un bloque sin liberar.
 * Para saber de donde sale una fuga: addr2line -e <ejecutable> <direccion>.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"
#include "menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#endif

#define FILAS 24

static int g_fugas;
static int g_contando;

static void preparar_datos(void)
{
    if (!db && (!entorno_base_limpia() || !entorno_sembrar(FILAS)))
    {
        fprintf(stderr, "no se pudo recrear la base\n");
        abort();
    }
}

/* Direccion tal como la espera addr2line (sin la carga aleatoria). */
static unsigned long long direccion(const void *donde)
{
#ifdef _WIN32
    const char *base = (const char *)(void *)GetModuleHandleA(NULL);
    return 0x140000000ULL + (unsigned long long)((const char *)donde - base);
#else
    return (unsigned long long)(size_t)donde;
#endif
}

static const char *g_camino;

static void ver(size_t bytes, void *donde, [[maybe_unused]] void *nada)
{
    fprintf(stderr, "%s: %zu bytes, pedidos en 0x%llx\n", g_camino, bytes,
            direccion(donde));
}

static void despues_de_accion(const char *camino, [[maybe_unused]] MonoFin fin)
{
    if (!g_contando)
    {
        if (camino)
        {
            preparar_datos();
        }
        return;
    }
    if (camino && mock_memoria_vivos(NULL, NULL) > 0)
    {
        g_fugas++;
        g_camino = camino;
        mock_memoria_listar(ver, NULL);
    }
    preparar_datos();
    mock_memoria_vigilar(1);
}

static void menu_principal(void)
{
    ejecutar_menu("MENU PRINCIPAL", menu_get_items(), menu_get_item_count());
}

static void vuelta(MonoModo modo, unsigned semilla)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    TEST_ASSERT_TRUE(entorno_sembrar(FILAS));
    mono_olvidar_visitados();
    mono_correr("Principal", menu_principal, modo, semilla, 60, despues_de_accion);
}

static void sin_fugas(MonoModo modo, unsigned semilla)
{
    g_contando = 0;
    vuelta(modo, semilla);
    g_fugas = 0;
    g_contando = 1;
    vuelta(modo, semilla);
    mock_memoria_vigilar(0);
    g_contando = 0;
    TEST_ASSERT_GREATER_THAN_INT(250, mono_acciones());
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_fugas, "ver el detalle arriba");
}

void setUp(void)
{
    /* Unity exige que exista. */
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

static void test_entrada_valida_no_pierde_memoria(void)
{
    sin_fugas(MONO_VALIDO, 1);
}

static void test_entrada_hostil_no_pierde_memoria(void)
{
    sin_fugas(MONO_HOSTIL, 13);
}

static void test_abrir_y_cerrar_no_pierde_memoria(void)
{
    db_close();
    TEST_ASSERT_TRUE(db_init());
    db_close();
    sqlite3_int64 antes = sqlite3_memory_used();
    mock_memoria_vigilar(1);
    for (int i = 0; i < 20; i++)
    {
        TEST_ASSERT_TRUE(db_init());
        db_close();
    }
    TEST_ASSERT_EQUAL_INT(0, mock_memoria_vivos(NULL, NULL));
    mock_memoria_vigilar(0);
    TEST_ASSERT_EQUAL_INT(antes, sqlite3_memory_used());
}

static void test_ninguna_consulta_queda_abierta_al_cerrar(void)
{
    TEST_ASSERT_TRUE(db_init());
    TEST_ASSERT_NULL(sqlite3_next_stmt(db, NULL));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("fugas"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_entrada_valida_no_pierde_memoria);
    RUN_TEST(test_entrada_hostil_no_pierde_memoria);
    RUN_TEST(test_abrir_y_cerrar_no_pierde_memoria);
    RUN_TEST(test_ninguna_consulta_queda_abierta_al_cerrar);
    entorno_cerrar();
    return UNITY_END();
}
