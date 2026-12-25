/*
 * Un test por defecto corregido durante la auditoria de pruebas (4.8.2). Los que
 * eran "la entrada cerrada repite la pregunta para siempre" y "la consulta no
 * compila" los cubre test_recorrido_menus en todas las pantallas.
 */
#include "helpers/entorno.h"
#include "compat_port.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "analisis.h"
#include "bienestar.h"
#include "camiseta.h"
#include "cancha.h"
#include "equipo.h"
#include "export.h"
#include "export_all.h"
#include "export_camisetas.h"
#include "export_estadisticas_generales.h"
#include "export_lesiones.h"
#include "export_ods.h"
#include "export_partidos.h"
#include "export_recordatorios.h"
#include "export_temporada.h"
#include "filtros.h"
#include "import.h"
#include "lang.h"
#include "logros.h"
#include "notificaciones.h"
#include "partido.h"
#include "progresion.h"
#include "recordatorios.h"
#include "settings.h"
#include "temporada.h"
#include "torneo.h"
#include "undo.h"
#include "usuarios.h"
#include "utils.h"
#include "ascii_charts.h"
#include "backup.h"
#include "media.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    char motivo[256] = "";
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void muestra(const char *texto)
{
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(mono_salida(), texto), texto);
}

static void no_muestra(const char *texto)
{
    TEST_ASSERT_NULL_MESSAGE(strstr(mono_salida(), texto), texto);
}

static char *leer(const char *dir, const char *archivo)
{
    char ruta[1200];
    app_build_path(ruta, sizeof(ruta), dir, archivo);
    char *texto = entorno_leer(ruta, NULL);
    TEST_ASSERT_NOT_NULL_MESSAGE(texto, ruta);
    return texto;
}

static void escribir(const char *dir, const char *archivo, const char *texto)
{
    char ruta[1200];
    app_build_path(ruta, sizeof(ruta), dir, archivo);
    entorno_escribir(ruta, texto, strlen(texto));
}

static void sembrar_partidos(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte')");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    entorno_sql("INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, goles, asistencias, "
                "resultado, rendimiento_general) VALUES"
                "(1, 1, 1, '2026-05-01 10:00', 1, 0, 1, 7),"
                "(2, 1, 1, '2026-05-31 21:30', 2, 1, 2, 8),"
                "(3, 1, 1, '2026-06-01 09:00', 4, 0, 3, 7)");
}

/* ---------- utils ---------- */

static void test_trim_con_espacios_a_ambos_lados(void)
{
    char texto[] = "  hola mundo   ";
    trim_whitespace(texto);
    TEST_ASSERT_EQUAL_STRING("hola mundo", texto);
}

static void test_sqrt_disponible_en_sql(void)
{
    TEST_ASSERT_EQUAL_INT(3, entorno_entero("SELECT CAST(sqrt(9) AS INTEGER)"));
    TEST_ASSERT_EQUAL_STRING("null", entorno_texto("SELECT typeof(sqrt(-1))"));
}

static void test_grafico_de_un_caracter_de_ancho(void)
{
    static const double valores[] = {1.0, 5.0, 3.0};
    dibujar_grafico_lineas(valores, 3, "Uno", 1, 4);
    dibujar_minigrafico(valores, 3, 1);
}

/* ---------- partidos, filtros y analisis ---------- */

static void test_filtro_hasta_incluye_el_ultimo_dia(void)
{
    sembrar_partidos();
    FiltrosBusqueda f = {0};
    f.usar_fecha_hasta = 1;
    snprintf(f.fecha_hasta, sizeof(f.fecha_hasta), "2026-05-31");
    TEST_ASSERT_EQUAL_INT(2, aplicar_filtros_partidos(&f));
}

static void test_meses_de_partidos_con_fecha_vieja(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte')");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    entorno_sql("INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, goles, asistencias, "
                "rendimiento_general) VALUES(1, 1, 1, '15/02/2025 10:00', 3, 0, 9), "
                "(2, 1, 1, '2025-08-10 10:00', 1, 0, 5)");
    mono_guion(inicio_vs_fin_anio, "\n");
    muestra("Inicio de ano (Ene-Jun):");
    muestra("Goles: 3.00");
    muestra("Fin de ano (Jul-Dic):");
    muestra("Goles: 1.00");
    mono_guion(mejor_mes_historico, "\n");
    muestra("2025");
    no_muestra("0/0");
}

static void test_progreso_total_sin_partidos_avisa(void)
{
    mono_guion(progreso_total_jugador, "\n");
    muestra("No hay datos suficientes");
}

/* ---------- canchas y equipos ---------- */

static void sembrar_equipo(int jugadores)
{
    entorno_sql("INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES(1, 'Verde', 1, 4, 11)");
    for (int i = 1; i <= jugadores; i++)
    {
        char sql[200];
        snprintf(sql, sizeof(sql),
                 "INSERT INTO jugador(id, equipo_id, nombre, numero, posicion, es_capitan) "
                 "VALUES(%d, 1, 'J%d', %d, 2, %d)", i, i, i, i == 1);
        entorno_sql(sql);
    }
}

/* Equipo 1 > jugadores > modificar uno: @p resto sigue desde el numero. */

static void modificar_jugador(const char *resto)
{
    char guion[200];
    snprintf(guion, sizeof(guion), "1\n4\n1\n%s", resto);
    mono_guion(modificar_equipo, guion);
}

static void test_equipo_con_mas_de_once_jugadores(void)
{
    sembrar_equipo(20);
    modificar_jugador("1\n5\n\n\n\n");
    muestra("J11");
}

static void test_jugador_conserva_su_propio_numero(void)
{
    sembrar_equipo(3);
    modificar_jugador("2\n2\n2\n\n\n\n");
    muestra("Numero del jugador actualizado");
    modificar_jugador("2\n2\n3\n\n\n\n");
    muestra("ya esta en uso");
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT numero FROM jugador WHERE id = 2"));
}

static void test_un_solo_capitan_por_equipo(void)
{
    sembrar_equipo(3);
    entorno_sql("INSERT INTO jugador(id, equipo_id, nombre, numero, posicion, es_capitan) "
                "VALUES(50, 2, 'Otro', 1, 2, 1)");
    modificar_jugador("2\n4\n\n\n\n");
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT id FROM jugador WHERE equipo_id = 1 AND es_capitan"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1 AND es_capitan"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT es_capitan FROM jugador WHERE id = 50"));
    modificar_jugador("2\n4\n\n\n\n");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1 AND es_capitan"));
}

