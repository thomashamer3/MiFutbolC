/*
 * Modo Personalizado: el menu principal muestra lo elegido en Ajustes > Modo sin
 * reiniciar, y la eleccion se conserva.
 */
#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

#include "test_db_fixture.h"
#include "compat_port.h"
#include "test_guion.h"
#include "menu.h"
#include "settings.h"

#define PERFIL_TEST "test_modo_personalizado"

void setUp(void)
{
    abrir_base_limpia();
    exec_ok("INSERT INTO settings (id, mode) VALUES (1, 1);"); /* Avanzado */
    settings_init();
}

void tearDown(void)
{
    settings_get()->mode = MODE_SIMPLE;
    cerrar_y_borrar_base();
}

static void correr_menu_principal(void)
{
    int count = 0;
    MenuItem *items = create_filtered_menu(&count);
    run_menu(items, count);
}

static void test_el_menu_principal_cambia_sin_reiniciar(void)
{
    /* Ajustes > Modo > Personalizado, habilitar Logros y Torneos, y volver. */
    char *salida = correr_con_guion(correr_menu_principal,
                                    "24\n7\n3\n9\n\n11\n\n0\n\n0\n0\n0\n");

    /* Calendario queda oculto: Camisetas pasa a ser la opcion 1. */
    const char *menu = strstr(salida, "1.Camisetas");
    TEST_ASSERT_NOT_NULL(menu);
    TEST_ASSERT_NOT_NULL(strstr(menu, ".Logros"));
    TEST_ASSERT_NOT_NULL(strstr(menu, ".Torneos"));
    TEST_ASSERT_NOT_NULL(strstr(menu, ".Ajustes"));
    TEST_ASSERT_NULL(strstr(menu, ".Financiamiento"));
    free(salida);
}

static void test_todos_los_modulos_se_pueden_mostrar_y_ocultar(void)
{
    const char *(*getters[])(void) = {get_menu_torneos, get_menu_logros, get_menu_calendario};
    const char *nombres[] = {"torneos", "logros", "calendario"};

    settings_set_mode(MODE_CUSTOM);
    for (size_t i = 0; i < sizeof(nombres) / sizeof(nombres[0]); i++)
    {
        set_custom_menu_enabled(nombres[i], 0);
        TEST_ASSERT_NULL(getters[i]());
        set_custom_menu_enabled(nombres[i], 1);
        TEST_ASSERT_NOT_NULL(getters[i]());
    }
}

static void test_volver_a_elegir_el_modo_conserva_lo_oculto(void)
{
    settings_set_mode(MODE_CUSTOM);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("lesiones"));

    set_custom_menu_enabled("lesiones", 0);
    settings_set_mode(MODE_ADVANCED);
    settings_set_mode(MODE_CUSTOM);

    TEST_ASSERT_FALSE(is_custom_menu_enabled("lesiones"));
    TEST_ASSERT_TRUE(is_custom_menu_enabled("partidos"));
}

/* Una opcion invalida vuelve a mostrar la lista; con la entrada cerrada, sale. */
static void test_la_lista_termina_con_eof(void)
{
    char *salida = correr_con_guion(menu_custom_menus, "99\n\n");
    TEST_ASSERT_NOT_NULL(strstr(salida, "Entrada cerrada (EOF)"));
    free(salida);
}

int main(void)
{
    if (!guion_iniciar(PERFIL_TEST))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_el_menu_principal_cambia_sin_reiniciar);
    RUN_TEST(test_todos_los_modulos_se_pueden_mostrar_y_ocultar);
    RUN_TEST(test_volver_a_elegir_el_modo_conserva_lo_oculto);
    RUN_TEST(test_la_lista_termina_con_eof);
    return fixture_terminar();
}
