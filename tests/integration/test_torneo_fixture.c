/*
 * Cubre: fixture por menu (administrar_torneo), ingreso de resultados, tabla de
 * posiciones, fases de eliminacion, estadisticas de jugadores, historial al
 * finalizar, exportaciones y vistas del modulo torneo.
 *
 * SOSPECHA: get_equipo_nombre: devuelve un puntero a un unico buffer static y
 * varios llamadores imprimen get_equipo_nombre(e1) y get_equipo_nombre(e2) en el
 * mismo printf/fprintf (escribir_resultados_reporte, print_proximo_partido,
 * print_fixture_match, printf final de ingresar_resultado): ambos %s muestran el
 * nombre del segundo equipo. Los tests verifican IDs, marcadores y secciones en
 * vez de los nombres de esas lineas.
 *
 * SOSPECHA: ingresar_resultado: no valida que el partido siga pendiente; si se
 * carga dos veces el mismo partido se duplican PJ, goles y puntos.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "torneo.h"
#include "db.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_arg1;
static int g_arg2;

static void wrap_ingresar_resultado(void)        { ingresar_resultado(g_arg1); }
static void wrap_ver_tabla_posiciones(void)      { ver_tabla_posiciones(g_arg1); }
static void wrap_estado_equipos(void)            { estado_equipos(g_arg1); }
static void wrap_estadisticas_jugador(void)      { mostrar_estadisticas_jugador(g_arg1, g_arg2); }
static void wrap_finalizar_torneo(void)          { finalizar_torneo(g_arg1); }
static void wrap_exportar_tabla_posiciones(void) { exportar_tabla_posiciones(g_arg1); }
static void wrap_exportar_estadisticas(void)     { exportar_estadisticas_jugadores(g_arg1, g_arg2); }
static void wrap_generar_reporte(void)           { generar_reporte_torneo(g_arg1); }
static void wrap_dashboard(void)                 { mostrar_dashboard_torneo(g_arg1, g_arg2); }
static void wrap_proximos_partidos(void)         { mostrar_proximos_partidos(g_arg1, g_arg2); }

static void insertar_torneo(int id, const char *nombre, int cantidad, int tipo)
{
    char sql[256];
    snprintf(sql, sizeof(sql), "INSERT INTO torneo (id, nombre, tiene_equipo_fijo, cantidad_equipos, tipo_torneo, formato_torneo) VALUES (%d, '%s', 0, %d, %d, 2);", id, nombre, cantidad, tipo);
    entorno_sql(sql);
}

static void insertar_equipo(int id, const char *nombre)
{
    char sql[160];
    snprintf(sql, sizeof(sql), "INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores) VALUES (%d, '%s', 1, 1, 5);", id, nombre);
    entorno_sql(sql);
}

static void asociar(int torneo_id, int equipo_id)
{
    char sql[128];
    snprintf(sql, sizeof(sql), "INSERT INTO equipo_torneo (torneo_id, equipo_id) VALUES (%d, %d);", torneo_id, equipo_id);
    entorno_sql(sql);
}

static void base2(const char *nombre, int tipo)
{
    insertar_torneo(1, nombre, 2, tipo);
    insertar_equipo(1, "Alfa");
    insertar_equipo(2, "Beta");
    asociar(1, 1);
    asociar(1, 2);
}

static void insertar_jugador(int id, int equipo_id, const char *nombre)
{
    char sql[160];
    snprintf(sql, sizeof(sql), "INSERT INTO jugador (id, equipo_id, nombre, numero, posicion, es_capitan) VALUES (%d, %d, '%s', 10, 1, 1);", id, equipo_id, nombre);
    entorno_sql(sql);
}

static void insertar_stats_jugador(int jugador_id, int torneo_id, int equipo_id, int goles, int asist)
{
    char sql[200];
    snprintf(sql, sizeof(sql), "INSERT INTO jugador_estadisticas (jugador_id, torneo_id, equipo_id, goles, asistencias) VALUES (%d, %d, %d, %d, %d);", jugador_id, torneo_id, equipo_id, goles, asist);
    entorno_sql(sql);
}

static void insertar_stats(int torneo_id, int equipo_id, int pj, int pg, int pe, int pp, int gf, int gc, int pts)
{
    char sql[300];
    snprintf(sql, sizeof(sql), "INSERT INTO equipo_torneo_estadisticas (torneo_id, equipo_id, partidos_jugados, partidos_ganados, partidos_empatados, partidos_perdidos, goles_favor, goles_contra, puntos) VALUES (%d, %d, %d, %d, %d, %d, %d, %d, %d);", torneo_id, equipo_id, pj, pg, pe, pp, gf, gc, pts);
    entorno_sql(sql);
}

static void insertar_partido(int id, int torneo_id, int e1, int e2, const char *estado_sql)
{
    char sql[220];
    snprintf(sql, sizeof(sql), "INSERT INTO partido_torneo (id, torneo_id, equipo1_id, equipo2_id, estado) VALUES (%d, %d, %d, %d, %s);", id, torneo_id, e1, e2, estado_sql);
    entorno_sql(sql);
}

static const char *snapshot_equipo(int equipo_id)
{
    static char sql[512];
    snprintf(sql, sizeof(sql), "SELECT puntos || '/' || partidos_jugados || '/' || partidos_ganados || '/' || partidos_empatados || '/' || partidos_perdidos || '/' || goles_favor || '/' || goles_contra FROM equipo_torneo_estadisticas WHERE torneo_id = 1 AND equipo_id = %d;", equipo_id);
    return entorno_texto(sql);
}

static const char *snapshot_historial(int equipo_id)
{
    static char sql[512];
    snprintf(sql, sizeof(sql), "SELECT posicion_final || '/' || partidos_jugados || '/' || partidos_ganados || '/' || partidos_empatados || '/' || partidos_perdidos || '/' || goles_favor || '/' || goles_contra || '/' || COALESCE(mejor_goleador, '') || '/' || goles_mejor_goleador FROM equipo_historial WHERE torneo_id = 1 AND equipo_id = %d;", equipo_id);
    return entorno_texto(sql);
}

static char *leer_exportado(const char *archivo, size_t *largo)
{
    char ruta[512];
    snprintf(ruta, sizeof(ruta), "%s/%s", get_export_dir(), archivo);
    return entorno_leer(ruta, largo);
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

void test_fixture_ida_y_vuelta_dos_equipos(void)
{
    base2("Liga", IDA_Y_VUELTA);
    mono_guion(administrar_torneo, "1\n1\n\n0\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE torneo_id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE equipo1_id = 2 AND equipo2_id = 1;"));
}

void test_fixture_solo_ida_cuatro_equipos(void)
{
    insertar_torneo(1, "Liga", 4, SOLO_IDA);
    insertar_equipo(1, "A");
    insertar_equipo(2, "B");
    insertar_equipo(3, "C");
    insertar_equipo(4, "D");
    asociar(1, 1);
    asociar(1, 2);
    asociar(1, 3);
    asociar(1, 4);
    mono_guion(administrar_torneo, "1\n1\n\n0\n");
    /* 4 equipos a una rueda: 4*3/2 = 6 partidos */
    TEST_ASSERT_EQUAL_INT(6, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE torneo_id = 1;"));
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE torneo_id = 1 AND (equipo1_id = 1 OR equipo2_id = 1);"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE equipo1_id = equipo2_id OR equipo1_id < 0 OR equipo2_id < 0;"));
}