static void test_cumpleanos_de_un_jugador(void)
{
    char guion[60];
    time_t ahora = time(NULL);
    struct tm hoy;
    localtime_s(&hoy, &ahora);
    snprintf(guion, sizeof(guion), "1\n6\n%02d/%02d/1990\n\n\n\n", hoy.tm_mday, hoy.tm_mon + 1);

    sembrar_equipo(2);
    modificar_jugador("1\n6\n31/13/1990\n\n\n\n");
    TEST_ASSERT_EQUAL_STRING("", entorno_texto("SELECT fecha_nacimiento FROM jugador WHERE id = 1"));
    modificar_jugador(guion);
    mono_guion(menu_notificaciones, "10\n\n0\n");
    muestra("J1: 1990-");
    muestra("HOY!");
}

static void test_jugador_sin_nombre_se_rechaza(void)
{
    sembrar_equipo(1);
    modificar_jugador("1\n1\n   \n\n\n\n");
    TEST_ASSERT_EQUAL_STRING("J1", entorno_texto("SELECT nombre FROM jugador WHERE id = 1"));
}

/* ---------- torneos y temporadas ---------- */

static int g_torneo = 1;

static void cargar_resultado(void)
{
    ingresar_resultado(g_torneo);
}

static void sembrar_torneo(void)
{
    entorno_sql("INSERT INTO torneo(id, nombre, tiene_equipo_fijo, cantidad_equipos, tipo_torneo, "
                "formato_torneo) VALUES(1, 'Copa', 0, 2, 0, 0)");
    entorno_sql("INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) VALUES"
                "(1, 'Verde', 1, 1, 5), (2, 'Azul', 1, 1, 5)");
    entorno_sql("INSERT INTO equipo_torneo(torneo_id, equipo_id) VALUES(1, 1), (1, 2)");
    entorno_sql("INSERT INTO partido_torneo(id, torneo_id, equipo1_id, equipo2_id, fecha, estado) "
                "VALUES(1, 1, 1, 2, '2026-05-01', 'Pendiente'), (2, 1, 2, 1, '2026-05-08', "
                "'Pendiente')");
}

static void test_nombres_de_los_dos_equipos(void)
{
    sembrar_torneo();
    const char *uno = get_equipo_nombre(1);
    const char *dos = get_equipo_nombre(2);
    TEST_ASSERT_EQUAL_STRING("Verde", uno);
    TEST_ASSERT_EQUAL_STRING("Azul", dos);
}

static void test_resultado_de_torneo_se_carga_una_vez(void)
{
    sembrar_torneo();
    mono_guion(cargar_resultado, "1\n3\n1\n\n\n");
    muestra("Verde 3 - 1 Azul");
    mono_guion(cargar_resultado, "1\n9\n0\n\n");
    muestra("ya jugado");
    TEST_ASSERT_EQUAL_INT(3, entorno_entero("SELECT goles_equipo1 FROM partido_torneo WHERE id = 1"));
    mono_guion(cargar_resultado, "2\n-1\n0\n\n");
    muestra("no pueden ser negativos");
    TEST_ASSERT_EQUAL_STRING("Pendiente", entorno_texto("SELECT estado FROM partido_torneo WHERE id = 2"));
}

static void finalizar(void)
{
    finalizar_torneo(1);
}

/* Cada paso se guardaba aparte y sin mirar si habia salido bien. */
static void test_el_resumen_mensual_cuenta_los_partidos_de_torneo(void)
{
    sembrar_torneo();
    entorno_sql("UPDATE partido_torneo SET fecha = NULL, estado = NULL");
    entorno_sql("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin) "
                "VALUES(1, 'T', 2026, '2026-01-01', '2026-12-31')");
    entorno_sql("INSERT INTO torneo_temporada(torneo_id, temporada_id) VALUES(1, 1)");
    g_torneo = 1;
    mono_guion(cargar_resultado, "1\n3\n1\n40/13/2026\n09/05/2026\n\n");
    mono_guion(cargar_resultado, "2\n0\n0\n\n\n");
    TEST_ASSERT_EQUAL_STRING("2026-05-09", entorno_texto("SELECT fecha FROM partido_torneo "
                             "WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT fecha = date('now', 'localtime') FROM "
                                            "partido_torneo WHERE id = 2"));
    generar_resumen_mensual(1, "2026-05");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT total_partidos FROM mensual_resumen"));
}

static void test_borrar_una_camiseta_con_estadisticas_importadas(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    escribir(get_import_dir(), "estadisticas.csv",
             "camiseta,goles,asistencias,partidos,victorias,empates,derrotas\nRoja,5,1,10,4,3,3\n");
    importar_estadisticas_csv();
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM estadistica"));
    mono_guion(eliminar_camiseta, "1\ns\nBORRAR CAMISETA 1\n");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM camiseta"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM estadistica"));
}

static void sembrar_jugador_con_historia(void)
{
    sembrar_equipo(1);
    entorno_sql("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin) "
                "VALUES(1, 'T', 2026, '2026-01-01', '2026-12-31')");
    entorno_sql("INSERT INTO jugador_temporada_fatiga(jugador_id, temporada_id, fecha) VALUES(1, 1, '2026-01-02')");
    entorno_sql("INSERT INTO equipo_temporada_fatiga(equipo_id, temporada_id, fecha) VALUES(1, 1, '2026-01-02')");
    entorno_sql("INSERT INTO entrenamiento_plan(id, nombre, descripcion) VALUES(1, 'Fuerza', '')");
    entorno_sql("INSERT INTO progresion_jugador(jugador_id, plan_id, semana) VALUES(1, 1, 1)");
    entorno_sql("INSERT INTO temporada_resumen(temporada_id, equipo_campeon_id, "
                "mejor_goleador_jugador_id, fecha_generacion) VALUES(1, 1, 1, '2026-01-02')");
}

/* equipo.c no lo publica en su .h. */
void eliminar_jugador_existente(const int *jugadores_ids, const int *jugadores_numeros,
                                int jugador_count);

static void eliminar_jugador_1(void)
{
    eliminar_jugador_existente((const int[]) { 1 }, (const int[]) { 1 }, 1);
}

/* Con las relaciones activas, lo que depende de lo borrado se va o se suelta antes. */
static void test_borrar_un_jugador_o_equipo_con_historia(void)
{
    sembrar_jugador_con_historia();
    mono_guion(eliminar_jugador_1, "1\ns\n\n");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM jugador"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM progresion_jugador"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM temporada_resumen "
                                            "WHERE mejor_goleador_jugador_id IS NULL"));

    TEST_ASSERT_TRUE(entorno_base_limpia());
    sembrar_jugador_con_historia();
    mono_guion(eliminar_equipo, "1\ns\n\n");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM equipo"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM jugador"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM temporada_resumen "
                                            "WHERE equipo_campeon_id IS NULL"));
}

