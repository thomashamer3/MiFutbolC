#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

/*
 * Estadisticas > Generales > Por Anio: tabla de años con fechas "dd/mm/aaaa" y
 * "aaaa-mm-dd" mezcladas, un año por camiseta y la comparacion de dos años.
 * Tambien que Resumen de Carrera ya no repita la tabla. Usa un perfil propio
 * (mifutbol_test_estadisticas_anio.db) y lo borra al terminar.
 */

#include "test_db_fixture.h"
#include "test_guion.h"
#include "carrera.h"
#include "estadisticas_anio.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

#define PERFIL_TEST "test_estadisticas_anio"

#define ASSERT_CONTIENE(salida, texto) TEST_ASSERT_NOT_NULL_MESSAGE(strstr((salida), (texto)), (texto))
#define ASSERT_NO_CONTIENE(salida, texto) TEST_ASSERT_NULL_MESSAGE(strstr((salida), (texto)), (texto))

static int g_actual;

static void partido(const char *fecha, int camiseta, int goles, int asistencias, int resultado,
                    int rendimiento)
{
    char sql[320];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(cancha_id, fecha_hora, goles, asistencias, camiseta_id, mes_anio, "
             "resultado, rendimiento_general) VALUES(1, '%s', %d, %d, %d, '', %d, %d);",
             fecha, goles, asistencias, camiseta, resultado, rendimiento);
    exec_ok(sql);
}

/* 2019: 3 partidos (uno sin rendimiento). 2020: 1. Año pasado: 1. Año en curso: 2. */
static void cargar_partidos(void)
{
    char fecha[32];
    partido("2019-03-10 20:00", 1, 2, 0, 1, 8);
    partido("15/05/2019 20:00", 1, 0, 1, 3, 6);
    partido("2019-12-31 23:30", 2, 1, 0, 2, 0);
    partido("2020-01-01 00:10", 2, 4, 2, 1, 10);
    snprintf(fecha, sizeof(fecha), "%d-07-01 20:00", g_actual - 1);
    partido(fecha, 1, 1, 0, 1, 7);
    snprintf(fecha, sizeof(fecha), "%d-01-01 10:00", g_actual);
    partido(fecha, 1, 0, 0, 3, 5);
    partido(fecha, 2, 3, 0, 1, 9);
}

void setUp(void)
{
    abrir_base_limpia();
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');");
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(2, 'Azul');");
    exec_ok("INSERT INTO cancha(id, nombre) VALUES(1, 'Cancha A');");
}

void tearDown(void)
{
    cerrar_y_borrar_base();
}

/* Salida con los espacios seguidos reducidos a uno: no depende del ancho de las columnas. */
static char *correr(void (*accion)(void), const char *guion)
{
    char *salida = correr_con_guion(accion, guion);
    char *destino = salida;
    for (const char *c = salida; *c; c++)
    {
        if (*c != ' ' || destino == salida || destino[-1] != ' ')
        {
            *destino++ = *c;
        }
    }
    *destino = '\0';
    return salida;
}

static void test_tabla_de_anios(void)
{
    char linea[64];
    cargar_partidos();
    char *salida = correr(mostrar_estadisticas_por_anio, "0\n");

    ASSERT_CONTIENE(salida, "Total: 7 partidos");
    ASSERT_CONTIENE(salida, " 2019 3 3 1 1.00 44.4% 7.0");
    ASSERT_CONTIENE(salida, " 2020 1 4 2 4.00 100.0% 10.0");
    snprintf(linea, sizeof(linea), " %d * 2 3 0 1.50 50.0%% 7.0", g_actual);
    ASSERT_CONTIENE(salida, linea);
    ASSERT_CONTIENE(salida, "* año en curso");
    free(salida);
}

static void test_tabla_sin_partidos(void)
{
    char *salida = correr(mostrar_estadisticas_por_anio, "\n");
    ASSERT_CONTIENE(salida, "No hay estadisticas registradas");
    ASSERT_NO_CONTIENE(salida, "Comparar dos");
    free(salida);
}

static void test_ver_un_anio_por_camiseta(void)
{
    cargar_partidos();
    char *salida = correr(mostrar_estadisticas_por_anio, "1\n2019\n\n0\n");
    ASSERT_CONTIENE(salida, "Roja | PJ: 2 | G: 2 | A: 1 | G/P: 1.00 | A/P: 0.50");
    ASSERT_CONTIENE(salida, "Azul | PJ: 1 | G: 1 | A: 0 |");
    ASSERT_CONTIENE(salida, "2019: 3 de 7 partidos (42.9%)");
    free(salida);

    salida = correr(mostrar_estadisticas_por_anio, "1\n2015\n\n0\n");
    ASSERT_CONTIENE(salida, "No hay partidos en 2015");
    free(salida);
}

