/*
 * Tests de flujo de entrenador_ia.c: activar_ia_antes_torneo, activar_ia_estadisticas,
 * obtener/actualizar_perfil_usuario, guardar_consejo_historial, configurar_nivel,
 * historial, predecir/recomendar/sugerir/analizar y evaluar_decision_pasada.
 * Tambien el ciclo de alerta de activar_ia_antes_partido (silencio, cooldown, critico).
 */
#include "unity/unity.h"
#include "entrenador_ia.h"
#include "db.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

void setUp(void);
void tearDown(void);

/* Crea las tres tablas que usa entrenador_ia.c pero no estan en el esquema
 * estandar (init_ia_tables no es accesible: sus #ifndef UNIT_TEST lo evitan). */
static void crear_tablas_ia(void)
{
    entorno_sql("CREATE TABLE IF NOT EXISTS consejos_historial ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                "fecha INTEGER NOT NULL,"
                "consejo TEXT NOT NULL,"
                "seguido INTEGER NOT NULL DEFAULT 0);");
    entorno_sql("CREATE TABLE IF NOT EXISTS perfil_usuario_ia ("
                "id INTEGER PRIMARY KEY,"
                "consejos_aceptados INTEGER DEFAULT 0,"
                "consejos_ignorados INTEGER DEFAULT 0,"
                "indice_prudencia REAL DEFAULT 0.5);");
    entorno_sql("CREATE TABLE IF NOT EXISTS ia_config ("
                "id INTEGER PRIMARY KEY,"
                "nivel_intervencion INTEGER NOT NULL DEFAULT 2,"
                "ultima_alerta INTEGER NOT NULL DEFAULT 0,"
                "ultimo_riesgo REAL NOT NULL DEFAULT 0);");
    entorno_sql("INSERT OR IGNORE INTO ia_config "
                "(id, nivel_intervencion, ultima_alerta, ultimo_riesgo) "
                "VALUES (1, 2, 0, 0);");
}

/* Inserta un partido cuya fecha_hora es (ahora - dias_atras). Crea row 1 en
 * camiseta y cancha para satisfacer potenciales FK. */
static void insertar_partido(int dias_atras, int rend, int cansancio, int animo,
                             int resultado, int goles, int asistencias)
{
    entorno_sql("INSERT OR IGNORE INTO camiseta (id, nombre) VALUES (1, 'Test');");
    entorno_sql("INSERT OR IGNORE INTO cancha (id, nombre) VALUES (1, 'Test');");

    time_t t = time(NULL) - (time_t)dias_atras * 86400;
    struct tm tm_buf;
#ifdef _WIN32
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif
    char fecha[32];
    strftime(fecha, sizeof(fecha), "%Y-%m-%d %H:%M", &tm_buf);

    char sql[512];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido (cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
             "resultado, rendimiento_general, cansancio, estado_animo) "
             "VALUES (1, '%s', %d, %d, 1, %d, %d, %d, %d);",
             fecha, goles, asistencias, resultado, rend, cansancio, animo);
    entorno_sql(sql);
}

/* Al menos 6 partidos en los ultimos 7 dias dispara partidos_consecutivos=6>5. */
static void test_activar_ia_antes_torneo_recomienda_descanso(void)
{
    for (int i = 0; i < 6; i++)
    {
        insertar_partido(i, 5, 5, 5, 1, 1, 1);
    }
    MonoFin fin = mono_guion(activar_ia_antes_torneo, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Muchos partidos consecutivos"));
}

static void test_activar_ia_antes_torneo_sin_sobrecarga(void)
{
    insertar_partido(0, 5, 5, 5, 1, 1, 1);
    insertar_partido(1, 5, 5, 5, 1, 1, 1);
    MonoFin fin = mono_guion(activar_ia_antes_torneo, "");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Analizando estado antes de torneo"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Muchos partidos consecutivos"));
}

static void test_activar_ia_estadisticas_prudente(void)
{
    crear_tablas_ia();
    entorno_sql("INSERT INTO perfil_usuario_ia "
                "(id, consejos_aceptados, consejos_ignorados, indice_prudencia) "
                "VALUES (1, 8, 2, 0.8);");
    MonoFin fin = mono_guion(activar_ia_estadisticas, "");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Prudente"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "80.0%"));
}

