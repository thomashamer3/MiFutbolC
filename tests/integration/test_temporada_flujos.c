/*
 * Cubre temporada.c: helpers de consulta y flujos administrativos/mensuales.
 *
 * Cubre: get_nombre_tipo_fase, get_temporada_actual_id, fecha_en_temporada,
 * crear_fases_temporada_defecto, calcular_fatiga_equipo/jugador,
 * actualizar_fatiga_equipo/jugador, actualizar_evolucion_equipo,
 * asociar_torneo_temporada (aplicado y cancelado), generar_resumen_mensual,
 * mostrar/listar/exportar resumen mensual, exportar_resumen_temporada,
 * modificar_temporada (via menu) para descripcion y estado invalido,
 * eliminar_temporada (cancelado).
 *
 * SOSPECHA: generar_resumen_temporada: LEFT JOIN lesion ON 1=1 multiplica
 *   total_goles por la cantidad de lesiones y cuenta lesiones de toda la base.
 * SOSPECHA: actualizar_fatiga_jugador: une lesion.camiseta_id con jugador.numero.
 * SOSPECHA: calcular_fatiga_jugador: JOIN por torneo_id multiplica minutos.
 * SOSPECHA: actualizar_fatiga_equipo/jugador: INSERT OR REPLACE sin UNIQUE
 *   duplica filas en re-ejecuciones.
 * SOSPECHA: actualizar_evolucion_equipo: cuenta empates como ganados (puntos>0).
 */
#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "temporada.h"
#include "db.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

static int cerca(double a, double b)
{
    return fabs(a - b) < 0.001;
}

static void ins_temporada(int id, const char *nombre)
{
    char sql[300];
    snprintf(sql, sizeof(sql),
             "INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, estado) "
             "VALUES (%d, '%s', 2024, '2024-01-01', '2024-12-31', 'Activa');",
             id, nombre);
    entorno_sql(sql);
}

static void ins_equipo(int id, const char *nombre)
{
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores) "
             "VALUES (%d, '%s', 1, 1, 7);", id, nombre);
    entorno_sql(sql);
}

static void ins_torneo(int id, const char *nombre)
{
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO torneo (id, nombre, tiene_equipo_fijo, cantidad_equipos, "
             "tipo_torneo, formato_torneo) VALUES (%d, '%s', 0, 2, 1, 1);", id, nombre);
    entorno_sql(sql);
}

static void ins_jugador(int id, int equipo_id, const char *nombre, int numero)
{
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO jugador (id, equipo_id, nombre, numero, posicion, es_capitan) "
             "VALUES (%d, %d, '%s', %d, 1, 0);", id, equipo_id, nombre, numero);
    entorno_sql(sql);
}

/* Wrappers void(void) para mono_guion. */
static void envolver_asociar_1(void) { asociar_torneo_temporada(1); }
static void envolver_mostrar_mensual_05(void) { mostrar_resumen_mensual(1, "2024-05"); }
static void envolver_listar_mensuales_1(void) { listar_resumenes_mensuales(1); }

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

static void test_tipos_fase(void)
{
    TEST_ASSERT_EQUAL_STRING("Pretemporada", get_nombre_tipo_fase(PRETEMPORADA));
    TEST_ASSERT_EQUAL_STRING("Temporada Regular", get_nombre_tipo_fase(TEMPORADA_REGULAR));
    TEST_ASSERT_EQUAL_STRING("Postemporada", get_nombre_tipo_fase(POSTTEMPORADA));
    TEST_ASSERT_EQUAL_STRING("Desconocido", get_nombre_tipo_fase(TIPO_FASE_INVALIDA));
}

static void test_temporada_actual_sin_activa(void)
{
    TEST_ASSERT_EQUAL_INT(-1, get_temporada_actual_id());
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, estado) "
                "VALUES (1, 'Vieja', 2023, '2023-01-01', '2023-12-31', 'Finalizada');");
    TEST_ASSERT_EQUAL_INT(-1, get_temporada_actual_id());
}

