#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

/*
 * Pantallas y exportaciones que agrupan o filtran por fecha, con los dos
 * formatos mezclados: "aaaa-mm-dd" (como se guardan los partidos y las lesiones
 * modificadas) y "dd/mm/aaaa" (lesiones nuevas y datos viejos). Usa un perfil y
 * una carpeta de exportacion propios y los borra al terminar.
 */

#include "test_db_fixture.h"
#include "test_guion.h"
#include "entrenador_ia.h"
#include "estadisticas_generales.h"
#include "estadisticas_lesiones.h"
#include "estadisticas_meta.h"
#include "estadisticas_mes.h"
#include "export_estadisticas_generales.h"
#include "export_lesiones_mejorado.h"
#include "export_pdf.h"
#include "export_records_rankings.h"
#include "lesion.h"
#include "records_rankings.h"
#include "resumen_compartible.h"
#include "temporada.h"
#include <stdio.h>
#include <string.h>

#define PERFIL_TEST "test_fechas"

void init_ia_tables(void); /* sin declarar en entrenador_ia.h */

#define ASSERT_CONTIENE(texto, parte) TEST_ASSERT_NOT_NULL_MESSAGE(strstr((texto), (parte)), (parte))
#define ASSERT_NO_CONTIENE(texto, parte) TEST_ASSERT_NULL_MESSAGE(strstr((texto), (parte)), (parte))

static void partido(const char *fecha, int goles, int rendimiento)
{
    char sql[320];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(cancha_id, fecha_hora, goles, asistencias, camiseta_id, mes_anio, "
             "resultado, rendimiento_general) VALUES(1, '%s', %d, 0, 1, '', 1, %d);",
             fecha, goles, rendimiento);
    exec_ok(sql);
}

/* Domingo 10/03/2019, miercoles 15/05/2019 y lunes 06/01/2020. */
static void cargar_partidos(void)
{
    partido("2019-03-10 20:00", 2, 8);
    partido("15/05/2019 20:00", 1, 6);
    partido("2020-01-06 20:00", 4, 3);
}

/* Dos lesiones de abril de 2019, a 10 dias, una en cada formato. */
static void cargar_lesiones(void)
{
    exec_ok("INSERT INTO lesion(id, jugador, tipo, descripcion, fecha, camiseta_id) "
            "VALUES(1, 'Yo', 'Golpe', 'x', '20/04/2019 21:00', 1);");
    exec_ok("INSERT INTO lesion(id, jugador, tipo, descripcion, fecha, camiseta_id) "
            "VALUES(2, 'Yo', 'Esguince', 'x', '2019-04-10 21:00', 1);");
}

void setUp(void)
{
    abrir_base_limpia();
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');");
    exec_ok("INSERT INTO cancha(id, nombre) VALUES(1, 'Cancha A');");
}

void tearDown(void)
{
    cerrar_y_borrar_base();
}

/* En Windows la salida se guarda con CRLF: se comparan solo saltos \n. */
static char *correr(void (*accion)(void), const char *guion)
{
    char *salida = correr_con_guion(accion, guion);
    char *destino = salida;
    for (const char *c = salida; *c; c++)
    {
        if (*c != '\r')
        {
            *destino++ = *c;
        }
    }
    *destino = '\0';
    return salida;
}

static void comprobar(void (*accion)(void), const char *guion, const char *debe)
{
    char *salida = correr(accion, guion);
    ASSERT_CONTIENE(salida, debe);
    free(salida);
}

/* Exporta y devuelve el archivo (lo borra). */
static char *exportar(void (*accion)(void), const char *archivo)
{
    char ruta[1200];
    free(correr(accion, "\n"));
    snprintf(ruta, sizeof(ruta), "%s" TEST_SEP "%s", get_export_dir(), archivo);
    return leer_y_borrar(ruta, NULL);
}

static void test_por_mes(void)
{
    cargar_partidos();
    char *salida = correr(mostrar_estadisticas_por_mes, "\n");
    ASSERT_CONTIENE(salida, "Mes: 2019-03\n");
    ASSERT_CONTIENE(salida, "Mes: 2019-05\n");
    ASSERT_CONTIENE(salida, "Mes: 2020-01\n");
    free(salida);
}

