#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

/*
 * Estilos de consola: sin consola la salida queda sin codigos, colores y barras
 * con la deteccion forzada, racha del inicio, calendario y el ajuste de colores.
 */

#include "test_db_fixture.h"
#include "test_guion.h"
#include "calendario.h"
#include "camiseta.h"
#include "cancha.h"
#include "estilo.h"
#include "partido.h"
#include "settings.h"
#include "utils.h"
#include <math.h>
#include <string.h>

#define PERFIL_TEST "test_estilo"

void setUp(void)
{
    abrir_base_limpia();
    estilo_test_forzar(-1, 0);
    estilo_fijar_colores(1);
    estilo_fijar_base("0", 0);
    estilo_fijar_acento(ACENTO_CELESTE);
}

void tearDown(void)
{
    estilo_test_forzar(-1, -1);
    cerrar_y_borrar_base();
}

/* La salida redirigida sale con \r\n en Windows. */
static char *correr_sin_cr(void (*accion)(void), const char *guion)
{
    char *salida = correr_con_guion(accion, guion);
    size_t escrito = 0;
    for (size_t i = 0; salida[i] != '\0'; i++)
    {
        if (salida[i] != '\r')
        {
            salida[escrito++] = salida[i];
        }
    }
    salida[escrito] = '\0';
    return salida;
}

static void imprimir_mensajes(void)
{
    ui_exito("\n  Guardado: %s\n\n", "ok");
    ui_error("Error %d\n", 7);
    ui_aviso("Cuidado");
}

static void test_sin_consola_el_texto_queda_igual(void)
{
    char *salida = correr_sin_cr(imprimir_mensajes, "");
    TEST_ASSERT_EQUAL_STRING("\n  Guardado: ok\n\nError 7\nCuidado", salida);
    free(salida);
}

static void test_con_color_el_codigo_rodea_solo_el_texto(void)
{
    estilo_test_forzar(1, 0);
    char *salida = correr_sin_cr(imprimir_mensajes, "");
    TEST_ASSERT_EQUAL_STRING("\n  \033[32m+ Guardado: ok\033[0m\n\n"
                             "\033[1;31mx Error 7\033[0m\n"
                             "\033[33m! Cuidado\033[0m",
                             salida);
    free(salida);
}

static void test_el_fin_vuelve_al_color_del_tema(void)
{
    estilo_test_forzar(1, 0);
    estilo_fijar_base("0;37;44", 1);
    TEST_ASSERT_EQUAL_STRING("\033[0;37;44m", estilo_fin());
    TEST_ASSERT_EQUAL_STRING("\033[0;40;92m", estilo(ESTILO_EXITO));
    estilo_test_forzar(0, 0);
    TEST_ASSERT_EQUAL_STRING("", estilo_fin());
    TEST_ASSERT_EQUAL_STRING("", estilo(ESTILO_EXITO));
}

#ifdef _WIN32
static const char *g_release_json;

static void avisar_release(void)
{
    char ruta[1024];
    FILE *f = NULL;
    TEST_ASSERT_TRUE(app_ruta_temporal(ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, ruta, "wb"));
    fputs(g_release_json, f);
    fclose(f);
    actualizacion_test_avisar(ruta);
    remove(ruta);
}

static int avisa_version_nueva(const char *json)
{
    g_release_json = json;
    char *salida = correr_sin_cr(avisar_release, "\n");
    int avisa = strstr(salida, "NUEVA VERSION") != NULL;
    free(salida);
    return avisa;
}

static void test_aviso_de_actualizacion(void)
{
    TEST_ASSERT_TRUE(avisa_version_nueva("{\"tag_name\":\"Version-99.0\"}"));
    TEST_ASSERT_TRUE(avisa_version_nueva("{\"tag_name\":\"v99.1.2\"}"));
    TEST_ASSERT_TRUE(avisa_version_nueva("{\"tag_name\":\"99.1\"}"));
    TEST_ASSERT_FALSE(avisa_version_nueva("{\"tag_name\":\"Version-1.0.5\"}"));
    TEST_ASSERT_FALSE(avisa_version_nueva("{\"message\":\"rate limit\"}"));
    TEST_ASSERT_FALSE(avisa_version_nueva("no es json"));
    TEST_ASSERT_FALSE(avisa_version_nueva(""));
}
#endif

