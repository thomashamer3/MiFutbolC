/*
 * Limites que las pruebas de mutacion mostraron sin comprobar: que pasa justo en
 * el borde de cada rango, con listas que crecen y con el dato que falta.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "clima_diferido.h"
#include "db.h"
#include "export_ods.h"
#include "equipo.h"
#include "financiamiento.h"
#include "partido.h"
#include "partido_internal.h"
#include "recordatorios.h"
#include "settings.h"
#include "temporada.h"
#include "torneo.h"
#include "undo.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte')");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
}

void tearDown(void)
{
    char motivo[256] = "";
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void muestra(const char *texto)
{
    if (!strstr(mono_salida(), texto))
    {
        fprintf(stderr, "%s\n", mono_salida());
        TEST_FAIL_MESSAGE(texto);
    }
}

static void no_muestra(const char *texto)
{
    TEST_ASSERT_NULL_MESSAGE(strstr(mono_salida(), texto), texto);
}

/* Lee el archivo cuya ruta mostro la ultima exportacion. */
static char *leer_exportado(size_t *largo)
{
    static const char aviso[] = "Exportado a: ";
    char ruta[1200];
    const char *desde = strstr(mono_salida(), aviso);
    TEST_ASSERT_NOT_NULL(desde);
    desde += sizeof(aviso) - 1;
    snprintf(ruta, sizeof(ruta), "%.*s", (int)strcspn(desde, "\r\n"), desde);
    char *datos = entorno_leer(ruta, largo);
    TEST_ASSERT_NOT_NULL_MESSAGE(datos, ruta);
    remove(ruta);
    return datos;
}

/* ---- Partidos ---- */

static void listar(void)
{
    listar_partidos();
}

/* Sin el momento del dia guardado se calcula con la hora y el mes. */
static void test_momento_del_dia_segun_la_epoca(void)
{
    static const struct
    {
        const char *fecha;
        const char *momento;
    } casos[] =
    {
        {"2025-03-10 17:30", "Tarde"}, {"2025-03-10 18:00", "Atardecer"}, {"2025-03-10 20:00", "Noche"},
        {"2025-04-10 16:59", "Tarde"}, {"2025-04-10 17:00", "Atardecer"}, {"2025-04-10 19:00", "Noche"},
        {"2025-08-10 17:00", "Atardecer"}, {"2025-08-10 19:00", "Noche"},
        {"2025-09-10 17:30", "Tarde"}, {"2025-10-10 18:00", "Atardecer"},
        {"2025-11-10 18:30", "Tarde"}, {"2025-11-10 19:00", "Atardecer"}, {"2025-12-10 21:00", "Noche"},
        {"2025-01-10 05:59", "Madrugada"}, {"2025-01-10 06:00", "Manana"}, {"2025-01-10 11:59", "Manana"},
        {"2025-01-10 12:00", "Mediodia"}, {"2025-01-10 15:00", "Tarde"}
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        char sql[300];
        char linea[60];
        entorno_sql("DELETE FROM partido");
        snprintf(sql, sizeof(sql), "INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, goles, "
                 "asistencias, dia) VALUES(1, 1, 1, '%s', 0, 0, 0)", casos[i].fecha);
        entorno_sql(sql);
        mono_guion(listar, "\n\n");
        snprintf(linea, sizeof(linea), "Dia: %s", casos[i].momento);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(mono_salida(), linea), casos[i].fecha);
        /* El que se guardo a mano manda sobre la hora: 1 y 6 son los extremos. */
        entorno_sql("UPDATE partido SET dia = 6");
        mono_guion(listar, "\n\n");
        snprintf(linea, sizeof(linea), "Dia: %s", dia_to_text(6));
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(mono_salida(), linea), casos[i].fecha);
    }
}

static char g_detalle[200];

static void pedir_dos_goles(void)
{
    pedir_detalle_evento(2, 0, g_detalle, sizeof(g_detalle));
}

