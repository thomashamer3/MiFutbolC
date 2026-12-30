/* entrenador_ia.c por dentro: fechas, limites de las reglas, evaluacion de decisiones y avisos. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static time_t g_ahora;

static time_t falso_time(time_t *t)
{
    time_t ahora = g_ahora ? g_ahora : time(NULL);
    if (t)
    {
        *t = ahora;
    }
    return ahora;
}

#define time falso_time
/* Sin UNIT_TEST, el modulo crea sus tablas al entrar, como en la app. */
#undef UNIT_TEST // NOSONAR: compila la version de la app, sin los ganchos de prueba
#include "../../entrenador_ia.c"
#undef time

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static void partido(int hace_dias, int rendimiento, int cansancio, int animo, int resultado)
{
    char sql[512];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido (cancha_id, fecha_hora, goles, asistencias, camiseta_id, resultado, "
             "rendimiento_general, cansancio, estado_animo) VALUES (1, "
             "strftime('%%Y-%%m-%%d %%H:%%M', 'now', 'localtime', '-%d days', '-1 minutes'), 0, 0, 1, "
             "%d, %d, %d, %d)",
             hace_dias, resultado, rendimiento, cansancio, animo);
    entorno_sql(sql);
}

void setUp(void)
{
    g_ahora = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    init_ia_tables();
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'C')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'R')");
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    mock_base_fallar_sql(NULL);
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_fechas_que_no_se_entienden(void)
{
    static const char *const malas[] = {"", "1/1/024", "abcdefgh", "2024-01", "1899-12-31",
                                        "2024-00-10", "2024-13-10", "2024-01-00", "2024-01-32"};
    struct tm t;
    TEST_ASSERT_EQUAL_INT(0, parsear_fecha_partido(NULL, &t));
    for (size_t i = 0; i < sizeof(malas) / sizeof(malas[0]); i++)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, parsear_fecha_partido(malas[i], &t), malas[i]);
    }
    TEST_ASSERT_EQUAL_INT(0, dias_desde_fecha("sin fecha", (time_t)2000000000));
}

static void test_fechas_de_los_dos_formatos(void)
{
    struct tm t;
    TEST_ASSERT_EQUAL_INT(1, parsear_fecha_partido("1/2/1900", &t));
    TEST_ASSERT_EQUAL_INT(0, t.tm_year);
    TEST_ASSERT_EQUAL_INT(1, t.tm_mon);
    TEST_ASSERT_EQUAL_INT(1, t.tm_mday);
    TEST_ASSERT_EQUAL_INT(1, parsear_fecha_partido("31/12/2024 18:30", &t));
    TEST_ASSERT_EQUAL_INT(31, t.tm_mday);
    TEST_ASSERT_EQUAL_INT(11, t.tm_mon);
    TEST_ASSERT_EQUAL_INT(18, t.tm_hour);
    TEST_ASSERT_EQUAL_INT(30, t.tm_min);
    TEST_ASSERT_EQUAL_INT(1, parsear_fecha_partido("2024-01-31", &t));
    TEST_ASSERT_EQUAL_INT(31, t.tm_mday);
}

static void test_un_consejo_que_no_entra_no_se_agrega(void)
{
    Consejo *consejos = NULL;
    int cuantos = INT_MAX;
    int capacidad = INT_MAX;
    agregar_consejo(&consejos, &cuantos, &capacidad, "x", CONSEJO_INFO, CATEGORIA_FISICO);
    TEST_ASSERT_NULL(consejos);
    TEST_ASSERT_EQUAL_INT(INT_MAX, cuantos);
    TEST_ASSERT_EQUAL_INT(INT_MAX, capacidad);
}

static void test_nombres_de_niveles_y_categorias(void)
{
    TEST_ASSERT_EQUAL_STRING("INFO", nivel_a_string(CONSEJO_INFO));
    TEST_ASSERT_EQUAL_STRING("ADVERTENCIA", nivel_a_string(CONSEJO_ADVERTENCIA));
    TEST_ASSERT_EQUAL_STRING("CRITICO", nivel_a_string(CONSEJO_CRITICO));
    TEST_ASSERT_EQUAL_STRING("UNKNOWN", nivel_a_string((NivelConsejo)99));
    TEST_ASSERT_EQUAL_STRING("Fisico", categoria_a_string(CATEGORIA_FISICO));
    TEST_ASSERT_EQUAL_STRING("Mental", categoria_a_string(CATEGORIA_MENTAL));
    TEST_ASSERT_EQUAL_STRING("Deportivo", categoria_a_string(CATEGORIA_DEPORTIVO));
    TEST_ASSERT_EQUAL_STRING("Salud", categoria_a_string(CATEGORIA_SALUD));
    TEST_ASSERT_EQUAL_STRING("Gestion", categoria_a_string(CATEGORIA_GESTION));
    TEST_ASSERT_EQUAL_STRING("Unknown", categoria_a_string((CategoriaConsejo)99));
}

