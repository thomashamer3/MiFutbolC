/*
 * tests/test_analisis_evolucion.c
 *
 * Cubre el modulo analisis.c en su parte de evolucion temporal:
 *   - evolucion_mensual_goles / asistencias / rendimiento (agrupado por mes-ano,
 *     orden descendente y camino vacio).
 *   - mejor_mes_historico / peor_mes_historico con datos y sin datos.
 *   - inicio_vs_fin_anio (agrupacion semestral + vacio).
 *   - meses_frios_vs_calidos (Frios / Calidos / Otros + vacio).
 *   - progreso_total_jugador (pocos partidos sin tendencia, tendencia ASCENDENTE
 *     y DESCENDENTE con >=10 partidos).
 *   - mostrar_evolucion_temporal (menu: salir con 0 y opcion 1).
 *   - mostrar_analisis (menu camino "Analisis Basico" con base vacia).
 *
 * SOSPECHA: comparar_inicio_fin_anio: imprime "(Ene-Jun)" tambien para el periodo
 *           "Fin" (Jul-Dic); la etiqueta es enganosa. No se valida esa parte.
 * SOSPECHA: calcular_progreso_total: el SELECT con COUNT/AVG/MIN/MAX siempre
 *           devuelve 1 fila, por lo que la rama "No hay datos suficientes"
 *           (sqlite3_step != SQLITE_ROW) es inalcanzable y con base vacia se
 *           imprimen ceros y fechas "N/A" en vez del mensaje.
 */

#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "analisis.h"
#include <stdio.h>
#include <string.h>

static void insertar_partido_completo(int id, const char *fecha, int goles, int asist, int rend)
{
    char sql[512];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido "
             "(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, resultado, "
             " rendimiento_general) "
             "VALUES (%d, 1, '%s', %d, %d, 1, 1, %d)",
             id, fecha, goles, asist, rend);
    entorno_sql(sql);
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha Test')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Camiseta Test')");
}

void tearDown(void)
{
}

/* ---------- evolucion mensual ---------- */

static void test_evolucion_goles_vacio(void)
{
    mono_guion(evolucion_mensual_goles, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(),
                                "No hay suficientes datos para mostrar la evolucion mensual."));
}

static void test_evolucion_goles_agrupado(void)
{
    /* Enero: (2+4)/2 = 3.00 con 2 partidos. Marzo: 3.00 con 1 partido. */
    insertar_partido_completo(1, "2024-01-15 10:00", 2, 1, 6);
    insertar_partido_completo(2, "2024-01-20 10:00", 4, 3, 8);
    insertar_partido_completo(3, "2024-03-05 10:00", 3, 0, 5);

    mono_guion(evolucion_mensual_goles, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Marzo 2024: 3.00 (1 partidos)"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Enero 2024: 3.00 (2 partidos)"));

    /* Orden DESC: Marzo antes que Enero. */
    const char *marzo = strstr(out, "Marzo 2024");
    const char *enero = strstr(out, "Enero 2024");
    TEST_ASSERT_TRUE(marzo < enero);
}

static void test_evolucion_asistencias_agrupado(void)
{
    /* Febrero: (1+2)/2 = 1.50 con 2 partidos. Abril: 4.00 con 1 partido. */
    insertar_partido_completo(1, "2024-02-05 10:00", 0, 1, 5);
    insertar_partido_completo(2, "2024-02-15 10:00", 0, 2, 5);
    insertar_partido_completo(3, "2024-04-10 10:00", 0, 4, 5);

    mono_guion(evolucion_mensual_asistencias, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Abril 2024: 4.00 (1 partidos)"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Febrero 2024: 1.50 (2 partidos)"));
}

static void test_evolucion_rendimiento_agrupado(void)
{
    /* Mayo: (4+6)/2 = 5.00 con 2 partidos. Julio: 9.00 con 1 partido. */
    insertar_partido_completo(1, "2024-05-05 10:00", 0, 0, 4);
    insertar_partido_completo(2, "2024-05-20 10:00", 0, 0, 6);
    insertar_partido_completo(3, "2024-07-10 10:00", 0, 0, 9);

    mono_guion(evolucion_mensual_rendimiento, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Julio 2024: 9.00 (1 partidos)"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Mayo 2024: 5.00 (2 partidos)"));
}

