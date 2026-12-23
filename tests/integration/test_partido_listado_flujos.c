/*
 * Tests de partido_listado.c (listar_partidos y sus flujos por menu).
 * Cubre: listado vacio, paginacion persistida y modos, navegacion entre paginas,
 * filtros (identidad, rangos, presencia de goles/asistencias, tag, favoritos,
 * clima, franja, limpiar), ranking por temperatura y busqueda por numero.
 * SOSPECHA: partido_listado_menu_orden: las etiquetas "Mas Antiguo Primero" y
 *   "Mas Reciente Primero" estan invertidas respecto de lo que devuelven; la
 *   opcion 1 (Mas Antiguo) deja orden DESC y la 2 (Mas Reciente) deja ASC.
 */
#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "partido.h"
#include <stdio.h>
#include <string.h>

static void preparar_cancha_y_camiseta(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Cancha Uno')");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Camiseta Uno')");
}

static void insertar_partido(int id, const char *fecha, int cancha_id, int camiseta_id,
                             int goles, int asistencias)
{
    char sql[512];

    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
             "VALUES(%d, %d, '%s', %d, %d, %d)",
             id, cancha_id, fecha, goles, asistencias, camiseta_id);
    entorno_sql(sql);
}

static void insertar_partidos_basicos(int cantidad)
{
    char fecha[32];
    int i;

    preparar_cancha_y_camiseta();
    for (i = 1; i <= cantidad; i++)
    {
        snprintf(fecha, sizeof(fecha), "2024-01-%02d 10:00", i);
        insertar_partido(i, fecha, 1, 1, 0, 0);
    }
}

static void test_base_vacia_crea_config_y_muestra_sin_partidos(void)
{
    MonoFin fin;
    const char *salida;

    fin = mono_guion(listar_partidos, "3\n\n0\n");
    salida = mono_salida();

    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(5, entorno_entero(
                              "SELECT partidos_por_pagina FROM partido_listado_config WHERE id = 1"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina 1 de 1 | Total: 0 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Paginacion: 5 por pagina"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Orden: Del Mas Antiguo Primero"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 0"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "No hay partidos para los filtros seleccionados."));
    TEST_ASSERT_NOT_NULL(strstr(salida, "No hay paginas disponibles con los filtros actuales."));
}

static void test_paginacion_menu_guarda_todos_y_deshabilita_navegacion(void)
{
    const char *salida;

    insertar_partidos_basicos(3);

    (void)mono_guion(listar_partidos, "4\n11\n0\n");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero(
                              "SELECT partidos_por_pagina FROM partido_listado_config WHERE id = 1"));

    (void)mono_guion(listar_partidos, "1\n\n2\n\n3\n\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "Paginacion: Todos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 3 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Navegacion por pagina deshabilitada en este modo."));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero(
                              "SELECT partidos_por_pagina FROM partido_listado_config WHERE id = 1"));
}

static void test_paginacion_menu_opcion_invalida_no_guarda(void)
{
    const char *salida;

    insertar_partidos_basicos(3);

    (void)mono_guion(listar_partidos, "4\n99\n\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "PAGINACION"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Opcion invalida."));
    TEST_ASSERT_EQUAL_INT(5, entorno_entero(
                              "SELECT partidos_por_pagina FROM partido_listado_config WHERE id = 1"));
}

static void test_config_invalida_usa_cinco_por_pagina(void)
{
    const char *salida;

    insertar_partidos_basicos(6);
    entorno_sql("CREATE TABLE IF NOT EXISTS partido_listado_config ("
                "id INTEGER PRIMARY KEY CHECK(id = 1), "
                "partidos_por_pagina INTEGER NOT NULL DEFAULT 5)");
    entorno_sql("INSERT INTO partido_listado_config(id, partidos_por_pagina) VALUES(1, 7)");

    (void)mono_guion(listar_partidos, "0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina 1 de 2 | Total: 6 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Paginacion: 5 por pagina"));
}

static void test_navegacion_paginas_y_pagina_invalida(void)
{
    const char *salida;

    insertar_partidos_basicos(6);

    (void)mono_guion(listar_partidos, "2\n3\n99\n\n1\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina 1 de 2 | Total: 6 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina 2 de 2 | Total: 6 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Pagina invalida (1 a 2)."));
}

static void test_primera_y_ultima_pagina_avisan(void)
{
    const char *salida;

    insertar_partidos_basicos(3);

    (void)mono_guion(listar_partidos, "1\n\n2\n\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "Ya esta en la primera pagina."));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Ya esta en la ultima pagina."));
}

static void test_filtro_tipo_partido_afecta_total(void)
{
    const char *salida;

    insertar_partidos_basicos(3);
    entorno_sql("UPDATE partido SET tipo_partido = 2 WHERE id IN (1, 2)");

    (void)mono_guion(listar_partidos, "5\n3\n2\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "3) Tipo de partido: Torneo"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 2 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 1"));
}