/* El año mas viejo va a la izquierda aunque se elija segundo. */
static void test_comparar_dos_anios(void)
{
    cargar_partidos();
    char *salida = correr(mostrar_estadisticas_por_anio, "2\n2020\n2019\n\n0\n");
    ASSERT_CONTIENE(salida, " 2019 2020 Diferencia");
    ASSERT_CONTIENE(salida, "Partidos 3 1 -2");
    ASSERT_CONTIENE(salida, "Goles 3 4 +1");
    ASSERT_CONTIENE(salida, "Goles por partido 1.00 4.00 +3.00");
    ASSERT_CONTIENE(salida, "Asistencias 1 2 +1");
    ASSERT_CONTIENE(salida, "Victorias 1 1 +0");
    ASSERT_CONTIENE(salida, "Empates 1 0 -1");
    ASSERT_CONTIENE(salida, "Derrotas 1 0 -1");
    ASSERT_CONTIENE(salida, "Efectividad 44.4% 100.0% +55.6");
    ASSERT_CONTIENE(salida, "Rendimiento 7.0 10.0 +3.0");
    ASSERT_CONTIENE(salida, "Roja 2 0 -2");
    ASSERT_CONTIENE(salida, "Azul 1 1 +0");
    ASSERT_NO_CONTIENE(salida, "todavia esta en curso");
    free(salida);
}

static void test_comparar_con_enter_usa_actual_y_anterior(void)
{
    char linea[64];
    cargar_partidos();
    char *salida = correr(mostrar_estadisticas_por_anio, "2\n\n\n\n0\n");
    snprintf(linea, sizeof(linea), " %d %d Diferencia", g_actual - 1, g_actual);
    ASSERT_CONTIENE(salida, linea);
    ASSERT_CONTIENE(salida, "Partidos 1 2 +1");
    snprintf(linea, sizeof(linea), "%d todavia esta en curso", g_actual);
    ASSERT_CONTIENE(salida, linea);
    free(salida);
}

static void test_comparar_rechaza_anios_no_comparables(void)
{
    cargar_partidos();
    char *salida = correr(mostrar_estadisticas_por_anio, "2\n2019\n2019\n\n2\n2019\n2015\n\n0\n");
    ASSERT_CONTIENE(salida, "dos años distintos");
    ASSERT_CONTIENE(salida, "No hay partidos en 2015");
    ASSERT_NO_CONTIENE(salida, "Diferencia");
    free(salida);
}

/* Un dato sin cargar no se compara como si fuera 0. */
static void test_comparar_sin_rendimiento(void)
{
    partido("2019-03-10 20:00", 1, 2, 0, 1, 0);
    partido("2020-03-10 20:00", 1, 2, 0, 1, 8);
    char *salida = correr(mostrar_estadisticas_por_anio, "2\n2019\n2020\n\n0\n");
    ASSERT_CONTIENE(salida, "Rendimiento - 8.0 -");
    free(salida);
}

/* Con la entrada cerrada en cualquier pantalla, termina. */
static void test_eof_no_repite_para_siempre(void)
{
    cargar_partidos();
    free(correr(mostrar_estadisticas_por_anio, ""));
    free(correr(mostrar_estadisticas_por_anio, "1\n"));
    free(correr(mostrar_estadisticas_por_anio, "2\n"));
}

static void test_resumen_de_carrera_no_repite_la_tabla(void)
{
    cargar_partidos();
    char *salida = correr(menu_carrera_futbolistica, "1\n\n0\n");
    ASSERT_CONTIENE(salida, "Partidos jugados : 7");
    ASSERT_CONTIENE(salida, "Tu mejor anio : 2020 | Goles: 4");
    ASSERT_CONTIENE(salida, "Estadisticas > Generales > Por Anio");
    ASSERT_NO_CONTIENE(salida, "Desglose por anio");
    free(salida);
}

int main(void)
{
    time_t ahora = time(NULL);
    struct tm fecha = {0};
#ifdef _WIN32
    localtime_s(&fecha, &ahora);
#else
    localtime_r(&ahora, &fecha);
#endif
    g_actual = fecha.tm_year + 1900;

    if (!guion_iniciar(PERFIL_TEST))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_tabla_de_anios);
    RUN_TEST(test_tabla_sin_partidos);
    RUN_TEST(test_ver_un_anio_por_camiseta);
    RUN_TEST(test_comparar_dos_anios);
    RUN_TEST(test_comparar_con_enter_usa_actual_y_anterior);
    RUN_TEST(test_comparar_rechaza_anios_no_comparables);
    RUN_TEST(test_comparar_sin_rendimiento);
    RUN_TEST(test_eof_no_repite_para_siempre);
    RUN_TEST(test_resumen_de_carrera_no_repite_la_tabla);
    return fixture_terminar();
}