static void test_detalle_de_goles(void)
{
    mono_guion(pedir_dos_goles, "1\n2\n");
    muestra("(ninguno)");
    muestra("(1 de 2)");
    TEST_ASSERT_NOT_NULL(strchr(g_detalle, ','));
    mono_guion(pedir_dos_goles, "999\n\n-1\n\n0\n");
    TEST_ASSERT_EQUAL_STRING("", g_detalle);
    /* Sin eventos no se pregunta ni se borra lo que habia. */
    snprintf(g_detalle, sizeof(g_detalle), "antes");
    pedir_detalle_evento(0, 0, g_detalle, sizeof(g_detalle));
    TEST_ASSERT_EQUAL_STRING("antes", g_detalle);
}

static void test_borrar_partido_sin_gasto_no_pregunta_por_finanzas(void)
{
    entorno_sql("INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, goles, asistencias) "
                "VALUES(1, 1, 1, '2024-05-10 20:00', 0, 0)");
    mono_guion(eliminar_partido, "0\n1\ns\n\n");
    no_muestra("borrar el gasto");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM partido"));
}

/* ---- Equipos ---- */

static Equipo g_equipo;

static void ver_alineacion(void)
{
    imprimir_alineacion_equipo("LOCAL", &g_equipo);
}

static void test_alineacion_solo_con_sus_jugadores(void)
{
    memset(&g_equipo, 0, sizeof(g_equipo));
    snprintf(g_equipo.nombre, sizeof(g_equipo.nombre), "Uno");
    g_equipo.num_jugadores = 2;
    for (int i = 0; i < 3; i++)
    {
        snprintf(g_equipo.jugadores[i].nombre, sizeof(g_equipo.jugadores[i].nombre), "J%d", i);
        g_equipo.jugadores[i].numero = 10 + i;
    }
    g_equipo.jugadores[1].es_capitan = 1;
    mono_guion(ver_alineacion, "");
    muestra("10. J0");
    muestra("11. J1 (C)");
    no_muestra("J2");
}

/* ---- Temporadas ---- */

static void ver_temporada(void)
{
    mostrar_dashboard_temporada(1);
}

static void test_estado_y_torneos_de_una_temporada(void)
{
    static const char *estados[] = {"Planificada", "Activa", "Finalizada"};
    entorno_sql("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin) "
                "VALUES(1, 'T', 2025, '2025-01-01', '2025-12-31')");
    for (int i = 0; i < 3; i++)
    {
        char guion[40];
        snprintf(guion, sizeof(guion), "\n1\n4\n%d\n\n", i + 1);
        mono_guion(modificar_temporada, guion);
        TEST_ASSERT_EQUAL_STRING(estados[i], entorno_texto("SELECT estado FROM temporada"));
    }
    mono_guion(modificar_temporada, "\n1\n4\n4\n\n");
    TEST_ASSERT_EQUAL_STRING("Finalizada", entorno_texto("SELECT estado FROM temporada"));

    mono_guion(ver_temporada, "\n");
    muestra("torneos asociados a esta temporada");
    entorno_sql("INSERT INTO torneo(id, nombre, tiene_equipo_fijo, cantidad_equipos, tipo_torneo, "
                "formato_torneo) VALUES(1, 'Copa', 0, 3, 0, 0), (2, 'Liga', 0, 3, 0, 0)");
    entorno_sql("INSERT INTO torneo_temporada(torneo_id, temporada_id, orden_en_temporada) VALUES(1, 1, 1), (2, 1, 2)");
    mono_guion(ver_temporada, "\n");
    muestra("1. Copa");
    muestra("2. Liga");
    no_muestra("torneos asociados a esta temporada");
}

/* ---- Finanzas ---- */

