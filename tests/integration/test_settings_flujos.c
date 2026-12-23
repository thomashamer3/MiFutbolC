/*
 * settings_test.c
 * Cubre: persistencia de settings (settings_init/save/set_*), validacion de
 * acento/colores, visibilidad de menus por modo (simple/advanced/custom),
 * habilitacion de menus basicos en modo custom, custom_menus (set/get y
 * menu_custom_menus), menu_color_acento, menu_settings (tema, idioma, reset)
 * y los wrappers get_menu_*.
 * SOSPECHA: reset_settings_to_defaults: cambia current_settings.language a
 * LANGUAGE_SPANISH sin llamar a lang_set(), asi que los textos siguen en el
 * idioma anterior hasta reiniciar.
 */
#include "settings.h"
#include "estilo.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "unity/unity.h"
#include <stdio.h>
#include <string.h>

/* Inserta una fila de settings conocida y llama a settings_init para fijar
 * tanto el estado estatico como el esquema (columna acento). La base limpia
 * ya trae la fila id=1, asi que se borra antes de insertar. */
static void preparar_settings(int tema, int idioma, int modo, int tam, int colores)
{
    char sql[256];
    entorno_sql("DELETE FROM settings;");
    snprintf(sql, sizeof(sql),
             "INSERT INTO settings (id, theme, language, mode, text_size, colores) "
             "VALUES (1, %d, %d, %d, %d, %d);",
             tema, idioma, modo, tam, colores);
    entorno_sql(sql);
    settings_init();
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

/* ---- settings_init / settings_save ---- */

static void test_init_carga_valores_guardados(void)
{
    preparar_settings(3, 1, 1, 2, 0);
    AppSettings *s = settings_get();
    TEST_ASSERT_TRUE(s->theme == THEME_GREEN);
    TEST_ASSERT_TRUE(s->language == LANGUAGE_ENGLISH);
    TEST_ASSERT_TRUE(s->mode == MODE_ADVANCED);
    TEST_ASSERT_TRUE(s->text_size == TEXT_SIZE_LARGE);
    TEST_ASSERT_TRUE(s->colores == 0);
    TEST_ASSERT_TRUE(s->acento == ACENTO_CELESTE);
    TEST_ASSERT_TRUE(entorno_entero("SELECT theme FROM settings WHERE id = 1;") == 3);
}

static void test_init_colores_null_usa_default(void)
{
    entorno_sql("DELETE FROM settings;");
    entorno_sql("INSERT INTO settings (id, theme, language, mode, text_size, colores) "
                "VALUES (1, 0, 0, 0, 1, NULL);");
    settings_init();
    TEST_ASSERT_TRUE(settings_get()->colores == 1);
}

static void test_init_sin_fila_opcion_simple_crea_config(void)
{
    /* Fijar el estado estatico y luego borrar la fila para forzar el prompt. */
    preparar_settings(5, 1, 1, 2, 0);
    entorno_sql("DELETE FROM settings;");
    TEST_ASSERT_TRUE(mono_guion(settings_init, "1\n") == MONO_OK);
    TEST_ASSERT_TRUE(settings_get()->mode == MODE_SIMPLE);
    TEST_ASSERT_TRUE(entorno_entero("SELECT mode FROM settings WHERE id = 1;") == 0);
    TEST_ASSERT_TRUE(entorno_entero("SELECT theme FROM settings WHERE id = 1;") == 5);
    TEST_ASSERT_TRUE(entorno_entero("SELECT colores FROM settings WHERE id = 1;") == 0);
}

static void test_init_sin_fila_opcion_invalida_guarda_simple(void)
{
    preparar_settings(7, 0, 1, 2, 1);
    entorno_sql("DELETE FROM settings;");
    TEST_ASSERT_TRUE(mono_guion(settings_init, "9\n") == MONO_OK);
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM settings WHERE id = 1;") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT mode FROM settings WHERE id = 1;") == 0);
    TEST_ASSERT_TRUE(entorno_entero("SELECT theme FROM settings WHERE id = 1;") == 7);
    TEST_ASSERT_TRUE(entorno_entero("SELECT text_size FROM settings WHERE id = 1;") == 2);
}