static void test_cuanto_descansa_el_cansancio(void)
{
    TEST_ASSERT_EQUAL_FLOAT(1.0F, factor_descanso_por_dias(0));
    TEST_ASSERT_EQUAL_FLOAT(1.0F - 1.0F / 14.0F, factor_descanso_por_dias(1));
    TEST_ASSERT_EQUAL_FLOAT(1.0F - 6.0F / 14.0F, factor_descanso_por_dias(6));
    TEST_ASSERT_EQUAL_FLOAT(0.5F, factor_descanso_por_dias(7));
    TEST_ASSERT_EQUAL_FLOAT(0.5F, factor_descanso_por_dias(13));
    TEST_ASSERT_EQUAL_FLOAT(0.0F, factor_descanso_por_dias(14));
}

static void test_un_partido_sin_fecha_no_cuenta_para_la_semana(void)
{
    entorno_sql("DROP TABLE partido");
    entorno_sql("CREATE TABLE partido (rendimiento_general, cansancio, estado_animo, fecha_hora, "
                "resultado)");
    entorno_sql("INSERT INTO partido VALUES (6, 4, 8, NULL, 1)");
    EstadoJugador estado = evaluar_estado_jugador();
    TEST_ASSERT_EQUAL_FLOAT(6.0F, estado.rendimiento_promedio);
    TEST_ASSERT_EQUAL_INT(0, estado.partidos_consecutivos);
    TEST_ASSERT_EQUAL_INT(0, estado.dias_descanso);
}

static int aconsejado(EstadoJugador estado, const char *parte)
{
    Consejo *consejos;
    int n;
    int esta = 0;
    generar_consejos(estado, &consejos, &n);
    for (int i = 0; i < n; i++)
    {
        esta |= strstr(consejos[i].mensaje, parte) != NULL;
        free(consejos[i].mensaje);
    }
    free(consejos);
    return esta;
}

static void test_limites_de_cansancio_y_riesgo(void)
{
    EstadoJugador e = {.rendimiento_promedio = 5, .estado_animo_promedio = 5,
                       .cansancio_promedio = 8.5F, .partidos_consecutivos = 3,
                       .riesgo_lesion = 3.0F};
    TEST_ASSERT_TRUE(aconsejado(e, "Se recomienda descanso"));
    TEST_ASSERT_FALSE(aconsejado(e, "Descanso obligatorio"));
    e.riesgo_lesion = 3.1F;
    TEST_ASSERT_TRUE(aconsejado(e, "Descanso obligatorio"));
    e.partidos_consecutivos = 2;
    TEST_ASSERT_FALSE(aconsejado(e, "Se recomienda descanso"));
    e.partidos_consecutivos = 3;
    e.cansancio_promedio = 8.0F;
    TEST_ASSERT_FALSE(aconsejado(e, "Se recomienda descanso"));
}

/* ---- Evaluacion de decisiones ---- */

static EstadisticasPeriodo g_antes;
static EstadisticasPeriodo g_despues;
static int g_acertada;
static int g_mejoras;

static void seguido(void)
{
    mostrar_evaluacion_seguido(g_acertada, &g_antes, &g_despues);
}

static void ignorado(void)
{
    mostrar_evaluacion_ignorado(g_acertada, g_mejoras, &g_antes, &g_despues);
}

static void conclusion(void)
{
    mostrar_conclusion(g_mejoras);
}