void test_fixture_impar_y_regeneracion(void)
{
    insertar_torneo(1, "Liga", 3, SOLO_IDA);
    insertar_equipo(1, "A");
    insertar_equipo(2, "B");
    insertar_equipo(3, "C");
    asociar(1, 1);
    asociar(1, 2);
    asociar(1, 3);
    mono_guion(administrar_torneo, "1\n1\n\n0\n");
    /* 3 equipos a una rueda: 3 partidos; el fantasma -1 no se inserta */
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE torneo_id = 1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE equipo1_id < 0 OR equipo2_id < 0;"));
    insertar_partido(99, 1, 1, 2, "NULL");
    TEST_ASSERT_EQUAL_INT(4, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE torneo_id = 1;"));
    mono_guion(administrar_torneo, "1\n1\n\n0\n");
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE torneo_id = 1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE id = 99;"));
}

void test_fixture_con_un_solo_equipo_no_toca_nada(void)
{
    insertar_torneo(1, "Liga", 1, SOLO_IDA);
    insertar_equipo(1, "A");
    asociar(1, 1);
    insertar_partido(50, 1, 1, 1, "NULL");
    mono_guion(administrar_torneo, "1\n1\n\n0\n");
    /* aborta antes del DELETE: el partido previo sigue ahi */
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE torneo_id = 1;"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Se necesitan al menos 2 equipos"));
}

