/*
 * Tests de alta y gestion de equipos (equipo.c):
 * - nombres de posicion y tipo de futbol
 * - mostrar_equipo e imprimir_alineacion_equipo
 * - listar_equipos (activos, inactivos, vacio)
 * - crear_equipo: fijo y momentaneo, cancelaciones y nombre vacio
 * - modificar_equipo: nombre, tipo, asignacion, jugadores (nombre, numero, posicion, capitan,
 *   agregar, eliminar)
 * - eliminar_equipo y reactivar/desactivar equipo
 * - cargar_imagen_equipo / ver_imagen_equipo
 *
 * SOSPECHA: agregar_nuevo_jugador: solo corta en 11 jugadores; no valida el maximo segun
 *           tipo_futbol (permite exceder el cupo de Futbol 5/7/8).
 * SOSPECHA: handle_modify_player_name: acepta nombre vacio, a diferencia de
 *           agregar_nuevo_jugador que usa input_nombre_jugador.
 */

#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "equipo.h"
#include "db.h"
#include <stdio.h>
#include <string.h>

static Equipo g_equipo;

static void insertar_equipo(int id, const char *nombre, int tipo_futbol, int activa)
{
    char sql[400];
    snprintf(sql, sizeof(sql),
             "INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores, partido_id, activa) "
             "VALUES (%d, '%s', 0, %d, 0, -1, %d);",
             id, nombre, tipo_futbol, activa);
    entorno_sql(sql);
}

static void insertar_jugador(int equipo_id, const char *nombre, int numero, int pos, int cap)
{
    char sql[400];
    snprintf(sql, sizeof(sql),
             "INSERT INTO jugador (equipo_id, nombre, numero, posicion, es_capitan) "
             "VALUES (%d, '%s', %d, %d, %d);",
             equipo_id, nombre, numero, pos, cap);
    entorno_sql(sql);
}

static void envol_mostrar_equipo(void)
{
    mostrar_equipo(&g_equipo);
}

static void envol_alineacion(void)
{
    imprimir_alineacion_equipo("EQUIPO LOCAL", &g_equipo);
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    mock_sistema_reiniciar();
}

void tearDown(void)
{
}

static void test_nombres_posicion_y_tipo_futbol(void)
{
    TEST_ASSERT_EQUAL_STRING("Arquero", get_nombre_posicion(ARQUERO));
    TEST_ASSERT_EQUAL_STRING("Defensor", get_nombre_posicion(DEFENSOR));
    TEST_ASSERT_EQUAL_STRING("Mediocampista", get_nombre_posicion(MEDIOCAMPISTA));
    TEST_ASSERT_EQUAL_STRING("Delantero", get_nombre_posicion(DELANTERO));
    TEST_ASSERT_EQUAL_STRING("Desconocido", get_nombre_posicion(POSICION_INVALIDA));

    TEST_ASSERT_EQUAL_STRING("Futbol 5", get_nombre_tipo_futbol(FUTBOL_5));
    TEST_ASSERT_EQUAL_STRING("Futbol 7", get_nombre_tipo_futbol(FUTBOL_7));
    TEST_ASSERT_EQUAL_STRING("Futbol 8", get_nombre_tipo_futbol(FUTBOL_8));
    TEST_ASSERT_EQUAL_STRING("Futbol 11", get_nombre_tipo_futbol(FUTBOL_11));
    TEST_ASSERT_EQUAL_STRING("Desconocido", get_nombre_tipo_futbol(FUTBOL_INVALIDO));
}

