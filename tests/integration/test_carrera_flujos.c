/*
 * Tests de carrera.c enfocados en Modo Retro:
 *  - notificacion al inicio (con/sin recuerdos, aceptar/rechazar)
 *  - listado de recuerdos (partidos y hitos: primer partido, primer gol)
 *  - linea de resultado (con marcador, solo rival, sin rival)
 *  - detalle de partido y comparacion de dos partidos
 *  - recuerdos del mes y fechas en formato latam
 *  - opcion invalida dentro del menu retro
 *  - partidos de anio actual o de otro dia no aparecen como recuerdo
 *
 * Notas sobre el guion:
 *   - confirmar() acepta "s"/"S"; "1" NO confirma.
 *   - pause_console() consume una linea vacia ("\n").
 *   - el menu retro sale con "0".
 */

#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "carrera.h"
#include "db.h"
#include <stdio.h>
#include <string.h>

static int g_dia;
static int g_mes;
static int g_anio;

static void obtener_fecha_hoy(void)
{
    g_dia = (int)entorno_entero("SELECT CAST(strftime('%d','now','localtime') AS INTEGER)");
    g_mes = (int)entorno_entero("SELECT CAST(strftime('%m','now','localtime') AS INTEGER)");
    g_anio = (int)entorno_entero("SELECT CAST(strftime('%Y','now','localtime') AS INTEGER)");
}

typedef struct
{
    int id;
    int anio;
    int goles;
    int asist;
    int rend;
    int resultado;
    int goles_eq;
    int goles_riv;
    const char *rival;
} FilaPartido;

#define insertar_partido(...) insertar_fila(&(FilaPartido){__VA_ARGS__})

static void insertar_fila(const FilaPartido *p)
{
    char sql[640];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
             "camiseta_id, resultado, rendimiento_general, goles_equipo, goles_rival, "
             "rival_nombre) "
             "VALUES (%d, 1, '%04d-%02d-%02d 10:00', %d, %d, 1, %d, %d, %d, %d, '%s')",
             p->id, p->anio, g_mes, g_dia, p->goles, p->asist, p->resultado, p->rend, p->goles_eq,
             p->goles_riv, p->rival);
    entorno_sql(sql);
}

static int contiene(const char *texto)
{
    const char *out = mono_salida();
    if (!out)
    {
        return 0;
    }
    return strstr(out, texto) != NULL;
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

static void test_menu_carrera_abre_y_sale(void)
{
    mono_guion(menu_carrera_futbolistica, "0\n");
    TEST_ASSERT_TRUE(contiene("CARRERA FUTBOLISTICA"));
}

static void test_notificar_sin_recuerdos_no_muestra_aviso(void)
{
    mono_guion(carrera_notificar_modo_retro_inicio, "");
    TEST_ASSERT_FALSE(contiene("MODO RETRO"));
}

static void test_notificar_rechazado_no_abre_menu(void)
{
    obtener_fecha_hoy();
    insertar_partido(1, g_anio - 2, 0, 0, 5, 2, -1, -1, "");
    mono_guion(carrera_notificar_modo_retro_inicio, "n\n");
    TEST_ASSERT_TRUE(contiene("[MODO RETRO]"));
    TEST_ASSERT_FALSE(contiene("Que queres hacer"));
}

static void test_notificar_aceptado_muestra_lista(void)
{
    obtener_fecha_hoy();
    insertar_partido(1, g_anio - 2, 2, 1, 7, 1, 3, 1, "RivalX");
    mono_guion(carrera_notificar_modo_retro_inicio, "s\n0\n");
    TEST_ASSERT_TRUE(contiene("HACE 2 ANIOS"));
    TEST_ASSERT_TRUE(contiene("Tu equipo 3 - 1 RivalX"));
    TEST_ASSERT_TRUE(contiene("Cancha: N/A"));
}

static void test_retro_hito_primer_partido(void)
{
    obtener_fecha_hoy();
    insertar_partido(1, g_anio - 2, 0, 0, 5, 2, -1, -1, "");
    mono_guion(carrera_notificar_modo_retro_inicio, "s\n0\n");
    TEST_ASSERT_TRUE(contiene("HITO - Primer partido registrado"));
}

static void test_retro_hito_primer_gol(void)
{
    obtener_fecha_hoy();
    insertar_partido(1, g_anio - 2, 1, 0, 6, 1, 1, 0, "");
    mono_guion(carrera_notificar_modo_retro_inicio, "s\n0\n");
    TEST_ASSERT_TRUE(contiene("Aniversario de tu primer gol"));
}

static void test_retro_linea_resultado_sin_marcador_con_rival(void)
{
    obtener_fecha_hoy();
    insertar_partido(1, g_anio - 2, 0, 0, 5, 0, -1, -1, "RivalSinMarcador");
    mono_guion(carrera_notificar_modo_retro_inicio, "s\n0\n");
    TEST_ASSERT_TRUE(contiene("Vs RivalSinMarcador"));
}

static void test_retro_linea_resultado_sin_rival(void)
{
    obtener_fecha_hoy();
    insertar_partido(1, g_anio - 2, 0, 0, 5, 0, -1, -1, "");
    mono_guion(carrera_notificar_modo_retro_inicio, "s\n0\n");
    TEST_ASSERT_TRUE(contiene("Partido registrado en tu historial"));
}

static void test_retro_ver_detalle_partido(void)
{
    obtener_fecha_hoy();
    insertar_partido(1, g_anio - 2, 2, 1, 7, 1, 3, 1, "RivalDetalle");
    /* s -> confirmar; 1 -> detalle del unico partido; Enter -> pausa; 0 -> volver */
    mono_guion(carrera_notificar_modo_retro_inicio, "s\n1\n\n0\n");
    TEST_ASSERT_TRUE(contiene("DETALLE DEL PARTIDO"));
    TEST_ASSERT_TRUE(contiene("Partido #1"));
    TEST_ASSERT_TRUE(contiene("RivalDetalle"));
    TEST_ASSERT_TRUE(contiene("Actuacion: 2 goles | 1 asistencias"));
}

static void test_retro_comparar_dos_partidos(void)
{
    obtener_fecha_hoy();
    insertar_partido(1, g_anio - 2, 1, 2, 5, 1, 2, 1, "RivalA");
    insertar_partido(2, g_anio - 3, 3, 0, 8, 1, 4, 0, "RivalB");
    /* s -> confirmar; 3 -> comparar (opcion se habilita con >=2 partidos);
     * Enter -> pausa; 0 -> volver */
    mono_guion(carrera_notificar_modo_retro_inicio, "s\n3\n\n0\n");
    TEST_ASSERT_TRUE(contiene("COMPARACION DE PARTIDOS"));
    TEST_ASSERT_TRUE(contiene("Goles: 1 vs 3"));
    TEST_ASSERT_TRUE(contiene("Asistencias: 2 vs 0"));
    TEST_ASSERT_TRUE(contiene("Rendimiento: 5/10 vs 8/10"));
}

static void test_retro_ver_recuerdos_mes(void)
{
    obtener_fecha_hoy();
    insertar_partido(1, g_anio - 2, 2, 1, 7, 1, 3, 0, "RivalMes");
    /* s -> confirmar; 2 -> recuerdos del mes (con 1 solo partido, opciones:
     * [1] detalle, [2] recuerdos del mes); Enter -> pausa; 0 -> volver */
    mono_guion(carrera_notificar_modo_retro_inicio, "s\n2\n\n0\n");
    TEST_ASSERT_TRUE(contiene("RECUERDOS DEL MES"));
    TEST_ASSERT_TRUE(contiene("hace 2 anios"));
}

static void test_retro_fecha_latam(void)
{
    obtener_fecha_hoy();
    char sql[640];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
             "camiseta_id, resultado, rendimiento_general, goles_equipo, goles_rival, "
             "rival_nombre) "
             "VALUES (1, 1, '%02d/%02d/%04d 10:00', 1, 0, 1, 1, 6, 1, 0, 'RivalLatam')",
             g_dia, g_mes, g_anio - 2);
    entorno_sql(sql);
    mono_guion(carrera_notificar_modo_retro_inicio, "s\n0\n");
    TEST_ASSERT_TRUE(contiene("HACE 2 ANIOS"));
    TEST_ASSERT_TRUE(contiene("RivalLatam"));
}

