/*
 * Cubre busqueda.c: busqueda por tabla (canchas, jugadores, partidos,
 * lesiones, torneos, temporadas, financiamiento), paginacion, menu y
 * busqueda global.
 *
 * SOSPECHA: buscar_en_equipos: la consulta de datos selecciona la columna
 *   `modalidad`, inexistente en la tabla equipo (tiene tipo/tipo_futbol);
 *   con coincidencias devuelve el conteo pero no imprime ninguna fila.
 * SOSPECHA: buscar_en_camisetas: consulta la columna `color`, inexistente
 *   en camiseta (hay color_principal/color_secundario); siempre devuelve 0.
 * SOSPECHA: buscar_en_bienestar: consulta la columna `descripcion`,
 *   inexistente en bienestar_objetivo (tiene nombre y notas); siempre 0.
 */

#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "busqueda.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static int (*g_busqueda)(const char *) = NULL;
static const char *g_argumento = "";
static int g_retorno = -1;
static char g_termino_global[64];

static void envoltorio_busqueda(void)
{
    g_retorno = g_busqueda(g_argumento);
}

static void envoltorio_global(void)
{
    buscar_global(g_termino_global);
}

static void sembrar_21_canchas(void)
{
    for (int i = 1; i <= 21; i++)
    {
        char sql[128];
        snprintf(sql, sizeof(sql),
                 "INSERT INTO cancha (id, nombre) VALUES (%d, 'Pag %02d');", i, i);
        entorno_sql(sql);
    }
}

static void sembrar_datos_global(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha Alpha');");
    entorno_sql("INSERT INTO camiseta (id, nombre, color_principal) "
                "VALUES (1, 'Verde', 'Verde');");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES (1, 1, '2024-03-01 18:00', 1, 0, 1);");
    entorno_sql("INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES (1, 'Otro Equipo', 1, 1, 11);");
    entorno_sql("INSERT INTO jugador (id, equipo_id, nombre, numero, posicion, es_capitan) "
                "VALUES (1, 1, 'Alpha Jugador', 5, 1, 0);");
    entorno_sql("INSERT INTO lesion (id, jugador, tipo, descripcion, fecha, camiseta_id) "
                "VALUES (1, 'Pedro', 'Golpe', 'dolor alpha', '2024-04-01', 1);");
    entorno_sql("INSERT INTO torneo (id, nombre, tiene_equipo_fijo, cantidad_equipos, "
                "tipo_torneo, formato_torneo) VALUES (1, 'Torneo Alpha', 0, 8, 2, 1);");
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin) "
                "VALUES (1, 'Temporada Beta', 2022, '2022-01-01', '2022-12-31');");
    entorno_sql("INSERT INTO financiamiento (id, fecha, tipo, categoria, descripcion, monto, "
                "item_especifico) VALUES (1, '2024-05-01', 1, 1, 'Gasto alpha', 100.0, 'x');");
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

static void test_canchas_muestra_y_ordena(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha Uno');");
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (2, 'Cancha Dos');");

    g_busqueda = buscar_en_canchas;
    g_argumento = "cancha";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(2, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Canchas encontradas:"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 1: Cancha Uno"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 2: Cancha Dos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina 1/1  (1-2 de 2)"));
    const char *pos_dos = strstr(salida, "ID 2: Cancha Dos");
    const char *pos_uno = strstr(salida, "ID 1: Cancha Uno");
    TEST_ASSERT_TRUE(pos_dos < pos_uno);
}

static void test_canchas_sin_resultados(void)
{
    g_busqueda = buscar_en_canchas;
    g_argumento = "noexiste";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(0, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "No se encontraron resultados"));
    TEST_ASSERT_NULL(strstr(salida, "ID "));
}