static void test_barra_limites(void)
{
    char barra[64];
    barra_armar(barra, sizeof(barra), 50.0, 4);
    TEST_ASSERT_EQUAL_STRING("[##--]", barra);
    barra_armar(barra, sizeof(barra), -10.0, 4);
    TEST_ASSERT_EQUAL_STRING("[----]", barra);
    barra_armar(barra, sizeof(barra), 250.0, 4);
    TEST_ASSERT_EQUAL_STRING("[####]", barra);
    barra_armar(barra, sizeof(barra), (double)NAN, 4);
    TEST_ASSERT_EQUAL_STRING("[----]", barra);
    barra_armar(barra, sizeof(barra), 99.9, 4);
    TEST_ASSERT_EQUAL_STRING("[###-]", barra);

    estilo_test_forzar(-1, 1);
    barra_armar(barra, sizeof(barra), 50.0, 2);
    TEST_ASSERT_EQUAL_STRING("[\xE2\x96\x88\xE2\x96\x91]", barra);
    /* Sin lugar no corta un caracter por la mitad. */
    barra_armar(barra, 6, 100.0, 4);
    TEST_ASSERT_EQUAL_STRING("[\xE2\x96\x88", barra);
}

static void avanzar_progreso(void)
{
    progreso_actualizar("Subiendo", 1, 2);
    progreso_fin();
}

static void test_progreso_no_escribe_sin_consola(void)
{
    char *salida = correr_con_guion(avanzar_progreso, "");
    TEST_ASSERT_EQUAL_STRING("", salida);
    free(salida);
}

static void crear_partidos(void)
{
    exec_ok("INSERT INTO cancha(id, nombre) VALUES(1, 'La Bombonerita');");
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Titular');");
    exec_ok("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
            "resultado, tipo_partido) VALUES"
            "(1, 1, '2026-03-01 20:00', 1, 0, 1, 1, 1),"
            "(2, 1, '2026-03-02 20:00', 1, 0, 1, 3, 1),"
            "(3, 1, '2026-03-03 20:00', 1, 0, 1, 2, 1),"
            "(4, 1, '2026-03-04 20:00', 1, 0, 1, 1, 3),"
            "(5, 1, '2026-03-05 21:30', 2, 1, 1, 1, 1);");
}

static void test_racha_sin_entrenamientos_y_del_mas_reciente(void)
{
    int racha[5];
    TEST_ASSERT_EQUAL_INT(0, partido_racha_reciente(racha, 5));
    crear_partidos();
    TEST_ASSERT_EQUAL_INT(4, partido_racha_reciente(racha, 5));
    TEST_ASSERT_EQUAL_INT(1, racha[0]);
    TEST_ASSERT_EQUAL_INT(2, racha[1]);
    TEST_ASSERT_EQUAL_INT(3, racha[2]);
    TEST_ASSERT_EQUAL_INT(1, racha[3]);
    TEST_ASSERT_EQUAL_INT(2, partido_racha_reciente(racha, 2));
}

static void ver_marzo(void)
{
    mostrar_calendario_mes(3, 2026);
}

static void ver_cinco_de_marzo(void)
{
    mostrar_eventos_dia(5, 3, 2026);
}

static void test_calendario_marca_los_dias_con_partido(void)
{
    crear_partidos();
    char *salida = correr_con_guion(ver_marzo, "");
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(salida, "  5P "), salida);
    TEST_ASSERT_NULL_MESSAGE(strstr(salida, "  6P "), salida);
    free(salida);

    salida = correr_con_guion(ver_cinco_de_marzo, "\n");
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(salida, "21:30 - La Bombonerita | Goles: 2, Asistencias: 1"),
                                 salida);
    free(salida);
}