static void test_no_se_borra_un_equipo_que_juega_un_torneo(void)
{
    sembrar_torneo();
    mono_guion(eliminar_equipo, "1\ns\n\n");
    muestra("participa en un torneo");
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM equipo"));
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM partido_torneo"));
}

static void test_borrar_un_plan_conserva_la_progresion(void)
{
    sembrar_jugador_con_historia();
    mono_guion(menu_entrenamiento_plan, "3\n1\n0\n");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM entrenamiento_plan"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM progresion_jugador "
                                            "WHERE plan_id IS NULL"));
}

static void test_borrar_un_control_medico_con_estudios(void)
{
    entorno_sql("INSERT INTO bienestar_control_medico(id, fecha, tipo) "
                "VALUES(1, '2026-01-01', 'Anual')");
    entorno_sql("INSERT INTO bienestar_estudio_archivo(control_id, nombre_original, ruta_archivo, "
                "fecha_subida) VALUES(1, 'a.pdf', 'a.pdf', '2026-01-01')");
    mono_guion(menu_bienestar, "8\n6\n\n1\ns\n\n0\n0\n");
    muestra("Control medico eliminado.");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM bienestar_control_medico"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM bienestar_estudio_archivo"));
}

static void test_si_falla_un_paso_del_torneo_no_queda_nada_a_medias(void)
{
    sembrar_torneo();
    entorno_sql("INSERT INTO jugador(id, equipo_id, nombre, numero, posicion, es_capitan) VALUES"
                "(1, 1, 'J1', 1, 0, 1), (2, 2, 'J2', 2, 0, 1)");

    mock_base_fallar_sql("UPDATE jugador_estadisticas");
    mono_guion(cargar_resultado, "1\n3\n1\n\n\n");
    muestra("El resultado no se registro");
    no_muestra("Resultado registrado");
    TEST_ASSERT_EQUAL_STRING("Pendiente", entorno_texto("SELECT estado FROM partido_torneo WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM equipo_torneo_estadisticas"));

    mock_base_fallar_sql(NULL);
    mono_guion(cargar_resultado, "1\n3\n1\n\n\n");
    muestra("Verde 3 - 1 Azul");
    TEST_ASSERT_EQUAL_INT(3, entorno_entero("SELECT puntos FROM equipo_torneo_estadisticas "
                                            "WHERE equipo_id = 1"));

    mock_base_fallar_sql("INSERT INTO equipo_historial");
    mono_guion(finalizar, "s\n\n");
    no_muestra("OPERACION EXITOSA");
    TEST_ASSERT_TRUE(sqlite3_get_autocommit(db));

    mock_base_fallar_sql("DELETE FROM torneo WHERE");
    mono_guion(eliminar_torneo, "1\ns\n\n");
    no_muestra("OPERACION EXITOSA");
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM partido_torneo"));

    mock_base_fallar_sql("DELETE FROM equipo WHERE");
    mono_guion(eliminar_equipo, "1\ns\n\n");
    no_muestra("OPERACION EXITOSA");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));

    mock_base_fallar_sql(NULL);
    mono_guion(finalizar, "s\n\n");
    muestra("Historial de 2 equipo(s) guardado");
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM equipo_historial"));
    mono_guion(eliminar_torneo, "1\ns\n\n");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM torneo"));
    mono_guion(eliminar_equipo, "1\ns\n\n");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM equipo"));
}

static void test_torneo_sin_nombre_se_rechaza(void)
{
    mono_guion(crear_torneo, "   \n\n");
    muestra("necesita un nombre");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM torneo"));
}

static void test_resumen_de_temporada_no_multiplica_goles(void)
{
    sembrar_torneo();
    entorno_sql("UPDATE partido_torneo SET goles_equipo1 = 2, goles_equipo2 = 1, estado = 'Jugado'");
    entorno_sql("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin) "
                "VALUES(1, 'T', 2026, '2026-01-01', '2026-12-31')");
    entorno_sql("INSERT INTO torneo_temporada(torneo_id, temporada_id) VALUES(1, 1)");
    entorno_sql("INSERT INTO lesion(jugador, tipo, descripcion, fecha, camiseta_id) VALUES"
                "('a', 't', 'd', '10/02/2026', 0), ('a', 't', 'd', '2026-03-01', 0), "
                "('a', 't', 'd', '2025-03-01', 0)");
    generar_resumen_temporada(1);
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT total_partidos FROM temporada_resumen"));
    TEST_ASSERT_EQUAL_INT(6, entorno_entero("SELECT total_goles FROM temporada_resumen"));
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT total_lesiones FROM temporada_resumen"));
}

/* ---------- importar y exportar ---------- */

static void test_importar_lesiones(void)
{
    escribir(get_import_dir(), "lesiones.json",
             "[{\"id\":1,\"jugador\":\"Ana\",\"tipo\":\"Esguince\",\"descripcion\":\"Tobillo\","
             "\"fecha\":\"2026-02-01\"}]");
    mono_guion(importar_lesiones_json, "\n");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM lesion"));
}

static void test_ranking_de_canchas_no_repite_partidos(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(50, 'Techada')");
    entorno_sql("INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, goles, asistencias, "
                "rendimiento_general) VALUES(501, 50, 1, '2026-01-10 20:00', 0, 0, 10), "
                "(502, 50, 1, '2026-01-17 20:00', 0, 0, 4)");
    entorno_sql("INSERT INTO lesion(jugador, tipo, descripcion, fecha, camiseta_id, partido_id) VALUES"
                "('a', 't', 'd', '2026-01-10', 1, 501), ('a', 't', 'd', '2026-01-10', 1, 501)");
    exportar_ranking_canchas_txt();
    char *texto = leer(get_export_dir(), "ranking_canchas.txt");
    TEST_ASSERT_NOT_NULL_MESSAGE(
        strstr(texto, "Techada | Partidos: 2 | Rendimiento Promedio: 7.00 | Lesiones: 2"), texto);
    free(texto);
}

static void test_exportar_promedios_con_decimales(void)
{
    sembrar_partidos();
    exportar_estadisticas_generales_csv();
    char *csv = leer(get_export_dir(), "estadisticas_generales.csv");
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(csv, "Roja,7.33"), csv);
    free(csv);
}