static void test_activar_ia_estadisticas_arriesgado(void)
{
    crear_tablas_ia();
    entorno_sql("INSERT INTO perfil_usuario_ia "
                "(id, consejos_aceptados, consejos_ignorados, indice_prudencia) "
                "VALUES (1, 1, 4, 0.2);");
    MonoFin fin = mono_guion(activar_ia_estadisticas, "");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Arriesgado"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "20.0%"));
}

static void test_activar_ia_estadisticas_moderado_por_defecto(void)
{
    crear_tablas_ia();
    MonoFin fin = mono_guion(activar_ia_estadisticas, "");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Moderado"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "50.0%"));
}

static void test_obtener_perfil_usuario_vacio(void)
{
    crear_tablas_ia();
    PerfilUsuarioIA p = obtener_perfil_usuario();
    TEST_ASSERT_EQUAL_INT(0, p.consejos_aceptados);
    TEST_ASSERT_EQUAL_INT(0, p.consejos_ignorados);
    TEST_ASSERT_TRUE(p.indice_prudencia > 0.49F && p.indice_prudencia < 0.51F);
}

static void test_obtener_perfil_usuario_con_datos(void)
{
    crear_tablas_ia();
    entorno_sql("INSERT INTO perfil_usuario_ia "
                "(id, consejos_aceptados, consejos_ignorados, indice_prudencia) "
                "VALUES (1, 7, 3, 0.7);");
    PerfilUsuarioIA p = obtener_perfil_usuario();
    TEST_ASSERT_EQUAL_INT(7, p.consejos_aceptados);
    TEST_ASSERT_EQUAL_INT(3, p.consejos_ignorados);
    TEST_ASSERT_TRUE(p.indice_prudencia > 0.69F && p.indice_prudencia < 0.71F);
}

static void test_actualizar_perfil_usuario_primero_inserta(void)
{
    crear_tablas_ia();
    actualizar_perfil_usuario(1);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM perfil_usuario_ia;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT consejos_aceptados FROM perfil_usuario_ia WHERE id=1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT consejos_ignorados FROM perfil_usuario_ia WHERE id=1;"));
}

static void test_actualizar_perfil_usuario_secuencia(void)
{
    crear_tablas_ia();
    actualizar_perfil_usuario(1);
    actualizar_perfil_usuario(1);
    actualizar_perfil_usuario(0);
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT consejos_aceptados FROM perfil_usuario_ia WHERE id=1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT consejos_ignorados FROM perfil_usuario_ia WHERE id=1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM perfil_usuario_ia;"));
}

static void test_guardar_consejo_historial_inserta_y_actualiza_perfil(void)
{
    crear_tablas_ia();
    guardar_consejo_historial("Consejo de prueba", 1);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM consejos_historial;"));
    TEST_ASSERT_EQUAL_STRING("Consejo de prueba",
                             entorno_texto("SELECT consejo FROM consejos_historial WHERE id=1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT seguido FROM consejos_historial WHERE id=1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT consejos_aceptados FROM perfil_usuario_ia WHERE id=1;"));
}

