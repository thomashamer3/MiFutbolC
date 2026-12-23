/*
 * Pruebas de integracion del modulo partido (partido.c).
 *
 * Cubre: opciones mostradas (dia, arbitraje), textos (WMO, estado de cancha,
 * arbitraje), parseo y calculo de dia desde la hora, solicitud de fecha/hora,
 * futbol y detalle de eventos, entidad_esta_activa, buscador por goles/tags/
 * asistencias, flujo completo de creacion (amistoso, torneo y cancha inline,
 * con cancelaciones y prerequisitos), siguiente id, racha reciente, transaccion
 * financiera (alta, sincronizacion, respaldo, delimitadores) y eliminacion
 * (por id, con gasto, todos por filtro, pregunta de gasto y flujo interactivo).
 *
 * SOSPECHA: buscar_partidos_generico: llama existe_id(campo, valor) con
 *   "camiseta_id"/"cancha_id" (nombre de columna) en vez del nombre de tabla
 *   (existe_id espera una tabla, como en el resto del modulo). Como esa tabla
 *   no existe, existe_id devuelve 0 y las busquedas por camiseta y por cancha
 *   siempre responden "no existe" sin mostrar partidos.
 */
#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "partido.h"
#include "partido_internal.h"
#include <stdio.h>
#include <string.h>

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

static void assert_contiene(const char *texto)
{
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(out);
    TEST_ASSERT_TRUE_MESSAGE(strstr(out, texto) != NULL, texto);
}

static void assert_no_contiene(const char *texto)
{
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(out);
    TEST_ASSERT_TRUE_MESSAGE(strstr(out, texto) == NULL, texto);
}

static char g_fecha_buf[64];
static int g_fecha_ret;
static void envoltorio_fecha(void)
{
    memset(g_fecha_buf, 0, sizeof(g_fecha_buf));
    g_fecha_ret = solicitar_fecha_hora_partido(g_fecha_buf, sizeof(g_fecha_buf));
}

static char g_futbol[32];
static int g_futbol_ret;
static void envoltorio_futbol(void)
{
    g_futbol_ret = solicitar_futbol_partido(g_futbol, sizeof(g_futbol), 1);
}

static char g_detalle[128];
static int g_detalle_modo;
static void envoltorio_detalle(void)
{
    pedir_detalle_evento(2, g_detalle_modo, g_detalle, sizeof(g_detalle));
}

static int g_pregunta_ret;
static void envoltorio_preguntar(void)
{
    g_pregunta_ret = partido_preguntar_borrar_gastos_por("cancha_id", 1);
}

static void sembrar_cancha_camiseta(void)
{
    entorno_sql("INSERT INTO cancha(id,nombre) VALUES(1,'C1')");
    entorno_sql("INSERT INTO camiseta(id,nombre) VALUES(1,'Cam1')");
}

static void test_opciones_y_textos(void)
{
    mono_guion(mostrar_opciones_dia_partido, "");
    assert_contiene("Madrugada");
    assert_contiene("Noche");
    mono_guion(mostrar_opciones_arbitraje_partido, "");
    assert_contiene("Muy malo");
    assert_contiene("Excelente");
    TEST_ASSERT_EQUAL_STRING("Despejado", wmo_code_to_text(0));
    TEST_ASSERT_EQUAL_STRING("Tormenta", wmo_code_to_text(95));
    TEST_ASSERT_EQUAL_STRING("Desconocido", wmo_code_to_text(999));
    TEST_ASSERT_EQUAL_STRING("Excelente", estado_cancha_to_text(1));
    TEST_ASSERT_EQUAL_STRING("Pesima", estado_cancha_to_text(5));
    TEST_ASSERT_EQUAL_STRING("No definido", estado_cancha_to_text(0));
    TEST_ASSERT_EQUAL_STRING("Muy malo", arbitraje_score_to_text(1));
    TEST_ASSERT_EQUAL_STRING("Excelente", arbitraje_score_to_text(5));
    TEST_ASSERT_EQUAL_STRING("N/A", arbitraje_score_to_text(6));
}