static void test_imprimir_alineacion_incluye_capitan(void)
{
    memset(&g_equipo, 0, sizeof(g_equipo));
    snprintf(g_equipo.nombre, sizeof(g_equipo.nombre), "Los Pibes");
    g_equipo.num_jugadores = 2;
    snprintf(g_equipo.jugadores[0].nombre, sizeof(g_equipo.jugadores[0].nombre), "Pepe");
    g_equipo.jugadores[0].numero = 10;
    g_equipo.jugadores[0].es_capitan = 1;
    snprintf(g_equipo.jugadores[1].nombre, sizeof(g_equipo.jugadores[1].nombre), "Luis");
    g_equipo.jugadores[1].numero = 7;
    g_equipo.jugadores[1].es_capitan = 0;

    mono_guion(envol_alineacion, "");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "EQUIPO LOCAL (Los Pibes):"));
    TEST_ASSERT_NOT_NULL(strstr(out, "10. Pepe (C)"));
    TEST_ASSERT_NOT_NULL(strstr(out, "7. Luis"));
    TEST_ASSERT_NULL(strstr(out, "7. Luis (C)"));
}

static void test_mostrar_equipo_fijo_muestra_datos(void)
{
    memset(&g_equipo, 0, sizeof(g_equipo));
    snprintf(g_equipo.nombre, sizeof(g_equipo.nombre), "Los Pibes");
    g_equipo.tipo = FIJO;
    g_equipo.tipo_futbol = FUTBOL_7;
    g_equipo.num_jugadores = 2;
    g_equipo.partido_id = -1;
    snprintf(g_equipo.jugadores[0].nombre, sizeof(g_equipo.jugadores[0].nombre), "Pepe");
    g_equipo.jugadores[0].numero = 10;
    g_equipo.jugadores[0].posicion = ARQUERO;
    g_equipo.jugadores[0].es_capitan = 1;
    snprintf(g_equipo.jugadores[1].nombre, sizeof(g_equipo.jugadores[1].nombre), "Luis");
    g_equipo.jugadores[1].numero = 7;
    g_equipo.jugadores[1].posicion = DELANTERO;

    mono_guion(envol_mostrar_equipo, "");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Nombre: Los Pibes"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Tipo: Fijo"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Tipo de Futbol: Futbol 7"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Asignado a Partido: No"));
    TEST_ASSERT_NOT_NULL(strstr(out, "1. Pepe (Numero: 10, Posicion: Arquero) [CAPITAN]"));
    TEST_ASSERT_NOT_NULL(strstr(out, "2. Luis (Numero: 7, Posicion: Delantero)"));
}

static void test_listar_equipos_muestra_activos_y_oculta_inactivos(void)
{
    insertar_equipo(1, "Activo FC", 0, 1);
    insertar_equipo(2, "Oculto FC", 0, 0);

    mono_guion(listar_equipos, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Activo FC"));
    TEST_ASSERT_NULL(strstr(out, "Oculto FC"));
    TEST_ASSERT_NOT_NULL(strstr(out, "ID: 1"));
}

static void test_listar_equipos_vacio_muestra_mensaje(void)
{
    mono_guion(listar_equipos, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "equipos registrados"));
}