/* Todas las filas del recuadro miden lo mismo. */
static void test_calendario_recuadro_parejo(void)
{
    char *salida = correr_sin_cr(ver_marzo, "");
    int filas = 0;
    const char *linea = salida;
    while (*linea != '\0')
    {
        size_t largo = strcspn(linea, "\n");
        if (linea[0] == '|' || linea[0] == '+')
        {
            TEST_ASSERT_EQUAL_INT_MESSAGE(64, (int)largo, linea);
            filas++;
        }
        linea += largo + (linea[largo] == '\n');
    }
    TEST_ASSERT_TRUE(filas > 8);
    free(salida);
}

static void test_guardar_ajustes_conserva_lo_demas(void)
{
    exec_ok("INSERT OR REPLACE INTO settings(id, botin_predeterminado, image_viewer) "
            "VALUES(1, 9, 'visor');");
    settings_init();
    settings_set_colores(0);
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT colores FROM settings WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(9, consultar_int("SELECT botin_predeterminado FROM settings;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT image_viewer = 'visor' FROM settings;"));
    settings_set_colores(1);
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT colores FROM settings WHERE id = 1;"));
}

static void test_acento_cambia_titulo_y_acento(void)
{
    estilo_test_forzar(1, 0);
    TEST_ASSERT_EQUAL_STRING("\033[36m", estilo(ESTILO_ACENTO));
    TEST_ASSERT_EQUAL_STRING("\033[1;36m", estilo(ESTILO_TITULO));

    estilo_fijar_acento(ACENTO_VIOLETA);
    TEST_ASSERT_EQUAL_STRING("\033[35m", estilo(ESTILO_ACENTO));
    TEST_ASSERT_EQUAL_STRING("\033[1;35m", estilo(ESTILO_TITULO));
    TEST_ASSERT_EQUAL_STRING("\033[32m", estilo(ESTILO_EXITO));

    estilo_fijar_base("0;37;44", 1);
    TEST_ASSERT_EQUAL_STRING("\033[0;40;95m", estilo(ESTILO_ACENTO));
    TEST_ASSERT_EQUAL_STRING("\033[0;40;1;95m", estilo(ESTILO_TITULO));

    estilo_fijar_acento(ACENTO_TOTAL);
    TEST_ASSERT_EQUAL_STRING("\033[0;40;96m", estilo(ESTILO_ACENTO));
}