static void test_temporada_actual_mas_reciente(void)
{
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, estado) "
                "VALUES (1, 'Vieja', 2024, '2024-01-01', '2024-12-31', 'Activa');");
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, estado) "
                "VALUES (2, 'Nueva', 2025, '2025-01-01', '2025-12-31', 'Activa');");
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, estado) "
                "VALUES (3, 'Plan', 2026, '2026-01-01', '2026-12-31', 'Planificada');");
    TEST_ASSERT_EQUAL_INT(2, get_temporada_actual_id());
}

static void test_fecha_en_temporada(void)
{
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, estado) "
                "VALUES (1, 'T', 2024, '2024-01-01', '2024-12-31', 'Activa');");
    TEST_ASSERT_EQUAL_INT(1, fecha_en_temporada("2024-01-01", 1));
    TEST_ASSERT_EQUAL_INT(1, fecha_en_temporada("2024-12-31", 1));
    TEST_ASSERT_EQUAL_INT(1, fecha_en_temporada("2024-06-15", 1));
    TEST_ASSERT_EQUAL_INT(0, fecha_en_temporada("2023-12-31", 1));
    TEST_ASSERT_EQUAL_INT(0, fecha_en_temporada("2025-01-01", 1));
    TEST_ASSERT_EQUAL_INT(0, fecha_en_temporada("2024-06-15", 99));
}

static void test_crear_fases_defecto(void)
{
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, estado) "
                "VALUES (1, 'T', 2023, '2023-01-15', '2023-11-20', 'Finalizada');");
    crear_fases_temporada_defecto(1);
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero(
        "SELECT COUNT(*) FROM temporada_fase WHERE temporada_id = 1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM temporada_fase WHERE temporada_id = 1 AND tipo_fase = '0' "
        "AND fecha_inicio = '2023-01-01' AND fecha_fin = '2023-02-28'"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM temporada_fase WHERE temporada_id = 1 AND tipo_fase = '1' "
        "AND nombre = 'Temporada Regular' AND fecha_inicio = '2023-03-01'"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM temporada_fase WHERE temporada_id = 1 AND tipo_fase = '2' "
        "AND fecha_inicio = '2023-12-01' AND fecha_fin = '2023-12-31'"));
}

static void test_crear_fases_temporada_inexistente(void)
{
    crear_fases_temporada_defecto(99);
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM temporada_fase"));
}

static void test_fatiga_equipo_por_antiguedad(void)
{
    ins_torneo(1, "Apertura");
    ins_equipo(1, "Rojos");
    entorno_sql("INSERT INTO equipo_torneo (torneo_id, equipo_id) VALUES (1, 1);");
    entorno_sql("INSERT INTO partido_torneo (torneo_id, equipo1_id, equipo2_id, fecha, "
                "goles_equipo1, goles_equipo2) "
                "VALUES (1, 1, 2, date('now','-7 day'), 1, 0);");
    entorno_sql("INSERT INTO partido_torneo (torneo_id, equipo1_id, equipo2_id, fecha, "
                "goles_equipo1, goles_equipo2) "
                "VALUES (1, 1, 2, date('now','-8 day'), 1, 0);");
    TEST_ASSERT_TRUE(cerca(calcular_fatiga_equipo(1, 7), 10.0));
    TEST_ASSERT_TRUE(cerca(calcular_fatiga_equipo(1, 8), 20.0));
    TEST_ASSERT_TRUE(cerca(calcular_fatiga_equipo(2, 7), 0.0));
}