static void test_cada_metrica_suma_o_resta(void)
{
    EstadisticasPeriodo base = {5, 5, 2, 2, 2};
    /* Cada fila cambia una sola metrica a mejor; al reves, empeora. */
    const EstadisticasPeriodo mejores[] = {{6, 5, 2, 2, 2}, {5, 4, 2, 2, 2}, {5, 5, 3, 2, 2},
                                           {5, 5, 2, 1, 2}, {5, 5, 2, 2, 1}};
    int mejoras;
    int peores;
    for (int i = 0; i < 5; i++)
    {
        evaluar_metricas(&base, &mejores[i], &mejoras, &peores);
        TEST_ASSERT_EQUAL_INT(1, mejoras);
        TEST_ASSERT_EQUAL_INT(0, peores);
        evaluar_metricas(&mejores[i], &base, &mejoras, &peores);
        TEST_ASSERT_EQUAL_INT(0, mejoras);
        TEST_ASSERT_EQUAL_INT(1, peores);
    }
    evaluar_metricas(&base, &base, &mejoras, &peores);
    TEST_ASSERT_EQUAL_INT(0, mejoras + peores);
}

static void test_detalle_de_un_consejo_seguido(void)
{
    g_antes = (EstadisticasPeriodo){4, 8, 1, 3, 2};
    g_despues = (EstadisticasPeriodo){6, 5, 4, 1, 1};
    g_acertada = 1;
    mono_guion(seguido, "");
    TEST_ASSERT_TRUE(contiene("Rendimiento mejoro en 2.0"));
    TEST_ASSERT_TRUE(contiene("Cansancio se redujo en 3.0"));
    TEST_ASSERT_TRUE(contiene("Mas victorias (3)"));
    TEST_ASSERT_TRUE(contiene("Menos lesiones (1)"));

    g_despues = g_antes;
    mono_guion(seguido, "");
    TEST_ASSERT_FALSE(contiene("•"));

    g_acertada = 0;
    mono_guion(seguido, "");
    TEST_ASSERT_TRUE(contiene("CUESTIONABLE"));
    TEST_ASSERT_FALSE(contiene("•"));
    g_despues = (EstadisticasPeriodo){1, 9, 1, 5, 4};
    mono_guion(seguido, "");
    TEST_ASSERT_TRUE(contiene("Rendimiento empeoro en 3.0"));
    TEST_ASSERT_TRUE(contiene("Cansancio aumento en 1.0"));
    TEST_ASSERT_TRUE(contiene("Mas derrotas (2)"));
    TEST_ASSERT_TRUE(contiene("Mas lesiones (2)"));
}

static void test_detalle_de_un_consejo_ignorado(void)
{
    g_antes = (EstadisticasPeriodo){4, 5, 1, 1, 1};
    g_despues = (EstadisticasPeriodo){6, 5, 3, 1, 1};
    g_acertada = 1;
    g_mejoras = 2;
    mono_guion(ignorado, "");
    TEST_ASSERT_TRUE(contiene("algunas metricas mejoraron"));
    TEST_ASSERT_TRUE(contiene("Rendimiento mejoro en 2.0"));
    TEST_ASSERT_TRUE(contiene("Mas victorias (2)"));

    g_despues = g_antes;
    mono_guion(ignorado, "");
    TEST_ASSERT_TRUE(contiene("algunas metricas mejoraron"));
    TEST_ASSERT_FALSE(contiene("•"));
    g_mejoras = 0;
    mono_guion(ignorado, "");
    TEST_ASSERT_FALSE(contiene("algunas metricas mejoraron"));

    g_acertada = 0;
    mono_guion(ignorado, "");
    TEST_ASSERT_TRUE(contiene("ERRoNEA"));
    TEST_ASSERT_FALSE(contiene("•"));
    g_despues = (EstadisticasPeriodo){1, 7, 1, 4, 3};
    mono_guion(ignorado, "");
    TEST_ASSERT_TRUE(contiene("Rendimiento cayo 3.0"));
    TEST_ASSERT_TRUE(contiene("Cansancio aumento 2.0"));
    TEST_ASSERT_TRUE(contiene("Mas derrotas (3)"));
    TEST_ASSERT_TRUE(contiene("Mas lesiones (2)"));
}

static void test_conclusion_segun_cuantas_mejoraron(void)
{
    g_mejoras = 3;
    mono_guion(conclusion, "");
    TEST_ASSERT_TRUE(contiene("60% (3 de 5"));
    TEST_ASSERT_TRUE(contiene("fue acertada"));
    g_mejoras = 2;
    mono_guion(conclusion, "");
    TEST_ASSERT_TRUE(contiene("Resultados mixtos"));
    g_mejoras = 1;
    mono_guion(conclusion, "");
    TEST_ASSERT_TRUE(contiene("no fue optima"));
}