static void test_mejor_y_peor_temporada(void)
{
    cargar_partidos();
    comprobar(mostrar_mejor_temporada, "\n",
              "Anio: 2019\nRendimiento Promedio: 7.00\nPartidos Jugados: 2");
    comprobar(mostrar_peor_temporada, "\n",
              "Anio: 2020\nRendimiento Promedio: 3.00\nPartidos Jugados: 1");
}

static void test_resumen_mejor_temporada(void)
{
    cargar_partidos();
    exec_ok("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin) "
            "VALUES(1, '2019', 2019, '2019-01-01', '2019-12-31');");
    char *salida = correr(generar_resumen_mejor_temporada, "\n");
    ASSERT_CONTIENE(salida, "Anio: 2019\n");
    ASSERT_CONTIENE(salida, "Victorias: 2 de 2 partidos");
    free(salida);
}

/* El peor dia sale de los dias jugados, no de uno sin partidos (promedio 0). */
static void test_dia_de_la_semana(void)
{
    cargar_partidos();
    comprobar(mostrar_mejor_dia_semana, "\n", "Domingo                        : 8.00");
    comprobar(mostrar_peor_dia_semana, "\n", "Lunes                          : 3.00");
    comprobar(mostrar_goles_promedio_por_dia, "\n", "Miercoles                      : 1.00");
    comprobar(mostrar_goles_promedio_por_dia, "\n", "Viernes                        : 0.00");
}

/* Dos domingos en franjas horarias distintas (columna dia) son un solo dia de la semana. */
static void test_rendimiento_por_dia_no_agrupa_por_franja(void)
{
    partido("2019-03-10 11:00", 0, 8);
    partido("17/03/2019 21:00", 0, 4);
    exec_ok("UPDATE partido SET dia = id;");
    char *salida = correr(mostrar_dependencia_contexto, "\n");
    const char *domingo = strstr(salida, "Domingo");
    TEST_ASSERT_NOT_NULL(domingo);
    TEST_ASSERT_NULL(strstr(domingo + 1, "Domingo"));
    ASSERT_CONTIENE(salida, "Domingo                        : 6.00");
    ASSERT_NO_CONTIENE(salida, "Desconocido      ");
    free(salida);
}

static void test_peor_dia_sin_partidos(void)
{
    char *salida = correr(mostrar_peor_dia_semana, "\n");
    ASSERT_NO_CONTIENE(salida, "0.00");
    free(salida);
}

static void test_estadisticas_de_lesiones(void)
{
    cargar_partidos();
    cargar_lesiones();
    char *salida = correr(mostrar_estadisticas_lesiones, "\n");
    ASSERT_CONTIENE(salida, "Abril (2)");
    ASSERT_CONTIENE(salida, "Mes Con mas Lesiones:Abril");
    ASSERT_CONTIENE(salida, "Tiempo promedio entre lesiones: 10.0 dias");
    ASSERT_CONTIENE(salida, "antes de una lesion: 2.00");
    ASSERT_CONTIENE(salida, "despues de una lesion: 2.50");
    free(salida);
}

/* Orden cronologico real: la lesion 2 (10/04) va antes que la 1 (20/04). */
static void test_diferencias_entre_lesiones(void)
{
    cargar_lesiones();
    char *salida = correr(mostrar_diferencias_lesiones, "\n");
    ASSERT_CONTIENE(salida, "Lesion ID 2 (Esguince) - Primera lesion");
    ASSERT_CONTIENE(salida, "Lesion ID 1 (Golpe) - 10 dias despues");
    free(salida);
}

static void generar_mensual_abril(void)
{
    generar_resumen_mensual(1, "2019-04");
}

static void test_lesiones_del_resumen_mensual(void)
{
    cargar_lesiones();
    exec_ok("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin) "
            "VALUES(1, '2019', 2019, '2019-01-01', '2019-12-31');");
    free(correr(generar_mensual_abril, "\n"));
    TEST_ASSERT_EQUAL_INT(2, consultar_int("SELECT total_lesiones FROM mensual_resumen;"));
}