static void test_crear_equipo_fijo_guarda_equipo_y_jugadores(void)
{
    const char *lineas =
        "1\n"          /* menu: Fijo */
        "1\n"          /* tipo: Futbol 5 */
        "Mi Equipo\n"  /* nombre */
        "P1\n1\n2\n"
        "P2\n2\n2\n"
        "P3\n3\n2\n"
        "P4\n4\n2\n"
        "P5\n5\n2\n"
        "2\n"          /* capitan: P2 (indice 1) */
        "n\n"          /* carga imagen: no */
        "n\n"          /* asignar partido: no */
        "0\n";         /* salir menu */

    mono_guion(crear_equipo, lineas);

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM equipo;"));
    TEST_ASSERT_EQUAL_STRING("Mi Equipo", entorno_texto("SELECT nombre FROM equipo WHERE id=1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tipo FROM equipo WHERE id=1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tipo_futbol FROM equipo WHERE id=1;"));
    TEST_ASSERT_EQUAL_INT(5, (int)entorno_entero("SELECT num_jugadores FROM equipo WHERE id=1;"));
    TEST_ASSERT_EQUAL_INT(-1, (int)entorno_entero("SELECT partido_id FROM equipo WHERE id=1;"));
    TEST_ASSERT_EQUAL_INT(5, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id=1;"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero(
                             "SELECT numero FROM jugador WHERE equipo_id=1 AND es_capitan=1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                             "SELECT COUNT(*) FROM jugador WHERE equipo_id=1 AND es_capitan=1;"));
}

static void test_crear_equipo_fijo_nombre_vacio_reintenta(void)
{
    const char *lineas =
        "1\n"          /* menu: Fijo */
        "1\n"          /* tipo: Futbol 5 */
        "   \n"        /* nombre vacio tras trim */
        "Mi Equipo\n"
        "P1\n1\n2\n"
        "P2\n2\n2\n"
        "P3\n3\n2\n"
        "P4\n4\n2\n"
        "P5\n5\n2\n"
        "1\n"          /* capitan: P1 */
        "n\nn\n"
        "0\n";

    mono_guion(crear_equipo, lineas);

    TEST_ASSERT_EQUAL_STRING("Mi Equipo", entorno_texto("SELECT nombre FROM equipo WHERE id=1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                             "SELECT numero FROM jugador WHERE equipo_id=1 AND es_capitan=1;"));
}

static void test_crear_equipo_cancelar_o_tipo_invalido_no_guarda(void)
{
    mono_guion(crear_equipo, "1\n5\n0\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo;"));

    mono_guion(crear_equipo, "1\n9\n\n0\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM jugador;"));
}

static void test_crear_equipo_momentaneo_no_guarda(void)
{
    const char *lineas =
        "2\n"           /* menu: Momentaneo */
        "1\n"           /* Un solo equipo */
        "1\n"           /* tipo: Futbol 5 */
        "Temp FC\n"
        "J1\n2\n"
        "J2\n2\n"
        "J3\n2\n"
        "J4\n2\n"
        "J5\n2\n"
        "1\n"           /* capitan: J1 */
        "5\n"           /* finalizar gestion */
        "\n"            /* pausa final */
        "0\n"           /* salir menu momentaneo */
        "0\n";          /* salir menu crear */

    mono_guion(crear_equipo, lineas);
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Temp FC"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Este equipo es momentaneo y no se guardara."));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM jugador;"));
}

static void test_modificar_equipo_nombre_actualiza(void)
{
    insertar_equipo(1, "Viejo", 0, 1);

    mono_guion(modificar_equipo, "1\n1\nNuevo\n\n");

    TEST_ASSERT_EQUAL_STRING("Nuevo", entorno_texto("SELECT nombre FROM equipo WHERE id=1;"));
}

static void test_modificar_equipo_nombre_vacio_reintenta(void)
{
    insertar_equipo(1, "Viejo", 0, 1);

    mono_guion(modificar_equipo, "1\n1\n   \nNuevo\n\n");

    TEST_ASSERT_EQUAL_STRING("Nuevo", entorno_texto("SELECT nombre FROM equipo WHERE id=1;"));
}

static void test_modificar_equipo_tipo_futbol_actualiza(void)
{
    insertar_equipo(1, "Equipo", 0, 1);

    mono_guion(modificar_equipo, "1\n2\n4\n\n");

    /* opcion 4 del menu -> FUTBOL_11 (enum 3) */
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT tipo_futbol FROM equipo WHERE id=1;"));
}

static void test_modificar_equipo_tipo_invalido_no_cambia(void)
{
    insertar_equipo(1, "Equipo", 0, 1);

    mono_guion(modificar_equipo, "1\n2\n9\n\n\n");

    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tipo_futbol FROM equipo WHERE id=1;"));
}

static void test_modificar_equipo_remover_asignacion_partido(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    entorno_sql("UPDATE equipo SET partido_id = 5 WHERE id = 1;");

    mono_guion(modificar_equipo, "1\n3\nn\n\n");

    TEST_ASSERT_EQUAL_INT(-1, (int)entorno_entero("SELECT partido_id FROM equipo WHERE id=1;"));
}