static void test_fechas_y_dia(void)
{
    int a = 0, m = 0, d = 0, h = 0, mi = 0;
    TEST_ASSERT_EQUAL_INT(1, partido_parsear_fecha_hora("2026-05-25 15:30", &a, &m, &d, &h, &mi));
    TEST_ASSERT_EQUAL_INT(15, h);
    TEST_ASSERT_EQUAL_INT(30, mi);
    TEST_ASSERT_EQUAL_INT(1, partido_parsear_fecha_hora("2026-03-01", &a, &m, &d, &h, &mi));
    TEST_ASSERT_EQUAL_INT(12, h);
    TEST_ASSERT_EQUAL_INT(1, partido_parsear_fecha_hora("25/05/2026", &a, &m, &d, &h, &mi));
    TEST_ASSERT_EQUAL_INT(2026, a);
    TEST_ASSERT_EQUAL_INT(0, partido_parsear_fecha_hora("invalida", &a, &m, &d, &h, &mi));
    TEST_ASSERT_EQUAL_INT(0, partido_parsear_fecha_hora(NULL, &a, &m, &d, &h, &mi));
    TEST_ASSERT_EQUAL_INT(0, partido_parsear_fecha_hora("2026-05-25", NULL, &m, &d, &h, &mi));
    int dia = -1;
    /* Invierno (mayo): tarde_fin=17, atardecer_fin=19 */
    TEST_ASSERT_EQUAL_INT(1, calcular_dia_desde_fecha_hora("2026-05-25 03:00", &dia));
    TEST_ASSERT_EQUAL_INT(1, dia);
    TEST_ASSERT_EQUAL_INT(1, calcular_dia_desde_fecha_hora("2026-05-25 10:00", &dia));
    TEST_ASSERT_EQUAL_INT(2, dia);
    TEST_ASSERT_EQUAL_INT(1, calcular_dia_desde_fecha_hora("2026-05-25 13:00", &dia));
    TEST_ASSERT_EQUAL_INT(3, dia);
    TEST_ASSERT_EQUAL_INT(1, calcular_dia_desde_fecha_hora("2026-05-25 16:00", &dia));
    TEST_ASSERT_EQUAL_INT(4, dia);
    TEST_ASSERT_EQUAL_INT(1, calcular_dia_desde_fecha_hora("2026-05-25 18:00", &dia));
    TEST_ASSERT_EQUAL_INT(5, dia);
    TEST_ASSERT_EQUAL_INT(1, calcular_dia_desde_fecha_hora("2026-05-25 21:00", &dia));
    TEST_ASSERT_EQUAL_INT(6, dia);
    /* Verano (enero): tarde_fin=19, atardecer_fin=21 */
    TEST_ASSERT_EQUAL_INT(1, calcular_dia_desde_fecha_hora("2026-01-15 16:00", &dia));
    TEST_ASSERT_EQUAL_INT(4, dia);
    TEST_ASSERT_EQUAL_INT(1, calcular_dia_desde_fecha_hora("2026-01-15 20:00", &dia));
    TEST_ASSERT_EQUAL_INT(5, dia);
    TEST_ASSERT_EQUAL_INT(1, calcular_dia_desde_fecha_hora("2026-01-15 22:00", &dia));
    TEST_ASSERT_EQUAL_INT(6, dia);
    /* Otono (marzo): tarde_fin=18, atardecer_fin=20 */
    TEST_ASSERT_EQUAL_INT(1, calcular_dia_desde_fecha_hora("2026-03-15 19:30", &dia));
    TEST_ASSERT_EQUAL_INT(5, dia);
    TEST_ASSERT_EQUAL_INT(0, calcular_dia_desde_fecha_hora("invalida", &dia));
    TEST_ASSERT_EQUAL_INT(0, calcular_dia_desde_fecha_hora(NULL, &dia));
    TEST_ASSERT_EQUAL_INT(0, calcular_dia_desde_fecha_hora("2026-05-25 15:00", NULL));
}