static void test_alertas_del_entrenador(void)
{
    char *salida = correr(mostrar_alertas_rendimiento, "\n");
    ASSERT_CONTIENE(salida, "No se detectaron alertas");
    free(salida);

    cargar_partidos();
    salida = correr(mostrar_alertas_rendimiento, "\n");
    ASSERT_CONTIENE(salida, "Rendimiento bajo los Lunes (3.0/10)");
    ASSERT_NO_CONTIENE(salida, "Tendencia negativa");
    free(salida);

    for (int i = 1; i <= 5; i++)
    {
        char fecha[32];
        snprintf(fecha, sizeof(fecha), "2021-02-0%d 20:00", i);
        partido(fecha, 0, 2);
    }
    comprobar(mostrar_alertas_rendimiento, "\n", "Tendencia negativa en ultimos 5 partidos (2.0/10)");
}

/* La app usa la hora local: ninguna fecha cae en el borde de los 14 dias, para que la zona
 * horaria no cambie el resultado.
 * Consejo 1 (02/05/2019): 14 dias antes la lesion "20/04/2019", despues el partido "15/05/2019".
 * Consejo 2 (20/03/2019): 14 dias antes el partido "2019-03-10", despues la lesion "2019-03-30". */
static void test_evaluar_decision_pasada(void)
{
    cargar_partidos();
    cargar_lesiones();
    exec_ok("INSERT INTO lesion(id, jugador, tipo, descripcion, fecha, camiseta_id) "
            "VALUES(3, 'Yo', 'Golpe', 'x', '2019-03-30 21:00', 1);");
    init_ia_tables();
    exec_ok("INSERT INTO consejos_historial(id, fecha, consejo, seguido) VALUES"
            "(1, CAST(strftime('%s', '2019-05-02 12:00') AS INTEGER), 'Descansar', 1), "
            "(2, CAST(strftime('%s', '2019-03-20 12:00') AS INTEGER), 'Descansar', 1);");
    char *salida = correr(evaluar_decision_pasada, "1\n\n");
    ASSERT_CONTIENE(salida, "Rendimiento promedio     | 0.0      | 6.0      | +6.0");
    ASSERT_CONTIENE(salida, "Lesiones                 | 1        | 0        | -1");
    free(salida);

    salida = correr(evaluar_decision_pasada, "2\n\n");
    ASSERT_CONTIENE(salida, "Rendimiento promedio     | 8.0      | 0.0      | -8.0");
    ASSERT_CONTIENE(salida, "Lesiones                 | 0        | 1        | +1");
    free(salida);
}

/* Derrota es resultado 3; sin resultado (0) no cuenta como derrota. */
static void test_entrenador_cuenta_derrotas(void)
{
    partido("2019-04-28 20:00", 0, 5);
    partido("2019-05-06 20:00", 0, 5);
    partido("2019-05-07 20:00", 0, 5);
    partido("2019-05-08 20:00", 0, 5);
    exec_ok("UPDATE partido SET resultado = 3 WHERE id > 2;");
    TEST_ASSERT_EQUAL_INT(2, evaluar_estado_jugador().derrotas_consecutivas);

    init_ia_tables();
    exec_ok("UPDATE partido SET resultado = 0 WHERE id = 1;");
    exec_ok("INSERT INTO consejos_historial(id, fecha, consejo, seguido) "
            "VALUES(1, CAST(strftime('%s', '2019-05-04 15:00') AS INTEGER), 'Descansar', 1);");
    char *salida = correr(evaluar_decision_pasada, "1\n\n");
    ASSERT_CONTIENE(salida, "Derrotas                 | 0        | 2        | +2");
    free(salida);

    exec_ok("UPDATE partido SET resultado = 0;");
    TEST_ASSERT_EQUAL_INT(0, evaluar_estado_jugador().derrotas_consecutivas);
}