static void test_save_conserva_columnas_extra(void)
{
    entorno_sql("DELETE FROM settings;");
    entorno_sql("INSERT INTO settings (id, theme, language, mode, text_size, colores, "
                "image_viewer, botin_predeterminado) "
                "VALUES (1, 0, 0, 0, 1, 1, 'visor_x', 7);");
    settings_init();
    settings_set_theme(THEME_DARK);
    TEST_ASSERT_TRUE(entorno_entero("SELECT theme FROM settings WHERE id = 1;") == THEME_DARK);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT image_viewer FROM settings WHERE id = 1;"),
                            "visor_x") == 0);
    TEST_ASSERT_TRUE(entorno_entero("SELECT botin_predeterminado FROM settings WHERE id = 1;") == 7);
}

/* ---- setters basicos ---- */

static void test_set_theme_y_text_size_persisten(void)
{
    preparar_settings(0, 0, 0, 1, 1);
    settings_set_theme(THEME_PURPLE);
    settings_set_text_size(TEXT_SIZE_SMALL);
    TEST_ASSERT_TRUE(entorno_entero("SELECT theme FROM settings WHERE id = 1;") == THEME_PURPLE);
    TEST_ASSERT_TRUE(entorno_entero("SELECT text_size FROM settings WHERE id = 1;") ==
                     TEXT_SIZE_SMALL);
    TEST_ASSERT_TRUE(settings_get()->theme == THEME_PURPLE);
    TEST_ASSERT_TRUE(settings_get()->text_size == TEXT_SIZE_SMALL);
}

static void test_set_language_persiste(void)
{
    preparar_settings(0, 0, 0, 1, 1);
    settings_set_language(LANGUAGE_ENGLISH);
    TEST_ASSERT_TRUE(entorno_entero("SELECT language FROM settings WHERE id = 1;") == 1);
    TEST_ASSERT_TRUE(settings_get()->language == LANGUAGE_ENGLISH);
    settings_set_language(LANGUAGE_SPANISH);
    TEST_ASSERT_TRUE(entorno_entero("SELECT language FROM settings WHERE id = 1;") == 0);
}

static void test_set_colores_normaliza_a_cero_o_uno(void)
{
    preparar_settings(0, 0, 0, 1, 1);
    settings_set_colores(0);
    TEST_ASSERT_TRUE(entorno_entero("SELECT colores FROM settings WHERE id = 1;") == 0);
    TEST_ASSERT_TRUE(settings_get()->colores == 0);
    settings_set_colores(7);
    TEST_ASSERT_TRUE(entorno_entero("SELECT colores FROM settings WHERE id = 1;") == 1);
    TEST_ASSERT_TRUE(settings_get()->colores == 1);
}

static void test_set_acento_valida_rango(void)
{
    preparar_settings(0, 0, 0, 1, 1);
    settings_set_acento(3);
    TEST_ASSERT_TRUE(entorno_entero("SELECT acento FROM settings WHERE id = 1;") == 3);
    settings_set_acento(-1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT acento FROM settings WHERE id = 1;") == 0);
    settings_set_acento(ACENTO_TOTAL);
    TEST_ASSERT_TRUE(entorno_entero("SELECT acento FROM settings WHERE id = 1;") == 0);
    settings_set_acento(ACENTO_TOTAL - 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT acento FROM settings WHERE id = 1;") ==
                     ACENTO_TOTAL - 1);
}

/* ---- modo y menus custom ---- */

static void test_set_mode_custom_habilita_menus_basicos(void)
{
    entorno_sql("DELETE FROM custom_menus;");
    preparar_settings(0, 0, 0, 1, 1);
    settings_set_mode(MODE_CUSTOM);
    TEST_ASSERT_TRUE(entorno_entero("SELECT mode FROM settings WHERE id = 1;") == MODE_CUSTOM);
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM custom_menus WHERE enabled = 1;") == 6);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("camisetas") == 1);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("canchas") == 1);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("partidos") == 1);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("lesiones") == 1);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("equipos") == 1);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("estadisticas") == 1);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("torneos") == 0);
}

static void test_set_mode_custom_no_pisa_menus_deshabilitados(void)
{
    entorno_sql("DELETE FROM custom_menus;");
    entorno_sql("INSERT INTO custom_menus (menu_name, enabled) VALUES ('camisetas', 0);");
    preparar_settings(0, 0, 0, 1, 1);
    settings_set_mode(MODE_CUSTOM);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("camisetas") == 0);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("canchas") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM custom_menus;") == 6);
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM custom_menus WHERE enabled = 1;") == 5);
}