void test_ingresar_resultados_actualizan_tabla(void)
{
    base2("Liga", SOLO_IDA);
    insertar_partido(1, 1, 1, 2, "NULL");
    insertar_partido(2, 1, 2, 1, "NULL");
    g_arg1 = 1;
    mono_guion(wrap_ingresar_resultado, "1\n3\n1\n\n");
    TEST_ASSERT_EQUAL_STRING("Jugado", entorno_texto("SELECT estado FROM partido_torneo WHERE id = 1;"));
    /* Alfa gano 3-1: 3 pts, 1 PJ, 1 PG, GF 3, GC 1 */
    TEST_ASSERT_EQUAL_STRING("3/1/1/0/0/3/1", snapshot_equipo(1));
    TEST_ASSERT_EQUAL_STRING("0/1/0/0/1/1/3", snapshot_equipo(2));
    /* segundo partido: Beta local 2 - 2 Alfa (empate) */
    mono_guion(wrap_ingresar_resultado, "2\n2\n2\n\n");
    /* Alfa: 4 pts, 2 PJ, 1 PG, 1 PE, GF 3+2=5, GC 1+2=3 */
    TEST_ASSERT_EQUAL_STRING("4/2/1/1/0/5/3", snapshot_equipo(1));
    /* Beta: 1 pt, 2 PJ, 1 PE, 1 PP, GF 1+2=3, GC 3+2=5 */
    TEST_ASSERT_EQUAL_STRING("1/2/0/1/1/3/5", snapshot_equipo(2));
}

void test_ingresar_resultado_partido_inexistente_no_cambia_nada(void)
{
    base2("Liga", SOLO_IDA);
    insertar_partido(1, 1, 1, 2, "NULL");
    g_arg1 = 1;
    mono_guion(wrap_ingresar_resultado, "77\n1\n0\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE estado = 'Jugado';"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo_estadisticas;"));
}

void test_ingresar_resultado_sin_pendientes_no_inserta_stats(void)
{
    base2("Liga", SOLO_IDA);
    insertar_partido(1, 1, 1, 2, "'Jugado'");
    g_arg1 = 1;
    mono_guion(wrap_ingresar_resultado, "\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo_estadisticas;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo WHERE estado = 'Jugado';"));
}

void test_eliminacion_directa_marca_clasificado_y_eliminado(void)
{
    base2("Copa", ELIMINACION_DIRECTA);
    entorno_sql("INSERT INTO equipo_fase (torneo_id, equipo_id, fase_id, grupo) VALUES (1, 1, 1, 'A'), (1, 2, 1, 'A');");
    insertar_partido(1, 1, 1, 2, "NULL");
    g_arg1 = 1;
    mono_guion(wrap_ingresar_resultado, "1\n2\n0\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT clasificado FROM equipo_fase WHERE torneo_id = 1 AND equipo_id = 1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT eliminado FROM equipo_fase WHERE torneo_id = 1 AND equipo_id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT eliminado FROM equipo_fase WHERE torneo_id = 1 AND equipo_id = 2;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT clasificado FROM equipo_fase WHERE torneo_id = 1 AND equipo_id = 2;"));
}