static void test_partidos_muestra_fecha_hora_y_ordena_desc(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Estadio Central');");
    entorno_sql("INSERT INTO camiseta (id, nombre, color_principal) VALUES (1, 'Roja', 'Rojo');");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES (1, 1, '2024-05-10 19:30', 2, 1, 1);");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES (2, 1, '2024-06-15 21:00', 0, 3, 1);");

    g_busqueda = buscar_en_partidos;
    g_argumento = "central";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(2, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Partidos encontrados:"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "2024-06-15 21:00"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "2024-05-10 19:30"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Roja"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina 1/1  (1-2 de 2)"));
    const char *junio = strstr(salida, "2024-06-15");
    const char *mayo = strstr(salida, "2024-05-10");
    TEST_ASSERT_TRUE(junio < mayo);
}

static void test_partido_sin_cancha_usa_texto_por_defecto(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre, color_principal) VALUES (1, 'Roja', 'Rojo');");
    entorno_sql("PRAGMA foreign_keys = OFF;");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES (1, 99, '2024-07-01 10:00', 1, 0, 1);");
    entorno_sql("PRAGMA foreign_keys = ON;");

    g_busqueda = buscar_en_partidos;
    g_argumento = "roja";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(1, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Sin cancha"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Roja"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "2024-07-01 10:00"));
}

static void test_jugadores_muestra_numero_y_posicion(void)
{
    entorno_sql("INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES (1, 'Equipo Base', 1, 1, 11);");
    entorno_sql("INSERT INTO jugador (id, equipo_id, nombre, numero, posicion, es_capitan) "
                "VALUES (1, 1, 'Lionel', 10, 2, 1);");

    g_busqueda = buscar_en_jugadores;
    g_argumento = "lio";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(1, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Jugadores encontrados:"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 1: Lionel (#10, Pos: 2)"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina 1/1  (1-1 de 1)"));
}

static void test_lesiones_busca_por_tipo_y_jugador(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre, color_principal) VALUES (1, 'Roja', 'Rojo');");
    entorno_sql("INSERT INTO lesion (id, jugador, tipo, descripcion, fecha, camiseta_id) "
                "VALUES (1, 'Juan Perez', 'Esguince', 'Torcedura de tobillo', '2024-02-01', 1);");

    g_busqueda = buscar_en_lesiones;
    g_argumento = "esguince";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(1, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 1: Juan Perez - Esguince (Torcedura de tobillo)"));

    g_argumento = "perez";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");
    salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(1, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Juan Perez"));
}

static void test_torneos_muestra_tipo(void)
{
    entorno_sql("INSERT INTO torneo (id, nombre, tiene_equipo_fijo, cantidad_equipos, "
                "tipo_torneo, formato_torneo) VALUES (1, 'Copa Verano', 0, 8, 2, 1);");

    g_busqueda = buscar_en_torneos;
    g_argumento = "verano";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(1, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Torneos encontrados:"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 1: Copa Verano (Tipo: 2)"));
}

static void test_temporadas_busca_nombre_y_descripcion(void)
{
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, descripcion) "
                "VALUES (1, 'Temporada Alfa', 2024, '2024-01-01', '2024-12-31', NULL);");
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, descripcion) "
                "VALUES (2, 'Beta', 2023, '2023-01-01', '2023-12-31', 'pretemporada especial');");

    g_busqueda = buscar_en_temporadas;
    g_argumento = "temporada";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(2, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 1: Temporada Alfa (2024)"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 2: Beta (2023)"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina 1/1  (1-2 de 2)"));
    const char *p_alfa = strstr(salida, "Temporada Alfa");
    const char *p_beta = strstr(salida, "ID 2: Beta");
    TEST_ASSERT_TRUE(p_alfa < p_beta);
}