static void test_custom_menu_set_y_get(void)
{
    entorno_sql("DELETE FROM custom_menus;");
    TEST_ASSERT_TRUE(is_custom_menu_enabled("torneos") == 0);
    set_custom_menu_enabled("torneos", 1);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("torneos") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT enabled FROM custom_menus WHERE menu_name = 'torneos';")
                     == 1);
    set_custom_menu_enabled("torneos", 0);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("torneos") == 0);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("no_existe") == 0);
}

/* ---- get_menu_* segun modo ---- */

static void test_get_menu_simple_oculta_avanzados(void)
{
    preparar_settings(0, 0, MODE_SIMPLE, 1, 1);
    const char *m = get_menu_camisetas();
    TEST_ASSERT_TRUE(m != NULL);
    TEST_ASSERT_TRUE(strcmp(m, get_text("menu_camisetas")) == 0);
    TEST_ASSERT_TRUE(get_menu_lesiones() != NULL);
    TEST_ASSERT_TRUE(get_menu_calendario() != NULL);
    TEST_ASSERT_TRUE(get_menu_tutorial() != NULL);
    TEST_ASSERT_TRUE(get_menu_equipos() == NULL);
    TEST_ASSERT_TRUE(get_menu_estadisticas() == NULL);
    TEST_ASSERT_TRUE(get_menu_logros() == NULL);
    TEST_ASSERT_TRUE(get_menu_exportar() == NULL);
    TEST_ASSERT_TRUE(get_menu_entrenador_ia() == NULL);
}

static void test_get_menu_advanced_muestra_todos(void)
{
    preparar_settings(0, 0, MODE_ADVANCED, 1, 1);
    TEST_ASSERT_TRUE(get_menu_camisetas() != NULL);
    TEST_ASSERT_TRUE(get_menu_equipos() != NULL);
    TEST_ASSERT_TRUE(get_menu_estadisticas() != NULL);
    TEST_ASSERT_TRUE(get_menu_logros() != NULL);
    TEST_ASSERT_TRUE(get_menu_exportar() != NULL);
    TEST_ASSERT_TRUE(get_menu_importar() != NULL);
    TEST_ASSERT_TRUE(get_menu_torneos() != NULL);
    TEST_ASSERT_TRUE(get_menu_entrenador_ia() != NULL);
    TEST_ASSERT_TRUE(get_menu_tiendas() != NULL);
    TEST_ASSERT_TRUE(get_menu_media() != NULL);
    TEST_ASSERT_TRUE(get_menu_resumen_compartible() != NULL);
    TEST_ASSERT_TRUE(get_menu_ranking_amigos() != NULL);
    TEST_ASSERT_TRUE(strcmp(get_menu_equipos(), get_text("menu_equipos")) == 0);
}

static void test_get_menu_custom_respeta_habilitados(void)
{
    entorno_sql("DELETE FROM custom_menus;");
    preparar_settings(0, 0, MODE_SIMPLE, 1, 1);
    settings_set_mode(MODE_CUSTOM);
    /* Los seis basicos quedan habilitados por defecto. */
    TEST_ASSERT_TRUE(get_menu_camisetas() != NULL);
    TEST_ASSERT_TRUE(get_menu_equipos() != NULL);
    /* Los avanzados arrancan apagados. */
    TEST_ASSERT_TRUE(get_menu_torneos() == NULL);
    TEST_ASSERT_TRUE(get_menu_ranking_amigos() == NULL);
    set_custom_menu_enabled("torneos", 1);
    TEST_ASSERT_TRUE(get_menu_torneos() != NULL);
    TEST_ASSERT_TRUE(strcmp(get_menu_torneos(), get_text("menu_torneos")) == 0);
    set_custom_menu_enabled("equipos", 0);
    TEST_ASSERT_TRUE(get_menu_equipos() == NULL);
}

static void test_get_menu_textos_estaticos(void)
{
    preparar_settings(0, 0, MODE_SIMPLE, 1, 1);
    TEST_ASSERT_TRUE(strcmp(get_menu_settings(), get_text("menu_settings")) == 0);
    TEST_ASSERT_TRUE(strcmp(get_menu_exit(), get_text("menu_exit")) == 0);
    TEST_ASSERT_TRUE(strcmp(get_menu_title(), get_text("menu_title")) == 0);
    TEST_ASSERT_TRUE(strcmp(get_menu_usuario(), get_text("menu_usuario")) == 0);
    TEST_ASSERT_TRUE(strcmp(get_settings_theme(), get_text("settings_theme")) == 0);
    TEST_ASSERT_TRUE(strcmp(get_settings_language(), get_text("settings_language")) == 0);
    TEST_ASSERT_TRUE(strcmp(get_show_current(), get_text("show_current")) == 0);
    TEST_ASSERT_TRUE(strcmp(get_reset_defaults(), get_text("reset_defaults")) == 0);
    TEST_ASSERT_TRUE(strcmp(get_menu_back(), get_text("menu_back")) == 0);
}