static void test_solicitar_fecha_futbol_detalle(void)
{
    /* Enter: fecha/hora actual en formato de almacenamiento */
    mono_guion(envoltorio_fecha, "\n");
    TEST_ASSERT_EQUAL_INT(1, g_fecha_ret);
    TEST_ASSERT_EQUAL_INT(16, (int)strlen(g_fecha_buf));
    TEST_ASSERT_EQUAL_INT(' ', (int)g_fecha_buf[10]);
    TEST_ASSERT_EQUAL_INT(':', (int)g_fecha_buf[13]);
    mono_guion(envoltorio_fecha, "25/05/2026 22:20\n");
    TEST_ASSERT_EQUAL_INT(1, g_fecha_ret);
    TEST_ASSERT_EQUAL_STRING("2026-05-25 22:20", g_fecha_buf);
    mono_guion(envoltorio_fecha, "basura\n25/05/2026 22:20\n");
    TEST_ASSERT_EQUAL_STRING("2026-05-25 22:20", g_fecha_buf);
    mono_guion(envoltorio_fecha, "");
    TEST_ASSERT_EQUAL_INT(0, g_fecha_ret);
    mono_guion(envoltorio_futbol, "2\n");
    TEST_ASSERT_EQUAL_INT(1, g_futbol_ret);
    TEST_ASSERT_EQUAL_STRING("Futbol 7", g_futbol);
    mono_guion(envoltorio_futbol, "9\n3\n");
    TEST_ASSERT_EQUAL_STRING("Futbol 8", g_futbol);
    mono_guion(envoltorio_futbol, "5\n");
    TEST_ASSERT_EQUAL_INT(0, g_futbol_ret);
    g_detalle_modo = 0;
    mono_guion(envoltorio_detalle, "1\n3\n");
    TEST_ASSERT_EQUAL_STRING("Derecha,Cabeza", g_detalle);
    mono_guion(envoltorio_detalle, "50\n\n2\n0\n");
    TEST_ASSERT_EQUAL_STRING("Izquierda", g_detalle);
    g_detalle_modo = 1;
    mono_guion(envoltorio_detalle, "2\n0\n");
    TEST_ASSERT_EQUAL_STRING("Pase filtrado", g_detalle);
}

static void test_entidad_activa(void)
{
    entorno_sql("INSERT INTO cancha(id,nombre,activa) VALUES(1,'C1',1)");
    entorno_sql("INSERT INTO cancha(id,nombre,activa) VALUES(2,'C2',0)");
    entorno_sql("INSERT INTO cancha(id,nombre) VALUES(3,'C3')");
    TEST_ASSERT_EQUAL_INT(1, entidad_esta_activa("cancha", 1));
    TEST_ASSERT_EQUAL_INT(0, entidad_esta_activa("cancha", 2));
    TEST_ASSERT_EQUAL_INT(1, entidad_esta_activa("cancha", 3));
    TEST_ASSERT_EQUAL_INT(0, entidad_esta_activa("cancha", 99));
    TEST_ASSERT_EQUAL_INT(0, entidad_esta_activa("tabla_inexistente", 1));
}

static void test_buscar_goles_tag_asistencias(void)
{
    sembrar_cancha_camiseta();
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado,tags) "
                "VALUES(1,1,'2026-05-25 15:00',3,0,1,1,'futbol,ofensivo')");
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado,tags) "
                "VALUES(2,1,'2026-05-26 15:00',1,5,1,1,'defensivo')");
    mono_guion(buscar_partidos, "2\n3\n\n0\n");
    assert_contiene("Partido: 1");
    assert_no_contiene("Partido: 2");
    mono_guion(buscar_partidos, "3\n5\n\n0\n");
    assert_contiene("Partido: 2");
    assert_no_contiene("Partido: 1");
    mono_guion(buscar_partidos, "5\nFUTBOL\n\n0\n");
    assert_contiene("Partido: 1");
    assert_no_contiene("Partido: 2");
    mono_guion(buscar_partidos, "5\n\n\n0\n");
    assert_contiene("Debe ingresar un tag");
}