static void test_fatiga_equipo_tope(void)
{
    ins_torneo(1, "Apertura");
    ins_equipo(1, "Rojos");
    entorno_sql("INSERT INTO equipo_torneo (torneo_id, equipo_id) VALUES (1, 1);");
    entorno_sql("WITH RECURSIVE c(x) AS (SELECT 1 UNION ALL SELECT x + 1 FROM c WHERE x < 12) "
                "INSERT INTO partido_torneo (torneo_id, equipo1_id, equipo2_id, fecha, "
                "goles_equipo1, goles_equipo2) "
                "SELECT 1, 1, 2, date('now','-1 day'), 1, 0 FROM c;");
    TEST_ASSERT_TRUE(cerca(calcular_fatiga_equipo(1, 7), 100.0));
}

static void test_fatiga_jugador_por_minutos(void)
{
    ins_torneo(1, "Apertura");
    ins_equipo(1, "Rojos");
    ins_jugador(1, 1, "Juan", 10);
    entorno_sql("INSERT INTO jugador_estadisticas (jugador_id, torneo_id, equipo_id, "
                "minutos_jugados) VALUES (1, 1, 1, 90);");
    entorno_sql("INSERT INTO partido_torneo (torneo_id, equipo1_id, equipo2_id, fecha, "
                "goles_equipo1, goles_equipo2) "
                "VALUES (1, 1, 2, date('now','-1 day'), 1, 0);");
    /* 90 * 15 / 90 = 15.0 */
    TEST_ASSERT_TRUE(cerca(calcular_fatiga_jugador(1, 7), 15.0));
    TEST_ASSERT_TRUE(cerca(calcular_fatiga_jugador(2, 7), 0.0));
}

static void test_actualizar_fatiga_equipo(void)
{
    ins_torneo(1, "Apertura");
    ins_equipo(1, "Rojos");
    entorno_sql("INSERT INTO equipo_torneo (torneo_id, equipo_id) VALUES (1, 1);");
    entorno_sql("INSERT INTO partido_torneo (torneo_id, equipo1_id, equipo2_id, fecha, "
                "goles_equipo1, goles_equipo2) "
                "VALUES (1, 1, 2, date('now','-1 day'), 1, 0);");
    actualizar_fatiga_equipo(1, 1, 1);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM equipo_temporada_fatiga WHERE equipo_id = 1"));
    TEST_ASSERT_TRUE(cerca((double)entorno_entero(
        "SELECT fatiga_acumulada FROM equipo_temporada_fatiga WHERE equipo_id = 1"), 10.0));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT partidos_jugados FROM equipo_temporada_fatiga WHERE equipo_id = 1"));
}

static void test_actualizar_fatiga_jugador_sin_lesion(void)
{
    ins_torneo(1, "Apertura");
    ins_equipo(1, "Rojos");
    ins_jugador(1, 1, "Juan", 10);
    entorno_sql("INSERT INTO jugador_estadisticas (jugador_id, torneo_id, equipo_id, "
                "minutos_jugados) VALUES (1, 1, 1, 90);");
    entorno_sql("INSERT INTO partido_torneo (torneo_id, equipo1_id, equipo2_id, fecha, "
                "goles_equipo1, goles_equipo2) "
                "VALUES (1, 1, 2, date('now','-1 day'), 1, 0);");
    actualizar_fatiga_jugador(1, 1, 90, 0);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM jugador_temporada_fatiga WHERE jugador_id = 1"));
    TEST_ASSERT_TRUE(cerca((double)entorno_entero(
        "SELECT fatiga_acumulada FROM jugador_temporada_fatiga WHERE jugador_id = 1"), 15.0));
    TEST_ASSERT_EQUAL_INT(90, (int)entorno_entero(
        "SELECT minutos_jugados_total FROM jugador_temporada_fatiga WHERE jugador_id = 1"));
}