/* ---- menus interactivos ---- */

static void test_menu_custom_menus_alterna_y_sale(void)
{
    entorno_sql("DELETE FROM custom_menus;");
    /* Opcion 2 = camisetas: apagado -> encendido. */
    TEST_ASSERT_TRUE(mono_guion(menu_custom_menus, "2\n\n0\n") == MONO_OK);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("camisetas") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM custom_menus;") == 1);
    /* Otra vez: encendido -> apagado. */
    TEST_ASSERT_TRUE(mono_guion(menu_custom_menus, "2\n\n0\n") == MONO_OK);
    TEST_ASSERT_TRUE(is_custom_menu_enabled("camisetas") == 0);
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM custom_menus;") == 1);
}

static void test_menu_custom_menus_opcion_invalida_no_cambia(void)
{
    entorno_sql("DELETE FROM custom_menus;");
    TEST_ASSERT_TRUE(mono_guion(menu_custom_menus, "99\n\n0\n") == MONO_OK);
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM custom_menus;") == 0);
}

static void test_menu_color_acento_selecciona_color(void)
{
    preparar_settings(0, 0, 0, 1, 1);
    /* Opcion 2 corresponde al acento de indice 1 (AZUL). */
    TEST_ASSERT_TRUE(mono_guion(menu_color_acento, "2\n\n") == MONO_OK);
    TEST_ASSERT_TRUE(entorno_entero("SELECT acento FROM settings WHERE id = 1;") == ACENTO_AZUL);
    TEST_ASSERT_TRUE(settings_get()->acento == ACENTO_AZUL);
}

static void test_menu_color_acento_cero_no_cambia(void)
{
    preparar_settings(0, 0, 0, 1, 1);
    settings_set_acento(ACENTO_VERDE);
    TEST_ASSERT_TRUE(mono_guion(menu_color_acento, "0\n") == MONO_OK);
    TEST_ASSERT_TRUE(entorno_entero("SELECT acento FROM settings WHERE id = 1;") == ACENTO_VERDE);
}

static void test_menu_settings_cambia_tema_y_guarda(void)
{
    preparar_settings(0, 0, 0, 1, 1);
    /* 1 -> menu tema, 2 -> oscuro, ENTER (pausa), 0 -> volver, 0 -> salir. */
    TEST_ASSERT_TRUE(mono_guion(menu_settings, "1\n2\n\n0\n0\n") == MONO_OK);
    TEST_ASSERT_TRUE(entorno_entero("SELECT theme FROM settings WHERE id = 1;") == THEME_DARK);
    TEST_ASSERT_TRUE(settings_get()->theme == THEME_DARK);
    TEST_ASSERT_TRUE(strstr(mono_salida(), get_text("settings_saved")) != NULL);
}

static void test_menu_settings_cambia_idioma(void)
{
    preparar_settings(0, 0, 0, 1, 1);
    /* 2 -> menu idioma, 2 -> ingles, ENTER (pausa), 0 -> volver, 0 -> salir. */
    TEST_ASSERT_TRUE(mono_guion(menu_settings, "2\n2\n\n0\n0\n") == MONO_OK);
    TEST_ASSERT_TRUE(entorno_entero("SELECT language FROM settings WHERE id = 1;") == 1);
    TEST_ASSERT_TRUE(settings_get()->language == LANGUAGE_ENGLISH);
}