static void test_filtro_cancha_rechaza_id_invalido_y_aplica_valido(void)
{
    const char *salida;

    preparar_cancha_y_camiseta();
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(2, 'Cancha Dos')");
    insertar_partido(1, "2024-02-01 10:00", 1, 1, 0, 0);
    insertar_partido(2, "2024-02-02 10:00", 2, 1, 0, 0);
    insertar_partido(3, "2024-02-03 10:00", 1, 1, 0, 0);

    (void)mono_guion(listar_partidos, "5\n1\n9999999\n1\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "1) Cancha ID: 1"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 2 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 1"));
}

static void test_presencia_goles_cicla_estados(void)
{
    const char *salida;

    insertar_partidos_basicos(3);
    entorno_sql("UPDATE partido SET goles = 2 WHERE id = 1");

    (void)mono_guion(listar_partidos, "5\n15\n15\n15\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "15) Presencia de goles: Con goles"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "15) Presencia de goles: Sin goles"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "15) Presencia de goles: Todos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 3 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 0"));
}

static void test_presencia_goles_y_asistencias_no_se_pisan(void)
{
    const char *salida;

    insertar_partidos_basicos(3);
    entorno_sql("UPDATE partido SET goles = 2, asistencias = 1 WHERE id = 1");
    entorno_sql("UPDATE partido SET goles = 2, asistencias = 0 WHERE id = 2");
    entorno_sql("UPDATE partido SET goles = 0, asistencias = 0 WHERE id = 3");

    (void)mono_guion(listar_partidos, "5\n15\n16\n16\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "15) Presencia de goles: Con goles"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "16) Presencia de asistencias: Sin asistencias"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 1 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 2"));
}

static void test_ranking_mas_frios_limita_total_a_cinco(void)
{
    const char *salida;

    insertar_partidos_basicos(7);
    entorno_sql("UPDATE partido SET temperatura_c = 20 WHERE id = 1");
    entorno_sql("UPDATE partido SET temperatura_c = 10 WHERE id = 2");
    entorno_sql("UPDATE partido SET temperatura_c = -5 WHERE id = 3");
    entorno_sql("UPDATE partido SET temperatura_c = 30 WHERE id = 4");
    entorno_sql("UPDATE partido SET temperatura_c = 0 WHERE id = 5");
    entorno_sql("UPDATE partido SET temperatura_c = 25 WHERE id = 6");
    entorno_sql("UPDATE partido SET temperatura_c = 35 WHERE id = 7");

    (void)mono_guion(listar_partidos, "5\n17\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "Ranking: Top 5 partidos (Mas frios)"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 5 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 1"));
}

static void test_ranking_mas_calurosos_y_vuelta_a_fecha(void)
{
    const char *salida;

    insertar_partidos_basicos(7);
    /* El ranking por temperatura exige temperatura_c NOT NULL: hay que setearla
     * para que el filtro deje pasar partidos y el conteo sea "Top 5". */
    entorno_sql("UPDATE partido SET temperatura_c = 20 WHERE id = 1");
    entorno_sql("UPDATE partido SET temperatura_c = 10 WHERE id = 2");
    entorno_sql("UPDATE partido SET temperatura_c = 0 WHERE id = 3");
    entorno_sql("UPDATE partido SET temperatura_c = 30 WHERE id = 4");
    entorno_sql("UPDATE partido SET temperatura_c = 5 WHERE id = 5");
    entorno_sql("UPDATE partido SET temperatura_c = 25 WHERE id = 6");
    entorno_sql("UPDATE partido SET temperatura_c = 35 WHERE id = 7");

    /* Entra a filtros, activa el ranking de calurosos y sale: el listado
     * principal debe mostrar el Top 5. Luego repite para desactivarlo. */
    (void)mono_guion(listar_partidos, "5\n18\n0\n5\n18\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "Ranking: Top 5 partidos (Mas calurosos)"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 5 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 1"));
    /* Al desactivar el ranking vuelven a contarse todos los partidos. */
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 7 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 0"));
}

static void test_buscar_por_id_inexistente_muestra_mensaje(void)
{
    const char *salida;

    insertar_partidos_basicos(1);

    (void)mono_guion(listar_partidos, "7\n999\n\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "BUSCAR PARTIDO POR NUMERO"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "No se encontro el partido con numero 999."));
}

static void test_buscar_por_id_existente_y_cancelar(void)
{
    const char *salida;

    insertar_partidos_basicos(1);

    (void)mono_guion(listar_partidos, "7\n0\n7\n1\n\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "BUSCAR PARTIDO POR NUMERO"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "DETALLE DEL PARTIDO"));
    TEST_ASSERT_NULL(strstr(salida, "No se encontro el partido con numero"));
}

static void test_filtro_goles_rango_invalido_swap_y_aplicacion(void)
{
    const char *salida;

    insertar_partidos_basicos(4);
    entorno_sql("UPDATE partido SET goles = 0 WHERE id = 1");
    entorno_sql("UPDATE partido SET goles = 3 WHERE id = 2");
    entorno_sql("UPDATE partido SET goles = 7 WHERE id = 3");
    entorno_sql("UPDATE partido SET goles = 10 WHERE id = 4");

    (void)mono_guion(listar_partidos, "5\n4\n20\n5\n2\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "Valor invalido. Ingrese -1 o un valor entre 0 y 10"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "4) Goles: 2 a 5"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 1 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 1"));
}