static void test_configurar_nivel_intervencion_guarda(void)
{
    crear_tablas_ia();
    MonoFin fin = mono_guion(configurar_nivel_intervencion, "3\n\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT nivel_intervencion FROM ia_config WHERE id=1;"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Nivel configurado: 3"));
}

static void test_configurar_nivel_intervencion_invalido(void)
{
    crear_tablas_ia();
    entorno_sql("UPDATE ia_config SET nivel_intervencion = 2 WHERE id = 1;");
    MonoFin fin = mono_guion(configurar_nivel_intervencion, "9\n\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT nivel_intervencion FROM ia_config WHERE id=1;"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Nivel no valido"));
}

static void test_mostrar_historial_consejos_vacio(void)
{
    crear_tablas_ia();
    MonoFin fin = mono_guion(mostrar_historial_consejos, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Historial de Consejos:"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Seguido"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Ignorado"));
}

static void test_mostrar_historial_consejos_con_datos(void)
{
    crear_tablas_ia();
    entorno_sql("INSERT INTO consejos_historial (fecha, consejo, seguido) "
                "VALUES (1700000000, 'Descansa mas', 1);");
    entorno_sql("INSERT INTO consejos_historial (fecha, consejo, seguido) "
                "VALUES (1700000100, 'Mejora defensa', 0);");
    MonoFin fin = mono_guion(mostrar_historial_consejos, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Descansa mas"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Mejora defensa"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "[Seguido]"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "[Ignorado]"));
}

static void test_predecir_resultado_partido_sin_datos(void)
{
    /* Sin partidos: r=0,c=0,a=0,der=0.
       prob_v = 50 + (0-5)*5 - (0-5)*3 + (0-5)*4 = 50-25+15-20 = 20%.
       prob_e = (100-20)*0.3 = 24%. prob_d = 56%. */
    MonoFin fin = mono_guion(predecir_resultado_partido, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Probabilidad de VICTORIA:  20%"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Probabilidad de EMPATE:    24%"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Probabilidad de DERROTA:   56%"));
}

static void test_recomendar_formacion_cansado(void)
{
    insertar_partido(0, 5, 9, 5, 1, 1, 1);
    MonoFin fin = mono_guion(recomendar_formacion, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "4-5-1 (Defensiva)"));
}

static void test_mostrar_alertas_rendimiento_sin_datos(void)
{
    MonoFin fin = mono_guion(mostrar_alertas_rendimiento, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No se detectaron alertas"));
}

static void test_sugerir_descanso_urgente(void)
{
    insertar_partido(0, 5, 9, 5, 1, 1, 1);
    MonoFin fin = mono_guion(sugerir_descanso, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Descanso recomendado: 7 dias"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "URGENTE"));
}

static void test_sugerir_descanso_no_necesario(void)
{
    /* 1 partido hace 11 dias, cansancio 5 -> dias_descanso>=10 -> 0 dias. */
    insertar_partido(11, 5, 5, 5, 1, 1, 1);
    MonoFin fin = mono_guion(sugerir_descanso, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No requieres descanso"));
}

static void test_analizar_puntos_debiles_sin_debilidades(void)
{
    insertar_partido(0, 5, 5, 5, 1, 3, 2);
    MonoFin fin = mono_guion(analizar_puntos_debiles, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No se identificaron debilidades"));
}

static void test_analizar_puntos_debiles_goles_bajos(void)
{
    /* goles promedio 0 < 1.5 -> debilidad ofensiva. */
    insertar_partido(0, 5, 5, 5, 1, 0, 2);
    MonoFin fin = mono_guion(analizar_puntos_debiles, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Capacidad ofensiva"));
}

static void test_evaluar_decision_pasada_vacio(void)
{
    crear_tablas_ia();
    MonoFin fin = mono_guion(evaluar_decision_pasada, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NULL(strstr(mono_salida(), "Analisis de Impacto"));
}

static void test_evaluar_decision_pasada_cancelar(void)
{
    crear_tablas_ia();
    entorno_sql("INSERT INTO consejos_historial (fecha, consejo, seguido) "
                "VALUES (1700000000, 'Consejo X', 1);");
    MonoFin fin = mono_guion(evaluar_decision_pasada, "0\n\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NULL(strstr(mono_salida(), "Analisis de Impacto"));
}

static void test_evaluar_decision_pasada_consejo_ignorado(void)
{
    crear_tablas_ia();
    entorno_sql("INSERT INTO consejos_historial (fecha, consejo, seguido) "
                "VALUES (1700000000, 'Consejo Y', 0);");
    MonoFin fin = mono_guion(evaluar_decision_pasada, "1\n\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "IGNORAR el consejo"));
}

static void test_activar_ia_antes_partido_silencioso(void)
{
    crear_tablas_ia();
    entorno_sql("UPDATE ia_config SET nivel_intervencion = 0 WHERE id = 1;");
    MonoFin fin = mono_guion(activar_ia_antes_partido, "");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NULL(strstr(mono_salida(), "Alto riesgo detectado"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT ultima_alerta FROM ia_config WHERE id=1;"));
}

static void test_activar_ia_antes_partido_cooldown_activo(void)
{
    /* 7 partidos hoy, cansancio=10, victoria -> riesgo=10/10 + 7/3 + 0/2 = 3.33.
       Nivel Moderado umbral 3.0, no critico (<4.0). Con ultima_alerta hace 1h
       el cooldown debe cortocircuitar sin pedir input ni reescribir la marca. */
    crear_tablas_ia();
    for (int i = 0; i < 7; i++)
    {
        insertar_partido(i, 5, 10, 5, 1, 1, 1);
    }
    time_t hace_una_hora = time(NULL) - 3600;
    char sql[256];
    snprintf(sql, sizeof(sql),
             "UPDATE ia_config SET nivel_intervencion = 2, ultima_alerta = %lld, "
             "ultimo_riesgo = 3.5 WHERE id = 1;",
             (long long)hace_una_hora);
    entorno_sql(sql);

    MonoFin fin = mono_guion(activar_ia_antes_partido, "");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NULL(strstr(mono_salida(), "Alto riesgo detectado"));
    long long ultima = entorno_entero("SELECT ultima_alerta FROM ia_config WHERE id=1;");
    TEST_ASSERT_TRUE(ultima == (long long)hace_una_hora);
}

static void test_activar_ia_antes_partido_riesgo_critico_prompt(void)
{
    /* 5 partidos con cansancio=10 y derrota -> riesgo=10/10 + 5/3 + 5/2 = 5.17.
       Critico (>= 4.0) ignora el cooldown, pregunta y registrar_alerta_ia
       actualiza la marca. */
    crear_tablas_ia();
    for (int i = 0; i < 5; i++)
    {
        insertar_partido(i, 0, 10, 0, 3, 0, 0);
    }
    time_t hace_una_hora = time(NULL) - 3600;
    char sql[256];
    snprintf(sql, sizeof(sql),
             "UPDATE ia_config SET nivel_intervencion = 2, ultima_alerta = %lld, "
             "ultimo_riesgo = 3.5 WHERE id = 1;",
             (long long)hace_una_hora);
    entorno_sql(sql);

    MonoFin fin = mono_guion(activar_ia_antes_partido, "n\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Alto riesgo detectado"));
    long long nueva = entorno_entero("SELECT ultima_alerta FROM ia_config WHERE id=1;");
    TEST_ASSERT_TRUE(nueva > (long long)hace_una_hora);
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
    if (!entorno_abrir("entrenador_ia_flujos")) return 1;
    UNITY_BEGIN();
    RUN_TEST(test_activar_ia_antes_torneo_recomienda_descanso);
    RUN_TEST(test_activar_ia_antes_torneo_sin_sobrecarga);
    RUN_TEST(test_activar_ia_estadisticas_prudente);
    RUN_TEST(test_activar_ia_estadisticas_arriesgado);
    RUN_TEST(test_activar_ia_estadisticas_moderado_por_defecto);
    RUN_TEST(test_obtener_perfil_usuario_vacio);
    RUN_TEST(test_obtener_perfil_usuario_con_datos);
    RUN_TEST(test_actualizar_perfil_usuario_primero_inserta);
    RUN_TEST(test_actualizar_perfil_usuario_secuencia);
    RUN_TEST(test_guardar_consejo_historial_inserta_y_actualiza_perfil);
    RUN_TEST(test_configurar_nivel_intervencion_guarda);
    RUN_TEST(test_configurar_nivel_intervencion_invalido);
    RUN_TEST(test_mostrar_historial_consejos_vacio);
    RUN_TEST(test_mostrar_historial_consejos_con_datos);
    RUN_TEST(test_predecir_resultado_partido_sin_datos);
    RUN_TEST(test_recomendar_formacion_cansado);
    RUN_TEST(test_mostrar_alertas_rendimiento_sin_datos);
    RUN_TEST(test_sugerir_descanso_urgente);
    RUN_TEST(test_sugerir_descanso_no_necesario);
    RUN_TEST(test_analizar_puntos_debiles_sin_debilidades);
    RUN_TEST(test_analizar_puntos_debiles_goles_bajos);
    RUN_TEST(test_evaluar_decision_pasada_vacio);
    RUN_TEST(test_evaluar_decision_pasada_cancelar);
    RUN_TEST(test_evaluar_decision_pasada_consejo_ignorado);
    RUN_TEST(test_activar_ia_antes_partido_silencioso);
    RUN_TEST(test_activar_ia_antes_partido_cooldown_activo);
    RUN_TEST(test_activar_ia_antes_partido_riesgo_critico_prompt);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