/* ---------- meses historicos ---------- */

static void test_mejor_mes_con_datos(void)
{
    /* Enero avg rend = (6+8)/2 = 7.00 (2 partidos). Marzo avg rend = 5.00 (1). */
    insertar_partido_completo(1, "2024-01-15 10:00", 2, 1, 6);
    insertar_partido_completo(2, "2024-01-20 10:00", 4, 3, 8);
    insertar_partido_completo(3, "2024-03-05 10:00", 3, 0, 5);

    mono_guion(mejor_mes_historico, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "MEJOR MES HISTORICO:"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Mes: Enero 2024"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Rendimiento promedio: 7.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Partidos jugados: 2"));
}

static void test_peor_mes_con_datos(void)
{
    insertar_partido_completo(1, "2024-01-15 10:00", 2, 1, 6);
    insertar_partido_completo(2, "2024-01-20 10:00", 4, 3, 8);
    insertar_partido_completo(3, "2024-03-05 10:00", 3, 0, 5);

    mono_guion(peor_mes_historico, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "PEOR MES HISTORICO:"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Mes: Marzo 2024"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Rendimiento promedio: 5.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Partidos jugados: 1"));
}

static void test_mejor_mes_vacio(void)
{
    mono_guion(mejor_mes_historico, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(),
                                "No hay suficientes datos para determinar el mejor mes historico."));
}

/* ---------- inicio vs fin de anio ---------- */

static void test_inicio_fin_con_datos(void)
{
    /* Inicio (Marzo): 1 partido, goles 2, asist 4, rend 6.
     * Fin    (Sept) : 1 partido, goles 1, asist 1, rend 7. */
    insertar_partido_completo(1, "2024-03-10 10:00", 2, 4, 6);
    insertar_partido_completo(2, "2024-09-10 10:00", 1, 1, 7);

    mono_guion(inicio_vs_fin_anio, "\n");
    const char *out = mono_salida();

    /* Se evita validar la etiqueta "(Ene-Jun)" del bloque "Fin" (ver SOSPECHA). */
    TEST_ASSERT_NOT_NULL(strstr(out, "Inicio de ano"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Fin de ano"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Goles: 2.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Asistencias: 4.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Rendimiento: 6.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Goles: 1.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Rendimiento: 7.00"));
}

static void test_inicio_fin_vacio(void)
{
    mono_guion(inicio_vs_fin_anio, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(),
                                "No hay suficientes datos para comparar inicio vs fin de ano."));
}

/* ---------- frios vs calidos ---------- */

static void test_frios_calidos_con_datos(void)
{
    /* Frios (Jun, Jul): 2 partidos -> goles (2+4)/2=3.00, asist (1+3)/2=2.00,
     *                    rend (5+7)/2=6.00.
     * Calidos (Ene)   : 1 partido  -> goles 1.00, asist 0.00, rend 8.00. */
    insertar_partido_completo(1, "2024-06-10 10:00", 2, 1, 5);
    insertar_partido_completo(2, "2024-07-10 10:00", 4, 3, 7);
    insertar_partido_completo(3, "2024-01-10 10:00", 1, 0, 8);

    mono_guion(meses_frios_vs_calidos, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Meses Frios:"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Meses Calidos:"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Goles: 3.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Asistencias: 2.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Rendimiento: 6.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Partidos: 2"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Goles: 1.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Rendimiento: 8.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Partidos: 1"));
}

static void test_frios_calidos_vacio(void)
{
    mono_guion(meses_frios_vs_calidos, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(),
                                "No hay suficientes datos en meses frios o calidos para comparar."));
}

/* ---------- progreso total ---------- */

static void test_progreso_pocos_partidos(void)
{
    /* 2 partidos: goles (2+4)/2=3.00, asist (1+3)/2=2.00, rend (4+8)/2=6.00.
     * Con < 10 partidos no se imprime TENDENCIA. */
    insertar_partido_completo(1, "2024-01-05 10:00", 2, 1, 4);
    insertar_partido_completo(2, "2024-03-15 10:00", 4, 3, 8);

    mono_guion(progreso_total_jugador, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "PROGRESO TOTAL DEL JUGADOR:"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Periodo: 2024-01-05 10:00 - 2024-03-15 10:00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Total de partidos: 2"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Promedio de goles: 3.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Promedio de asistencias: 2.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Promedio de rendimiento: 6.00"));
    TEST_ASSERT_NULL(strstr(out, "TENDENCIA:"));
}