static void test_actualizar_fatiga_jugador_con_lesion(void)
{
    ins_torneo(1, "Apertura");
    ins_equipo(1, "Rojos");
    ins_jugador(1, 1, "Juan", 10);
    entorno_sql("INSERT INTO jugador_estadisticas (jugador_id, torneo_id, equipo_id, "
                "minutos_jugados) VALUES (1, 1, 1, 90);");
    entorno_sql("INSERT INTO partido_torneo (torneo_id, equipo1_id, equipo2_id, fecha, "
                "goles_equipo1, goles_equipo2) "
                "VALUES (1, 1, 2, date('now','-1 day'), 1, 0);");
    actualizar_fatiga_jugador(1, 1, 90, 1);
    /* 15 + 20 = 35 */
    TEST_ASSERT_TRUE(cerca((double)entorno_entero(
        "SELECT fatiga_acumulada FROM jugador_temporada_fatiga WHERE jugador_id = 1"), 35.0));
}

static void test_evolucion_equipo_estable(void)
{
    ins_temporada(1, "T24");
    ins_torneo(1, "A");
    ins_torneo(2, "B");
    ins_torneo(3, "C");
    ins_torneo(4, "D");
    ins_torneo(5, "E");
    ins_equipo(1, "Rojos");
    entorno_sql("INSERT INTO torneo_temporada (torneo_id, temporada_id) "
                "VALUES (1,1),(2,1),(3,1),(4,1),(5,1);");
    /* 5 registros: 3 con puntos>0 (ganados), 2 con 0 (perdidos) ->
       puntuacion = 3*100/5 = 60.0 -> Estable */
    entorno_sql("INSERT INTO equipo_torneo_estadisticas (torneo_id, equipo_id, puntos) "
                "VALUES (1, 1, 3), (2, 1, 3), (3, 1, 3), (4, 1, 0), (5, 1, 0);");
    actualizar_evolucion_equipo(1, 1);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM equipo_temporada_evolucion WHERE equipo_id = 1"));
    TEST_ASSERT_TRUE(cerca((double)entorno_entero(
        "SELECT puntuacion_rendimiento FROM equipo_temporada_evolucion WHERE equipo_id = 1"),
        60.0));
    TEST_ASSERT_EQUAL_STRING("Estable", entorno_texto(
        "SELECT tendencia FROM equipo_temporada_evolucion WHERE equipo_id = 1"));
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero(
        "SELECT partidos_ganados FROM equipo_temporada_evolucion WHERE equipo_id = 1"));
    TEST_ASSERT_EQUAL_INT(5, (int)entorno_entero(
        "SELECT partidos_totales FROM equipo_temporada_evolucion WHERE equipo_id = 1"));
}

static void test_evolucion_equipo_mejorando(void)
{
    ins_temporada(1, "T24");
    ins_torneo(1, "A");
    ins_torneo(2, "B");
    ins_equipo(1, "Rojos");
    entorno_sql("INSERT INTO torneo_temporada (torneo_id, temporada_id) VALUES (1,1),(2,1);");
    entorno_sql("INSERT INTO equipo_torneo_estadisticas (torneo_id, equipo_id, puntos) "
                "VALUES (1, 1, 3), (2, 1, 3);");
    actualizar_evolucion_equipo(1, 1);
    TEST_ASSERT_TRUE(cerca((double)entorno_entero(
        "SELECT puntuacion_rendimiento FROM equipo_temporada_evolucion WHERE equipo_id = 1"),
        100.0));
    TEST_ASSERT_EQUAL_STRING("Mejorando", entorno_texto(
        "SELECT tendencia FROM equipo_temporada_evolucion WHERE equipo_id = 1"));
}

static void test_asociar_torneo_temporada(void)
{
    ins_temporada(1, "T24");
    ins_torneo(1, "Apertura");
    /* listar_temporadas -> pause (linea vacia); luego input_int -> "1" */
    MonoFin fin = mono_guion(envolver_asociar_1, "\n1\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM torneo_temporada WHERE torneo_id = 1 AND temporada_id = 1"));
}

static void test_asociar_torneo_temporada_cancel(void)
{
    ins_temporada(1, "T24");
    ins_torneo(1, "Apertura");
    MonoFin fin = mono_guion(envolver_asociar_1, "\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM torneo_temporada"));
}