static void test_exportar_temporadas_con_sus_datos(void)
{
    entorno_sql("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin, estado, descripcion) "
                "VALUES(1, 'Apertura', 2026, '2026-01-01', '2026-06-30', 'Activa', 'Primera')");
    exportar_temporadas_all();
    char *csv = leer(get_export_dir(), "temporadas.csv");
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(csv, "2026-06-30,2026,Activa,Primera"), csv);
    free(csv);
}

/* ---------- recordatorios ---------- */

static void test_exportar_recordatorio_con_nota(void)
{
    escribir(get_data_dir(), "recordatorios.json",
             "[{\"id\":1,\"fecha\":\"2026-05-01 10:00\",\"nota\":\"Llevar agua\","
             "\"tematica\":\"Entrenar\"}]");
    exportar_recordatorios_csv();
    char *csv = leer(get_export_dir(), "recordatorios.csv");
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(csv, "Llevar agua"), csv);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(csv, "Entrenar"), csv);
    free(csv);
}

static int contar(const char *texto, const char *parte)
{
    int n = 0;
    const char *p = strstr(texto, parte);
    while (p)
    {
        n++;
        p = strstr(p + strlen(parte), parte);
    }
    return n;
}

static void test_recurrente_diario_llega_a_hoy_una_vez(void)
{
    /* Cinco dias atras: antes saltaba de a 1, 2 y 3 dias y pasaba de largo hoy. */
    time_t ahora = time(NULL);
    time_t antes = ahora - 5 * 86400;
    char hoy[40];
    char vieja[40];
    struct tm tm_hoy;
    struct tm tm_vieja;
    TEST_ASSERT_EQUAL_INT(0, localtime_s(&tm_hoy, &ahora));
    TEST_ASSERT_EQUAL_INT(0, localtime_s(&tm_vieja, &antes));
    strftime(hoy, sizeof(hoy), "\"fecha\":\"%Y-%m-%d 10:00\"", &tm_hoy);
    strftime(vieja, sizeof(vieja), "\"fecha\":\"%Y-%m-%d 10:00\"", &tm_vieja);
    char json[300];
    snprintf(json, sizeof(json),
             "[{\"id\":1,%s,\"nota\":\"Correr\",\"tematica\":\"x\",\"periodicidad\":1}]", vieja);
    escribir(get_data_dir(), "recordatorios.json", json);
    for (int vez = 0; vez < 2; vez++)
    {
        mono_guion(menu_recordatorios, "9\n\n\n0\n");
        char *texto = leer(get_data_dir(), "recordatorios.json");
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, contar(texto, hoy), texto);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, contar(texto, vieja), texto);
        free(texto);
    }
}

/* ---------- deshacer, idioma ---------- */

static void ejecutar_undo(void)
{
    undo_ejecutar();
}

static void test_undo_no_ejecuta_sql_del_archivo(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    undo_registrar(UNDO_CREATE, "camiseta; DROP TABLE camiseta; --", 1, "x", "{}", NULL);
    mono_guion(ejecutar_undo, "s\n\n");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM camiseta"));
}

static void test_restablecer_ajustes_vuelve_al_espanol(void)
{
    settings_set_language(LANGUAGE_ENGLISH);
    TEST_ASSERT_EQUAL_STRING("en", lang_get_current());
    mono_guion(menu_settings, "6\ns\n\n0\n");
    TEST_ASSERT_EQUAL_STRING("es", lang_get_current());
}

/* ---------- CSV de ida y vuelta, base bloqueada, registro ---------- */

static void test_csv_de_partidos_de_ida_y_vuelta(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte, la \"vieja\"')");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja, manga larga')");
    entorno_sql("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "resultado, clima, dia, rendimiento_general, cansancio, estado_animo, "
                "comentario_personal) VALUES(1, 1, '2025-03-04 20:00', 2, 1, 1, 1, 1, 3, 8, 5, 7, "
                "'bien, muy bien')");
    exportar_partidos_csv();
    char *texto = leer(get_export_dir(), "partidos.csv");
    entorno_sql("DELETE FROM partido");
    escribir(get_import_dir(), "partidos.csv", texto);
    free(texto);
    importar_partidos_csv();
    TEST_ASSERT_EQUAL_INT(1, entorno_entero(
                              "SELECT COUNT(*) FROM partido p JOIN cancha c ON c.id = p.cancha_id "
                              "JOIN camiseta m ON m.id = p.camiseta_id WHERE c.nombre = "
                              "'Norte, la \"vieja\"' AND m.nombre = 'Roja, manga larga' AND "
                              "p.goles = 2 AND p.comentario_personal = 'bien, muy bien'"));
}

static void test_importar_camisetas_con_espacios_en_el_nombre(void)
{
    escribir(get_import_dir(), "camisetas.csv", "id,nombre\n1,Roja manga larga\n2,\"Azul, 2024\"\n");
    importar_camisetas_csv();
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM camiseta WHERE nombre = "
                                            "'Roja manga larga'"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM camiseta WHERE nombre = "
                                            "'Azul, 2024'"));
}