static void test_exportar_por_mes_y_por_anio(void)
{
    cargar_partidos();
    char *csv = exportar(exportar_estadisticas_por_mes_csv, "estadisticas_por_mes.csv");
    const char *enero = strstr(csv, "2020-01,Roja,1,4,0");
    const char *mayo = strstr(csv, "2019-05,Roja,1,1,0");
    TEST_ASSERT_NOT_NULL(enero);
    TEST_ASSERT_NOT_NULL(mayo);
    TEST_ASSERT_TRUE(enero < mayo);
    free(csv);

    csv = exportar(exportar_estadisticas_por_anio_csv, "estadisticas_por_anio.csv");
    ASSERT_CONTIENE(csv, "2019,Roja,2,3,0");
    ASSERT_CONTIENE(csv, "2020,Roja,1,4,0");
    free(csv);
}

static void test_exportar_temporadas(void)
{
    cargar_partidos();
    char *texto = exportar(exportar_mejor_temporada_csv, "mejor_temporada.csv");
    ASSERT_CONTIENE(texto, "2019,7.00,2");
    free(texto);
    texto = exportar(exportar_records_rankings_txt, "records_rankings.txt");
    ASSERT_CONTIENE(texto, "Mejor Temporada: Anio: 2019, Rendimiento Promedio: 7.00, Partidos: 2");
    ASSERT_CONTIENE(texto, "Peor Temporada: Anio: 2020, Rendimiento Promedio: 3.00, Partidos: 1");
    free(texto);
}

/* Antes: 1 partido (8). Despues: 2 partidos (6 y 3). */
static void test_exportar_lesiones(void)
{
    cargar_partidos();
    cargar_lesiones();
    char *csv = exportar(exportar_lesiones_csv_mejorado, "lesiones_mejorado.csv");
    ASSERT_CONTIENE(csv, "20/04/2019 21:00,Roja,1,2,8.00,4.50,-43.75");
    ASSERT_CONTIENE(csv, "2019-04-10 21:00,Roja,1,2,8.00,4.50,-43.75");
    free(csv);
}

static void generar_pdf_mayo(void)
{
    generar_informe_personal_mensual_pdf("2019-05");
}

static int contiene_bytes(const char *datos, long largo, const char *parte)
{
    size_t n = strlen(parte);
    for (long i = 0; i + (long)n <= largo; i++)
    {
        if (memcmp(datos + i, parte, n) == 0)
        {
            return 1;
        }
    }
    return 0;
}

static void test_informe_mensual_pdf(void)
{
    char ruta[1200];
    long largo = 0;
    cargar_partidos();
    free(correr(generar_pdf_mayo, "\n"));
    snprintf(ruta, sizeof(ruta), "%s" TEST_SEP "Informe Personal 05-2019.pdf", get_export_dir());
    char *pdf = leer_y_borrar(ruta, &largo);
    TEST_ASSERT_TRUE(contiene_bytes(pdf, largo, "Partidos: 1"));
    free(pdf);
}

int main(void)
{
    if (!guion_iniciar(PERFIL_TEST))
    {
        return 1;
    }
    /* Las exportaciones van a la carpeta de datos de prueba, no a la del usuario. */
    db_test_fijar_export_dir(get_data_dir());

    UNITY_BEGIN();
    RUN_TEST(test_por_mes);
    RUN_TEST(test_mejor_y_peor_temporada);
    RUN_TEST(test_resumen_mejor_temporada);
    RUN_TEST(test_dia_de_la_semana);
    RUN_TEST(test_rendimiento_por_dia_no_agrupa_por_franja);
    RUN_TEST(test_peor_dia_sin_partidos);
    RUN_TEST(test_estadisticas_de_lesiones);
    RUN_TEST(test_diferencias_entre_lesiones);
    RUN_TEST(test_lesiones_del_resumen_mensual);
    RUN_TEST(test_alertas_del_entrenador);
    RUN_TEST(test_evaluar_decision_pasada);
    RUN_TEST(test_entrenador_cuenta_derrotas);
    RUN_TEST(test_exportar_por_mes_y_por_anio);
    RUN_TEST(test_exportar_temporadas);
    RUN_TEST(test_exportar_lesiones);
    RUN_TEST(test_informe_mensual_pdf);
    return fixture_terminar();
}