static void test_crear_prerequisitos_cancelaciones(void)
{
    mono_guion(crear_partido, "\n");
    assert_contiene("no hay canchas");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    sembrar_cancha_camiseta();
    mono_guion(crear_partido, "0\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    mono_guion(crear_partido, "1\n0\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
}

static void test_crear_amistoso(void)
{
    sembrar_cancha_camiseta();
    entorno_sql("INSERT INTO botin(id,nombre,predeterminado) VALUES(1,'Bot1',1)");
    mono_guion(crear_partido,
        "1\n"                      /* modalidad Amistoso */
        "1\n"                      /* cancha */
        "2\n"                      /* estado de cancha */
        "1\n"                      /* futbol 5 */
        "1\n"                      /* goles */
        "n\n"                      /* sin detalle de goles */
        "1\n"                      /* asistencias */
        "n\n"                      /* sin detalle de asistencias */
        "0\n"                      /* goles en contra */
        "1\n"                      /* resultado victoria */
        "2\n"                      /* diferencia de gol */
        "-1\n"                     /* nueva camiseta */
        "Camiseta Nueva\n"
        "8\n5\n7\nBien\n1\n0\n0\n" /* rend..atajaste */
        "25/05/2026 15:00\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT cancha_id FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT camiseta_id FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT botin_id FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT resultado FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT diferencia_gol FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(8, (int)entorno_entero("SELECT rendimiento_general FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT precio FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(4, (int)entorno_entero("SELECT dia FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("2026-05-25 15:00",
                             entorno_texto("SELECT fecha_hora FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Bien",
                             entorno_texto("SELECT comentario_personal FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Camiseta Nueva",
                             entorno_texto("SELECT nombre FROM camiseta WHERE id=2"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento"));
}

static void test_crear_torneo(void)
{
    sembrar_cancha_camiseta();
    entorno_sql("INSERT INTO botin(id,nombre,predeterminado) VALUES(1,'Bot1',1)");
    mono_guion(crear_partido,
        "2\n"                        /* modalidad Torneo */
        "1\n"                        /* cancha */
        "3\n"                        /* estado de cancha -> Regular */
        "2\n"                        /* futbol 7 */
        "0\n"                        /* goles */
        "0\n"                        /* asistencias */
        "1\n"                        /* resultado victoria */
        "1\n"                        /* diferencia de gol */
        "1\n"                        /* camiseta */
        "6\n4\n9\nFormal\n2\n2500\n1\n" /* rend..atajaste */
        "25/05/2026 15:00\n"
        "Rival FC\n"                 /* rival */
        "2\n"                        /* tipo de rival: Torneo */
        "2\n"                        /* goles equipo */
        "1\n"                        /* goles rival */
        "Delantero\n"                /* posicion */
        "90\n"                       /* minutos */
        "7\n"                        /* intensidad */
        "1\n"                        /* dolor fisico */
        "2\n"                        /* tarjeta */
        "3\n"                        /* goles en contra */
        "4\n"                        /* arbitraje */
        "Bien\n"                     /* lo mejor */
        "Nada\n"                     /* que mejorar */
        "tag1\n"                     /* tags */
        "golazo\n"                   /* eventos clave */
        "8\n7\n6\n");                /* ratings */
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT tipo_partido FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Rival FC",
                             entorno_texto("SELECT rival_nombre FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Torneo",
                             entorno_texto("SELECT tipo_rival FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT goles_equipo FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT goles_rival FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Delantero",
                             entorno_texto("SELECT posicion_jugada FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(90, (int)entorno_entero("SELECT minutos_jugados FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(7, (int)entorno_entero("SELECT intensidad FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT dolor_fisico FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT tarjeta FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT goles_en_contra FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(4, (int)entorno_entero("SELECT arbitraje_score FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Bueno",
                             entorno_texto("SELECT arbitraje FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Bien",
                             entorno_texto("SELECT lo_mejor FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Nada",
                             entorno_texto("SELECT que_mejorar FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("tag1", entorno_texto("SELECT tags FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("golazo",
                             entorno_texto("SELECT eventos_clave FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(8, (int)entorno_entero("SELECT rating_tecnico FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(7, (int)entorno_entero("SELECT rating_fisico FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(6, (int)entorno_entero("SELECT rating_mental FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Regular",
                             entorno_texto("SELECT condicion_cancha FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Futbol 7",
                             entorno_texto("SELECT formato_partido FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(2500, (int)entorno_entero("SELECT precio FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento"));
    TEST_ASSERT_EQUAL_INT(2500, (int)entorno_entero("SELECT CAST(monto AS INTEGER) FROM financiamiento"));
    TEST_ASSERT_TRUE(partido_buscar_transaccion(1) > 0);
}

static void test_crear_cancha_inline(void)
{
    sembrar_cancha_camiseta();
    mono_guion(crear_partido,
        "1\n"                 /* modalidad Amistoso */
        "-1\n"                /* nueva cancha */
        "Cancha Nueva\n"
        "1\n"                 /* estado de cancha */
        "5\n");               /* futbol: cancelar */
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM cancha"));
    TEST_ASSERT_EQUAL_STRING("Cancha Nueva", entorno_texto("SELECT nombre FROM cancha WHERE id=2"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
}

static void test_siguiente_id_y_racha(void)
{
    TEST_ASSERT_EQUAL_INT(1, (int)partido_siguiente_id());
    sembrar_cancha_camiseta();
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado,tipo_partido) "
                "VALUES(1,1,'2026-01-01 10:00',0,0,1,1,1)");
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado,tipo_partido) "
                "VALUES(5,1,'2026-01-05 10:00',0,0,1,2,2)");
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado,tipo_partido) "
                "VALUES(2,1,'2026-01-02 10:00',0,0,1,3,1)");
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado,tipo_partido) "
                "VALUES(3,1,'2026-01-03 10:00',0,0,1,2,3)");   /* entrenamiento: no cuenta */
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado,tipo_partido) "
                "VALUES(4,1,'2026-01-04 10:00',0,0,1,0,1)");   /* resultado 0: no cuenta */
    TEST_ASSERT_EQUAL_INT(6, (int)partido_siguiente_id());
    entorno_sql("INSERT OR REPLACE INTO partido_id_secuencia(id,ultimo) VALUES(1,10)");
    TEST_ASSERT_EQUAL_INT(11, (int)partido_siguiente_id());
    int res[4] = {0, 0, 0, 0};
    TEST_ASSERT_EQUAL_INT(3, partido_racha_reciente(res, 3));
    TEST_ASSERT_EQUAL_INT(2, res[0]);
    TEST_ASSERT_EQUAL_INT(3, res[1]);
    TEST_ASSERT_EQUAL_INT(1, res[2]);
    TEST_ASSERT_EQUAL_INT(0, partido_racha_reciente(NULL, 3));
    TEST_ASSERT_EQUAL_INT(0, partido_racha_reciente(res, 0));
}

static void test_transaccion(void)
{
    long long tid;
    sembrar_cancha_camiseta();
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado,precio) "
                "VALUES(1,1,'2026-05-25 15:00',2,1,1,1,5000)");
    TEST_ASSERT_EQUAL_INT(0, (int)partido_buscar_transaccion(1));
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(1, 5000));
    TEST_ASSERT_EQUAL_INT(5000, (int)entorno_entero("SELECT CAST(monto AS INTEGER) FROM financiamiento"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento "
                           "WHERE item_especifico LIKE '(1 |Cancha:C1%'"));
    tid = partido_buscar_transaccion(1);
    TEST_ASSERT_TRUE(tid > 0);
    /* Actualizacion del monto */
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(1, 7000));
    TEST_ASSERT_EQUAL_INT(7000, (int)entorno_entero("SELECT CAST(monto AS INTEGER) FROM financiamiento"));
    TEST_ASSERT_EQUAL_INT((int)tid, (int)partido_buscar_transaccion(1));
    /* Precio 0: se borra la transaccion */
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(1, 0));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento"));
    TEST_ASSERT_EQUAL_INT(0, (int)partido_buscar_transaccion(1));
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(1, 0));
    /* Partido inexistente: respaldo "Partido ID: N (...)" */
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(99, 1000));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento "
                           "WHERE item_especifico = 'Partido ID: 99 (no encontrado)'"));
    /* El partido 9 no debe confundirse con el respaldo del 99 */
    TEST_ASSERT_EQUAL_INT(0, (int)partido_buscar_transaccion(9));
}

static void test_eliminar_id_y_dependencias(void)
{
    sembrar_cancha_camiseta();
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado) "
                "VALUES(1,1,'2026-05-25 15:00',0,0,1,1)");
    TEST_ASSERT_EQUAL_INT(0, partido_borrar_dependencias_por("nombre", 1));
    TEST_ASSERT_EQUAL_INT(0, partido_borrar_dependencias_por(NULL, 1));
    TEST_ASSERT_EQUAL_INT(1, partido_borrar_dependencias_por("id", 1));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(1, partido_eliminar_por_id(1));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(0, partido_eliminar_por_id(1));
    TEST_ASSERT_EQUAL_STRING("el partido no existe", partido_error_eliminar());
}

static void test_eliminar_con_transaccion_y_todos(void)
{
    entorno_sql("INSERT INTO cancha(id,nombre) VALUES(1,'C1')");
    entorno_sql("INSERT INTO cancha(id,nombre) VALUES(2,'C2')");
    entorno_sql("INSERT INTO camiseta(id,nombre) VALUES(1,'Cam1')");
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado) "
                "VALUES(1,1,'2026-05-25 15:00',0,0,1,1)");
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado) "
                "VALUES(2,1,'2026-05-26 15:00',0,0,1,1)");
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado) "
                "VALUES(3,2,'2026-05-27 15:00',0,0,1,1)");
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(1, 1000));
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(2, 2000));
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(3, 3000));
    /* Borra partido 1 y su gasto: quedan 2 gastos (partidos 2 y 3) */
    TEST_ASSERT_EQUAL_INT(1, partido_eliminar_con_transaccion(1, 1));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento"));
    /* Partido inexistente: falla y no toca nada */
    TEST_ASSERT_EQUAL_INT(0, partido_eliminar_con_transaccion(99, 1));
    TEST_ASSERT_EQUAL_STRING("el partido no existe", partido_error_eliminar());
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento"));
    /* Borra los partidos de la cancha 1 sin tocar Finanzas: quedan el partido 3
     * y los gastos de los partidos 2 y 3 (2 filas). */
    TEST_ASSERT_EQUAL_INT(1, partido_eliminar_todos_por("cancha_id", 1, 0));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido WHERE id=3"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento"));
    TEST_ASSERT_EQUAL_INT(1, partido_eliminar_todos_por("cancha_id", 99, 0));
    TEST_ASSERT_EQUAL_INT(0, partido_eliminar_todos_por("goles", 0, 0));
    TEST_ASSERT_EQUAL_STRING("columna de filtro invalida", partido_error_eliminar());
}