void test_eliminacion_empate_o_liga_no_tocan_fases(void)
{
    insertar_torneo(1, "Copa", 2, ELIMINACION_DIRECTA);
    insertar_torneo(2, "Liga", 2, SOLO_IDA);
    insertar_equipo(1, "Alfa");
    insertar_equipo(2, "Beta");
    entorno_sql("INSERT INTO equipo_fase (torneo_id, equipo_id, fase_id, grupo) VALUES "
                "(1, 1, 1, 'A'), (1, 2, 1, 'A'), (2, 1, 1, 'A'), (2, 2, 1, 'A');");
    insertar_partido(1, 1, 1, 2, "NULL");
    insertar_partido(2, 2, 1, 2, "NULL");
    /* empate en copa: no debe marcar a nadie */
    g_arg1 = 1;
    mono_guion(wrap_ingresar_resultado, "1\n1\n1\n\n");
    /* victoria en liga: el tipo no es eliminacion, no toca equipo_fase */
    g_arg1 = 2;
    mono_guion(wrap_ingresar_resultado, "2\n3\n0\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo_fase WHERE clasificado <> 0 OR eliminado <> 0;"));
}

void test_tabla_posiciones_acumula_varios_partidos(void)
{
    base2("Liga", SOLO_IDA);
    actualizar_tabla_posiciones(1, 1, 2, 2, 1);
    TEST_ASSERT_EQUAL_STRING("3/1/1/0/0/2/1", snapshot_equipo(1));
    TEST_ASSERT_EQUAL_STRING("0/1/0/0/1/1/2", snapshot_equipo(2));
    actualizar_tabla_posiciones(1, 2, 1, 1, 1);
    TEST_ASSERT_EQUAL_STRING("4/2/1/1/0/3/2", snapshot_equipo(1));
    TEST_ASSERT_EQUAL_STRING("1/2/0/1/1/2/3", snapshot_equipo(2));
}

void test_ver_tabla_posiciones_ordena_por_puntos_y_diferencia(void)
{
    insertar_torneo(1, "Liga", 3, SOLO_IDA);
    insertar_equipo(1, "Alfa");
    insertar_equipo(2, "Beta");
    insertar_equipo(3, "Gama");
    /* Alfa y Beta con 4 pts; Alfa tiene mejor DG (+3 contra 0) */
    insertar_stats(1, 1, 2, 1, 1, 0, 5, 2, 4);
    insertar_stats(1, 2, 2, 1, 1, 0, 3, 3, 4);
    insertar_stats(1, 3, 2, 0, 1, 1, 1, 4, 1);
    g_arg1 = 1;
    mono_guion(wrap_ver_tabla_posiciones, "\n");
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, " 1. Alfa"));
    TEST_ASSERT_NOT_NULL(strstr(out, " 2. Beta"));
    TEST_ASSERT_NOT_NULL(strstr(out, " 3. Gama"));
}

void test_estado_equipos_muestra_grupos_y_marcas(void)
{
    base2("Copa", GRUPOS_Y_ELIMINACION);
    entorno_sql("INSERT INTO equipo_fase (torneo_id, equipo_id, fase_id, grupo, clasificado) "
                "VALUES (1, 1, 1, 'A', 1);");
    entorno_sql("INSERT INTO equipo_fase (torneo_id, equipo_id, fase_id, grupo, eliminado) "
                "VALUES (1, 2, 1, 'A', 1);");
    g_arg1 = 1;
    mono_guion(wrap_estado_equipos, "\n");
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "--- Grupo A ---"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Alfa [CLASIFICADO]"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Beta [ELIMINADO]"));
}

void test_estado_equipos_sin_fases_usa_estadisticas(void)
{
    base2("Liga", SOLO_IDA);
    insertar_stats(1, 1, 3, 2, 0, 1, 4, 2, 6);
    g_arg1 = 1;
    mono_guion(wrap_estado_equipos, "\n");
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Pts:6 PJ:3"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Alfa"));
}