static void test_generar_resumen_mensual(void)
{
    ins_temporada(1, "T24");
    ins_torneo(1, "Apertura");
    ins_equipo(1, "Rojos");
    ins_equipo(2, "Azules");
    entorno_sql("INSERT INTO torneo_temporada (torneo_id, temporada_id) VALUES (1, 1);");
    entorno_sql("INSERT INTO equipo_torneo (torneo_id, equipo_id) VALUES (1, 1), (1, 2);");
    entorno_sql("INSERT INTO partido_torneo (torneo_id, equipo1_id, equipo2_id, fecha, "
                "goles_equipo1, goles_equipo2, estado) "
                "VALUES (1, 1, 2, '2024-05-15', 3, 1, 'Jugado');");
    generar_resumen_mensual(1, "2024-05");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM mensual_resumen "
        "WHERE temporada_id = 1 AND mes_anio = '2024-05'"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT total_partidos FROM mensual_resumen WHERE temporada_id = 1"));
    TEST_ASSERT_EQUAL_INT(4, (int)entorno_entero(
        "SELECT total_goles FROM mensual_resumen WHERE temporada_id = 1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT partidos_ganados FROM mensual_resumen WHERE temporada_id = 1"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
        "SELECT partidos_empatados FROM mensual_resumen WHERE temporada_id = 1"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
        "SELECT partidos_perdidos FROM mensual_resumen WHERE temporada_id = 1"));
    TEST_ASSERT_TRUE(cerca((double)entorno_entero(
        "SELECT promedio_goles_partido FROM mensual_resumen WHERE temporada_id = 1"), 4.0));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT mejor_equipo_mes FROM mensual_resumen WHERE temporada_id = 1"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero(
        "SELECT peor_equipo_mes FROM mensual_resumen WHERE temporada_id = 1"));
}

static void test_mostrar_resumen_mensual(void)
{
    ins_temporada(1, "T24");
    entorno_sql("INSERT INTO mensual_resumen (temporada_id, mes_anio, total_partidos, "
                "total_goles, promedio_goles_partido, partidos_ganados, partidos_empatados, "
                "partidos_perdidos, total_lesiones, total_gastos, total_ingresos, "
                "fecha_generacion) "
                "VALUES (1, '2024-05', 1, 4, 4.0, 1, 0, 0, 0, 0, 0, '2024-05-31');");
    /* pause_console consume 1 linea vacia */
    MonoFin fin = mono_guion(envolver_mostrar_mensual_05, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "TEMPORADA: T24"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Total jugados: 1"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Goles totales: 4"));
}

static void test_mostrar_resumen_mensual_inexistente(void)
{
    ins_temporada(1, "T24");
    MonoFin fin = mono_guion(envolver_mostrar_mensual_05, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No hay resumen disponible"));
}

static void test_listar_resumenes_mensuales(void)
{
    ins_temporada(1, "T24");
    entorno_sql("INSERT INTO mensual_resumen (temporada_id, mes_anio, total_partidos, "
                "total_goles, promedio_goles_partido, total_lesiones, total_gastos, "
                "total_ingresos, fecha_generacion) "
                "VALUES (1, '2024-05', 3, 9, 3.0, 1, 100, 250, '2024-05-31');");
    MonoFin fin = mono_guion(envolver_listar_mensuales_1, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "TEMPORADA: T24"));
    TEST_ASSERT_NOT_NULL(strstr(out, "2024-05"));
}