static void gastar(int gastado, int limite)
{
    char sql[300];
    entorno_sql("DELETE FROM financiamiento");
    entorno_sql("DELETE FROM presupuesto_mensual");
    snprintf(sql, sizeof(sql), "INSERT INTO presupuesto_mensual(mes_anio, presupuesto_total, limite_gasto, "
             "alertas_habilitadas, fecha_creacion, fecha_modificacion) VALUES("
             "strftime('%%Y-%%m', 'now', 'localtime'), 100000, %d, 1, 'x', 'x')", limite);
    entorno_sql(sql);
    snprintf(sql, sizeof(sql), "INSERT INTO financiamiento(fecha, tipo, categoria, descripcion, monto) VALUES("
             "strftime('%%Y-%%m-01', 'now', 'localtime'), 1, 1, 'Gasto', %d)", gastado);
    entorno_sql(sql);
}

static void test_tipo_de_transaccion_en_los_bordes(void)
{
    gastar(100, 1000);
    entorno_sql("UPDATE financiamiento SET id = 1");
    static const struct
    {
        const char *opcion;
        int queda;
    } casos[] = {{"1", 0}, {"3", 0}, {"2", 1}, {"0", 1}};
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        char guion[60];
        snprintf(guion, sizeof(guion), "\n1\n2\n%s\n\n\n", casos[i].opcion);
        mono_guion(modificar_transaccion, guion);
        TEST_ASSERT_EQUAL_INT_MESSAGE(casos[i].queda, entorno_entero("SELECT tipo FROM financiamiento"),
                                      casos[i].opcion);
    }
}

static void test_avisos_del_presupuesto_en_cada_limite(void)
{
    gastar(8000, 10000);
    mono_guion(ver_estado_presupuesto, "\n\n");
    muestra("Uso del limite de gasto: 80.0%");
    no_muestra("mas del 80%");
    mono_guion(verificar_alertas_presupuesto, "\n\n");
    muestra("mas del 75%");

    gastar(8001, 10000);
    mono_guion(ver_estado_presupuesto, "\n\n");
    muestra("mas del 80%");

    gastar(7500, 10000);
    mono_guion(verificar_alertas_presupuesto, "\n\n");
    muestra("dentro de los limites");
    gastar(9000, 10000);
    mono_guion(verificar_alertas_presupuesto, "\n\n");
    muestra("mas del 75%");
    gastar(9001, 10000);
    mono_guion(verificar_alertas_presupuesto, "\n\n");
    muestra("cerca del limite");

    /* Gastar justo el limite todavia no es pasarse. */
    gastar(10000, 10000);
    mono_guion(verificar_alertas_presupuesto, "\n\n");
    muestra("cerca del limite");
    gastar(10001, 10000);
    mono_guion(verificar_alertas_presupuesto, "\n\n");
    no_muestra("cerca del limite");

    /* Sin limite no hay porcentaje que calcular. */
    gastar(0, 0);
    mono_guion(ver_estado_presupuesto, "\n\n");
    muestra("Uso del limite de gasto: 0.0%");
}

/* ---- Agenda ---- */