void test_exportar_tabla_posiciones_escribe_archivo(void)
{
    base2("Liga", SOLO_IDA);
    insertar_stats(1, 1, 2, 1, 1, 0, 5, 2, 4);
    insertar_stats(1, 2, 2, 0, 0, 2, 1, 4, 0);
    g_arg1 = 1;
    mono_guion(wrap_exportar_tabla_posiciones, "\n");
    size_t largo = 0;
    char *txt = leer_exportado("tabla_posiciones_1.txt", &largo);
    TEST_ASSERT_NOT_NULL(txt);
    TEST_ASSERT_NOT_NULL(strstr(txt, "1. Alfa - Pts:4 PJ:2 PG:1 PE:1 PP:0 GF:5 GC:2 DG:+3"));
    TEST_ASSERT_NOT_NULL(strstr(txt, "2. Beta - Pts:0 PJ:2 PG:0 PE:0 PP:2 GF:1 GC:4 DG:-3"));
    free(txt);
}

void test_exportar_estadisticas_jugadores_por_equipo(void)
{
    base2("Liga", SOLO_IDA);
    insertar_jugador(1, 1, "Pepe");
    insertar_stats_jugador(1, 1, 1, 3, 2);
    g_arg1 = 1;
    g_arg2 = 1;
    mono_guion(wrap_exportar_estadisticas, "\n");
    size_t largo = 0;
    char *txt = leer_exportado("estadisticas_jugadores_1_1.txt", &largo);
    TEST_ASSERT_NOT_NULL(txt);
    TEST_ASSERT_NOT_NULL(strstr(txt, "Equipo: Alfa"));
    TEST_ASSERT_NOT_NULL(strstr(txt, "Pepe - Goles:3 Asist:2 TA:0 TR:0"));
    free(txt);
}

void test_exportar_estadisticas_jugadores_todos_los_equipos(void)
{
    base2("Liga", SOLO_IDA);
    insertar_jugador(1, 1, "Pepe");
    insertar_jugador(2, 2, "Luis");
    insertar_stats_jugador(1, 1, 1, 3, 2);
    insertar_stats_jugador(2, 1, 2, 7, 1);
    g_arg1 = 1;
    g_arg2 = 0;
    mono_guion(wrap_exportar_estadisticas, "\n");
    size_t largo = 0;
    char *txt = leer_exportado("estadisticas_jugadores_1.txt", &largo);
    TEST_ASSERT_NOT_NULL(txt);
    TEST_ASSERT_NOT_NULL(strstr(txt, "=== ESTADISTICAS DE JUGADORES ==="));
    TEST_ASSERT_NOT_NULL(strstr(txt, "Luis (Beta) - Goles:7 Asist:1"));
    TEST_ASSERT_NOT_NULL(strstr(txt, "Pepe (Alfa) - Goles:3 Asist:2"));
    free(txt);
}

void test_generar_reporte_torneo_incluye_las_tres_secciones(void)
{
    base2("Liga Test", SOLO_IDA);
    insertar_stats(1, 1, 1, 1, 0, 0, 2, 1, 3);
    insertar_jugador(1, 1, "Pepe");
    insertar_stats_jugador(1, 1, 1, 7, 1);
    entorno_sql("INSERT INTO partido_torneo (id, torneo_id, equipo1_id, equipo2_id, goles_equipo1, goles_equipo2, estado) VALUES (1, 1, 1, 2, 2, 1, 'Jugado');");
    insertar_partido(2, 1, 2, 1, "NULL");
    g_arg1 = 1;
    mono_guion(wrap_generar_reporte, "\n");
    size_t largo = 0;
    char *txt = leer_exportado("reporte_torneo_1.txt", &largo);
    TEST_ASSERT_NOT_NULL(txt);
    TEST_ASSERT_NOT_NULL(strstr(txt, "REPORTE DEL TORNEO: Liga Test"));
    TEST_ASSERT_NOT_NULL(strstr(txt, "1. Alfa - Pts:3 PJ:1 PG:1 PE:0 PP:0 GF:2 GC:1 DG:+1"));
    TEST_ASSERT_NOT_NULL(strstr(txt, "Pepe (Alfa) - 7 goles"));
    /* marcador del partido jugado y estado del pendiente (los nombres estan bajo SOSPECHA) */
    TEST_ASSERT_NOT_NULL(strstr(txt, " - 2 - 1"));
    TEST_ASSERT_NOT_NULL(strstr(txt, "- Pendiente"));
    free(txt);
}