/* ---- Perfil, nivel y avisos ---- */

static void test_perfil_que_no_se_puede_leer_es_el_neutro(void)
{
    actualizar_perfil_usuario(1);
    TEST_ASSERT_EQUAL_INT(1, obtener_perfil_usuario().consejos_aceptados);
    mock_base_fallar_sql("FROM perfil_usuario_ia");
    PerfilUsuarioIA perfil = obtener_perfil_usuario();
    TEST_ASSERT_EQUAL_INT(0, perfil.consejos_aceptados);
    TEST_ASSERT_EQUAL_FLOAT(0.5F, perfil.indice_prudencia);
}

static void test_contadores_danados_no_dividen_por_cero(void)
{
    entorno_sql("INSERT INTO perfil_usuario_ia VALUES (2, -1, 0, 0.9)");
    actualizar_perfil_usuario(1);
    TEST_ASSERT_EQUAL_INT(500, entorno_entero("SELECT CAST(indice_prudencia * 1000 AS INTEGER) "
                          "FROM perfil_usuario_ia WHERE id = 1"));
}

static void test_umbral_y_nivel_fuera_de_rango(void)
{
    TEST_ASSERT_EQUAL_FLOAT(4.0F, umbral_riesgo_para_nivel(NIVEL_IA_CONSERVADOR));
    TEST_ASSERT_EQUAL_FLOAT(3.0F, umbral_riesgo_para_nivel(NIVEL_IA_MODERADO));
    TEST_ASSERT_EQUAL_FLOAT(2.0F, umbral_riesgo_para_nivel(NIVEL_IA_AGRESIVO));
    TEST_ASSERT_EQUAL_FLOAT(3.0F, umbral_riesgo_para_nivel(99));
    static const int casos[][2] = {{-1, 2}, {0, 0}, {3, 3}, {4, 2}};
    for (int i = 0; i < 4; i++)
    {
        TEST_ASSERT_TRUE(guardar_nivel_intervencion(casos[i][0]));
        TEST_ASSERT_EQUAL_INT(casos[i][1], obtener_nivel_intervencion());
    }
}

static void test_elegir_silencio_avisa_que_no_interrumpe(void)
{
    mono_guion(configurar_nivel_intervencion, "0\n\n");
    TEST_ASSERT_TRUE(contiene("ya no avisara"));
    TEST_ASSERT_EQUAL_INT(0, obtener_nivel_intervencion());
    mono_guion(configurar_nivel_intervencion, "1\n\n");
    TEST_ASSERT_TRUE(contiene("como maximo una vez cada 24 horas"));
}

static void test_ultima_alerta_que_no_se_puede_leer_ni_guardar(void)
{
    time_t cuando = 5;
    float riesgo = 5;
    registrar_alerta_ia(1000, 2.5F);
    mock_base_fallar_sql("ia_config");
    obtener_ultima_alerta_ia(&cuando, &riesgo);
    TEST_ASSERT_EQUAL_INT(0, cuando);
    TEST_ASSERT_EQUAL_FLOAT(0.0F, riesgo);
    registrar_alerta_ia(2000, 4.0F);
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(1000, entorno_entero("SELECT ultima_alerta FROM ia_config"));

    entorno_sql("DELETE FROM ia_config");
    cuando = 5;
    obtener_ultima_alerta_ia(&cuando, &riesgo);
    TEST_ASSERT_EQUAL_INT(0, cuando);
}

/* Un partido de hoy con cansancio 10: fatiga extrema sin riesgo alto (1.0 + 0.33). */
static void test_aviso_por_fatiga_como_mucho_una_vez_por_dia(void)
{
    partido(0, 5, 10, 5, 1);
    g_ahora = time(NULL);
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(activar_ia_antes_partido, "n\n"));
    TEST_ASSERT_TRUE(contiene("Alto riesgo detectado"));
    TEST_ASSERT_FALSE(contiene("Consejos Actuales"));
    TEST_ASSERT_EQUAL_INT(g_ahora, entorno_entero("SELECT ultima_alerta FROM ia_config"));

    g_ahora += IA_SEGUNDOS_ENFRIAMIENTO - 1;
    mono_guion(activar_ia_antes_partido, "n\n");
    TEST_ASSERT_FALSE(contiene("Alto riesgo detectado"));

    g_ahora += 1;
    mono_guion(activar_ia_antes_partido, "s\nn\nn\nn\n\n");
    TEST_ASSERT_TRUE(contiene("Alto riesgo detectado"));
    TEST_ASSERT_TRUE(contiene("Estado Actual del Jugador"));
}