static void test_agenda_larga_y_en_orden(void)
{
    char ruta[1200];
    for (int i = 40; i >= 1; i--)
    {
        char sql[300];
        snprintf(sql, sizeof(sql), "INSERT INTO partido(cancha_id, camiseta_id, fecha_hora, goles, "
                 "asistencias, comentario_personal) VALUES(1, 1, '20%02d-06-15 %02d:00', 0, 0, 'P%02d.')",
                 60 + i % 20, i % 2 ? 9 : 21, i);
        entorno_sql(sql);
    }
    /* Un recordatorio con la fecha en el formato viejo entra en el medio. */
    const char *json = "[{\"id\":1,\"fecha\":\"01/01/2070 10:00\",\"nota\":\"Medio\",\"tematica\":\"T\","
                       "\"periodicidad\":0,\"fecha_fin\":\"\"}]";
    app_build_path(ruta, sizeof(ruta), get_data_dir(), "recordatorios.json");
    entorno_escribir(ruta, json, strlen(json));
    mono_guion(menu_recordatorios, "8\n\n0\n");
    const char *futuros = strstr(mono_salida(), "=== Agenda: Pr");
    TEST_ASSERT_NOT_NULL(futuros);
    char anterior[20] = "";
    int cuantos = 0;
    for (const char *p = futuros; (p = strstr(p, " | Partido - ")) != NULL; p++)
    {
        char fecha[20];
        snprintf(fecha, sizeof(fecha), "%.16s", p - 16);
        TEST_ASSERT_TRUE_MESSAGE(strcmp(anterior, fecha) <= 0, fecha);
        snprintf(anterior, sizeof(anterior), "%s", fecha);
        cuantos++;
    }
    TEST_ASSERT_EQUAL_INT(40, cuantos);
    const char *medio = strstr(futuros, "Medio");
    TEST_ASSERT_NOT_NULL(medio);
    TEST_ASSERT_TRUE(strstr(futuros, "2069-06-15") < medio);
    TEST_ASSERT_TRUE(strstr(futuros, "2070-06-15") > medio);
    remove(ruta);
}

/* ---- Clima ---- */

static void test_canchas_sin_coordenadas_utiles(void)
{
    static const struct
    {
        const char *lat;
        const char *lon;
        int sirve;
    } casos[] = {{"NULL", "NULL", 0}, {"-34.6", "NULL", 0}, {"NULL", "-58.4", 0}, {"0", "0", 0},
        {"0", "-58.4", 1}, {"-34.6", "0", 1}, {"-34.6", "-58.4", 1}
    };
    TEST_ASSERT_TRUE(clima_diferido_init());
    entorno_sql("INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, goles, asistencias) "
                "VALUES(1, 1, 1, '2024-05-10 20:00', 0, 0)");
    settings_get()->mode = MODE_ADVANCED;
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        char sql[200];
        snprintf(sql, sizeof(sql), "UPDATE cancha SET latitud = %s, longitud = %s", casos[i].lat, casos[i].lon);
        entorno_sql(sql);
        TEST_ASSERT_EQUAL_INT_MESSAGE(casos[i].sirve, clima_diferido_cancha_tiene_coordenadas(1), sql);
        /* Un partido cuya cancha no se puede ubicar deja de estar pendiente. */
        clima_diferido_finalizar();
        entorno_sql("DELETE FROM partido_clima_pendiente");
        entorno_sql("INSERT INTO partido_clima_pendiente(partido_id) VALUES(1)");
        TEST_ASSERT_EQUAL_INT_MESSAGE(casos[i].sirve ? 1 : 0, clima_diferido_test_buscar_siguiente(), sql);
    }
    TEST_ASSERT_EQUAL_INT(0, clima_diferido_cancha_tiene_coordenadas(99));
    clima_diferido_finalizar();
}

/* ---- Torneos ---- */

static void crear_torneo_con_equipos(void)
{
    entorno_sql("INSERT INTO torneo(id, nombre, tiene_equipo_fijo, cantidad_equipos, tipo_torneo, "
                "formato_torneo) VALUES(1, 'Copa', 0, 3, 0, 0)");
    entorno_sql("INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) VALUES"
                "(1, 'Uno', 0, 0, 1), (2, 'Dos', 0, 0, 1), (3, 'Tres', 0, 0, 1)");
    entorno_sql("INSERT INTO jugador(id, equipo_id, nombre, numero, posicion, es_capitan) VALUES"
                "(1, 1, 'Ana', 1, 0, 0), (2, 2, 'Beto', 1, 0, 0)");
}

static void ver_estado(void)
{
    estado_equipos(1);
}

static void ver_posiciones(void)
{
    ver_tabla_posiciones(1);
}

static void ver_proximos(void)
{
    mostrar_proximos_partidos(1, 0);
}