static void test_exportar_resumen_mensual(void)
{
    ins_temporada(1, "T24");
    entorno_sql("INSERT INTO mensual_resumen (temporada_id, mes_anio, total_partidos, "
                "total_goles, promedio_goles_partido, partidos_ganados, partidos_empatados, "
                "partidos_perdidos, total_lesiones, total_gastos, total_ingresos, "
                "fecha_generacion) "
                "VALUES (1, '2024-05', 1, 4, 4.0, 1, 0, 0, 0, 0, 0, '2024-05-31');");
    exportar_resumen_mensual(1, "2024-05");
    char ruta[512];
    snprintf(ruta, sizeof(ruta), "%s%sresumen_mensual_T24_2024-05.txt",
             get_export_dir(), SEP);
    size_t largo = 0;
    char *buf = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(buf);
    TEST_ASSERT_NOT_NULL(strstr(buf, "RESUMEN MENSUAL: T24 - 2024-05"));
    TEST_ASSERT_NOT_NULL(strstr(buf, "Partidos jugados: 1"));
    TEST_ASSERT_NOT_NULL(strstr(buf, "Goles totales: 4"));
    free(buf);
}

static void test_modificar_temporada_descripcion(void)
{
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, "
                "estado, descripcion) "
                "VALUES (1, 'T24', 2024, '2024-01-01', '2024-12-31', 'Activa', 'old');");
    /* listar(1) + id(1) + opcion(3) + descripcion(1) + pause final(1) = 5 lineas */
    MonoFin fin = mono_guion(modificar_temporada,
                             "\n1\n3\nNueva descripcion del torneo\n\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_STRING("Nueva descripcion del torneo", entorno_texto(
        "SELECT descripcion FROM temporada WHERE id = 1"));
}

static void test_modificar_temporada_estado_invalido(void)
{
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, estado) "
                "VALUES (1, 'T24', 2024, '2024-01-01', '2024-12-31', 'Finalizada');");
    /* listar(1) + id(1) + opcion(4) + estado(9) + pause interno(1) = 5 lineas */
    MonoFin fin = mono_guion(modificar_temporada, "\n1\n4\n9\n\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_STRING("Finalizada", entorno_texto(
        "SELECT estado FROM temporada WHERE id = 1"));
}

static void test_eliminar_temporada_cancelado(void)
{
    entorno_sql("INSERT INTO temporada (id, nombre, anio, fecha_inicio, fecha_fin, estado) "
                "VALUES (1, 'T24', 2024, '2024-01-01', '2024-12-31', 'Activa');");
    /* listar(1) + id(1) + confirmar(1) + pause en else(1) = 4 lineas */
    MonoFin fin = mono_guion(eliminar_temporada, "\n1\nn\n\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM temporada WHERE id = 1"));
}

static void test_exportar_resumen_temporada(void)
{
    ins_temporada(1, "T24");
    entorno_sql("INSERT INTO temporada_resumen (temporada_id, total_partidos, total_goles, "
                "promedio_goles_partido, total_lesiones, fecha_generacion) "
                "VALUES (1, 5, 15, 3.0, 2, '2024-12-31');");
    exportar_resumen_temporada(1);
    char ruta[512];
    snprintf(ruta, sizeof(ruta), "%s%sresumen_temporada_T24.txt",
             get_export_dir(), SEP);
    size_t largo = 0;
    char *buf = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(buf);
    TEST_ASSERT_NOT_NULL(strstr(buf, "RESUMEN DE TEMPORADA: T24"));
    TEST_ASSERT_NOT_NULL(strstr(buf, "Partidos jugados: 5"));
    TEST_ASSERT_NOT_NULL(strstr(buf, "Goles totales: 15"));
    free(buf);
}