static void test_guardar_acento(void)
{
    exec_ok("INSERT OR REPLACE INTO settings(id, botin_predeterminado) VALUES(1, 9);");
    settings_init();
    TEST_ASSERT_EQUAL_INT(ACENTO_CELESTE, settings_get()->acento);
    settings_set_acento(ACENTO_AZUL);
    TEST_ASSERT_EQUAL_INT(ACENTO_AZUL, consultar_int("SELECT acento FROM settings WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(9, consultar_int("SELECT botin_predeterminado FROM settings;"));

    estilo_fijar_acento(ACENTO_CELESTE);
    settings_init();
    estilo_test_forzar(1, 0);
    TEST_ASSERT_EQUAL_INT(ACENTO_AZUL, settings_get()->acento);
    TEST_ASSERT_EQUAL_STRING("\033[94m", estilo(ESTILO_ACENTO));
}

static void test_menu_color_de_acento(void)
{
    exec_ok("INSERT OR REPLACE INTO settings(id) VALUES(1);");
    settings_init();
    char *salida = correr_sin_cr(menu_color_acento, "3\n");
    TEST_ASSERT_NOT_NULL(strstr(salida, "Violeta"));
    TEST_ASSERT_EQUAL_INT(ACENTO_VIOLETA, consultar_int("SELECT acento FROM settings WHERE id = 1;"));
    free(salida);

    salida = correr_sin_cr(menu_color_acento, "0\n");
    TEST_ASSERT_EQUAL_INT(ACENTO_VIOLETA, consultar_int("SELECT acento FROM settings WHERE id = 1;"));
    free(salida);

    salida = correr_sin_cr(menu_color_acento, "");
    TEST_ASSERT_EQUAL_INT(ACENTO_VIOLETA, settings_get()->acento);
    free(salida);
}

static void cargar_listados(void)
{
    exec_ok("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte'), (2, 'Sur');");
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Titular'), (2, 'Suplente');");
    exec_ok("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
            "resultado) VALUES(1, 1, '2026-03-05 20:00', 2, 1, 1, 1);");
    estilo_test_forzar(1, 0);
}

static void verificar_listado(void (*listar)(void), const char *victoria, const char *empate,
                              const char *derrota)
{
    char *salida = correr_sin_cr(listar, "0\n");
    TEST_ASSERT_NULL(strstr(salida, "\033[2m")); /* ninguna fila atenuada */
    TEST_ASSERT_NOT_NULL(strstr(salida, victoria));
    TEST_ASSERT_NOT_NULL(strstr(salida, empate));
    TEST_ASSERT_NOT_NULL(strstr(salida, derrota));
    free(salida);
}

static void test_listado_de_camisetas_con_colores(void)
{
    cargar_listados();
    verificar_listado(listar_camisetas, "\033[32mVictoria:  1 (100.0%)\033[0m",
                      "\033[33mEmpate:  0 (0.0%)\033[0m", "\033[1;31mDerrota:  0 (0.0%)\033[0m");
    verificar_listado(listar_camisetas, "\033[32mV: 1 (100.0%)\033[0m",
                      "\033[33mE: 0 (0.0%)\033[0m", "\033[1;31mD: 0 (0.0%)\033[0m");

    char *salida = correr_sin_cr(listar_camisetas, "0\n");
    TEST_ASSERT_NOT_NULL(strstr(salida, "\033[1;35m>>> MAS EFECTIVA"));
    free(salida);
}

static void test_listado_de_canchas_con_colores(void)
{
    cargar_listados();
    verificar_listado(listar_canchas, "\033[32mVictorias:  1 (100.0%)\033[0m",
                      "\033[33mEmpates:  0 (0.0%)\033[0m", "\033[1;31mDerrotas:  0 (0.0%)\033[0m");
    verificar_listado(listar_canchas, "\033[32mVictorias: 1 (100.0%)\033[0m",
                      "\033[33mEmpates: 0 (0.0%)\033[0m", "\033[1;31mDerrotas: 0 (0.0%)\033[0m");
}

/* Sin colores el texto queda como siempre. */
static void test_listado_sin_colores(void)
{
    cargar_listados();
    estilo_test_forzar(0, 0);
    char *salida = correr_sin_cr(listar_camisetas, "0\n");
    TEST_ASSERT_NOT_NULL(strstr(salida, "Victoria:  1 (100.0%) | Empate:  0 (0.0%) | "
                                "Derrota:  0 (0.0%) | Prom (Goles+Asist)/Partido: 3.00"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "     >>> MAS EFECTIVA (mayor goles+asistencias) <<<\n"));
    free(salida);
}

int main(void)
{
    if (!guion_iniciar(PERFIL_TEST))
    {
        return 1;
    }

    UNITY_BEGIN();

    RUN_TEST(test_sin_consola_el_texto_queda_igual);
    RUN_TEST(test_con_color_el_codigo_rodea_solo_el_texto);
    RUN_TEST(test_el_fin_vuelve_al_color_del_tema);
    RUN_TEST(test_barra_limites);
#ifdef _WIN32
    RUN_TEST(test_aviso_de_actualizacion);
#endif
    RUN_TEST(test_progreso_no_escribe_sin_consola);
    RUN_TEST(test_racha_sin_entrenamientos_y_del_mas_reciente);
    RUN_TEST(test_calendario_marca_los_dias_con_partido);
    RUN_TEST(test_calendario_recuadro_parejo);
    RUN_TEST(test_guardar_ajustes_conserva_lo_demas);
    RUN_TEST(test_acento_cambia_titulo_y_acento);
    RUN_TEST(test_guardar_acento);
    RUN_TEST(test_menu_color_de_acento);
    RUN_TEST(test_listado_de_camisetas_con_colores);
    RUN_TEST(test_listado_de_canchas_con_colores);
    RUN_TEST(test_listado_sin_colores);

    return UNITY_END();
}