static void test_torneo_grupos_goles_y_pendientes(void)
{
    crear_torneo_con_equipos();
    mono_guion(ver_posiciones, "\n");
    muestra("posiciones registradas");
    mono_guion(ver_proximos, "\n");
    muestra("No hay partidos pendientes");

    entorno_sql("INSERT INTO partido_torneo(id, torneo_id, equipo1_id, equipo2_id, estado) "
                "VALUES(1, 1, 1, 2, 'Pendiente')");
    mono_guion(ver_proximos, "\n");
    no_muestra("No hay partidos pendientes");

    /* Cada equipo suma solo sus goles, y el que no hizo ninguno no cambia. */
    actualizar_estadisticas_jugadores(1, 1, 2, 0, 3);
    TEST_ASSERT_EQUAL_STRING("2:3", entorno_texto(
        "SELECT group_concat(jugador_id || ':' || goles) FROM jugador_estadisticas"));
    actualizar_estadisticas_jugadores(1, 1, 2, 2, 0);
    TEST_ASSERT_EQUAL_STRING("1:2,2:3", entorno_texto("SELECT group_concat(jugador_id || ':' || goles) "
                             "FROM (SELECT * FROM jugador_estadisticas ORDER BY jugador_id)"));

    /* El titulo de cada grupo sale una vez, y sin grupo no se cae. */
    entorno_sql("INSERT INTO equipo_fase(torneo_id, fase_id, equipo_id, grupo, posicion_en_grupo) VALUES"
                "(1, 1, 1, 'A', 1), (1, 1, 2, 'A', 2), (1, 1, 3, NULL, 1)");
    mono_guion(ver_estado, "\n");
    const char *grupo = strstr(mono_salida(), "--- Grupo A ---");
    TEST_ASSERT_NOT_NULL(grupo);
    TEST_ASSERT_NULL(strstr(grupo + 1, "--- Grupo"));
    muestra("Tres");
}

/* ---- Deshacer ---- */

static void test_historial_numerado_desde_el_ultimo(void)
{
    undo_registrar(UNDO_CREATE, "camiseta", 1, "Primera", NULL, "{\"id\":1}");
    undo_registrar(UNDO_CREATE, "camiseta", 2, "Segunda", NULL, "{\"id\":2}");
    mono_guion(undo_mostrar_historial, "\n");
    const char *uno = strstr(mono_salida(), "  1.");
    const char *dos = strstr(mono_salida(), "  2.");
    TEST_ASSERT_NOT_NULL(uno);
    TEST_ASSERT_NOT_NULL(dos);
    const char *segunda = strstr(uno, "Segunda");
    TEST_ASSERT_TRUE(segunda && segunda < dos);
    TEST_ASSERT_NOT_NULL(strstr(dos, "Primera"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "  3."));
    muestra("Total: 2 operacion(es)");
    mono_guion(undo_limpiar, "s\n\n");

    TEST_ASSERT_NULL(undo_tomar_snapshot(NULL, 1));
    TEST_ASSERT_NULL(undo_tomar_snapshot("camiseta", 0));
    TEST_ASSERT_NULL(undo_tomar_snapshot("camiseta", 99));
}

/* ---- Archivos ---- */

static void exportar_planilla(void)
{
    TEST_ASSERT_TRUE(exportar_camisetas_ods());
}