static void test_modificar_equipo_id_inexistente(void)
{
    insertar_equipo(1, "Equipo", 0, 1);

    mono_guion(modificar_equipo, "99\n\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "ID de equipo invalido."));
}

static void test_modificar_equipo_cancelar_id_cero(void)
{
    insertar_equipo(1, "Equipo", 0, 1);

    mono_guion(modificar_equipo, "0\n");
    const char *out = mono_salida();

    TEST_ASSERT_NULL(strstr(out, "Seleccione que desea modificar"));
    TEST_ASSERT_EQUAL_STRING("Equipo", entorno_texto("SELECT nombre FROM equipo WHERE id=1;"));
}

static void test_modificar_equipo_jugador_cambia_nombre(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 0);

    mono_guion(modificar_equipo, "1\n4\n1\n10\n1\nPepito\n\n\n");

    TEST_ASSERT_EQUAL_STRING("Pepito", entorno_texto(
                                 "SELECT nombre FROM jugador WHERE equipo_id=1 AND numero=10;"));
}

static void test_modificar_equipo_jugador_numero_repetido_no_cambia(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 0);
    insertar_jugador(1, "Luis", 7, 1, 0);

    mono_guion(modificar_equipo, "1\n4\n1\n10\n2\n7\n\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                             "SELECT COUNT(*) FROM jugador WHERE equipo_id=1 AND numero=10;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
                             "SELECT COUNT(*) FROM jugador WHERE equipo_id=1 AND numero=9;"));
}

static void test_modificar_equipo_jugador_numero_valido(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 0);

    mono_guion(modificar_equipo, "1\n4\n1\n10\n2\n9\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                             "SELECT COUNT(*) FROM jugador WHERE equipo_id=1 AND numero=9;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
                             "SELECT COUNT(*) FROM jugador WHERE equipo_id=1 AND numero=10;"));
}

static void test_modificar_equipo_jugador_cambia_posicion(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 0); /* DEFENSOR */

    mono_guion(modificar_equipo, "1\n4\n1\n10\n3\n1\n\n\n");

    /* opcion 1 -> ARQUERO (enum 0) */
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
                             "SELECT posicion FROM jugador WHERE equipo_id=1 AND numero=10;"));
}

static void test_modificar_equipo_jugador_arquero_duplicado(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Arqui", 10, 0, 0); /* ARQUERO */
    insertar_jugador(1, "Defe", 7, 1, 0);   /* DEFENSOR */

    mono_guion(modificar_equipo, "1\n4\n1\n7\n3\n1\n\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                             "SELECT posicion FROM jugador WHERE equipo_id=1 AND numero=7;"));
}

static void test_modificar_equipo_jugador_toggle_capitan(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 0);

    mono_guion(modificar_equipo, "1\n4\n1\n10\n4\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                             "SELECT es_capitan FROM jugador WHERE equipo_id=1 AND numero=10;"));
}

static void test_modificar_equipo_agregar_jugador(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 0);

    mono_guion(modificar_equipo, "1\n4\n2\nNuevo\n7\n3\n\n");

    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id=1;"));
    TEST_ASSERT_EQUAL_STRING("Nuevo", entorno_texto(
                                 "SELECT nombre FROM jugador WHERE equipo_id=1 AND numero=7;"));
    /* opcion 3 -> MEDIOCAMPISTA (enum 2) */
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero(
                             "SELECT posicion FROM jugador WHERE equipo_id=1 AND numero=7;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
                             "SELECT es_capitan FROM jugador WHERE equipo_id=1 AND numero=7;"));
}

static void test_modificar_equipo_agregar_jugador_numero_repetido_reintenta(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 0);

    mono_guion(modificar_equipo, "1\n4\n2\nNuevo\n10\n7\n3\n\n");

    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id=1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                             "SELECT COUNT(*) FROM jugador WHERE equipo_id=1 AND numero=7;"));
}