static void test_filtro_tag_case_insensitive_y_limpieza(void)
{
    const char *salida;

    insertar_partidos_basicos(3);
    entorno_sql("UPDATE partido SET tags = 'Gran FINAL' WHERE id = 1");
    entorno_sql("UPDATE partido SET tags = 'amistoso' WHERE id = 2");

    (void)mono_guion(listar_partidos, "5\n12\nFINAL\n0\n5\n12\n\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "12) Tag contiene: FINAL"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "12) Tag contiene: (sin filtro)"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 1 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 3 partidos"));
}

static void test_filtro_solo_favoritos_y_ayuda(void)
{
    const char *salida;

    insertar_partidos_basicos(3);
    entorno_sql("INSERT INTO partido_meta(partido_id, favorito) VALUES(1, 1)");
    entorno_sql("INSERT INTO partido_meta(partido_id, favorito) VALUES(2, 0)");

    (void)mono_guion(listar_partidos, "5\n13\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "Solo favoritos:"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Si = muestra solo partidos marcados como favorito"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "13) Solo favoritos: Si"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 1 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 1"));
}

static void test_filtros_clima_y_franja_horaria(void)
{
    const char *salida;

    insertar_partidos_basicos(3);
    entorno_sql("UPDATE partido SET clima = 5, dia = 6 WHERE id = 1");
    entorno_sql("UPDATE partido SET clima = 5, dia = 2 WHERE id = 2");
    entorno_sql("UPDATE partido SET clima = 1, dia = 6 WHERE id = 3");

    (void)mono_guion(listar_partidos, "5\n10\n5\n11\n6\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "Opciones de clima:"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "10) Clima: 5"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "11) Franja horaria:"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 1 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 2"));
}

static void test_limpiar_filtros_restaura_todos(void)
{
    const char *salida;

    insertar_partidos_basicos(3);
    entorno_sql("UPDATE partido SET tipo_partido = 2 WHERE id = 1");

    (void)mono_guion(listar_partidos, "5\n3\n2\n14\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "3) Tipo de partido: Torneo"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "3) Tipo de partido: Todos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Total: 3 partidos"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Filtros activos: 0"));
}

static void test_opciones_invalidas_en_menu_principal_y_filtros(void)
{
    const char *salida;

    insertar_partidos_basicos(1);

    (void)mono_guion(listar_partidos, "42\n\n5\n42\n\n0\n0\n");
    salida = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(salida, "Opcion invalida."));
    TEST_ASSERT_NOT_NULL(strstr(salida, "FILTROS DE PARTIDOS"));
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

int main(void)
{
    if (!entorno_abrir("partido_listado_flujos"))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_base_vacia_crea_config_y_muestra_sin_partidos);
    RUN_TEST(test_paginacion_menu_guarda_todos_y_deshabilita_navegacion);
    RUN_TEST(test_paginacion_menu_opcion_invalida_no_guarda);
    RUN_TEST(test_config_invalida_usa_cinco_por_pagina);
    RUN_TEST(test_navegacion_paginas_y_pagina_invalida);
    RUN_TEST(test_primera_y_ultima_pagina_avisan);
    RUN_TEST(test_filtro_tipo_partido_afecta_total);
    RUN_TEST(test_filtro_cancha_rechaza_id_invalido_y_aplica_valido);
    RUN_TEST(test_presencia_goles_cicla_estados);
    RUN_TEST(test_presencia_goles_y_asistencias_no_se_pisan);
    RUN_TEST(test_ranking_mas_frios_limita_total_a_cinco);
    RUN_TEST(test_ranking_mas_calurosos_y_vuelta_a_fecha);
    RUN_TEST(test_buscar_por_id_inexistente_muestra_mensaje);
    RUN_TEST(test_buscar_por_id_existente_y_cancelar);
    RUN_TEST(test_filtro_goles_rango_invalido_swap_y_aplicacion);
    RUN_TEST(test_filtro_tag_case_insensitive_y_limpieza);
    RUN_TEST(test_filtro_solo_favoritos_y_ayuda);
    RUN_TEST(test_filtros_clima_y_franja_horaria);
    RUN_TEST(test_limpiar_filtros_restaura_todos);
    RUN_TEST(test_opciones_invalidas_en_menu_principal_y_filtros);
    int fallos = UNITY_END();

    entorno_cerrar();
    return fallos;
}