/* La hoja pasa varias veces los 64 KB con los que empieza el buffer. */
static void test_planilla_grande_y_con_fecha(void)
{
    char aguja[60];
    size_t largo = 0;
    entorno_sql("WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 3000) "
                "INSERT INTO camiseta(id, nombre) SELECT 100 + i, 'Camiseta numero ' || i || '.' FROM n");
    mono_guion(exportar_planilla, "\n");
    char *datos = leer_exportado(&largo);
    TEST_ASSERT_GREATER_THAN_INT(4 * 65536, (int)largo);
    int encontradas = 0;
    snprintf(aguja, sizeof(aguja), "Camiseta numero ");
    const size_t n = strlen(aguja);
    for (size_t i = 0; i + n < largo; i++)
    {
        encontradas += datos[i] == 'C' && memcmp(datos + i, aguja, n) == 0;
    }
    TEST_ASSERT_EQUAL_INT(3000, encontradas);

    /* Cabecera ZIP: la fecha va en los bytes 12 y 13, en formato DOS. */
    time_t ahora = time(NULL);
    struct tm hoy;
    (void)localtime_s(&hoy, &ahora);
    int fecha = (unsigned char)datos[12] | (unsigned char)datos[13] << 8;
    TEST_ASSERT_EQUAL_INT(hoy.tm_mday, fecha & 31);
    TEST_ASSERT_EQUAL_INT(hoy.tm_mon + 1, (fecha >> 5) & 15);
    TEST_ASSERT_EQUAL_INT(hoy.tm_year + 1900, (fecha >> 9) + 1980);
    free(datos);
}

static void test_menor_id_libre(void)
{
    TEST_ASSERT_EQUAL_INT(2, obtener_siguiente_id("camiseta"));
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(2, 'B'), (4, 'D')");
    TEST_ASSERT_EQUAL_INT(3, obtener_siguiente_id("camiseta"));
    entorno_sql("DELETE FROM camiseta WHERE id = 1");
    TEST_ASSERT_EQUAL_INT(1, obtener_siguiente_id("camiseta"));
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'A')");
    TEST_ASSERT_EQUAL_INT(1, obtener_siguiente_id("camiseta; DROP TABLE camiseta"));
    TEST_ASSERT_EQUAL_INT(1, obtener_siguiente_id(NULL));
}

static void test_ruta_de_imagen_con_datos_invalidos(void)
{
    char ruta[300] = "";
    entorno_sql("UPDATE camiseta SET imagen_ruta = 'roja.png'");
    TEST_ASSERT_TRUE(db_get_image_path_by_id("camiseta", 1, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("roja.png", ruta);
    entorno_sql("UPDATE camiseta SET id = 0");
    TEST_ASSERT_FALSE(db_get_image_path_by_id("camiseta", 0, ruta, sizeof(ruta)));
    TEST_ASSERT_FALSE(db_get_image_path_by_id("camiseta; DROP", 1, ruta, sizeof(ruta)));
    TEST_ASSERT_FALSE(db_get_image_path_by_id("", 1, ruta, sizeof(ruta)));
    TEST_ASSERT_FALSE(db_get_image_path_by_id("camiseta", 1, ruta, 0));
    mock_base_fallar_sql("imagen_ruta");
    TEST_ASSERT_FALSE(db_get_image_path_by_id("camiseta", 1, ruta, sizeof(ruta)));
}

int main(void)
{
    if (!entorno_abrir("casos_limite"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_momento_del_dia_segun_la_epoca);
    RUN_TEST(test_detalle_de_goles);
    RUN_TEST(test_borrar_partido_sin_gasto_no_pregunta_por_finanzas);
    RUN_TEST(test_alineacion_solo_con_sus_jugadores);
    RUN_TEST(test_estado_y_torneos_de_una_temporada);
    RUN_TEST(test_tipo_de_transaccion_en_los_bordes);
    RUN_TEST(test_menor_id_libre);
    RUN_TEST(test_avisos_del_presupuesto_en_cada_limite);
    RUN_TEST(test_agenda_larga_y_en_orden);
    RUN_TEST(test_canchas_sin_coordenadas_utiles);
    RUN_TEST(test_torneo_grupos_goles_y_pendientes);
    RUN_TEST(test_historial_numerado_desde_el_ultimo);
    RUN_TEST(test_planilla_grande_y_con_fecha);
    RUN_TEST(test_ruta_de_imagen_con_datos_invalidos);
    entorno_cerrar();
    return UNITY_END();
}