static void test_preguntar_gastos(void)
{
    sembrar_cancha_camiseta();
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado) "
                "VALUES(1,1,'2026-05-25 15:00',0,0,1,1)");
    g_pregunta_ret = -5;
    mono_guion(envoltorio_preguntar, "");
    TEST_ASSERT_EQUAL_INT(0, g_pregunta_ret);
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(1, 1000));
    mono_guion(envoltorio_preguntar, "s\n");
    TEST_ASSERT_EQUAL_INT(1, g_pregunta_ret);
    mono_guion(envoltorio_preguntar, "n\n");
    TEST_ASSERT_EQUAL_INT(0, g_pregunta_ret);
    TEST_ASSERT_EQUAL_INT(-1, partido_preguntar_borrar_gastos_por("nombre", 1));
}

static void test_eliminar_interactivo(void)
{
    /* Sin registros: mensaje + pausa */
    mono_guion(eliminar_partido, "\n");
    assert_contiene("partidos");
    sembrar_cancha_camiseta();
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado,precio) "
                "VALUES(1,1,'2026-05-25 15:00',0,0,1,1,3000)");
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,resultado,precio) "
                "VALUES(2,1,'2026-05-26 15:00',0,0,1,1,4000)");
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(1, 3000));
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(2, 4000));
    /* El listado paginado pide opcion: se sale con 0 y recien despues va el ID. */
    mono_guion(eliminar_partido, "0\n0\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    mono_guion(eliminar_partido, "0\n99\n\n");
    assert_contiene("no Existe");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    /* Borra el partido 1 pero conserva el gasto */
    mono_guion(eliminar_partido, "0\n1\ns\nn\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento"));
    /* Borra el partido 2 con su gasto */
    mono_guion(eliminar_partido, "0\n2\ns\ns\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento"));
}

int main(void)
{
    if (!entorno_abrir("partido_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_opciones_y_textos);
    RUN_TEST(test_fechas_y_dia);
    RUN_TEST(test_solicitar_fecha_futbol_detalle);
    RUN_TEST(test_entidad_activa);
    RUN_TEST(test_buscar_goles_tag_asistencias);
    RUN_TEST(test_crear_prerequisitos_cancelaciones);
    RUN_TEST(test_crear_amistoso);
    RUN_TEST(test_crear_torneo);
    RUN_TEST(test_crear_cancha_inline);
    RUN_TEST(test_siguiente_id_y_racha);
    RUN_TEST(test_transaccion);
    RUN_TEST(test_eliminar_id_y_dependencias);
    RUN_TEST(test_eliminar_con_transaccion_y_todos);
    RUN_TEST(test_preguntar_gastos);
    RUN_TEST(test_eliminar_interactivo);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