static void test_retro_opcion_invalida(void)
{
    obtener_fecha_hoy();
    insertar_partido(1, g_anio - 2, 1, 0, 6, 1, 2, 1, "RivalX");
    /* s -> confirmar; 99 -> opcion invalida; Enter -> pausa; 0 -> volver */
    mono_guion(carrera_notificar_modo_retro_inicio, "s\n99\n\n0\n");
    TEST_ASSERT_TRUE(contiene("Opcion invalida"));
}

static void test_retro_partido_de_anio_actual_no_aparece(void)
{
    obtener_fecha_hoy();
    insertar_partido(1, g_anio, 1, 0, 6, 1, 2, 1, "RivalActual");
    mono_guion(carrera_notificar_modo_retro_inicio, "");
    TEST_ASSERT_FALSE(contiene("MODO RETRO"));
}

static void test_retro_partido_de_otro_dia_no_aparece(void)
{
    obtener_fecha_hoy();
    int otro_dia = (g_dia == 1) ? 2 : 1;
    char sql[640];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, "
             "camiseta_id, resultado, rendimiento_general) "
             "VALUES (1, 1, '%04d-%02d-%02d 10:00', 1, 0, 1, 1, 6)",
             g_anio - 2, g_mes, otro_dia);
    entorno_sql(sql);
    mono_guion(carrera_notificar_modo_retro_inicio, "");
    TEST_ASSERT_FALSE(contiene("MODO RETRO"));
}

int main(void)
{
    if (!entorno_abrir("carrera_flujos"))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_menu_carrera_abre_y_sale);
    RUN_TEST(test_notificar_sin_recuerdos_no_muestra_aviso);
    RUN_TEST(test_notificar_rechazado_no_abre_menu);
    RUN_TEST(test_notificar_aceptado_muestra_lista);
    RUN_TEST(test_retro_hito_primer_partido);
    RUN_TEST(test_retro_hito_primer_gol);
    RUN_TEST(test_retro_linea_resultado_sin_marcador_con_rival);
    RUN_TEST(test_retro_linea_resultado_sin_rival);
    RUN_TEST(test_retro_ver_detalle_partido);
    RUN_TEST(test_retro_comparar_dos_partidos);
    RUN_TEST(test_retro_ver_recuerdos_mes);
    RUN_TEST(test_retro_fecha_latam);
    RUN_TEST(test_retro_opcion_invalida);
    RUN_TEST(test_retro_partido_de_anio_actual_no_aparece);
    RUN_TEST(test_retro_partido_de_otro_dia_no_aparece);
    int fallos = UNITY_END();

    entorno_cerrar();
    return fallos;
}
