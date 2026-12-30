/* carrera.c por dentro: rachas, etiquetas de perfil, fechas del modo retro y datos incompletos. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "utils.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int falso_hay_registros(const char *tabla)
{
    return FALLA(hay_registros) ? 1 : hay_registros(tabla);
}

static time_t falso_mktime(struct tm *t)
{
    return FALLA(mktime) ? (time_t)-1 : mktime(t);
}

/* Hoy es siempre el 18/06/2025. */
static time_t falso_time(time_t *salida)
{
    struct tm t = {0};
    t.tm_year = 125;
    t.tm_mon = 5;
    t.tm_mday = 18;
    t.tm_hour = 12;
    time_t fijo = mktime(&t);
    if (salida)
    {
        *salida = fijo;
    }
    return fijo;
}

static int g_largo_falso;

/* Solo el resumen narrativo: el resto se arma como siempre. */
static int falso_snprintf(char *destino, size_t tam, const char *formato, ...) // NOSONAR: misma firma que snprintf
{
    va_list args;
    va_start(args, formato);
    int n = vsnprintf(destino, tam, formato, args); // NOSONAR: el formato es el de la app
    va_end(args);
    if (FALLA(snprintf) && strncmp(formato, "Entre %s", 8) == 0)
    {
        return g_largo_falso;
    }
    return n;
}

static int g_columna;
static const char *g_texto;

/* Sin memoria, SQLite devuelve NULL aunque la consulta use COALESCE. */
static const unsigned char *falso_column_text(sqlite3_stmt *stmt, int columna)
{
    if (FALLA(column_text) && (g_columna < 0 || columna == g_columna))
    {
        return (const unsigned char *)g_texto;
    }
    return sqlite3_column_text(stmt, columna);
}

#define sqlite3_column_text falso_column_text
#define hay_registros falso_hay_registros
#define mktime falso_mktime
#define time falso_time
#define snprintf falso_snprintf
#include "../../carrera.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef hay_registros
#undef mktime
#undef time
#undef snprintf

#define HOY_DIA 18
#define HOY_MES 6
#define HOY_ANIO 2025

static int contiene(const char *texto)
{
    return strstr(mono_salida(), texto) != NULL;
}

/* La salida sin los \r que agrega Windows. */
static const char *salida_plana(void)
{
    static char plana[16384];
    size_t n = 0;
    const char *p = mono_salida();
    while (*p && n < sizeof(plana) - 1)
    {
        if (*p != '\r')
        {
            plana[n++] = *p;
        }
        p++;
    }
    plana[n] = '\0';
    return plana;
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Central');"
                "INSERT INTO camiseta(id, nombre) VALUES(1, 'Titular');");
}