static void test_modificar_equipo_eliminar_jugador_confirmado(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 0);
    insertar_jugador(1, "Luis", 7, 1, 0);

    mono_guion(modificar_equipo, "1\n4\n3\n10\ns\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id=1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
                             "SELECT COUNT(*) FROM jugador WHERE equipo_id=1 AND numero=10;"));
}

static void test_modificar_equipo_eliminar_jugador_cancelado(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 0);
    insertar_jugador(1, "Luis", 7, 1, 0);

    mono_guion(modificar_equipo, "1\n4\n3\n10\nn\n\n\n");

    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id=1;"));
}

static void test_modificar_equipo_cambiar_capitan(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 1);
    insertar_jugador(1, "Luis", 7, 1, 0);

    mono_guion(modificar_equipo, "1\n4\n4\n7\n\n");

    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
                             "SELECT es_capitan FROM jugador WHERE equipo_id=1 AND numero=10;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                             "SELECT es_capitan FROM jugador WHERE equipo_id=1 AND numero=7;"));
}

static void test_modificar_equipo_cambiar_capitan_inexistente(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 1);
    insertar_jugador(1, "Luis", 7, 1, 0);

    mono_guion(modificar_equipo, "1\n4\n4\n99\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                             "SELECT es_capitan FROM jugador WHERE equipo_id=1 AND numero=10;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
                             "SELECT es_capitan FROM jugador WHERE equipo_id=1 AND numero=7;"));
}

static void test_eliminar_equipo_confirmado_borra_jugadores(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 0);
    insertar_jugador(1, "Luis", 7, 1, 0);

    mono_guion(eliminar_equipo, "1\ns\n\n");

    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM jugador;"));
}

static void test_eliminar_equipo_cancelado_no_borra(void)
{
    insertar_equipo(1, "Equipo", 0, 1);
    insertar_jugador(1, "Pepe", 10, 1, 0);

    mono_guion(eliminar_equipo, "1\nn\n\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Eliminacion cancelada."));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM equipo;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador;"));
}

static void test_eliminar_equipo_id_cero_cancela(void)
{
    insertar_equipo(1, "Equipo", 0, 1);

    mono_guion(eliminar_equipo, "0\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM equipo;"));
}

static void test_reactivar_equipo_desactiva(void)
{
    insertar_equipo(1, "Equipo", 0, 1);

    mono_guion(menu_equipos, "7\n1\ns\n\n0\n");

    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT activa FROM equipo WHERE id=1;"));
}

static void test_reactivar_equipo_reactiva(void)
{
    insertar_equipo(1, "Equipo", 0, 0);

    mono_guion(menu_equipos, "7\n1\ns\n\n0\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT activa FROM equipo WHERE id=1;"));
}

static void test_reactivar_equipo_cancelado_mantiene(void)
{
    insertar_equipo(1, "Equipo", 0, 1);

    mono_guion(menu_equipos, "7\n1\nn\n\n0\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Operacion cancelada."));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT activa FROM equipo WHERE id=1;"));
}