/* Recorre las partes de un ZIP sin comprimir y devuelve sus nombres. */
static unsigned crc32_de(const char *datos, size_t largo)
{
    unsigned crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < largo; i++)
    {
        crc ^= (unsigned char)datos[i];
        for (int bit = 0; bit < 8; bit++)
        {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

/* Nombres de las partes. Comprueba lo que revisa quien abre el archivo: el CRC
 * de cada parte y que el directorio central las apunte a todas. */
static const char *partes_zip(const char *datos, size_t largo)
{
    size_t inicios[10];
    int partes = 0;
    static char nombres[600];
    size_t pos = 0;
    nombres[0] = '\0';
    while (pos + 30 < largo && memcmp(datos + pos, "PK\3\4", 4) == 0)
    {
        unsigned crc;
        unsigned tam;
        unsigned short nombre;
        TEST_ASSERT_TRUE(partes < 10);
        inicios[partes++] = pos;
        memcpy(&crc, datos + pos + 14, sizeof(crc));
        memcpy(&tam, datos + pos + 18, sizeof(tam));
        memcpy(&nombre, datos + pos + 26, sizeof(nombre));
        size_t usado = strlen(nombres);
        snprintf(nombres + usado, sizeof(nombres) - usado, "%.*s|", (int)nombre, datos + pos + 30);
        pos += 30u + nombre;
        TEST_ASSERT_TRUE(pos + tam <= largo);
        /* Un largo mal contado dejaba ceros en medio del XML. */
        TEST_ASSERT_NULL_MESSAGE(memchr(datos + pos, 0, tam), nombres);
        TEST_ASSERT_TRUE_MESSAGE(crc32_de(datos + pos, tam) == crc, nombres);
        pos += tam;
    }
    size_t directorio = pos;
    for (int i = 0; i < partes; i++)
    {
        unsigned inicio;
        unsigned short nombre;
        TEST_ASSERT_TRUE(pos + 46 <= largo && memcmp(datos + pos, "PK\1\2", 4) == 0);
        /* Version, metodo, hora, CRC y largos iguales a los de la parte. */
        TEST_ASSERT_EQUAL_INT(0, memcmp(datos + pos + 6, datos + inicios[i] + 4, 22));
        memcpy(&nombre, datos + pos + 28, sizeof(nombre));
        memcpy(&inicio, datos + pos + 42, sizeof(inicio));
        TEST_ASSERT_TRUE(inicio == inicios[i]);
        pos += 46u + nombre;
    }
    unsigned tam_directorio;
    unsigned pos_directorio;
    unsigned short total;
    TEST_ASSERT_TRUE(pos + 22 == largo && memcmp(datos + pos, "PK\5\6", 4) == 0);
    memcpy(&total, datos + pos + 10, sizeof(total));
    memcpy(&tam_directorio, datos + pos + 12, sizeof(tam_directorio));
    memcpy(&pos_directorio, datos + pos + 16, sizeof(pos_directorio));
    TEST_ASSERT_EQUAL_INT(partes, total);
    TEST_ASSERT_TRUE(tam_directorio == pos - directorio && pos_directorio == directorio);
    return nombres;
}

static char *leer_planilla(const char *extension, size_t *largo)
{
    char ruta[1300];
    for (long t = (long)time(NULL); t > (long)time(NULL) - 60; t--)
    {
        snprintf(ruta, sizeof(ruta), "%s/Partidos_%ld.%s", get_export_dir(), t, extension);
        char *datos = entorno_leer(ruta, largo);
        if (datos)
        {
            return datos;
        }
    }
    TEST_FAIL_MESSAGE("no se genero la planilla");
    return NULL;
}

static int contiene_bytes(const char *datos, size_t largo, const char *texto)
{
    size_t n = strlen(texto);
    for (size_t i = 0; i + n <= largo; i++)
    {
        if (memcmp(datos + i, texto, n) == 0)
        {
            return 1;
        }
    }
    return 0;
}

static void test_planillas_con_todas_sus_partes(void)
{
    size_t largo = 0;
    sembrar_partidos();
    mono_guion(menu_exportar_xlsx, "1\n\n0\n");
    char *datos = leer_planilla("xlsx", &largo);
    TEST_ASSERT_EQUAL_STRING("[Content_Types].xml|_rels/.rels|xl/workbook.xml|"
                             "xl/_rels/workbook.xml.rels|xl/worksheets/sheet1.xml|",
                             partes_zip(datos, largo));
    /* Los goles van como numero y los nombres como texto. */
    TEST_ASSERT_TRUE(contiene_bytes(datos, largo, "<c><v>4</v></c>"));
    TEST_ASSERT_TRUE(contiene_bytes(datos, largo, "Norte"));
    TEST_ASSERT_FALSE(contiene_bytes(datos, largo, "<v>Norte"));
    free(datos);
    mono_guion(menu_exportar_ods, "1\n\n0\n");
    datos = leer_planilla("ods", &largo);
    TEST_ASSERT_EQUAL_STRING("mimetype|META-INF/manifest.xml|content.xml|", partes_zip(datos, largo));
    free(datos);
}

/* Al pasar de 16 repeticiones el arreglo se muda de lugar en memoria. */
static void test_muchos_recordatorios_que_se_repiten(void)
{
    char json[12000] = "[";
    for (int i = 1; i <= 40; i++)
    {
        size_t n = strlen(json);
        snprintf(json + n, sizeof(json) - n, "%s{\"id\":%d,\"tematica\":\"Tema %d\","
                 "\"fecha\":\"2020-01-01 10:00\",\"nota\":\"Nota %d\",\"periodicidad\":1}", i > 1 ? "," : "", i, i, i);
    }
    strcat_s(json, sizeof(json), "]");
    escribir(get_data_dir(), "recordatorios.json", json);
    mono_guion(menu_recordatorios, "9\n\n\n0\n");
    char *texto = leer(get_data_dir(), "recordatorios.json");
    TEST_ASSERT_EQUAL_INT(2, contar(texto, "\"Tema 40\""));
    TEST_ASSERT_EQUAL_INT(2, contar(texto, "\"Nota 1\""));
    free(texto);
}

static void test_informe_con_la_fecha_de_hoy(void)
{
    char hoy[64];
    char esperado[100];
    sembrar_partidos();
    mono_guion(menu_exportar, "21\n\n\n0\n");
    char *texto = leer(get_export_dir(), "exportacion_completa.md");
    get_datetime(hoy, sizeof(hoy));
    snprintf(esperado, sizeof(esperado), "*Generado el %.10s", hoy); /* sin la hora */
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(texto, esperado), esperado);
    free(texto);
}

static void test_cerrar_con_una_consulta_abierta(void)
{
    sqlite3_stmt *stmt = NULL;
    sembrar_partidos();
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, "SELECT * FROM partido", -1, &stmt, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    db_close();
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, remove(entorno_ruta_db()), "el archivo quedo tomado");
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

static void test_eliminar_temporada_avisa_si_no_pudo(void)
{
    entorno_sql("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin) "
                "VALUES(1, 'T', 2025, '2025-01-01', '2025-12-31')");
    entorno_sql("PRAGMA query_only = 1");
    mono_guion(eliminar_temporada, "\n1\ns\n\n\n");
    entorno_sql("PRAGMA query_only = 0");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No se pudo eliminar la temporada"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM temporada"));
}

static void test_equipo_nuevo_desde_un_torneo(void)
{
    /* Con "Volver" no se crea nada: antes igual decia "creado exitosamente". */
    mono_guion(crear_torneo, "Copa\ns\n\n0\n0\n\n");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM equipo"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "creado exitosamente"));
}

