/* partido_listado.c por dentro: guardas, limites de paginacion, filtros y busqueda. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "../../partido_listado.c" // NOSONAR: es la forma de llegar a sus funciones static

static int g_a;
static int g_b;
static int g_res;
static PartidoListadoFiltros g_f;

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static void sembrar(int partidos)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'RojaUno');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'CanchaUno')");
    for (int i = 1; i <= partidos; i++)
    {
        char sql[300];
        snprintf(sql, sizeof(sql),
                 "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                 "temperatura_c) VALUES(%d, 1, '2026-01-%02d 10:00', 1, 0, 1, %d)",
                 i, i, 10 + i);
        entorno_sql(sql);
    }
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    partido_listado_limpiar_filtros(&g_f);
}

void tearDown(void)
{
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_textos_y_modos_sin_filtros(void)
{
    TEST_ASSERT_EQUAL_INT(0, partido_listado_es_modo_temperatura(NULL));
    TEST_ASSERT_EQUAL_STRING("No", partido_listado_texto_modo_temperatura(NULL));
    TEST_ASSERT_EQUAL_STRING("No", partido_listado_texto_modo_temperatura(&g_f));
    g_f.vista.orden_temperatura = PARTIDO_TEMP_MAS_FRIOS;
    TEST_ASSERT_EQUAL_STRING("Mas frios", partido_listado_texto_modo_temperatura(&g_f));
    g_f.vista.orden_temperatura = PARTIDO_TEMP_MAS_CALIDOS;
    TEST_ASSERT_EQUAL_STRING("Mas calurosos", partido_listado_texto_modo_temperatura(&g_f));
    TEST_ASSERT_EQUAL_INT(PARTIDO_PRESENCIA_TODOS, partido_listado_get_modo_presencia_goles(NULL));
    TEST_ASSERT_EQUAL_INT(PARTIDO_PRESENCIA_TODOS,
                          partido_listado_get_modo_presencia_asistencias(NULL));
    TEST_ASSERT_EQUAL_INT(0, partido_listado_contar_filtros_activos(NULL));
}

static void test_presencia_de_goles_y_asistencias_no_se_pisan(void)
{
    partido_listado_set_modo_presencia_goles(NULL, 1);
    partido_listado_set_modo_presencia_asistencias(NULL, 1);
    partido_listado_set_modo_presencia_goles(&g_f, 2);
    partido_listado_set_modo_presencia_asistencias(&g_f, 1);
    TEST_ASSERT_EQUAL_INT(2, partido_listado_get_modo_presencia_goles(&g_f));
    TEST_ASSERT_EQUAL_INT(1, partido_listado_get_modo_presencia_asistencias(&g_f));
}

static void test_tamanos_de_pagina_validos(void)
{
    TEST_ASSERT_TRUE(partido_listado_paginacion_es_valida(0));
    TEST_ASSERT_TRUE(partido_listado_paginacion_es_valida(5));
    TEST_ASSERT_TRUE(partido_listado_paginacion_es_valida(50));
    TEST_ASSERT_FALSE(partido_listado_paginacion_es_valida(4));
    TEST_ASSERT_FALSE(partido_listado_paginacion_es_valida(-5));
    TEST_ASSERT_FALSE(partido_listado_paginacion_es_valida(55));
    TEST_ASSERT_FALSE(partido_listado_paginacion_es_valida(7));
    TEST_ASSERT_EQUAL_STRING("Todos", partido_listado_texto_paginacion(0));
    TEST_ASSERT_EQUAL_STRING("Por paginas", partido_listado_texto_paginacion(5));
}

static void test_un_tamano_invalido_no_se_guarda(void)
{
    partido_listado_guardar_paginacion(10);
    partido_listado_guardar_paginacion(7);
    TEST_ASSERT_EQUAL_INT(10, entorno_entero("SELECT partidos_por_pagina FROM partido_listado_config"));
    TEST_ASSERT_EQUAL_INT(10, partido_listado_cargar_paginacion());
}

static void test_las_clausulas_no_se_salen_del_buffer(void)
{
    char d[9] = "abcdefg";
    partido_listado_limpiar_filtros(NULL);
    TEST_ASSERT_EQUAL_size_t(0, partido_listado_strnlen_seguro(NULL, 5));
    TEST_ASSERT_EQUAL_size_t(3, partido_listado_strnlen_seguro("abcdef", 3));
    partido_listado_append_clause(NULL, 8, "x");
    partido_listado_append_clause(d, 8, NULL);
    partido_listado_append_clause(d, 0, "x");
    partido_listado_append_clause(d, 8, "x");
    TEST_ASSERT_EQUAL_STRING("abcdefg", d);
    memset(d, 'a', sizeof(d));
    partido_listado_append_clause(d, 8, "x");
    TEST_ASSERT_EACH_EQUAL_CHAR('a', d, sizeof(d));
    snprintf(d, sizeof(d), "%s", "abcdef");
    partido_listado_append_clause(d, 8, "xy");
    TEST_ASSERT_EQUAL_STRING("abcdefx", d);
}

static void test_la_condicion_sin_datos_no_se_arma(void)
{
    char w[20] = "antes";
    partido_listado_construir_where_clause(NULL, w, sizeof(w));
    partido_listado_construir_where_clause(&g_f, NULL, sizeof(w));
    partido_listado_construir_where_clause(&g_f, w, 0);
    TEST_ASSERT_EQUAL_STRING("antes", w);
    TEST_ASSERT_EQUAL_INT(4, partido_listado_bind_filtros(NULL, &g_f, 4));
    TEST_ASSERT_EQUAL_INT(3, partido_listado_bind_filtros((sqlite3_stmt *)&g_f, NULL, 3));
    TEST_ASSERT_EQUAL_INT(2, partido_listado_bind_tag_si(NULL, 2, NULL));
    TEST_ASSERT_EQUAL_INT(2, partido_listado_bind_tag_si(NULL, 2, ""));
}

static void test_filtros_por_camiseta_y_tipo(void)
{
    char w[512];
    sembrar(2);
    g_f.camiseta_id = 1;
    g_f.cancha_id = 1;
    g_f.tipo_partido = 1;
    TEST_ASSERT_EQUAL_INT(2, partido_listado_contar_total(&g_f));
    g_f.tipo_partido = 3;
    TEST_ASSERT_EQUAL_INT(0, partido_listado_contar_total(&g_f));
    g_f.tipo_partido = 1;
    g_f.camiseta_id = 2;
    TEST_ASSERT_EQUAL_INT(0, partido_listado_contar_total(&g_f));
    g_f.camiseta_id = 0;
    g_f.tipo_partido = 4;
    partido_listado_construir_where_clause(&g_f, w, sizeof(w));
    TEST_ASSERT_NULL(strstr(w, "tipo_partido"));
    TEST_ASSERT_NULL(strstr(w, "camiseta_id"));
    TEST_ASSERT_EQUAL_INT(2, partido_listado_contar_total(&g_f));
    TEST_ASSERT_EQUAL_INT(1, partido_listado_contar_filtros_activos(&g_f));
}

static void test_un_rango_con_solo_el_maximo_cuenta_como_filtro(void)
{
    int *maximos[] = {&g_f.goles_max,       &g_f.asistencias_max, &g_f.precio_max,
                      &g_f.rendimiento_max, &g_f.cansancio_max,   &g_f.estado_animo_max};
    int *minimos[] = {&g_f.goles_min,       &g_f.asistencias_min, &g_f.precio_min,
                      &g_f.rendimiento_min, &g_f.cansancio_min,   &g_f.estado_animo_min};
    for (int i = 0; i < 6; i++)
    {
        partido_listado_limpiar_filtros(&g_f);
        *maximos[i] = 0;
        TEST_ASSERT_EQUAL_INT(1, partido_listado_contar_filtros_activos(&g_f));
        *maximos[i] = -1;
        *minimos[i] = 0;
        TEST_ASSERT_EQUAL_INT(1, partido_listado_contar_filtros_activos(&g_f));
    }
    partido_listado_limpiar_filtros(&g_f);
    TEST_ASSERT_EQUAL_INT(0, partido_listado_contar_filtros_activos(&g_f));
}

static void mostrar_fuera_de_rango(void)
{
    g_res = partido_listado_mostrar_pagina_actual(g_a, 5, 3, 0, &g_f);
}

/* Un LIMIT negativo en SQLite no limita nada: se recorta a cero. */
static void test_una_pagina_mas_alla_del_final_no_muestra_nada(void)
{
    sembrar(3);
    g_a = 3;
    mono_guion(mostrar_fuera_de_rango, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_FALSE(contiene("CanchaUno"));
    g_a = 1;
    mono_guion(mostrar_fuera_de_rango, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_TRUE(contiene("CanchaUno"));
}

static void menu_paginacion(void)
{
    g_res = partido_listado_menu_paginacion(g_a);
}

static void menu_orden(void)
{
    g_res = partido_listado_menu_orden(g_a);
}

static void test_los_menus_con_volver_no_cambian_nada(void)
{
    g_a = 0;
    mono_guion(menu_paginacion, "0\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("Actual: Todos los partidos"));
    g_a = 15;
    mono_guion(menu_paginacion, "0\n");
    TEST_ASSERT_EQUAL_INT(15, g_res);
    TEST_ASSERT_TRUE(contiene("Actual: 15 partidos por pagina"));
    g_a = 1;
    g_res = 9;
    mono_guion(menu_orden, "0\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    g_a = 0;
    g_res = 9;
    mono_guion(menu_orden, "0\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
}

static void rango_sin_minimo_de_salida(void)
{
    partido_listado_configurar_rango("Goles", 0, 10, 3, NULL, &g_b);
    partido_listado_configurar_rango("Goles", 0, 10, 3, &g_a, NULL);
}

static void rango_con_tope(void)
{
    partido_listado_configurar_rango("Goles", 0, 10, 3, &g_a, &g_b);
}

static void test_un_rango_no_puede_superar_la_diferencia_maxima(void)
{
    g_a = 77;
    g_b = 77;
    mono_guion(rango_sin_minimo_de_salida, "1\n2\n");
    TEST_ASSERT_EQUAL_INT(77, g_a);
    TEST_ASSERT_EQUAL_INT(77, g_b);
    TEST_ASSERT_EQUAL_STRING("", mono_salida());

    mono_guion(rango_con_tope, "1\n5\n\n2\n5\n");
    TEST_ASSERT_TRUE(contiene("El rango de Goles no puede superar 3."));
    TEST_ASSERT_EQUAL_INT(2, g_a);
    TEST_ASSERT_EQUAL_INT(5, g_b);

    mono_guion(rango_con_tope, "-1\n9\n");
    TEST_ASSERT_EQUAL_INT(-1, g_a);
    TEST_ASSERT_EQUAL_INT(9, g_b);
    mono_guion(rango_con_tope, "9\n-1\n");
    TEST_ASSERT_EQUAL_INT(9, g_a);
    TEST_ASSERT_EQUAL_INT(-1, g_b);
}

static void ayuda_con_tope(void)
{
    partido_listado_mostrar_ayuda_rango("Goles", 0, 10, g_a);
}

static void test_la_ayuda_avisa_la_diferencia_maxima_solo_si_la_hay(void)
{
    g_a = 1;
    mono_guion(ayuda_con_tope, "");
    TEST_ASSERT_TRUE(contiene("Diferencia maxima entre MIN y MAX: 1"));
    g_a = 0;
    mono_guion(ayuda_con_tope, "");
    TEST_ASSERT_FALSE(contiene("Diferencia maxima"));
}

static void llamar_sin_datos(void)
{
    g_res = partido_listado_aplicar_opcion_filtro(NULL, 14) +
            partido_listado_aplicar_opcion_filtro_identidad(NULL, 1);
    partido_listado_menu_filtros(NULL);
    partido_listado_ir_pagina_anterior(NULL);
    partido_listado_ir_pagina_siguiente(10, 2, NULL);
    partido_listado_ir_a_pagina(10, 2, NULL);
    partido_listado_cambiar_paginacion(NULL, &g_a);
    partido_listado_cambiar_paginacion(&g_a, NULL);
    partido_listado_cambiar_orden(NULL, &g_a);
    partido_listado_cambiar_orden(&g_a, NULL);
    partido_listado_abrir_filtros(NULL, &g_a);
    partido_listado_abrir_filtros(&g_f, NULL);
    partido_listado_normalizar_pagina_actual(NULL, 3);
}

static void test_sin_datos_no_se_pregunta_ni_se_cambia_nada(void)
{
    g_a = 7;
    g_res = 9;
    mono_guion(llamar_sin_datos, "1\n1\n1\n");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_INT(7, g_a);
}

static void test_la_pagina_actual_queda_dentro_del_total(void)
{
    g_a = 0;
    partido_listado_normalizar_pagina_actual(&g_a, 3);
    TEST_ASSERT_EQUAL_INT(1, g_a);
    g_a = 4;
    partido_listado_normalizar_pagina_actual(&g_a, 3);
    TEST_ASSERT_EQUAL_INT(3, g_a);
}

static void test_buscar_sin_partidos(void)
{
    mono_guion(partido_listado_buscar_por_id, "\n1\n");
    TEST_ASSERT_TRUE(contiene("partidos"));
    TEST_ASSERT_FALSE(contiene("Numero de Partido"));
}

static void test_buscar_con_la_base_ocupada(void)
{
    sembrar(1);
    mock_base_fallar_sql("WHERE p.id = ?");
    mono_guion(partido_listado_buscar_por_id, "1\n\n");
    TEST_ASSERT_TRUE(contiene("buscar"));
    TEST_ASSERT_FALSE(contiene("DETALLE DEL PARTIDO"));
    TEST_ASSERT_FALSE(contiene("No se encontro"));
}

static void test_el_ranking_por_temperatura_cuenta_solo_cinco(void)
{
    sembrar(7);
    mono_guion(listar_partidos, "5\n17\n0\n0\n");
    TEST_ASSERT_TRUE(contiene("Total: 7 partidos"));
    TEST_ASSERT_TRUE(contiene("Pagina 1 de 1 | Total: 5 partidos"));
    TEST_ASSERT_TRUE(contiene("Ranking: Top 5 partidos (Mas frios)"));
}

static void test_con_menos_de_cinco_el_ranking_no_inventa_partidos(void)
{
    sembrar(3);
    mono_guion(listar_partidos, "5\n18\n0\n0\n");
    TEST_ASSERT_TRUE(contiene("Ranking: Top 5 partidos (Mas calurosos)"));
    TEST_ASSERT_FALSE(contiene("Total: 5 partidos"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_partido_listado"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_textos_y_modos_sin_filtros);
    RUN_TEST(test_presencia_de_goles_y_asistencias_no_se_pisan);
    RUN_TEST(test_tamanos_de_pagina_validos);
    RUN_TEST(test_un_tamano_invalido_no_se_guarda);
    RUN_TEST(test_las_clausulas_no_se_salen_del_buffer);
    RUN_TEST(test_la_condicion_sin_datos_no_se_arma);
    RUN_TEST(test_filtros_por_camiseta_y_tipo);
    RUN_TEST(test_un_rango_con_solo_el_maximo_cuenta_como_filtro);
    RUN_TEST(test_una_pagina_mas_alla_del_final_no_muestra_nada);
    RUN_TEST(test_los_menus_con_volver_no_cambian_nada);
    RUN_TEST(test_un_rango_no_puede_superar_la_diferencia_maxima);
    RUN_TEST(test_la_ayuda_avisa_la_diferencia_maxima_solo_si_la_hay);
    RUN_TEST(test_sin_datos_no_se_pregunta_ni_se_cambia_nada);
    RUN_TEST(test_la_pagina_actual_queda_dentro_del_total);
    RUN_TEST(test_buscar_sin_partidos);
    RUN_TEST(test_buscar_con_la_base_ocupada);
    RUN_TEST(test_el_ranking_por_temperatura_cuenta_solo_cinco);
    RUN_TEST(test_con_menos_de_cinco_el_ranking_no_inventa_partidos);
    entorno_cerrar();
    return UNITY_END();
}