void test_finalizar_torneo_guarda_historial_con_goleador(void)
{
    base2("Liga", SOLO_IDA);
    insertar_stats(1, 1, 2, 2, 0, 0, 4, 1, 6);
    insertar_stats(1, 2, 2, 0, 0, 2, 1, 4, 0);
    insertar_jugador(1, 1, "Pepe");
    insertar_stats_jugador(1, 1, 1, 5, 0);
    g_arg1 = 1;
    mono_guion(wrap_finalizar_torneo, "s\n\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM equipo_historial WHERE torneo_id = 1;"));
    /* Alfa primero por 6 puntos, con Pepe y sus 5 goles */
    TEST_ASSERT_EQUAL_STRING("1/2/2/0/0/4/1/Pepe/5", snapshot_historial(1));
    /* Beta segundo, sin jugadores con estadisticas */
    TEST_ASSERT_EQUAL_STRING("2/2/0/0/2/1/4//0", snapshot_historial(2));
}

void test_finalizar_torneo_cancelado_no_guarda_historial(void)
{
    base2("Liga", SOLO_IDA);
    insertar_stats(1, 1, 2, 2, 0, 0, 4, 1, 6);
    g_arg1 = 1;
    mono_guion(wrap_finalizar_torneo, "n\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo_historial WHERE torneo_id = 1;"));
}

void test_proximos_partidos_general_y_por_equipo(void)
{
    insertar_torneo(1, "Liga", 3, SOLO_IDA);
    insertar_equipo(1, "Alfa");
    insertar_equipo(2, "Beta");
    insertar_equipo(3, "Gama");
    insertar_partido(1, 1, 1, 2, "NULL");
    insertar_partido(2, 1, 1, 3, "'Jugado'");
    insertar_partido(3, 1, 2, 3, "NULL");
    g_arg1 = 1;
    g_arg2 = 0;
    mono_guion(wrap_proximos_partidos, "");
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Proximos partidos (generales):"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Partido 1:"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Partido 3:"));
    TEST_ASSERT_NULL(strstr(out, "Partido 2:"));
    /* equipo 1: solo el partido 1 sigue pendiente (el 3 no lo involucra) */
    g_arg2 = 1;
    mono_guion(wrap_proximos_partidos, "");
    out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Proximos partidos:"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Partido 1:"));
    TEST_ASSERT_NULL(strstr(out, "Partido 3:"));
}

void test_dashboard_torneo_muestra_posicion_y_estadisticas(void)
{
    base2("Liga", SOLO_IDA);
    insertar_stats(1, 1, 2, 2, 0, 0, 4, 1, 6);
    insertar_stats(1, 2, 2, 0, 1, 1, 1, 4, 1);
    insertar_partido(1, 1, 1, 2, "NULL");
    g_arg1 = 1;
    g_arg2 = 2;
    mono_guion(wrap_dashboard, "\n");
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Torneo: Liga (ID: 1)"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Equipo: Beta"));
    /* solo Alfa tiene mas puntos que Beta -> posicion 2 */
    TEST_ASSERT_NOT_NULL(strstr(out, "Posicion actual: 2"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Partidos: 2 | G: 0 | E: 1 | P: 1 | GF: 1 | GC: 4 | DG: -3 | Pts: 1"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Proximos partidos:"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Partido 1:"));
}

void test_estadisticas_jugador_goleadores_y_por_equipo(void)
{
    base2("Liga", SOLO_IDA);
    insertar_jugador(1, 1, "Pepe");
    insertar_jugador(2, 2, "Luis");
    insertar_stats_jugador(1, 1, 1, 3, 1);
    insertar_stats_jugador(2, 1, 2, 7, 2);
    /* equipo 0: ranking de goleadores, Luis (7) antes que Pepe (3) */
    g_arg1 = 1;
    g_arg2 = 0;
    mono_guion(wrap_estadisticas_jugador, "\n");
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Mejores goleadores del torneo:"));
    const char *pl = strstr(out, "Luis");
    const char *pp = strstr(out, "Pepe");
    TEST_ASSERT_NOT_NULL(pl);
    TEST_ASSERT_NOT_NULL(pp);
    TEST_ASSERT_TRUE(pl < pp);
    /* equipo 1: solo los jugadores de Alfa */
    g_arg2 = 1;
    mono_guion(wrap_estadisticas_jugador, "\n");
    out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Jugadores de Alfa:"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Goles:3 Asist:1"));
    TEST_ASSERT_NULL(strstr(out, "Luis"));
}