static void test_financiamiento_busca_por_item_y_descripcion(void)
{
    entorno_sql("INSERT INTO financiamiento (id, fecha, tipo, categoria, descripcion, monto, "
                "item_especifico) VALUES (1, '2024-01-10', 1, 1, 'Compra de pelotas', 1500.5, 'Pelotas');");
    entorno_sql("INSERT INTO financiamiento (id, fecha, tipo, categoria, descripcion, monto, "
                "item_especifico) VALUES (2, '2024-02-05', 2, 1, 'Pago arbitro', 800.0, 'Arbitraje');");

    g_busqueda = buscar_en_financiamiento;
    g_argumento = "arbitraje";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(1, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 2: Pago arbitro"));

    g_argumento = "pelotas";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");
    salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(1, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 1: Compra de pelotas"));
}

static void test_equipos_sin_resultados(void)
{
    g_busqueda = buscar_en_equipos;
    g_argumento = "zz";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(0, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Equipos encontrados:"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "No se encontraron resultados"));
}

static void test_camisetas_vacio_devuelve_cero(void)
{
    g_busqueda = buscar_en_camisetas;
    g_argumento = "zz";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(0, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Camisetas encontradas:"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "No se encontraron resultados"));
}

static void test_bienestar_vacio_devuelve_cero(void)
{
    g_busqueda = buscar_en_bienestar;
    g_argumento = "zz";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(0, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Bienestar encontrado:"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "No se encontraron resultados"));
}

static void test_canchas_paginacion_siguiente_y_salir(void)
{
    sembrar_21_canchas();

    g_busqueda = buscar_en_canchas;
    g_argumento = "pag";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "N\n0\n");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(21, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina 1/2  (1-20 de 21)"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina 2/2  (21-21 de 21)"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 21: Pag 21"));
}

static void test_canchas_paginacion_anterior_en_pagina_1_sale(void)
{
    sembrar_21_canchas();

    g_busqueda = buscar_en_canchas;
    g_argumento = "pag";
    g_retorno = -1;
    mono_guion(envoltorio_busqueda, "a\n");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(21, g_retorno);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina 1/2  (1-20 de 21)"));
    TEST_ASSERT_NULL(strstr(salida, "Pagina 2/2"));
}

static void test_menu_termino_corto(void)
{
    mono_guion(menu_busqueda_global, "a\n\n");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_NOT_NULL(strstr(salida, "al menos 2 caracteres"));
    TEST_ASSERT_NULL(strstr(salida, "Total de resultados"));
}

static void test_menu_termino_minimo_dos_caracteres(void)
{
    mono_guion(menu_busqueda_global, "ab\n\n");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Buscando: \"ab\""));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total de resultados: 0"));
}

static void test_buscar_global_suma_totales(void)
{
    sembrar_datos_global();
    snprintf(g_termino_global, sizeof(g_termino_global), "%s", "alpha");

    mono_guion(envoltorio_global, "\n");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Buscando: \"alpha\""));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total de resultados: 6"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 1: Cancha Alpha"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "ID 1: Alpha Jugador (#5, Pos: 1)"));
}

static void test_menu_busqueda_global_valida(void)
{
    sembrar_datos_global();

    mono_guion(menu_busqueda_global, "alpha\n\n");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total de resultados: 6"));
}

int main(void)
{
    if (!entorno_abrir("busqueda_flujos"))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_canchas_muestra_y_ordena);
    RUN_TEST(test_canchas_sin_resultados);
    RUN_TEST(test_partidos_muestra_fecha_hora_y_ordena_desc);
    RUN_TEST(test_partido_sin_cancha_usa_texto_por_defecto);
    RUN_TEST(test_jugadores_muestra_numero_y_posicion);
    RUN_TEST(test_lesiones_busca_por_tipo_y_jugador);
    RUN_TEST(test_torneos_muestra_tipo);
    RUN_TEST(test_temporadas_busca_nombre_y_descripcion);
    RUN_TEST(test_financiamiento_busca_por_item_y_descripcion);
    RUN_TEST(test_equipos_sin_resultados);
    RUN_TEST(test_camisetas_vacio_devuelve_cero);
    RUN_TEST(test_bienestar_vacio_devuelve_cero);
    RUN_TEST(test_canchas_paginacion_siguiente_y_salir);
    RUN_TEST(test_canchas_paginacion_anterior_en_pagina_1_sale);
    RUN_TEST(test_menu_termino_corto);
    RUN_TEST(test_menu_termino_minimo_dos_caracteres);
    RUN_TEST(test_buscar_global_suma_totales);
    RUN_TEST(test_menu_busqueda_global_valida);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