static void test_progreso_tendencia_ascendente(void)
{
    /* 10 partidos: 1..5 con rend=1 (avg 1.00), 6..10 con rend=9 (avg 9.00). */
    char fecha[32];
    for (int i = 1; i <= 10; i++)
    {
        snprintf(fecha, sizeof(fecha), "2024-01-%02d 10:00", i);
        int rend = (i <= 5) ? 1 : 9;
        insertar_partido_completo(i, fecha, 0, 0, rend);
    }

    mono_guion(progreso_total_jugador, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Total de partidos: 10"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Primeros 5 partidos: 1.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "ultimos 5 partidos: 9.00"));
    /* 9.00 - 1.00 = 8.00 -> ASCENDENTE */
    TEST_ASSERT_NOT_NULL(strstr(out, "Tendencia: ASCENDENTE (8.00)"));
}

static void test_progreso_tendencia_descendente(void)
{
    /* 10 partidos: 1..5 con rend=9, 6..10 con rend=1. */
    char fecha[32];
    for (int i = 1; i <= 10; i++)
    {
        snprintf(fecha, sizeof(fecha), "2024-01-%02d 10:00", i);
        int rend = (i <= 5) ? 9 : 1;
        insertar_partido_completo(i, fecha, 0, 0, rend);
    }

    mono_guion(progreso_total_jugador, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Primeros 5 partidos: 9.00"));
    TEST_ASSERT_NOT_NULL(strstr(out, "ultimos 5 partidos: 1.00"));
    /* 1.00 - 9.00 = -8.00 -> DESCENDENTE */
    TEST_ASSERT_NOT_NULL(strstr(out, "Tendencia: DESCENDENTE (-8.00)"));
}

/* ---------- menus ---------- */

static void test_evolucion_temporal_menu_sale(void)
{
    mono_guion(mostrar_evolucion_temporal, "0\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "EVOLUCION TEMPORAL"));
}

static void test_evolucion_temporal_menu_goles(void)
{
    insertar_partido_completo(1, "2024-01-15 10:00", 2, 1, 6);
    insertar_partido_completo(2, "2024-01-20 10:00", 4, 3, 8);
    insertar_partido_completo(3, "2024-03-05 10:00", 3, 0, 5);

    /* 1 -> Evolucion Mensual de Goles (con su pause_console), 0 -> salir. */
    mono_guion(mostrar_evolucion_temporal, "1\n\n0\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "EVOLUCION MENSUAL DE GOLES"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Marzo 2024: 3.00 (1 partidos)"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Enero 2024: 3.00 (2 partidos)"));
}

static void test_mostrar_analisis_basico_vacio(void)
{
    /* Opcion 1 (Analisis Basico) con base sin partidos: mensaje + pause, luego salir. */
    mono_guion(mostrar_analisis, "1\n\n0\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(),
                                "No hay suficientes datos para realizar el analisis."));
}

int main(void)
{
    if (!entorno_abrir("analisis_evolucion"))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_evolucion_goles_vacio);
    RUN_TEST(test_evolucion_goles_agrupado);
    RUN_TEST(test_evolucion_asistencias_agrupado);
    RUN_TEST(test_evolucion_rendimiento_agrupado);
    RUN_TEST(test_mejor_mes_con_datos);
    RUN_TEST(test_peor_mes_con_datos);
    RUN_TEST(test_mejor_mes_vacio);
    RUN_TEST(test_inicio_fin_con_datos);
    RUN_TEST(test_inicio_fin_vacio);
    RUN_TEST(test_frios_calidos_con_datos);
    RUN_TEST(test_frios_calidos_vacio);
    RUN_TEST(test_progreso_pocos_partidos);
    RUN_TEST(test_progreso_tendencia_ascendente);
    RUN_TEST(test_progreso_tendencia_descendente);
    RUN_TEST(test_evolucion_temporal_menu_sale);
    RUN_TEST(test_evolucion_temporal_menu_goles);
    RUN_TEST(test_mostrar_analisis_basico_vacio);
    int fallos = UNITY_END();

    entorno_cerrar();
    return fallos;
}