static void test_reset_defaults_confirma_limpia(void)
{
    preparar_settings(THEME_DARK, LANGUAGE_ENGLISH, MODE_ADVANCED, TEXT_SIZE_LARGE, 0);
    settings_set_acento(ACENTO_AMARILLO);
    entorno_sql("DELETE FROM usuario;");
    entorno_sql("INSERT INTO usuario (id, nombre) VALUES (1, 'Ana');");

    /* 6 -> reset, S -> confirmar, ENTER (pausa), 0 -> salir. */
    TEST_ASSERT_TRUE(mono_guion(menu_settings, "6\nS\n\n0\n") == MONO_OK);

    TEST_ASSERT_TRUE(entorno_entero("SELECT theme FROM settings WHERE id = 1;") == THEME_LIGHT);
    TEST_ASSERT_TRUE(entorno_entero("SELECT language FROM settings WHERE id = 1;") == 0);
    TEST_ASSERT_TRUE(entorno_entero("SELECT mode FROM settings WHERE id = 1;") == MODE_SIMPLE);
    TEST_ASSERT_TRUE(entorno_entero("SELECT text_size FROM settings WHERE id = 1;") ==
                     TEXT_SIZE_MEDIUM);
    TEST_ASSERT_TRUE(entorno_entero("SELECT colores FROM settings WHERE id = 1;") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT acento FROM settings WHERE id = 1;") ==
                     ACENTO_CELESTE);
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM usuario;") == 0);
    TEST_ASSERT_TRUE(settings_get()->theme == THEME_LIGHT);
    TEST_ASSERT_TRUE(settings_get()->acento == ACENTO_CELESTE);
}

static void test_reset_defaults_cancela_no_cambia(void)
{
    preparar_settings(THEME_DARK, LANGUAGE_ENGLISH, MODE_ADVANCED, TEXT_SIZE_LARGE, 0);
    settings_set_acento(ACENTO_VIOLETA);
    entorno_sql("DELETE FROM usuario;");
    entorno_sql("INSERT INTO usuario (id, nombre) VALUES (1, 'Ana');");

    /* 6 -> reset, N -> cancelar, ENTER (pausa), 0 -> salir. */
    TEST_ASSERT_TRUE(mono_guion(menu_settings, "6\nN\n\n0\n") == MONO_OK);

    TEST_ASSERT_TRUE(entorno_entero("SELECT theme FROM settings WHERE id = 1;") == THEME_DARK);
    TEST_ASSERT_TRUE(entorno_entero("SELECT language FROM settings WHERE id = 1;") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT mode FROM settings WHERE id = 1;") == MODE_ADVANCED);
    TEST_ASSERT_TRUE(entorno_entero("SELECT text_size FROM settings WHERE id = 1;") ==
                     TEXT_SIZE_LARGE);
    TEST_ASSERT_TRUE(entorno_entero("SELECT colores FROM settings WHERE id = 1;") == 0);
    TEST_ASSERT_TRUE(entorno_entero("SELECT acento FROM settings WHERE id = 1;") ==
                     ACENTO_VIOLETA);
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM usuario;") == 1);
}

int main(void)
{
    if (!entorno_abrir("settings_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_init_carga_valores_guardados);
    RUN_TEST(test_init_colores_null_usa_default);
    RUN_TEST(test_init_sin_fila_opcion_simple_crea_config);
    RUN_TEST(test_init_sin_fila_opcion_invalida_guarda_simple);
    RUN_TEST(test_save_conserva_columnas_extra);
    RUN_TEST(test_set_theme_y_text_size_persisten);
    RUN_TEST(test_set_language_persiste);
    RUN_TEST(test_set_colores_normaliza_a_cero_o_uno);
    RUN_TEST(test_set_acento_valida_rango);
    RUN_TEST(test_set_mode_custom_habilita_menus_basicos);
    RUN_TEST(test_set_mode_custom_no_pisa_menus_deshabilitados);
    RUN_TEST(test_custom_menu_set_y_get);
    RUN_TEST(test_get_menu_simple_oculta_avanzados);
    RUN_TEST(test_get_menu_advanced_muestra_todos);
    RUN_TEST(test_get_menu_custom_respeta_habilitados);
    RUN_TEST(test_get_menu_textos_estaticos);
    RUN_TEST(test_menu_custom_menus_alterna_y_sale);
    RUN_TEST(test_menu_custom_menus_opcion_invalida_no_cambia);
    RUN_TEST(test_menu_color_acento_selecciona_color);
    RUN_TEST(test_menu_color_acento_cero_no_cambia);
    RUN_TEST(test_menu_settings_cambia_tema_y_guarda);
    RUN_TEST(test_menu_settings_cambia_idioma);
    RUN_TEST(test_reset_defaults_confirma_limpia);
    RUN_TEST(test_reset_defaults_cancela_no_cambia);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