static void test_html_de_partidos_de_ida_y_vuelta(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte & \"Sur\"')");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    entorno_sql("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "resultado, clima, dia, rendimiento_general, cansancio, estado_animo, "
                "comentario_personal) VALUES(1, 1, '2025-03-04 20:00', 2, 1, 1, 1, 1, 3, 8, 5, 7, "
                "'2 < 3 & gol''azo')");
    exportar_partidos_all();
    char *texto = leer(get_export_dir(), "partidos.html");
    entorno_sql("DELETE FROM partido");
    escribir(get_import_dir(), "partidos.html", texto);
    free(texto);
    importar_partidos_html();
    TEST_ASSERT_EQUAL_STRING("Norte & \"Sur\"|2|1|8|5|7|2 < 3 & gol'azo", entorno_texto(
        "SELECT c.nombre || '|' || goles || '|' || asistencias || '|' || rendimiento_general || '|' "
        "|| cansancio || '|' || estado_animo || '|' || comentario_personal FROM partido p "
        "JOIN cancha c ON c.id = p.cancha_id"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM cancha"));
}

static void reimportar(const char *archivo, const char *borrar, void (*importar)(void))
{
    char *texto = leer(get_export_dir(), archivo);
    entorno_sql(borrar);
    escribir(get_import_dir(), archivo, texto);
    free(texto);
    importar();
}

static void test_atajaste_y_resultado_de_ida_y_vuelta(void)
{
    static const struct
    {
        const char *archivo;
        void (*exportar)(void);
        void (*importar)(void);
    } formatos[] = {{"partidos.csv", exportar_partidos_csv, importar_partidos_csv},
        {"partidos.txt", exportar_partidos_txt, importar_partidos_txt},
        {"partidos.json", exportar_partidos_json, importar_partidos_json},
        {"partidos.html", exportar_partidos_all, importar_partidos_html}
    };
    static const char *const todo = "SELECT group_concat(atajaste_todo_el_partido || resultado || "
                                    "clima || dia || comentario_personal, ' ') FROM "
                                    "(SELECT * FROM partido ORDER BY fecha_hora)";
    for (size_t i = 0; i < sizeof(formatos) / sizeof(formatos[0]); i++)
    {
        TEST_ASSERT_TRUE(entorno_base_limpia());
        entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte')");
        entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
        entorno_sql("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                    "resultado, clima, dia, rendimiento_general, cansancio, estado_animo, "
                    "comentario_personal, atajaste_todo_el_partido) VALUES"
                    "(1, 1, '2025-03-04 20:00', 2, 1, 1, 1, 2, 6, 8, 5, 7, 'a', 0),"
                    "(2, 1, '2025-03-05 20:00', 2, 1, 1, 2, 1, 1, 8, 5, 7, 'b', 1),"
                    "(3, 1, '2025-03-06 20:00', 2, 1, 1, 3, 3, 2, 8, 5, 7, 'c', 2)");
        formatos[i].exportar();
        reimportar(formatos[i].archivo, "DELETE FROM partido", formatos[i].importar);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("0126a 1211b 2332c", entorno_texto(todo),
                                         formatos[i].archivo);
    }
}

static void test_camisetas_y_lesiones_de_ida_y_vuelta(void)
{
    static const struct
    {
        const char *camisetas;
        const char *lesiones;
        void (*importar_camisetas)(void);
        void (*importar_lesiones)(void);
    } FORMATOS[] = {
        {"camisetas.html", "lesiones.html", importar_camisetas_html, importar_lesiones_html},
        {"camisetas.csv", "lesiones.csv", importar_camisetas_csv, importar_lesiones_csv},
        {"camisetas.json", "lesiones.json", importar_camisetas_json, importar_lesiones_json}
    };
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja & \"blanca\"'), (2, 'Azul')");
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte')");
    entorno_sql("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "resultado) VALUES(1, 1, '2025-03-04 20:00', 7, 5, 1, 1)");
    entorno_sql("INSERT INTO lesion(id, jugador, tipo, descripcion, fecha, camiseta_id) "
                "VALUES(3, 'Ana <10>', 'Desgarro', 'dolor & reposo', '2025-03-05', 1)");
    exportar_camisetas_all();
    exportar_lesiones_all();
    for (int i = 0; i < 3; i++)
    {
        reimportar(FORMATOS[i].camisetas, "DELETE FROM camiseta", FORMATOS[i].importar_camisetas);
        reimportar(FORMATOS[i].lesiones, "DELETE FROM lesion", FORMATOS[i].importar_lesiones);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("1:Roja & \"blanca\"|2:Azul", entorno_texto(
            "SELECT group_concat(id || ':' || nombre, '|') FROM "
            "(SELECT * FROM camiseta ORDER BY id)"), FORMATOS[i].camisetas);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("3|Ana <10>|Desgarro|dolor & reposo", entorno_texto(
            "SELECT group_concat(id || '|' || jugador || '|' || tipo || '|' || descripcion) "
            "FROM lesion"), FORMATOS[i].lesiones);
    }
}

static void test_resumen_mensual_ingresos_gastos_y_equipos(void)
{
    entorno_sql("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin) "
                "VALUES(1, 'T', 2024, '2024-01-01', '2024-12-31')");
    entorno_sql("INSERT INTO torneo(id, nombre, tiene_equipo_fijo, cantidad_equipos, tipo_torneo, "
                "formato_torneo) VALUES(1, 'Copa', 0, 3, 0, 0)");
    entorno_sql("INSERT INTO torneo_temporada(torneo_id, temporada_id) VALUES(1, 1)");
    entorno_sql("INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) VALUES"
                "(1, 'Ausente', 0, 1, 5), (2, 'Verde', 0, 1, 5), (3, 'Azul', 0, 1, 5)");
    entorno_sql("INSERT INTO equipo_torneo(torneo_id, equipo_id) VALUES(1, 1), (1, 2), (1, 3)");
    entorno_sql("INSERT INTO partido_torneo(torneo_id, equipo1_id, equipo2_id, fecha, "
                "goles_equipo1, goles_equipo2, estado) VALUES(1, 2, 3, '2024-05-15', 1, 1, 'Jugado'), "
                "(1, 1, 2, '2024-05-20', 0, 0, NULL)");
    entorno_sql("INSERT INTO financiamiento(fecha, tipo, categoria, descripcion, monto) VALUES"
                "('2024-05-02', 0, 2, 'Cuota', 5000), ('2024-05-03', 1, 0, 'Viaje', 1200)");
    generar_resumen_mensual(1, "2024-05");
    TEST_ASSERT_EQUAL_INT(5000, entorno_entero("SELECT total_ingresos FROM mensual_resumen"));
    TEST_ASSERT_EQUAL_INT(1200, entorno_entero("SELECT total_gastos FROM mensual_resumen"));
    /* El partido pendiente no cuenta, y el empate suma solo a los dos que jugaron. */
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT total_partidos FROM mensual_resumen"));
    TEST_ASSERT_TRUE(entorno_entero("SELECT mejor_equipo_mes FROM mensual_resumen") != 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT peor_equipo_mes FROM mensual_resumen") != 1);
    generar_resumen_temporada(1);
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT total_partidos FROM temporada_resumen"));
}

static void test_comparar_temporadas_con_un_campeon_de_nombre_largo(void)
{
    entorno_sql("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin) "
                "VALUES(1, 'Uno', 2023, '2023-01-01', '2023-12-31'), "
                "(2, 'Dos', 2024, '2024-01-01', '2024-12-31')");
    entorno_sql("INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) VALUES"
                "(1, 'Club Social y Deportivo Defensores Unidos de la Cuadra del Sur', 0, 1, 5)");
    entorno_sql("INSERT INTO temporada_resumen(temporada_id, total_partidos, total_goles, "
                "equipo_campeon_id, fecha_generacion) VALUES(1, 4, 9, 1, '2024-01-01'), "
                "(2, 6, 7, 1, '2024-01-01')");
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(seleccionar_comparar_temporadas, "\n1\n2\n\n"));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(mono_salida(), "Partidos jugados: 4 vs 6 (+2)"), mono_salida());
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Goles totales: 9 vs 7 (-2)"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Cuadra del Sur vs Club Social"));
}