static void test_cargar_imagen_sin_equipos_muestra_mensaje(void)
{
    mono_guion(cargar_imagen_equipo, "\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "equipos"));
}

static void test_cargar_imagen_id_inexistente(void)
{
    insertar_equipo(1, "Equipo", 0, 1);

    mono_guion(cargar_imagen_equipo, "\n99\n\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "ID inexistente."));
}

static void test_cargar_imagen_cancelar_con_cero(void)
{
    insertar_equipo(1, "Con Nombre", 0, 1);

    mono_guion(cargar_imagen_equipo, "\n0\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Con Nombre"));
    TEST_ASSERT_NULL(strstr(out, "ID inexistente."));
}

static void test_ver_imagen_sin_ruta_muestra_mensaje(void)
{
    insertar_equipo(1, "Equipo", 0, 1);

    mono_guion(ver_imagen_equipo, "\n1\n\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "No se encontro imagen cargada para ese equipo."));
}

static void test_ver_imagen_archivo_presente_abre(void)
{
    char ruta[600];
    snprintf(ruta, sizeof(ruta), "%s/foto.jpg", get_images_dir());
    entorno_escribir(ruta, "x", 1);

    entorno_sql("INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores, partido_id, "
                "activa, imagen_ruta) VALUES (1, 'Con Foto', 0, 0, 0, -1, 1, 'foto.jpg');");

    mock_sistema.bloquear = 1;
    mock_sistema.abrir_ok = 1;

    mono_guion(ver_imagen_equipo, "\n1\n\n");
    const char *out = mono_salida();

    TEST_ASSERT_NOT_NULL(strstr(out, "Abriendo imagen..."));
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.abiertos);
}

int main(void)
{
    if (!entorno_abrir("equipo_alta")) return 1;
    UNITY_BEGIN();
    RUN_TEST(test_nombres_posicion_y_tipo_futbol);
    RUN_TEST(test_imprimir_alineacion_incluye_capitan);
    RUN_TEST(test_mostrar_equipo_fijo_muestra_datos);
    RUN_TEST(test_listar_equipos_muestra_activos_y_oculta_inactivos);
    RUN_TEST(test_listar_equipos_vacio_muestra_mensaje);
    RUN_TEST(test_crear_equipo_fijo_guarda_equipo_y_jugadores);
    RUN_TEST(test_crear_equipo_fijo_nombre_vacio_reintenta);
    RUN_TEST(test_crear_equipo_cancelar_o_tipo_invalido_no_guarda);
    RUN_TEST(test_crear_equipo_momentaneo_no_guarda);
    RUN_TEST(test_modificar_equipo_nombre_actualiza);
    RUN_TEST(test_modificar_equipo_nombre_vacio_reintenta);
    RUN_TEST(test_modificar_equipo_tipo_futbol_actualiza);
    RUN_TEST(test_modificar_equipo_tipo_invalido_no_cambia);
    RUN_TEST(test_modificar_equipo_remover_asignacion_partido);
    RUN_TEST(test_modificar_equipo_id_inexistente);
    RUN_TEST(test_modificar_equipo_cancelar_id_cero);
    RUN_TEST(test_modificar_equipo_jugador_cambia_nombre);
    RUN_TEST(test_modificar_equipo_jugador_numero_repetido_no_cambia);
    RUN_TEST(test_modificar_equipo_jugador_numero_valido);
    RUN_TEST(test_modificar_equipo_jugador_cambia_posicion);
    RUN_TEST(test_modificar_equipo_jugador_arquero_duplicado);
    RUN_TEST(test_modificar_equipo_jugador_toggle_capitan);
    RUN_TEST(test_modificar_equipo_agregar_jugador);
    RUN_TEST(test_modificar_equipo_agregar_jugador_numero_repetido_reintenta);
    RUN_TEST(test_modificar_equipo_eliminar_jugador_confirmado);
    RUN_TEST(test_modificar_equipo_eliminar_jugador_cancelado);
    RUN_TEST(test_modificar_equipo_cambiar_capitan);
    RUN_TEST(test_modificar_equipo_cambiar_capitan_inexistente);
    RUN_TEST(test_eliminar_equipo_confirmado_borra_jugadores);
    RUN_TEST(test_eliminar_equipo_cancelado_no_borra);
    RUN_TEST(test_eliminar_equipo_id_cero_cancela);
    RUN_TEST(test_reactivar_equipo_desactiva);
    RUN_TEST(test_reactivar_equipo_reactiva);
    RUN_TEST(test_reactivar_equipo_cancelado_mantiene);
    RUN_TEST(test_cargar_imagen_sin_equipos_muestra_mensaje);
    RUN_TEST(test_cargar_imagen_id_inexistente);
    RUN_TEST(test_cargar_imagen_cancelar_con_cero);
    RUN_TEST(test_ver_imagen_sin_ruta_muestra_mensaje);
    RUN_TEST(test_ver_imagen_archivo_presente_abre);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