static void test_eliminar_temporada_borra_todo_lo_suyo(void)
{
    static const char *const TABLAS[] = {"torneo_temporada", "temporada_fase",
                                         "equipo_temporada_fatiga", "jugador_temporada_fatiga",
                                         "equipo_temporada_evolucion", "temporada_resumen"};
    char sql[200];
    TEST_ASSERT_TRUE(entorno_sembrar(3));
    int con_filas = 0;
    for (int i = 0; i < 6; i++)
    {
        snprintf(sql, sizeof(sql), "UPDATE OR IGNORE %s SET temporada_id = 1", TABLAS[i]);
        entorno_sql(sql);
        snprintf(sql, sizeof(sql), "SELECT COUNT(*) > 0 FROM %s WHERE temporada_id = 1", TABLAS[i]);
        con_filas += (int)entorno_entero(sql);
    }
    TEST_ASSERT_EQUAL_INT(6, con_filas);
    long long otras = entorno_entero("SELECT COUNT(*) FROM temporada WHERE id <> 1");
    mono_guion(eliminar_temporada, "\n1\ns\n\n\n");
    for (int i = 0; i < 6; i++)
    {
        snprintf(sql, sizeof(sql), "SELECT COUNT(*) FROM %s WHERE temporada_id = 1", TABLAS[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, entorno_entero(sql), TABLAS[i]);
    }
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM temporada WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(otras, entorno_entero("SELECT COUNT(*) FROM temporada"));
}

static void test_estado_de_la_temporada_segun_sus_fechas(void)
{
    static const struct
    {
        const char *fechas;
        const char *estado;
    } CASOS[] = {{"01/01/2020\n31/12/2020\n", "Finalizada"},
        {"01/01/2090\n31/12/2090\n", "Planificada"},
        {"01/01/2020\n31/12/2090\n", "Activa"},
        {"\n\n", "Activa"}, /* hoy y hoy */
        {"02/01/2020\n01/01/2020\n02/01/2020\n", "Finalizada"} /* fin anterior: se pide otra */
    };
    for (int i = 0; i < 5; i++)
    {
        char guion[120];
        TEST_ASSERT_TRUE(entorno_base_limpia());
        snprintf(guion, sizeof(guion), "T\n2026\n%s\n\n\n", CASOS[i].fechas);
        mono_guion(crear_temporada, guion);
        TEST_ASSERT_EQUAL_STRING(CASOS[i].estado, entorno_texto("SELECT estado FROM temporada"));
        TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT fecha_fin >= fecha_inicio FROM temporada"));
    }
}

int main(void)
{
    if (!entorno_abrir("temporada_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_tipos_fase);
    RUN_TEST(test_temporada_actual_sin_activa);
    RUN_TEST(test_temporada_actual_mas_reciente);
    RUN_TEST(test_fecha_en_temporada);
    RUN_TEST(test_crear_fases_defecto);
    RUN_TEST(test_crear_fases_temporada_inexistente);
    RUN_TEST(test_fatiga_equipo_por_antiguedad);
    RUN_TEST(test_fatiga_equipo_tope);
    RUN_TEST(test_fatiga_jugador_por_minutos);
    RUN_TEST(test_actualizar_fatiga_equipo);
    RUN_TEST(test_actualizar_fatiga_jugador_sin_lesion);
    RUN_TEST(test_actualizar_fatiga_jugador_con_lesion);
    RUN_TEST(test_evolucion_equipo_estable);
    RUN_TEST(test_evolucion_equipo_mejorando);
    RUN_TEST(test_asociar_torneo_temporada);
    RUN_TEST(test_asociar_torneo_temporada_cancel);
    RUN_TEST(test_generar_resumen_mensual);
    RUN_TEST(test_mostrar_resumen_mensual);
    RUN_TEST(test_mostrar_resumen_mensual_inexistente);
    RUN_TEST(test_listar_resumenes_mensuales);
    RUN_TEST(test_exportar_resumen_mensual);
    RUN_TEST(test_modificar_temporada_descripcion);
    RUN_TEST(test_modificar_temporada_estado_invalido);
    RUN_TEST(test_eliminar_temporada_cancelado);
    RUN_TEST(test_exportar_resumen_temporada);
    RUN_TEST(test_eliminar_temporada_borra_todo_lo_suyo);
    RUN_TEST(test_estado_de_la_temporada_segun_sus_fechas);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