static void test_importar_nombres_largos_los_recorta(void)
{
    char html[900];
    char muchas[301];
    memset(muchas, 'L', 300);
    muchas[300] = '\0';
    snprintf(html, sizeof(html), "<table><tr><td>1</td><td>%s</td></tr></table>", muchas);
    escribir(get_import_dir(), "camisetas.html", html);
    importar_camisetas_html();
    TEST_ASSERT_EQUAL_INT(255, entorno_entero("SELECT length(nombre) FROM camiseta"));
    /* Logros reserva menos lugar para el nombre: escribia fuera de el. */
    mono_guion(mostrar_todos_logros, "\n1\n\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "LLLLL"));
}

static int numero_leido;

static void pedir_monto(void)
{
    numero_leido = input_centavos("Precio: ");
}

static void pedir_indice(void)
{
    numero_leido = input_indice(">");
}

static void test_numeros_extremos_no_desbordan(void)
{
    /* 2147483647 pesos no entran en un int de centavos: se vuelve a preguntar. */
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(pedir_monto, "2147483647\n-3\n21474836\n"));
    muestra("demasiado grande");
    muestra("no puede ser negativo");
    TEST_ASSERT_EQUAL_INT(2147483600, numero_leido);
    /* Con UBSan, restar 1 al entero minimo detiene la prueba. */
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(pedir_indice, "-2147483648\n"));
    TEST_ASSERT_EQUAL_INT(-1, numero_leido);
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(pedir_indice, "3\n"));
    TEST_ASSERT_EQUAL_INT(2, numero_leido);
}

/* Sin coma se piden por separado: "-34.7252" perdia el signo y el punto. */
static void test_coordenadas_por_separado_conservan_el_signo(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte')");
    mono_guion(modificar_cancha, "1\n23\nno\n-34.7252\n-58,3941\n\n0\n");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("-34.7252|-58.3941", entorno_texto(
        "SELECT latitud || '|' || longitud FROM cancha"), mono_salida());
}

static void crear_fases(void)
{
    crear_fases_temporada_defecto(1);
}

/* Con la base ocupada, COMMIT falla y la transaccion seguia abierta: lo que se
 * guardaba despues se perdia al salir. Ademas decia que habia salido bien. */
static void test_si_no_se_puede_confirmar_se_deshace_y_avisa(void)
{
    entorno_sql("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin, estado) "
                "VALUES(1, 'T', 2025, '2025-01-01', '2025-12-31', 'Activa')");
    mock_base_fallar_sql("COMMIT");
    mono_guion(crear_fases, "");
    muestra("No se guardaron los cambios");
    no_muestra("creadas automaticamente");
    TEST_ASSERT_TRUE(sqlite3_get_autocommit(db));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM temporada_fase"));

    escribir(get_import_dir(), "camisetas.csv", "ID,Nombre\n1,Roja\n");
    mono_guion(importar_camisetas_csv, "\n");
    muestra("No se guardaron los cambios");
    muestra("0 camisetas importadas");
    TEST_ASSERT_TRUE(sqlite3_get_autocommit(db));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM camiseta"));

    /* Sin transaccion cada fila se guardaba por separado: ahora no se empieza. */
    mock_base_fallar_sql("BEGIN");
    mono_guion(importar_camisetas_csv, "\n");
    muestra("No se pudo empezar a guardar");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM camiseta"));

    mock_base_fallar_sql(NULL);
    mono_guion(crear_fases, "");
    TEST_ASSERT_EQUAL_STRING("2025-01-01|2025-02-28,2025-03-01|2025-11-30,2025-12-01|2025-12-31",
                             entorno_texto("SELECT group_concat(fecha_inicio || '|' || fecha_fin) "
                                     "FROM (SELECT * FROM temporada_fase ORDER BY tipo_fase)"));
}

/* La fecha se leia despues de liberar la consulta: no se hacia nunca. */
static void test_backup_programado_se_hace_cuando_toca(void)
{
    entorno_sql("INSERT OR REPLACE INTO backup_config(id, activo, intervalo_horas, proximo_backup) "
                "VALUES(1, 0, 24, '2020-01-01 10:00:00')");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, verificar_backup_programado(), "esta desactivado");
    entorno_sql("UPDATE backup_config SET activo = 1");
    TEST_ASSERT_EQUAL_INT(1, verificar_backup_programado());
    /* El siguiente queda a 24 horas, asi que no se repite. */
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT proximo_backup > datetime('now', 'localtime', '+23 hours') "
                                            "AND proximo_backup < datetime('now', 'localtime', '+25 hours') "
                                            "FROM backup_config"));
    TEST_ASSERT_EQUAL_INT(0, verificar_backup_programado());
}

/* Los campos de rutas y direcciones rechazaban ':', '/' y la barra invertida. */
static void test_importar_una_base_desde_su_ruta_completa(void)
{
    char ruta[1200];
    char guion[1300];
    app_build_path(ruta, sizeof(ruta), mock_sandbox(), "de otro equipo.db");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(2, 'Del telefono')");
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(ruta));
    entorno_sql("DELETE FROM camiseta WHERE id = 2");
    snprintf(guion, sizeof(guion), "6\n%s\ns\n\n0\n", ruta);
    mono_guion(menu_backup_restore, guion);
    remove(ruta);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "importada correctamente"));
    TEST_ASSERT_TRUE(entorno_reabrir());
    TEST_ASSERT_EQUAL_STRING("Del telefono", entorno_texto("SELECT nombre FROM camiseta WHERE id = 2"));
}