void test_administrar_id_inexistente_y_cero_no_cambian_nada(void)
{
    base2("Liga", SOLO_IDA);
    mono_guion(administrar_torneo, "99\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo;"));
    mono_guion(administrar_torneo, "0\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo;"));
}

void test_administrar_opcion_exportar_tabla(void)
{
    base2("Liga", SOLO_IDA);
    insertar_stats(1, 1, 1, 1, 0, 0, 1, 0, 3);
    /* id, opcion 9 (exportar tabla), ENTER de pausa, 0 para volver */
    mono_guion(administrar_torneo, "1\n9\n\n0\n");
    size_t largo = 0;
    char *txt = leer_exportado("tabla_posiciones_1.txt", &largo);
    TEST_ASSERT_NOT_NULL(txt);
    TEST_ASSERT_NOT_NULL(strstr(txt, "1. Alfa - Pts:3 PJ:1 PG:1 PE:0 PP:0 GF:1 GC:0 DG:+1"));
    free(txt);
}

int main(void)
{
    if (!entorno_abrir("torneo_fixture"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_fixture_ida_y_vuelta_dos_equipos);
    RUN_TEST(test_fixture_solo_ida_cuatro_equipos);
    RUN_TEST(test_fixture_impar_y_regeneracion);
    RUN_TEST(test_fixture_con_un_solo_equipo_no_toca_nada);
    RUN_TEST(test_ingresar_resultados_actualizan_tabla);
    RUN_TEST(test_ingresar_resultado_partido_inexistente_no_cambia_nada);
    RUN_TEST(test_ingresar_resultado_sin_pendientes_no_inserta_stats);
    RUN_TEST(test_eliminacion_directa_marca_clasificado_y_eliminado);
    RUN_TEST(test_eliminacion_empate_o_liga_no_tocan_fases);
    RUN_TEST(test_tabla_posiciones_acumula_varios_partidos);
    RUN_TEST(test_ver_tabla_posiciones_ordena_por_puntos_y_diferencia);
    RUN_TEST(test_estado_equipos_muestra_grupos_y_marcas);
    RUN_TEST(test_estado_equipos_sin_fases_usa_estadisticas);
    RUN_TEST(test_exportar_tabla_posiciones_escribe_archivo);
    RUN_TEST(test_exportar_estadisticas_jugadores_por_equipo);
    RUN_TEST(test_exportar_estadisticas_jugadores_todos_los_equipos);
    RUN_TEST(test_generar_reporte_torneo_incluye_las_tres_secciones);
    RUN_TEST(test_finalizar_torneo_guarda_historial_con_goleador);
    RUN_TEST(test_finalizar_torneo_cancelado_no_guarda_historial);
    RUN_TEST(test_proximos_partidos_general_y_por_equipo);
    RUN_TEST(test_dashboard_torneo_muestra_posicion_y_estadisticas);
    RUN_TEST(test_estadisticas_jugador_goleadores_y_por_equipo);
    RUN_TEST(test_administrar_id_inexistente_y_cero_no_cambian_nada);
    RUN_TEST(test_administrar_opcion_exportar_tabla);
    int fallos = UNITY_END();

    entorno_cerrar();
    return fallos;
}
