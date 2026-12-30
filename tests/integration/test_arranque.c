/*
 * El arranque completo: main() desde el inicio de sesion hasta salir por el menu.
 * main.c no esta en la biblioteca de las pruebas; se incluye con otro nombre.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"

#include <string.h>

#define main app_main
#include "../../main.c" // NOSONAR: es la forma de probar main()
#undef main

#include "sync_internal.h"

#define PERFIL "Arranque"

static int g_salida;
static int g_pedidos;

static void arrancar(void)
{
#ifndef _WIN32
    /* La app lo suelta con atexit, y aca el proceso sigue: el arranque anterior
     * dejo el candado tomado. */
    release_single_instance_lock();
#endif
    g_salida = app_main();
}

static int sin_red([[maybe_unused]] const char *metodo, [[maybe_unused]] const char *url,
                   [[maybe_unused]] const char *token, [[maybe_unused]] const char *cuerpo,
                   SyncHttp *salida)
{
    g_pedidos++;
    salida->status = 0;
    salida->error = strdup("sin red");
    return 1;
}

void setUp(void)
{
    g_salida = -1;
    g_pedidos = 0;
    sync_test_http = sin_red;
}

void tearDown(void)
{
    sync_test_http = NULL;
}

/* Cerrar la pantalla de entrada no abre la base ni el menu. */
static void test_sin_iniciar_sesion_no_se_entra(void)
{
    db_close();
    MonoFin fin = mono_guion(arrancar, "");
    TEST_ASSERT_NOT_EQUAL(MONO_ATASCADO, fin);
    TEST_ASSERT_NULL(db);
    TEST_ASSERT_NULL(strstr(mono_salida(), "MENU PRINCIPAL"));
}

static void test_primer_arranque_llega_al_menu_y_sale(void)
{
    db_close();
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(arrancar, PERFIL "\nn\n1\n1\n\n0\n0\n0\n0\n0\n"));
    TEST_ASSERT_EQUAL_INT(0, g_salida);
    TEST_ASSERT_EQUAL_STRING(PERFIL, db_get_active_user());
    /* Al salir la base queda cerrada y sin pedir nada a la red. */
    TEST_ASSERT_NULL(db);
    TEST_ASSERT_EQUAL_INT(0, g_pedidos);
}

/* Con sesion guardada y el envio automatico activado, sincroniza al abrir. */
static void test_sincroniza_al_abrir_solo_si_se_pidio(void)
{
    static const struct
    {
        const char *automatico;
        const char *token;
        int pide;
    } casos[] = {{"1", "tok", 1}, {"0", "tok", 0}, {"1", "", 0}};
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        TEST_ASSERT_TRUE(db_set_active_user(PERFIL));
        TEST_ASSERT_TRUE(db_init());
        TEST_ASSERT_TRUE(sync_init_db());
        sync_config_set("url_local", "http://127.0.0.1:9");
        sync_config_set("user_id", "u1");
        sync_config_set("auto_sync", casos[i].automatico);
        sync_config_set("token", casos[i].token);
        db_close();
        g_pedidos = 0;
        TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(arrancar, "\n0\n0\n0\n0\n"));
        TEST_ASSERT_EQUAL_INT(0, g_salida);
        TEST_ASSERT_EQUAL_INT(casos[i].pide, g_pedidos > 0);
    }
}

int main(void)
{
    if (!entorno_abrir("arranque"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sin_iniciar_sesion_no_se_entra);
    RUN_TEST(test_primer_arranque_llega_al_menu_y_sale);
    RUN_TEST(test_sincroniza_al_abrir_solo_si_se_pidio);
    return UNITY_END();
}