static void test_importar_partidos_desde_una_ruta_completa(void)
{
    static const char json[] = "[{\"cancha\":\"R1\",\"fecha\":\"2024-06-01\",\"goles\":3,\"asistencias\":2,"
                               "\"camiseta\":\"Azul\",\"resultado\":1}]";
    char ruta[1200];
    char guion[1300];
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Azul')");
    app_build_path(ruta, sizeof(ruta), mock_sandbox(), "partidos.json");
    entorno_escribir(ruta, json, sizeof(json) - 1);
    snprintf(guion, sizeof(guion), "8\n2\n%s\n\n0\n0\n", ruta);
    mono_guion(menu_importar, guion);
    remove(ruta);
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM partido"));
}

static void test_direccion_de_un_video(void)
{
    mono_guion(media_crear, "1\nGol\nhttps://youtu.be/a?t=1&b=2\nNota\n\n");
    TEST_ASSERT_EQUAL_STRING("https://youtu.be/a?t=1&b=2", entorno_texto("SELECT url FROM media"));
    mono_guion(media_editar, "\n1\n\n1\n\n\n0\n\n");
    TEST_ASSERT_EQUAL_STRING("https://youtu.be/a?t=1&b=2", entorno_texto("SELECT url FROM media"));
    mono_guion(media_editar, "\n1\n\n1\nhttps://drive.test/x\n\n0\n\n");
    TEST_ASSERT_EQUAL_STRING("https://drive.test/x", entorno_texto("SELECT url FROM media"));
}

/* El usuario activo ya no esta en el registro: otra ventana borro la cuenta. */
static void test_contrasena_de_una_cuenta_borrada_no_dice_que_se_guardo(void)
{
    mono_guion(menu_usuario, "4\nClave1234\nClave1234\n\n0\n");
    no_muestra("actualizada correctamente");
    muestra("No se pudo actualizar la contrasena");
    mono_guion(menu_usuario, "5\n\n0\n");
    no_muestra("eliminada correctamente");
    muestra("No se pudo eliminar la contrasena");
}

int main(void)
{
    if (!entorno_abrir("regresiones"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_trim_con_espacios_a_ambos_lados);
    RUN_TEST(test_sqrt_disponible_en_sql);
    RUN_TEST(test_grafico_de_un_caracter_de_ancho);
    RUN_TEST(test_filtro_hasta_incluye_el_ultimo_dia);
    RUN_TEST(test_meses_de_partidos_con_fecha_vieja);
    RUN_TEST(test_progreso_total_sin_partidos_avisa);
    RUN_TEST(test_equipo_con_mas_de_once_jugadores);
    RUN_TEST(test_jugador_conserva_su_propio_numero);
    RUN_TEST(test_backup_programado_se_hace_cuando_toca);
    RUN_TEST(test_importar_una_base_desde_su_ruta_completa);
    RUN_TEST(test_importar_partidos_desde_una_ruta_completa);
    RUN_TEST(test_direccion_de_un_video);
    RUN_TEST(test_un_solo_capitan_por_equipo);
    RUN_TEST(test_cumpleanos_de_un_jugador);
    RUN_TEST(test_jugador_sin_nombre_se_rechaza);
    RUN_TEST(test_nombres_de_los_dos_equipos);
    RUN_TEST(test_resultado_de_torneo_se_carga_una_vez);
    RUN_TEST(test_torneo_sin_nombre_se_rechaza);
    RUN_TEST(test_resumen_de_temporada_no_multiplica_goles);
    RUN_TEST(test_importar_lesiones);
    RUN_TEST(test_ranking_de_canchas_no_repite_partidos);
    RUN_TEST(test_exportar_promedios_con_decimales);
    RUN_TEST(test_exportar_temporadas_con_sus_datos);
    RUN_TEST(test_exportar_recordatorio_con_nota);
    RUN_TEST(test_recurrente_diario_llega_a_hoy_una_vez);
    RUN_TEST(test_undo_no_ejecuta_sql_del_archivo);
    RUN_TEST(test_restablecer_ajustes_vuelve_al_espanol);
    RUN_TEST(test_csv_de_partidos_de_ida_y_vuelta);
    RUN_TEST(test_importar_camisetas_con_espacios_en_el_nombre);
    RUN_TEST(test_eliminar_temporada_avisa_si_no_pudo);
    RUN_TEST(test_planillas_con_todas_sus_partes);
    RUN_TEST(test_informe_con_la_fecha_de_hoy);
    RUN_TEST(test_cerrar_con_una_consulta_abierta);
    RUN_TEST(test_muchos_recordatorios_que_se_repiten);
    RUN_TEST(test_equipo_nuevo_desde_un_torneo);
    RUN_TEST(test_html_de_partidos_de_ida_y_vuelta);
    RUN_TEST(test_atajaste_y_resultado_de_ida_y_vuelta);
    RUN_TEST(test_camisetas_y_lesiones_de_ida_y_vuelta);
    RUN_TEST(test_resumen_mensual_ingresos_gastos_y_equipos);
    RUN_TEST(test_comparar_temporadas_con_un_campeon_de_nombre_largo);
    RUN_TEST(test_importar_nombres_largos_los_recorta);
    RUN_TEST(test_numeros_extremos_no_desbordan);
    RUN_TEST(test_coordenadas_por_separado_conservan_el_signo);
    RUN_TEST(test_si_no_se_puede_confirmar_se_deshace_y_avisa);
    RUN_TEST(test_contrasena_de_una_cuenta_borrada_no_dice_que_se_guardo);
    RUN_TEST(test_si_falla_un_paso_del_torneo_no_queda_nada_a_medias);
    RUN_TEST(test_el_resumen_mensual_cuenta_los_partidos_de_torneo);
    RUN_TEST(test_borrar_una_camiseta_con_estadisticas_importadas);
    RUN_TEST(test_borrar_un_jugador_o_equipo_con_historia);
    RUN_TEST(test_no_se_borra_un_equipo_que_juega_un_torneo);
    RUN_TEST(test_borrar_un_plan_conserva_la_progresion);
    RUN_TEST(test_borrar_un_control_medico_con_estudios);
    entorno_cerrar();
    return UNITY_END();
}