static void test_sin_fatiga_ni_riesgo_no_interrumpe(void)
{
    partido(0, 5, 8, 5, 1);
    mono_guion(activar_ia_antes_partido, "n\n");
    TEST_ASSERT_FALSE(contiene("Alto riesgo detectado"));
}

/* ---- Pantallas ---- */

static void test_abrir_el_menu_prepara_las_tablas(void)
{
    entorno_sql("DROP TABLE ia_config");
    mono_guion(menu_entrenador_ia, "0\n");
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT nivel_intervencion FROM ia_config"));
}

static void test_la_probabilidad_no_pasa_de_95(void)
{
    partido(30, 10, 0, 10, 1);
    mono_guion(predecir_resultado_partido, "\n");
    TEST_ASSERT_TRUE(contiene("VICTORIA:  95%"));
}

static void test_buen_rendimiento_recomienda_atacar(void)
{
    partido(30, 7, 7, 5, 1);
    mono_guion(recomendar_formacion, "\n");
    TEST_ASSERT_TRUE(contiene("4-3-3"));
}

static void test_descanso_segun_partidos_seguidos(void)
{
    for (int i = 0; i < 3; i++)
    {
        partido(i + 1, 5, 2, 5, 1);
    }
    mono_guion(sugerir_descanso, "\n");
    TEST_ASSERT_TRUE(contiene("Descanso recomendado: 3 dias"));
    TEST_ASSERT_FALSE(contiene("Alto riesgo de lesion"));

    partido(4, 5, 2, 5, 1);
    mono_guion(sugerir_descanso, "\n");
    TEST_ASSERT_TRUE(contiene("Descanso recomendado: 5 dias"));
}

static void test_mucho_riesgo_se_marca_como_critico(void)
{
    for (int i = 0; i < 5; i++)
    {
        partido(i + 1, 5, 9, 5, 3);
    }
    mono_guion(sugerir_descanso, "\n");
    TEST_ASSERT_TRUE(contiene("Alto riesgo de lesion detectado"));
}

int main(void)
{
    if (!entorno_abrir("interno_entrenador_ia"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_fechas_que_no_se_entienden);
    RUN_TEST(test_fechas_de_los_dos_formatos);
    RUN_TEST(test_un_consejo_que_no_entra_no_se_agrega);
    RUN_TEST(test_nombres_de_niveles_y_categorias);
    RUN_TEST(test_cuanto_descansa_el_cansancio);
    RUN_TEST(test_un_partido_sin_fecha_no_cuenta_para_la_semana);
    RUN_TEST(test_limites_de_cansancio_y_riesgo);
    RUN_TEST(test_cada_metrica_suma_o_resta);
    RUN_TEST(test_detalle_de_un_consejo_seguido);
    RUN_TEST(test_detalle_de_un_consejo_ignorado);
    RUN_TEST(test_conclusion_segun_cuantas_mejoraron);
    RUN_TEST(test_perfil_que_no_se_puede_leer_es_el_neutro);
    RUN_TEST(test_contadores_danados_no_dividen_por_cero);
    RUN_TEST(test_umbral_y_nivel_fuera_de_rango);
    RUN_TEST(test_elegir_silencio_avisa_que_no_interrumpe);
    RUN_TEST(test_ultima_alerta_que_no_se_puede_leer_ni_guardar);
    RUN_TEST(test_aviso_por_fatiga_como_mucho_una_vez_por_dia);
    RUN_TEST(test_sin_fatiga_ni_riesgo_no_interrumpe);
    RUN_TEST(test_abrir_el_menu_prepara_las_tablas);
    RUN_TEST(test_la_probabilidad_no_pasa_de_95);
    RUN_TEST(test_buen_rendimiento_recomienda_atacar);
    RUN_TEST(test_descanso_segun_partidos_seguidos);
    RUN_TEST(test_mucho_riesgo_se_marca_como_critico);
    entorno_cerrar();
    return UNITY_END();
}