void tearDown(void)
{
    char motivo[256] = "";
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void partido(const char *fecha, int goles, int asistencias, int resultado, int rendimiento)
{
    char sql[600];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(cancha_id, fecha_hora, goles, asistencias, camiseta_id, resultado, "
             "rendimiento_general) VALUES(1, '%s', %d, %d, 1, %d, %d)",
             fecha, goles, asistencias, resultado, rendimiento);
    entorno_sql(sql);
}

/* Copia la tabla sin NOT NULL ni claves: asi se ve una base vieja con huecos. */
static void sin_restricciones(const char *tabla)
{
    char sql[400];
    snprintf(sql, sizeof(sql),
             "PRAGMA foreign_keys=OFF; PRAGMA legacy_alter_table=ON;"
             "CREATE TABLE copia AS SELECT * FROM %s; DROP TABLE %s;"
             "ALTER TABLE copia RENAME TO %s;",
             tabla, tabla, tabla);
    entorno_sql(sql);
}

static void ver(void (*pantalla)(void), const char *teclas)
{
    mono_guion(pantalla, teclas);
}

/* ---------------- rachas y resumen ---------------- */

static void test_la_racha_sigue_solo_mientras_dura(void)
{
    RachaActual r = {0};
    int detener = 0;
    actualizar_racha_actual(&r, 2, &detener);
    TEST_ASSERT_EQUAL_INT(2, r.tipo);
    TEST_ASSERT_EQUAL_INT(1, r.invicto);
    actualizar_racha_actual(&r, 1, &detener);
    TEST_ASSERT_EQUAL_INT(2, r.invicto);
    TEST_ASSERT_EQUAL_INT(0, detener);
    actualizar_racha_actual(&r, 3, &detener);
    TEST_ASSERT_EQUAL_INT(1, detener);
    TEST_ASSERT_EQUAL_INT(2, r.invicto);

    RachaActual g = {0};
    detener = 0;
    actualizar_racha_actual(&g, 1, &detener);
    actualizar_racha_actual(&g, 2, &detener);
    TEST_ASSERT_EQUAL_INT(1, g.victorias);
    TEST_ASSERT_EQUAL_INT(1, detener);

    RachaActual p = {0};
    detener = 0;
    actualizar_racha_actual(&p, 3, &detener);
    actualizar_racha_actual(&p, 3, &detener);
    TEST_ASSERT_EQUAL_INT(2, p.derrotas);
    TEST_ASSERT_EQUAL_INT(0, detener);
    actualizar_racha_actual(&p, 1, &detener);
    TEST_ASSERT_EQUAL_INT(1, detener);
    TEST_ASSERT_EQUAL_INT(2, p.derrotas);
}

static RachaActual g_racha;

static void pantalla_racha(void)
{
    imprimir_racha_actual(&g_racha);
}

static void test_la_racha_se_muestra_segun_su_tipo(void)
{
    g_racha = (RachaActual){.tipo = 2, .invicto = 4};
    ver(pantalla_racha, "");
    TEST_ASSERT_TRUE(contiene("Partidos invicto       : 4"));
    TEST_ASSERT_FALSE(contiene("consecutivas"));

    g_racha = (RachaActual){.tipo = 1, .victorias = 3};
    ver(pantalla_racha, "");
    TEST_ASSERT_TRUE(contiene("Victorias consecutivas : 3"));
    g_racha = (RachaActual){.tipo = 3, .derrotas = 2};
    ver(pantalla_racha, "");
    TEST_ASSERT_TRUE(contiene("Derrotas consecutivas  : 2"));

    /* Con la cuenta en cero no se anuncia ninguna racha. */
    for (int tipo = 0; tipo <= 3; tipo++)
    {
        g_racha = (RachaActual){.tipo = tipo};
        ver(pantalla_racha, "");
        TEST_ASSERT_TRUE(contiene("Racha actual"));
        TEST_ASSERT_FALSE(contiene("consecutivas"));
        TEST_ASSERT_FALSE(contiene("invicto"));
    }
}

static void test_resumen_con_nombre_y_varios_anios(void)
{
    TEST_ASSERT_TRUE(set_user_name("Rulo"));
    partido("2023-03-01 10:00", 2, 1, 1, 8);
    partido("2025-03-01 10:00", 4, 0, 2, 6);
    ver(mostrar_resumen_carrera, "\n");
    TEST_ASSERT_TRUE(contiene("Carrera Futbolistica de Rulo"));
    TEST_ASSERT_TRUE(contiene("Anios jugando        : 3"));
    TEST_ASSERT_TRUE(contiene("Goles/partido        : 3.00"));
    TEST_ASSERT_TRUE(contiene("Tu mejor anio : 2025 | Goles: 4"));
    TEST_ASSERT_TRUE(contiene("Partidos invicto       : 2"));
}

static void test_resumen_con_fechas_ilegibles_no_inventa_el_mejor_anio(void)
{
    partido("sin fecha", 3, 0, 3, 5);
    ver(mostrar_resumen_carrera, "\n");
    TEST_ASSERT_TRUE(contiene("Carrera Futbolistica del Usuario"));
    TEST_ASSERT_TRUE(contiene("Anios jugando        : 1"));
    TEST_ASSERT_FALSE(contiene("Tu mejor anio"));
    TEST_ASSERT_TRUE(set_user_name(""));
    ver(imprimir_titulo_carrera_usuario, "");
    TEST_ASSERT_TRUE(contiene("Carrera Futbolistica del Usuario"));
}

static void test_resumen_si_los_partidos_desaparecen_no_divide_por_cero(void)
{
    g_falla = "hay_registros";
    ver(mostrar_resumen_carrera, "\n");
    TEST_ASSERT_TRUE(contiene("Partidos jugados     : 0"));
    TEST_ASSERT_TRUE(contiene("Goles/partido        : 0.00"));
    TEST_ASSERT_FALSE(contiene("Distribucion"));
}

/* ---------------- identidad ---------------- */

static void test_identidad_sin_destino_no_hace_nada(void)
{
    identidad_set_defaults(NULL);
    identidad_completar_desde_salud(NULL);
    TEST_ASSERT_EQUAL_INT(0, cargar_identidad(NULL));
    TEST_ASSERT_EQUAL_INT(0, guardar_identidad(NULL));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM carrera_identidad"));
    TEST_ASSERT_EQUAL_INT(0, calcular_momentum_delta(NULL));
    TEST_ASSERT_EQUAL_INT(0, calcular_perfil_dinamico(NULL));
}

static void test_identidad_toma_el_nombre_del_usuario(void)
{
    CarreraIdentidad id;
    identidad_set_defaults(&id);
    TEST_ASSERT_EQUAL_STRING("Derecho", id.pie_habil);
    TEST_ASSERT_TRUE(set_user_name("Rulo"));
    identidad_set_defaults(&id);
    TEST_ASSERT_EQUAL_STRING("Rulo", id.nombre);
    TEST_ASSERT_TRUE(set_user_name(""));
    identidad_set_defaults(&id);
    TEST_ASSERT_EQUAL_STRING("", id.nombre);
}

static void test_copiar_texto_respeta_el_lugar(void)
{
    char d[4] = "xyz";
    copiar_texto_limited(NULL, sizeof(d), "a");
    copiar_texto_limited(d, 0, "a");
    TEST_ASSERT_EQUAL_STRING("xyz", d);
    copiar_texto_limited(d, sizeof(d), NULL);
    TEST_ASSERT_EQUAL_STRING("", d);
    copiar_texto_limited(d, sizeof(d), "abcdef");
    TEST_ASSERT_EQUAL_STRING("abc", d);
}

static void test_una_ficha_con_huecos_conserva_los_valores_previos(void)
{
    CarreraIdentidad id;
    identidad_set_defaults(&id);
    snprintf(id.nombre, sizeof(id.nombre), "Previo");
    snprintf(id.estilo, sizeof(id.estilo), "Toque");
    sqlite3_stmt *stmt;
    TEST_ASSERT_TRUE(db_prepare_stmt(&stmt, "SELECT NULL, 30, NULL, NULL, 1.5, 2.5, NULL, 9, NULL, NULL"));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    identidad_cargar_fila(stmt, &id);
    sqlite3_finalize(stmt);
    TEST_ASSERT_EQUAL_STRING("Previo", id.nombre);
    TEST_ASSERT_EQUAL_STRING("Derecho", id.pie_habil);
    TEST_ASSERT_EQUAL_STRING("Toque", id.estilo);
    TEST_ASSERT_EQUAL_STRING("", id.posiciones);
    TEST_ASSERT_EQUAL_INT(30, id.edad);
    TEST_ASSERT_EQUAL_INT(9, id.dorsal_favorito);
}

static void test_la_salud_completa_solo_lo_que_falta(void)
{
    entorno_sql("INSERT INTO bienestar_salud(id, altura_cm, peso_kg) VALUES(1, 180, 75)");
    CarreraIdentidad id = {0};
    id.altura_cm = 170;
    identidad_completar_desde_salud(&id);
    TEST_ASSERT_EQUAL_DOUBLE(170, id.altura_cm);
    TEST_ASSERT_EQUAL_DOUBLE(75, id.peso_kg);
    id = (CarreraIdentidad){0}; // NOSONAR: falso positivo, la asercion anterior no corta la prueba
    id.peso_kg = 80;
    identidad_completar_desde_salud(&id);
    TEST_ASSERT_EQUAL_DOUBLE(180, id.altura_cm);
    TEST_ASSERT_EQUAL_DOUBLE(80, id.peso_kg);
    id.altura_cm = 160; // NOSONAR: falso positivo, la asercion anterior no corta la prueba
    identidad_completar_desde_salud(&id);
    TEST_ASSERT_EQUAL_DOUBLE(160, id.altura_cm);
}

static void test_la_ficha_sin_pie_habil_dice_na(void)
{
    entorno_sql("INSERT INTO carrera_identidad(id, pie_habil) VALUES(1, '')");
    ver(mostrar_ficha_identidad, "\n");
    TEST_ASSERT_TRUE(contiene("Pie habil: N/A"));
}

/* ---------------- perfil ---------------- */

static const char *etiqueta(int partidos, int victorias, double goles, double asist, double rend,
                            double animo, double dispersion)
{
    static PerfilDinamico p;
    p = (PerfilDinamico){0};
    p.partidos = partidos;
    p.victorias = victorias;
    p.avg_goles = goles;
    p.avg_asistencias = asist;
    p.avg_rendimiento = rend;
    p.avg_animo = animo;
    p.dispersion_rendimiento = dispersion;
    perfil_dinamico_definir_etiqueta(&p);
    TEST_ASSERT_TRUE(p.descripcion[0] != '\0');
    return p.etiqueta;
}

static void test_cada_etiqueta_tiene_su_limite(void)
{
    TEST_ASSERT_EQUAL_STRING("Goleador", etiqueta(10, 9, 1.20, 0.69, 5, 5, 3));
    TEST_ASSERT_EQUAL_STRING("Playmaker", etiqueta(10, 9, 1.20, 0.80, 5, 5, 3));
    TEST_ASSERT_EQUAL_STRING("Asistidor", etiqueta(10, 9, 0.89, 1.00, 5, 5, 3));
    TEST_ASSERT_EQUAL_STRING("Playmaker", etiqueta(10, 9, 0.90, 1.00, 5, 5, 3));
    TEST_ASSERT_EQUAL_STRING("Playmaker", etiqueta(10, 9, 0.60, 0.80, 5, 5, 3));
    TEST_ASSERT_EQUAL_STRING("Inconsistente", etiqueta(10, 9, 0.59, 0.80, 5, 5, 3));
    TEST_ASSERT_EQUAL_STRING("Equilibrado", etiqueta(10, 9, 0, 0, 7.50, 7.00, 3));
    TEST_ASSERT_EQUAL_STRING("Inconsistente", etiqueta(10, 9, 0, 0, 7.49, 7.00, 3));
    TEST_ASSERT_EQUAL_STRING("Inconsistente", etiqueta(10, 9, 0, 0, 7.50, 6.99, 3));
    TEST_ASSERT_EQUAL_STRING("Guerrero", etiqueta(100, 44, 0.40, 0.30, 5, 5, 3));
    TEST_ASSERT_EQUAL_STRING("Inconsistente", etiqueta(100, 45, 0.40, 0.30, 5, 5, 3));
    TEST_ASSERT_EQUAL_STRING("Inconsistente", etiqueta(100, 0, 0.40, 0.29, 5, 5, 3));
    TEST_ASSERT_EQUAL_STRING("Regular", etiqueta(15, 9, 0, 0, 5, 5, 1.20));
    TEST_ASSERT_EQUAL_STRING("Inconsistente", etiqueta(14, 9, 0, 0, 5, 5, 1.20));
    TEST_ASSERT_EQUAL_STRING("Inconsistente", etiqueta(15, 9, 0, 0, 5, 5, 1.21));
    /* Sin partidos el porcentaje de victorias es cero. */
    TEST_ASSERT_EQUAL_STRING("Guerrero", etiqueta(0, 0, 0.40, 0.30, 5, 5, 3));
}

static void test_un_bajon_reciente_es_momentum_descendente(void)
{
    char fecha[32];
    for (int i = 1; i <= 10; i++)
    {
        snprintf(fecha, sizeof(fecha), "2025-01-%02d 10:00", i);
        partido(fecha, 0, 0, 2, i <= 5 ? 9 : 4);
    }
    ver(mostrar_perfil_dinamico, "\n");
    TEST_ASSERT_TRUE(contiene("Momentum: DESCENDENTE (-5.00)"));
}

static void test_el_texto_del_momentum_cambia_pasado_el_margen(void)
{
    TEST_ASSERT_EQUAL_STRING("ascendente", resumen_narrativo_texto_momentum(0.41));
    TEST_ASSERT_EQUAL_STRING("estable", resumen_narrativo_texto_momentum(0.40));
    TEST_ASSERT_EQUAL_STRING("estable", resumen_narrativo_texto_momentum(-0.40));
    TEST_ASSERT_EQUAL_STRING("descendente", resumen_narrativo_texto_momentum(-0.41));
}

/* ---------------- hitos y timeline ---------------- */

static char g_tipo[64];

static void pantalla_tipo(void)
{
    seleccionar_tipo_hito(g_tipo, sizeof(g_tipo));
}

static void test_un_tipo_de_hito_vacio_queda_como_memorable(void)
{
    char t[8] = "igual";
    seleccionar_tipo_hito(NULL, sizeof(t));
    seleccionar_tipo_hito(t, 0);
    TEST_ASSERT_EQUAL_STRING("igual", t);
    ver(pantalla_tipo, "7\n\n");
    TEST_ASSERT_EQUAL_STRING("Memorable", g_tipo);
}

static void test_cancelar_no_marca_ni_borra_hitos(void)
{
    partido("2025-01-01 10:00", 0, 0, 2, 5);
    entorno_sql("INSERT INTO carrera_partido_hito(partido_id, tipo_hito) VALUES(1, 'Debut')");
    ver(guardar_hito_partido, "0\n");
    ver(eliminar_hito_partido, "\n0\n");
    TEST_ASSERT_EQUAL_STRING("Debut", entorno_texto("SELECT tipo_hito FROM carrera_partido_hito"));
}

static void test_un_hito_que_no_se_puede_guardar_se_avisa(void)
{
    partido("2025-01-01 10:00", 0, 0, 2, 5);
    mock_base_fallar_sql("INSERT INTO carrera_partido_hito");
    ver(guardar_hito_partido, "1\n1\nnota\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo guardar el hito."));
    mock_base_fallar_sql(NULL);
    entorno_sql("CREATE TRIGGER no_hito BEFORE INSERT ON carrera_partido_hito "
                "BEGIN SELECT RAISE(ABORT, 'disco lleno'); END");
    ver(guardar_hito_partido, "1\n1\nnota\n\n");
    TEST_ASSERT_TRUE(contiene("Error guardando hito: disco lleno"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM carrera_partido_hito"));
}

static void listar_partidos_simple_todos(void)
{
    listar_partidos_simple(30);
}

static void test_un_hito_con_huecos_se_lista_igual(void)
{
    partido("2025-01-01 10:00", 1, 0, 2, 5);
    entorno_sql("INSERT INTO carrera_partido_hito(partido_id, tipo_hito) VALUES(1, 'Debut')");
    sin_restricciones("partido");
    sin_restricciones("carrera_partido_hito");
    entorno_sql("UPDATE partido SET fecha_hora = NULL;"
                "UPDATE carrera_partido_hito SET tipo_hito = NULL, nota = NULL");
    ver(listar_partidos_hito, "\n");
    TEST_ASSERT_TRUE(contiene("Partido 1 | N/A | Hito | G:1 A:0 R:5"));
    TEST_ASSERT_FALSE(contiene("Nota:"));
    ver(listar_partidos_simple_todos, "");
    TEST_ASSERT_TRUE(contiene("1 | N/A | 1 | 0 | 5 |"));
}

static void test_la_timeline_marca_lo_que_no_tiene_fecha_ni_titulo(void)
{
    partido("", 0, 0, 2, 5);
    entorno_sql("INSERT INTO carrera_partido_hito(partido_id, tipo_hito) VALUES(1, 'x')");
    sin_restricciones("carrera_partido_hito");
    entorno_sql("UPDATE carrera_partido_hito SET tipo_hito = NULL");
    /* Un detalle vacio no deja un renglon en blanco. */
    ver(mostrar_timeline_carrera, "\n");
    TEST_ASSERT_NOT_NULL(strstr(salida_plana(), "Primer partido registrado\n- N/A | Evento\n\nPresione"));
    entorno_sql("UPDATE carrera_partido_hito SET nota = NULL");
    ver(mostrar_timeline_carrera, "\n");
    TEST_ASSERT_TRUE(contiene("- N/A | Debut"));
    TEST_ASSERT_TRUE(contiene("- N/A | Evento"));
    TEST_ASSERT_TRUE(contiene("Partido marcado por el usuario"));
}

/* ---------------- hall of fame e historial ---------------- */

static void test_hall_of_fame_con_datos_sin_nombre(void)
{
    partido("2025-01-01 10:00", 1, 0, 1, 7);
    entorno_sql("INSERT INTO torneo(id, nombre, tiene_equipo_fijo, cantidad_equipos, tipo_torneo, "
                "formato_torneo) VALUES(1, 'Copa', 0, 2, 1, 1);"
                "PRAGMA foreign_keys=OFF;"
                "INSERT INTO equipo_historial(equipo_id, torneo_id, posicion_final) VALUES(99, 1, 1)");
    sin_restricciones("partido");
    sin_restricciones("camiseta");
    sin_restricciones("torneo");
    entorno_sql("UPDATE partido SET fecha_hora = NULL; UPDATE camiseta SET nombre = NULL;"
                "UPDATE torneo SET nombre = NULL");
    ver(mostrar_hall_of_fame_personal, "\n");
    TEST_ASSERT_TRUE(contiene("Partido 1 | Fecha N/A | G:1 A:0 | Rend:7"));
    TEST_ASSERT_TRUE(contiene("N/A | PJ:1 | Victorias:1 | Rend:7.00"));
    TEST_ASSERT_TRUE(contiene("Trofeo 1 [ORO] Torneo"));
    TEST_ASSERT_TRUE(contiene("Equipo: Equipo desconocido"));
    TEST_ASSERT_FALSE(contiene("(tu equipo)"));
}

static ResumenNarrativoPeriodo g_periodo;

static void test_el_periodo_sin_partidos_es_na(void)
{
    resumen_narrativo_cargar_periodo(NULL);
    memset(&g_periodo, 'x', sizeof(g_periodo));
    resumen_narrativo_cargar_periodo(&g_periodo);
    TEST_ASSERT_EQUAL_STRING("N/A", g_periodo.fecha_inicio);
    TEST_ASSERT_EQUAL_STRING("N/A", g_periodo.fecha_fin);
    TEST_ASSERT_EQUAL_INT(0, g_periodo.partidos);
}

static void test_un_resumen_que_no_se_arma_o_no_entra_se_avisa(void)
{
    partido("2025-01-01 10:00", 1, 0, 1, 7);
    g_falla = "snprintf";
    g_largo_falso = -1;
    ver(generar_resumen_narrativo_automatico, "\n");
    TEST_ASSERT_TRUE(contiene("No se pudo generar el resumen narrativo."));
    TEST_ASSERT_FALSE(contiene("truncado"));
    g_largo_falso = 1200;
    ver(generar_resumen_narrativo_automatico, "\n");
    TEST_ASSERT_TRUE(contiene("fue truncado por longitud"));
    g_largo_falso = 1199;
    ver(generar_resumen_narrativo_automatico, "\n");
    TEST_ASSERT_FALSE(contiene("truncado"));
}

static void test_un_historial_con_huecos_muestra_na(void)
{
    entorno_sql("INSERT INTO carrera_resumen_narrativo(fecha, resumen) VALUES('x', 'y')");
    sin_restricciones("carrera_resumen_narrativo");
    entorno_sql("UPDATE carrera_resumen_narrativo SET fecha = NULL, periodo_inicio = NULL, "
                "periodo_fin = NULL, perfil_dinamico = NULL, resumen = NULL");
    ver(listar_resumenes_narrativos, "\n");
    TEST_ASSERT_NOT_NULL(strstr(salida_plana(), "Perfil: N/A\n\n\n"));
}

/* ---------------- fechas del modo retro ---------------- */

static void test_nombre_del_mes_y_fecha_de_hoy(void)
{
    TEST_ASSERT_EQUAL_STRING("mes", retro_nombre_mes(0));
    TEST_ASSERT_EQUAL_STRING("enero", retro_nombre_mes(1));
    TEST_ASSERT_EQUAL_STRING("diciembre", retro_nombre_mes(12));
    TEST_ASSERT_EQUAL_STRING("mes", retro_nombre_mes(13));
    retro_obtener_fecha_actual(NULL, NULL, NULL, NULL);
    int d = 0;
    int m = 0;
    int a = 0;
    int s = 0;
    retro_obtener_fecha_actual(&d, &m, &a, &s);
    TEST_ASSERT_EQUAL_INT(HOY_DIA, d);
    TEST_ASSERT_EQUAL_INT(HOY_MES, m);
    TEST_ASSERT_EQUAL_INT(HOY_ANIO, a);
    TEST_ASSERT_EQUAL_INT(24, s);
}

static void test_leer_numeros_de_una_fecha(void)
{
    TEST_ASSERT_EQUAL_INT(-1, retro_parse_2d(NULL));
    TEST_ASSERT_EQUAL_INT(-1, retro_parse_4d(NULL));
    TEST_ASSERT_EQUAL_INT(9, retro_parse_2d("09"));
    TEST_ASSERT_EQUAL_INT(90, retro_parse_2d("90"));
    const char *malos[] = {"/1", ":1", "1/", "1:"};
    for (int i = 0; i < 4; i++)
    {
        TEST_ASSERT_EQUAL_INT(-1, retro_parse_2d(malos[i]));
    }
    TEST_ASSERT_EQUAL_INT(9090, retro_parse_4d("9090"));
    TEST_ASSERT_EQUAL_INT(-1, retro_parse_4d("20/5"));
    TEST_ASSERT_EQUAL_INT(-1, retro_parse_4d("202:"));
}

static void test_limites_de_una_fecha_valida(void)
{
    TEST_ASSERT_TRUE(retro_fecha_valida(1, 1, 0));
    TEST_ASSERT_TRUE(retro_fecha_valida(31, 12, 2025));
    TEST_ASSERT_FALSE(retro_fecha_valida(1, 1, -1));
    TEST_ASSERT_FALSE(retro_fecha_valida(1, 0, 2025));
    TEST_ASSERT_FALSE(retro_fecha_valida(1, 13, 2025));
    TEST_ASSERT_FALSE(retro_fecha_valida(0, 1, 2025));
    TEST_ASSERT_FALSE(retro_fecha_valida(32, 1, 2025));
}

static void test_solo_se_asignan_los_datos_que_hay(void)
{
    int d = 7;
    int m = 8;
    int a = 9;
    retro_fecha_asignar(1, 2, 3, NULL, NULL, NULL);
    retro_fecha_asignar(0, 0, 0, &d, &m, &a);
    TEST_ASSERT_EQUAL_INT(7, d);
    TEST_ASSERT_EQUAL_INT(8, m);
    TEST_ASSERT_EQUAL_INT(9, a);
}

static void test_formatos_de_fecha(void)
{
    int d = 0;
    int m = 0;
    int a = 0;
    TEST_ASSERT_TRUE(retro_parse_fecha("2024-06-18", &d, &m, &a));
    TEST_ASSERT_EQUAL_INT(18, d);
    TEST_ASSERT_EQUAL_INT(6, m);
    TEST_ASSERT_EQUAL_INT(2024, a);
    TEST_ASSERT_TRUE(retro_parse_fecha("05/07/2023", &d, &m, &a));
    TEST_ASSERT_EQUAL_INT(5, d);
    TEST_ASSERT_EQUAL_INT(7, m);
    TEST_ASSERT_EQUAL_INT(2023, a);
    const char *malas[] = {"2024-13-01", "01/13/2024", "2024-06/18", "18/06-2024",
                           "18-06/2024", "20240618xx", "2024-6-1"
                          };
    for (size_t i = 0; i < sizeof(malas) / sizeof(malas[0]); i++)
    {
        TEST_ASSERT_FALSE_MESSAGE(retro_parse_fecha(malas[i], &d, &m, &a), malas[i]);
    }
    TEST_ASSERT_FALSE(retro_parse_fecha(NULL, &d, &m, &a));
    TEST_ASSERT_EQUAL_INT(5, d);
    TEST_ASSERT_EQUAL_INT(2023, a);
}

static void test_una_semana_que_no_se_puede_calcular(void)
{
    TEST_ASSERT_EQUAL_INT(24, retro_semana_del_anio(10, 6, 2024));
    g_falla = "mktime";
    TEST_ASSERT_EQUAL_INT(-1, retro_semana_del_anio(10, 6, 2024));
}

/* ---------------- recuerdos ---------------- */

static RetroRecuerdo g_rec[RETRO_MAX_RECUERDOS];

static void test_un_hito_solo_entra_si_es_de_un_anio_anterior(void)
{
    int n = 0;
    retro_reset_recuerdo(NULL);
    TEST_ASSERT_FALSE(retro_append_hito(NULL, &n, 4, HOY_ANIO, "2024-06-18", "t", "d"));
    TEST_ASSERT_FALSE(retro_append_hito(g_rec, NULL, 4, HOY_ANIO, "2024-06-18", "t", "d"));
    TEST_ASSERT_FALSE(retro_append_hito(g_rec, &n, 0, HOY_ANIO, "2024-06-18", "t", "d"));
    TEST_ASSERT_FALSE(retro_append_hito(g_rec, &n, 4, HOY_ANIO, NULL, "t", "d"));
    TEST_ASSERT_FALSE(retro_append_hito(g_rec, &n, 4, HOY_ANIO, "ayer a la tarde", "t", "d"));
    TEST_ASSERT_FALSE(retro_append_hito(g_rec, &n, 4, HOY_ANIO, "2025-06-18", "t", "d"));
    TEST_ASSERT_EQUAL_INT(0, n);
    TEST_ASSERT_TRUE(retro_append_hito(g_rec, &n, 1, HOY_ANIO, "2024-06-18", NULL, NULL));
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_STRING("HITO - Momento clave", g_rec[0].titulo);
    TEST_ASSERT_EQUAL_STRING("", g_rec[0].linea1);
    TEST_ASSERT_EQUAL_INT(1, g_rec[0].anios_atras);
}

static void test_el_marcador_se_muestra_solo_completo(void)
{
    RetroRecuerdo r = {0};
    retro_linea_resultado(&r, 1, 0, NULL);
    TEST_ASSERT_EQUAL_STRING("Partido registrado en tu historial", r.linea1);
    retro_linea_resultado(&r, 1, 0, "");
    TEST_ASSERT_EQUAL_STRING("Partido registrado en tu historial", r.linea1);
    retro_linea_resultado(&r, 0, 0, "Boca");
    TEST_ASSERT_EQUAL_STRING("Tu equipo 0 - 0 Boca", r.linea1);
    retro_linea_resultado(&r, 2, -1, "Boca");
    TEST_ASSERT_EQUAL_STRING("Vs Boca", r.linea1);
    retro_linea_resultado(&r, -1, 2, "Boca");
    TEST_ASSERT_EQUAL_STRING("Vs Boca", r.linea1);
}

static void test_los_partidos_de_hoy_respetan_el_tope_y_descartan_fechas_rotas(void)
{
    partido("2024-06-18 10:00", 1, 0, 1, 7);
    partido("2023-06-18 10:00", 1, 0, 1, 7);
    partido("2022-06-1x", 0, 0, 1, 7);
    int n = 0;
    TEST_ASSERT_TRUE(retro_cargar_partidos_hoy(g_rec, &n, 1, 1, HOY_MES, HOY_ANIO));
    TEST_ASSERT_EQUAL_INT(0, n);
    TEST_ASSERT_TRUE(retro_cargar_partidos_hoy(g_rec, &n, 1, HOY_DIA, HOY_MES, HOY_ANIO));
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_INT(2024, g_rec[0].anio_evento);
    TEST_ASSERT_EQUAL_STRING("VICTORIA | Cancha: Central", g_rec[0].linea2);
    TEST_ASSERT_EQUAL_STRING("Camiseta: Titular | Cansancio: 0/10", g_rec[0].linea4);
    n = 0;
    TEST_ASSERT_TRUE(retro_cargar_partidos_hoy(g_rec, &n, 8, 1, HOY_MES, HOY_ANIO));
    TEST_ASSERT_EQUAL_INT(0, n);

    /* Sin cancha ni camiseta cargadas. */
    entorno_sql("PRAGMA foreign_keys=OFF; DELETE FROM cancha; DELETE FROM camiseta");
    TEST_ASSERT_TRUE(retro_cargar_partidos_hoy(g_rec, &n, 8, HOY_DIA, HOY_MES, HOY_ANIO));
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_STRING("VICTORIA | Cancha: N/A", g_rec[0].linea2);
    TEST_ASSERT_EQUAL_STRING("Camiseta: N/A | Cansancio: 0/10", g_rec[0].linea4);
}

typedef void (*HitoPrimero)(RetroRecuerdo *, int *, int, int, int, int);

static int cuantos(HitoPrimero cargar, int dia, int mes, int anio)
{
    int n = 0;
    cargar(g_rec, &n, 8, dia, mes, anio);
    return n;
}

static void test_el_primer_partido_y_el_primer_gol_piden_el_mismo_dia(void)
{
    HitoPrimero cargas[] = {retro_cargar_hito_primer_partido, retro_cargar_hito_primer_gol};
    partido("2024-06-18 10:00", 1, 0, 1, 7);
    for (int i = 0; i < 2; i++)
    {
        TEST_ASSERT_EQUAL_INT(1, cuantos(cargas[i], HOY_DIA, HOY_MES, HOY_ANIO));
        TEST_ASSERT_EQUAL_INT(0, cuantos(cargas[i], 17, HOY_MES, HOY_ANIO));
        TEST_ASSERT_EQUAL_INT(0, cuantos(cargas[i], HOY_DIA, 7, HOY_ANIO));
        TEST_ASSERT_EQUAL_INT(0, cuantos(cargas[i], HOY_DIA, HOY_MES, 2024));
    }
    entorno_sql("UPDATE partido SET fecha_hora = 'sin fecha'");
    for (int i = 0; i < 2; i++)
    {
        TEST_ASSERT_EQUAL_INT(0, cuantos(cargas[i], HOY_DIA, HOY_MES, HOY_ANIO));
    }
}

static const RetroHitoPrimeraVez HITO_PRUEBA =
{
    "SELECT rival_nombre, fecha_hora FROM partido ORDER BY id", "jugaste contra", "ese rival", "T"
};

static void test_primera_vez_solo_dos_por_dia_y_con_su_nombre(void)
{
    partido("basura", 0, 0, 1, 5);
    partido("2025-06-18", 0, 0, 1, 5);
    partido("2024-06-17", 0, 0, 1, 5);
    partido("2024-05-18", 0, 0, 1, 5);
    partido("2024-06-18", 0, 0, 1, 5);
    partido("2023-06-18", 0, 0, 1, 5);
    partido("2022-06-18", 0, 0, 1, 5);
    entorno_sql("UPDATE partido SET rival_nombre = CASE id WHEN 5 THEN 'Boca' ELSE '' END");
    sin_restricciones("partido");
    entorno_sql("UPDATE partido SET rival_nombre = NULL WHERE id = 6");
    int n = 0;
    retro_cargar_hito_primera_vez(g_rec, &n, 8, HOY_DIA, HOY_MES, HOY_ANIO, &HITO_PRUEBA);
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_STRING("Primera vez que jugaste contra Boca.", g_rec[0].linea1);
    TEST_ASSERT_EQUAL_STRING("Primera vez que jugaste contra ese rival.", g_rec[1].linea1);
    TEST_ASSERT_EQUAL_INT(2023, g_rec[1].anio_evento);
    n = 0;
    retro_cargar_hito_primera_vez(g_rec, &n, 1, HOY_DIA, HOY_MES, HOY_ANIO, &HITO_PRUEBA);
    TEST_ASSERT_EQUAL_INT(1, n);
    n = 0;
    retro_cargar_hito_primera_vez(NULL, &n, 8, HOY_DIA, HOY_MES, HOY_ANIO, &HITO_PRUEBA);
    TEST_ASSERT_EQUAL_INT(0, n);
}

static int racha_en(int semana, int anio_actual)
{
    int n = 0;
    retro_cargar_hito_mejor_racha(g_rec, &n, 8, semana, anio_actual);
    return n;
}

static void test_la_mejor_racha_se_recuerda_en_su_semana(void)
{
    partido("2024-06-10", 0, 0, 1, 5);
    partido("2024-06-11", 0, 0, 1, 5);
    TEST_ASSERT_EQUAL_INT(0, racha_en(24, HOY_ANIO));
    partido("2024-06-12", 0, 0, 1, 5);
    partido("2024-07-01", 0, 0, 3, 5);
    partido("2024-07-02", 0, 0, 1, 5);
    TEST_ASSERT_EQUAL_INT(1, racha_en(24, HOY_ANIO));
    TEST_ASSERT_EQUAL_STRING("Esta semana de 2024 arrancaste tu mejor racha: 3 victorias seguidas "
                             "(10/06/2024 -> 12/06/2024).", g_rec[0].linea1);
    TEST_ASSERT_EQUAL_INT(0, racha_en(23, HOY_ANIO));
    TEST_ASSERT_EQUAL_INT(0, racha_en(24, 2024));
    g_falla = "mktime";
    TEST_ASSERT_EQUAL_INT(0, racha_en(-1, HOY_ANIO));
}

static void test_una_racha_sin_fechas_legibles_no_se_recuerda(void)
{
    for (int i = 0; i < 3; i++)
    {
        partido("ayer a la tarde", 0, 0, 1, 5);
    }
    TEST_ASSERT_EQUAL_INT(0, racha_en(24, HOY_ANIO));
    sin_restricciones("partido");
    entorno_sql("UPDATE partido SET fecha_hora = NULL");
    TEST_ASSERT_EQUAL_INT(0, racha_en(24, HOY_ANIO));
}

/* ---------------- pantallas retro ---------------- */

static int g_id;
static int g_otro;
static int g_cargado;
static RetroComparacionPartido g_comp;

static void pantalla_detalle(void)
{
    retro_mostrar_detalle_partido(g_id);
}

static void pantalla_comparar(void)
{
    retro_comparar_partidos(g_id, g_otro);
}

static void test_detalle_de_un_partido_que_no_se_puede_abrir(void)
{
    g_id = 99;
    ver(pantalla_detalle, "\n");
    TEST_ASSERT_TRUE(contiene("Partido no encontrado."));
    mock_base_fallar_sql("p.lo_mejor");
    ver(pantalla_detalle, "\n");
    TEST_ASSERT_TRUE(contiene("No se pudo abrir el detalle del partido."));
}

static void test_el_marcador_global_pide_los_dos_goles(void)
{
    partido("2024-06-18 10:00", 1, 0, 1, 7);
    partido("2023-06-18 10:00", 0, 0, 3, 5);
    g_id = 1;
    g_otro = 2;
    const char *sin_marcador[] =
    {
        "goles_equipo = -1, goles_rival = 1 WHERE id = 1", "goles_equipo = 1, goles_rival = -1 WHERE id = 1",
        "goles_equipo = -1, goles_rival = 1 WHERE id = 2", "goles_equipo = 1, goles_rival = -1 WHERE id = 2"
    };
    for (int i = 0; i < 4; i++)
    {
        char sql[200];
        entorno_sql("UPDATE partido SET goles_equipo = 0, goles_rival = 0");
        snprintf(sql, sizeof(sql), "UPDATE partido SET %s", sin_marcador[i]);
        entorno_sql(sql);
        ver(pantalla_comparar, "\n");
        TEST_ASSERT_TRUE(contiene("Goles: 1 vs 0 (delta -1)"));
        TEST_ASSERT_FALSE(contiene("Marcador global"));
    }
    entorno_sql("UPDATE partido SET goles_equipo = 0, goles_rival = 0");
    ver(pantalla_comparar, "\n");
    TEST_ASSERT_TRUE(contiene("Marcador global: 0-0 vs 0-0"));
    ver(pantalla_detalle, "\n");
    TEST_ASSERT_TRUE(contiene("Marcador global: 0 - 0"));
    entorno_sql("UPDATE partido SET goles_equipo = -1 WHERE id = 1");
    ver(pantalla_detalle, "\n");
    TEST_ASSERT_FALSE(contiene("Marcador global"));
    entorno_sql("UPDATE partido SET goles_equipo = 0, goles_rival = -1 WHERE id = 1");
    ver(pantalla_detalle, "\n");
    TEST_ASSERT_FALSE(contiene("Marcador global"));
}

static void test_no_se_compara_si_falta_un_partido(void)
{
    partido("2024-06-18 10:00", 1, 0, 1, 7);
    TEST_ASSERT_EQUAL_INT(0, retro_cargar_partido_para_comparacion(1, NULL));
    TEST_ASSERT_EQUAL_INT(0, retro_cargar_partido_para_comparacion(9, &g_comp));
    mock_base_fallar_sql("p.estado_animo");
    g_cargado = retro_cargar_partido_para_comparacion(1, &g_comp);
    TEST_ASSERT_EQUAL_INT(0, g_cargado);
    mock_base_fallar_sql(NULL);
    g_id = 1;
    g_otro = 9;
    ver(pantalla_comparar, "\n");
    TEST_ASSERT_TRUE(contiene("No se pudieron cargar ambos partidos"));
    TEST_ASSERT_FALSE(contiene("A) Partido"));
    g_id = 9;
    g_otro = 1;
    ver(pantalla_comparar, "\n");
    TEST_ASSERT_TRUE(contiene("No se pudieron cargar ambos partidos"));
}

static int g_mes;

static void pantalla_mes(void)
{
    retro_ver_recuerdos_mes(g_mes, HOY_ANIO);
}

static void test_recuerdos_del_mes(void)
{
    partido("0000-06-01", 0, 0, 1, 5);
    partido("2020-06-xx", 0, 0, 1, 5);
    g_mes = HOY_MES;
    ver(pantalla_mes, "\n");
    TEST_ASSERT_TRUE(contiene("No hay recuerdos registrados para junio"));
    partido("2024-06-01", 2, 0, 1, 5);
    ver(pantalla_mes, "\n");
    TEST_ASSERT_TRUE(contiene("[3] 01/06/2024 (hace 1 anios)"));
    TEST_ASSERT_TRUE(contiene("Rival: N/A | Cancha: Central"));
    TEST_ASSERT_TRUE(contiene("Camiseta: Titular"));
    TEST_ASSERT_FALSE(contiene("[1]"));
    TEST_ASSERT_FALSE(contiene("No hay recuerdos"));
    entorno_sql("PRAGMA foreign_keys=OFF; DELETE FROM cancha; DELETE FROM camiseta;"
                "UPDATE partido SET rival_nombre = 'Boca'");
    ver(pantalla_mes, "\n");
    TEST_ASSERT_TRUE(contiene("Rival: Boca | Cancha: N/A"));
    TEST_ASSERT_TRUE(contiene("Camiseta: N/A"));
    mock_base_fallar_sql("ORDER BY CASE");
    ver(pantalla_mes, "\n");
    TEST_ASSERT_TRUE(contiene("No se pudieron consultar recuerdos del mes."));
}

static RetroRecuerdo g_uno;

static void pantalla_recuerdo(void)
{
    retro_imprimir_recuerdo(&g_uno);
}

static void test_un_recuerdo_no_deja_renglones_vacios(void)
{
    retro_imprimir_recuerdo(NULL);
    g_uno = (RetroRecuerdo){.tipo = RETRO_RECUERDO_PARTIDO, .titulo = "T"};
    ver(pantalla_recuerdo, "");
    TEST_ASSERT_EQUAL_STRING("> T\n", salida_plana());
    g_uno = (RetroRecuerdo){.tipo = RETRO_RECUERDO_HITO, .titulo = "H", .anios_atras = 2};
    ver(pantalla_recuerdo, "");
    TEST_ASSERT_EQUAL_STRING("> H - fecha N/A (hace 2 anios)\n", salida_plana());
    g_uno = (RetroRecuerdo){.tipo = RETRO_RECUERDO_HITO, .titulo = "H", .anios_atras = 2,
                            .fecha_mostrar = "18/06/2023", .linea1 = "detalle"};
    ver(pantalla_recuerdo, "");
    TEST_ASSERT_EQUAL_STRING("> H - 18/06/2023 (hace 2 anios)\n  detalle\n", salida_plana());
}

static int g_opcion;

static void pantalla_menu_sin_extras(void)
{
    int idx[4] = {0, 0, -1, -1};
    int det[4] = {0};
    g_opcion = retro_mostrar_menu_hoy_y_leer_opcion(g_rec, idx, 2, HOY_MES, det, NULL, NULL);
}

static void pantalla_manejar(void)
{
    int idx[4] = {-1, -1, -1, -1};
    int det[4] = {1, 0, 0, 0};
    g_opcion = retro_manejar_detalle_hoy(1, g_rec, idx, 1, det);
}

static void test_el_menu_retro_solo_ofrece_lo_pedido(void)
{
    ver(pantalla_menu_sin_extras, "0\n");
    TEST_ASSERT_TRUE(contiene("[2] Ver detalle"));
    TEST_ASSERT_FALSE(contiene("Comparar"));
    TEST_ASSERT_FALSE(contiene("recuerdos de"));
    ver(pantalla_manejar, "");
    TEST_ASSERT_EQUAL_INT(0, g_opcion);
    TEST_ASSERT_FALSE(contiene("DETALLE"));
}

static void test_la_lista_retro_ofrece_cuatro_partidos_como_mucho(void)
{
    int idx[4];
    int det[4];
    memset(g_rec, 0, sizeof(g_rec));
    for (int i = 0; i < 5; i++)
    {
        g_rec[i].tipo = RETRO_RECUERDO_PARTIDO;
    }
    TEST_ASSERT_EQUAL_INT(4, retro_preparar_lista_menu_hoy(g_rec, 5, idx, det));
    TEST_ASSERT_EQUAL_INT(3, idx[3]);
}

/* ---------------- temporadas ---------------- */

static void test_temporadas_con_y_sin_partidos_o_datos(void)
{
    entorno_sql("INSERT INTO temporada(nombre, anio, fecha_inicio, fecha_fin) "
                "VALUES('Apertura', 2025, '2025-01-01', '2025-12-31')");
    partido("2025-03-01 10:00", 2, 1, 1, 8);
    ver(mostrar_estadisticas_temporada_visual, "\n");
    TEST_ASSERT_TRUE(contiene("1. Apertura (2025) [Planificada]"));
    TEST_ASSERT_TRUE(contiene("PJ:1 | G:2 | A:1 | V:1 E:0 D:0 | Rend:8.00"));
    sin_restricciones("temporada");
    entorno_sql("UPDATE temporada SET nombre = NULL, estado = NULL, fecha_inicio = NULL, "
                "fecha_fin = NULL");
    ver(mostrar_estadisticas_temporada_visual, "\n");
    TEST_ASSERT_TRUE(contiene("1. Temporada (2025) []"));
    TEST_ASSERT_TRUE(contiene("Periodo: ? al ?"));
    TEST_ASSERT_TRUE(contiene("Sin partidos registrados"));
}

static void test_la_mejor_racha_es_la_mas_larga(void)
{
    int resultados[] = {1, 1, 3, 1};
    char fecha[32];
    for (int i = 0; i < 4; i++)
    {
        snprintf(fecha, sizeof(fecha), "2025-01-%02d", i + 1);
        partido(fecha, 0, 0, resultados[i], 5);
    }
    TEST_ASSERT_EQUAL_INT(2, calcular_mejor_racha_victorias());
}

static void sin_texto(int columna, void (*pantalla)(void), const char *esperado)
{
    g_columna = columna;
    ver(pantalla, "\n");
    TEST_ASSERT_TRUE_MESSAGE(contiene(esperado), esperado);
}

static void test_un_texto_que_no_se_pudo_leer_se_reemplaza(void)
{
    partido("2024-06-18 10:00", 1, 0, 1, 7);
    entorno_sql("INSERT INTO carrera_partido_hito(partido_id, tipo_hito, nota) VALUES(1, 'Debut', 'n');"
                "INSERT INTO torneo(id, nombre, tiene_equipo_fijo, cantidad_equipos, tipo_torneo, "
                "formato_torneo) VALUES(1, 'Copa', 0, 2, 1, 1);"
                "INSERT INTO temporada(nombre, anio, fecha_inicio, fecha_fin) "
                "VALUES('Apertura', 2025, '2025-01-01', '2025-12-31');"
                "PRAGMA foreign_keys=OFF;"
                "INSERT INTO equipo_historial(equipo_id, torneo_id, posicion_final) VALUES(99, 1, 1)");
    g_mes = HOY_MES;
    g_texto = NULL;
    g_falla = "column_text";
    sin_texto(3, listar_partidos_hito, "Partido 1 | 2024-06-18 10:00 | Debut");
    TEST_ASSERT_FALSE(contiene("Nota:"));
    sin_texto(1, mostrar_timeline_carrera, "- N/A | Debut");
    sin_texto(2, mostrar_timeline_carrera, "| Evento");
    sin_texto(3, mostrar_timeline_carrera, "| Debut\r\n\r\n");
    sin_texto(2, mostrar_hall_of_fame_personal, "    Equipo: N/A");
    sin_texto(2, pantalla_mes, "Cancha: N/A");
    sin_texto(3, pantalla_mes, "Rival: N/A");
    sin_texto(8, pantalla_mes, "Camiseta: N/A");
    sin_texto(2, mostrar_estadisticas_temporada_visual, "[Sin estado]");
    int n = 0;
    g_columna = 9;
    TEST_ASSERT_TRUE(retro_cargar_partidos_hoy(g_rec, &n, 8, HOY_DIA, HOY_MES, HOY_ANIO));
    TEST_ASSERT_EQUAL_STRING("VICTORIA | Cancha: N/A", g_rec[0].linea2);
    n = 0;
    g_columna = 10;
    TEST_ASSERT_TRUE(retro_cargar_partidos_hoy(g_rec, &n, 8, HOY_DIA, HOY_MES, HOY_ANIO));
    TEST_ASSERT_EQUAL_STRING("Camiseta: N/A | Cansancio: 0/10", g_rec[0].linea4);
    /* Un partido de este anio no es un recuerdo. */
    n = 0;
    g_columna = 1;
    g_texto = "2025-06-18 10:00";
    TEST_ASSERT_TRUE(retro_cargar_partidos_hoy(g_rec, &n, 8, HOY_DIA, HOY_MES, HOY_ANIO));
    TEST_ASSERT_EQUAL_INT(0, n);
    sin_texto(1, pantalla_mes, "No hay recuerdos registrados para junio");
}

int main(void)
{
    if (!entorno_abrir("interno_carrera"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_la_racha_sigue_solo_mientras_dura);
    RUN_TEST(test_la_racha_se_muestra_segun_su_tipo);
    RUN_TEST(test_resumen_con_nombre_y_varios_anios);
    RUN_TEST(test_resumen_con_fechas_ilegibles_no_inventa_el_mejor_anio);
    RUN_TEST(test_resumen_si_los_partidos_desaparecen_no_divide_por_cero);
    RUN_TEST(test_identidad_sin_destino_no_hace_nada);
    RUN_TEST(test_identidad_toma_el_nombre_del_usuario);
    RUN_TEST(test_copiar_texto_respeta_el_lugar);
    RUN_TEST(test_una_ficha_con_huecos_conserva_los_valores_previos);
    RUN_TEST(test_la_salud_completa_solo_lo_que_falta);
    RUN_TEST(test_la_ficha_sin_pie_habil_dice_na);
    RUN_TEST(test_cada_etiqueta_tiene_su_limite);
    RUN_TEST(test_un_bajon_reciente_es_momentum_descendente);
    RUN_TEST(test_el_texto_del_momentum_cambia_pasado_el_margen);
    RUN_TEST(test_un_tipo_de_hito_vacio_queda_como_memorable);
    RUN_TEST(test_cancelar_no_marca_ni_borra_hitos);
    RUN_TEST(test_un_hito_que_no_se_puede_guardar_se_avisa);
    RUN_TEST(test_un_hito_con_huecos_se_lista_igual);
    RUN_TEST(test_la_timeline_marca_lo_que_no_tiene_fecha_ni_titulo);
    RUN_TEST(test_hall_of_fame_con_datos_sin_nombre);
    RUN_TEST(test_el_periodo_sin_partidos_es_na);
    RUN_TEST(test_un_resumen_que_no_se_arma_o_no_entra_se_avisa);
    RUN_TEST(test_un_historial_con_huecos_muestra_na);
    RUN_TEST(test_nombre_del_mes_y_fecha_de_hoy);
    RUN_TEST(test_leer_numeros_de_una_fecha);
    RUN_TEST(test_limites_de_una_fecha_valida);
    RUN_TEST(test_solo_se_asignan_los_datos_que_hay);
    RUN_TEST(test_formatos_de_fecha);
    RUN_TEST(test_una_semana_que_no_se_puede_calcular);
    RUN_TEST(test_un_hito_solo_entra_si_es_de_un_anio_anterior);
    RUN_TEST(test_el_marcador_se_muestra_solo_completo);
    RUN_TEST(test_los_partidos_de_hoy_respetan_el_tope_y_descartan_fechas_rotas);
    RUN_TEST(test_el_primer_partido_y_el_primer_gol_piden_el_mismo_dia);
    RUN_TEST(test_primera_vez_solo_dos_por_dia_y_con_su_nombre);
    RUN_TEST(test_la_mejor_racha_se_recuerda_en_su_semana);
    RUN_TEST(test_una_racha_sin_fechas_legibles_no_se_recuerda);
    RUN_TEST(test_detalle_de_un_partido_que_no_se_puede_abrir);
    RUN_TEST(test_el_marcador_global_pide_los_dos_goles);
    RUN_TEST(test_no_se_compara_si_falta_un_partido);
    RUN_TEST(test_recuerdos_del_mes);
    RUN_TEST(test_un_recuerdo_no_deja_renglones_vacios);
    RUN_TEST(test_el_menu_retro_solo_ofrece_lo_pedido);
    RUN_TEST(test_la_lista_retro_ofrece_cuatro_partidos_como_mucho);
    RUN_TEST(test_temporadas_con_y_sin_partidos_o_datos);
    RUN_TEST(test_la_mejor_racha_es_la_mas_larga);
    RUN_TEST(test_un_texto_que_no_se_pudo_leer_se_reemplaza);
    entorno_cerrar();
    return UNITY_END();
}
