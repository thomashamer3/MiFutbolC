/*
 * Tests de equipo.c - gestion persistente de equipos: listar, modificar
 * (nombre, tipo de futbol, asignacion a partido, jugadores y capitan) y eliminar,
 * mas las funciones de presentacion (mostrar_equipo, imprimir_alineacion_equipo,
 * get_nombre_posicion, get_nombre_tipo_futbol).
 *
 * Las funciones static (handle_modify_*, agregar_nuevo_jugador,
 * eliminar_jugador_existente, modificar_jugador_existente, cambiar_capitan_equipo,
 * assign_team_to_party) se alcanzan a traves de modificar_equipo().
 *
 * SOSPECHA: handle_modify_player_name: guarda el nombre sin validar que no este vacio.
 * SOSPECHA: handle_modify_player_number: numero_repetido(..., -1) tambien compara contra
 *           el propio jugador, por lo que rechaza ponerle el mismo numero que ya tiene.
 * SOSPECHA: handle_toggle_player_captain: invierte el bit sin limpiar los demas, el equipo
 *           puede quedar con dos capitanes.
 * SOSPECHA: handle_modify_players: carga jugadores en arrays de 11 sin verificar cuantas
 *           filas devuelve la consulta (desborda si el equipo tiene mas de 11).
 */

#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "equipo.h"
#include <stdio.h>
#include <string.h>

static Equipo g_equipo;

static void sembrar_equipo(int id, const char *nombre, int tipo_futbol, int num_jugadores,
                           int activa)
{
    char sql[400];
    snprintf(sql, sizeof(sql),
             "INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores, partido_id, activa) "
             "VALUES (%d, '%s', 0, %d, %d, -1, %d);",
             id, nombre, tipo_futbol, num_jugadores, activa);
    entorno_sql(sql);
}

static void sembrar_jugador(int equipo_id, int numero, const char *nombre, int posicion,
                            int capitan)
{
    char sql[400];
    snprintf(sql, sizeof(sql),
             "INSERT INTO jugador (equipo_id, nombre, numero, posicion, es_capitan) "
             "VALUES (%d, '%s', %d, %d, %d);",
             equipo_id, nombre, numero, posicion, capitan);
    entorno_sql(sql);
}

static void sembrar_partido(int id)
{
    char sql[400];
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha Test');");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Azul');");
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
             "VALUES (%d, 1, '2024-05-01 20:00', 2, 1, 1);", id);
    entorno_sql(sql);
}

static void armar_equipo_demo(void)
{
    memset(&g_equipo, 0, sizeof(g_equipo));
    g_equipo.id = 1;
    snprintf(g_equipo.nombre, sizeof(g_equipo.nombre), "Los Pibes");
    g_equipo.tipo = FIJO;
    g_equipo.tipo_futbol = FUTBOL_5;
    g_equipo.num_jugadores = 2;
    g_equipo.partido_id = -1;

    snprintf(g_equipo.jugadores[0].nombre, sizeof(g_equipo.jugadores[0].nombre), "Ana");
    g_equipo.jugadores[0].numero = 7;
    g_equipo.jugadores[0].posicion = DEFENSOR;
    g_equipo.jugadores[0].es_capitan = 0;

    snprintf(g_equipo.jugadores[1].nombre, sizeof(g_equipo.jugadores[1].nombre), "Beto");
    g_equipo.jugadores[1].numero = 9;
    g_equipo.jugadores[1].posicion = ARQUERO;
    g_equipo.jugadores[1].es_capitan = 1;
}

static void envolver_mostrar_equipo(void)
{
    mostrar_equipo(&g_equipo);
}

static void envolver_alineacion(void)
{
    imprimir_alineacion_equipo("EQUIPO LOCAL", &g_equipo);
}

static void envolver_alineacion_sin_titulo(void)
{
    imprimir_alineacion_equipo(NULL, &g_equipo);
}

/* ------------------------------ listar_equipos ------------------------------ */

void test_listar_equipos_muestra_equipo_y_jugadores(void)
{
    sembrar_equipo(1, "Rojo FC", 1, 2, 1);
    sembrar_jugador(1, 7, "Juan", 1, 0);
    sembrar_jugador(1, 9, "Pedro", 3, 1);

    mono_guion(listar_equipos, "\n");

    const char *s = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(s, "Rojo FC"));
    TEST_ASSERT_NOT_NULL(strstr(s, "Futbol 7"));
    TEST_ASSERT_NOT_NULL(strstr(s, "Numero de Jugadores: 2"));
    TEST_ASSERT_NOT_NULL(strstr(s, "7. Juan (Numero: 7, Posicion: Defensor)"));
    TEST_ASSERT_NOT_NULL(strstr(s, "Pedro (Numero: 9, Posicion: Delantero) [CAPITAN]"));
}

void test_listar_equipos_omite_inactivos(void)
{
    sembrar_equipo(1, "Visible FC", 0, 1, 1);
    sembrar_equipo(2, "Oculto FC", 0, 1, 0);

    mono_guion(listar_equipos, "\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Visible FC"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Oculto FC"));
}

void test_listar_equipos_vacio_no_lista(void)
{
    mono_guion(listar_equipos, "\n");

    const char *s = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(s, "LISTA DE EQUIPOS"));
    TEST_ASSERT_NULL(strstr(s, "Nombre:"));
    TEST_ASSERT_NULL(strstr(s, "ID:"));
}

/* ------------------------------ modificar_equipo ---------------------------- */

void test_modificar_nombre_reintenta_por_vacio(void)
{
    sembrar_equipo(1, "Viejo", 1, 2, 1);

    mono_guion(modificar_equipo, "1\n1\n\n   \nNuevo FC\n\n");

    TEST_ASSERT_EQUAL_STRING("Nuevo FC", entorno_texto("SELECT nombre FROM equipo WHERE id = 1"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "no puede estar vacio"));
}

void test_modificar_id_inexistente(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);

    mono_guion(modificar_equipo, "99\n\n");

    TEST_ASSERT_EQUAL_STRING("Verde", entorno_texto("SELECT nombre FROM equipo WHERE id = 1"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "invalido"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Seleccione que desea modificar"));
}

void test_modificar_cancelar_con_cero(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);

    mono_guion(modificar_equipo, "0\n");

    TEST_ASSERT_EQUAL_STRING("Verde", entorno_texto("SELECT nombre FROM equipo WHERE id = 1"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Seleccione que desea modificar"));
}

void test_modificar_tipo_futbol_cambia(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);

    mono_guion(modificar_equipo, "1\n2\n4\n\n");

    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT tipo_futbol FROM equipo WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Verde", entorno_texto("SELECT nombre FROM equipo WHERE id = 1"));
}

void test_modificar_tipo_futbol_invalido(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);

    mono_guion(modificar_equipo, "1\n2\n9\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT tipo_futbol FROM equipo WHERE id = 1"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Opcion invalida"));
}

void test_modificar_asignar_a_partido(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);
    sembrar_partido(1);

    /* El 0 sale del listado paginado de partidos. */
    mono_guion(modificar_equipo, "1\n3\ns\n0\n1\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT partido_id FROM equipo WHERE id = 1"));
}

void test_modificar_quitar_asignacion(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);
    entorno_sql("UPDATE equipo SET partido_id = 4 WHERE id = 1;");

    mono_guion(modificar_equipo, "1\n3\nn\n\n");

    TEST_ASSERT_EQUAL_INT(-1, (int)entorno_entero("SELECT partido_id FROM equipo WHERE id = 1"));
}

/* --------------------------- gestion de jugadores --------------------------- */

void test_modificar_agregar_jugador(void)
{
    sembrar_equipo(1, "Verde", 1, 1, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);

    mono_guion(modificar_equipo, "1\n4\n2\nPedro\n9\n2\n\n");

    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));
    TEST_ASSERT_EQUAL_STRING("Pedro",
                             entorno_texto("SELECT nombre FROM jugador WHERE equipo_id = 1 AND numero = 9"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT posicion FROM jugador WHERE equipo_id = 1 AND numero = 9"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT es_capitan FROM jugador WHERE equipo_id = 1 AND numero = 9"));
}

void test_modificar_agregar_jugador_numero_repetido(void)
{
    sembrar_equipo(1, "Verde", 1, 1, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);

    /* 5 esta tomado: debe reintentar y recien aceptar el 9. */
    mono_guion(modificar_equipo, "1\n4\n2\nPedro\n5\n9\n2\n\n");

    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE numero = 9"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1 AND numero = 5"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "ya esta en uso"));
}

void test_modificar_agregar_segundo_arquero(void)
{
    sembrar_equipo(1, "Verde", 1, 1, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);

    mono_guion(modificar_equipo, "1\n4\n2\nPedro\n9\n1\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Solo se permite uno"));
}

void test_modificar_agregar_jugador_limite(void)
{
    int i;
    sembrar_equipo(1, "Lleno", 3, 11, 1);
    for (i = 1; i <= 11; i++)
    {
        sembrar_jugador(1, i, "Jugador", 3, 0);
    }

    mono_guion(modificar_equipo, "1\n4\n2\n\n\n");

    TEST_ASSERT_EQUAL_INT(11, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "maximo de jugadores"));
}

void test_modificar_eliminar_jugador(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);
    sembrar_jugador(1, 7, "Beto", 1, 1);

    mono_guion(modificar_equipo, "1\n4\n3\n7\ns\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1 AND numero = 7"));
    TEST_ASSERT_EQUAL_STRING("Ana", entorno_texto("SELECT nombre FROM jugador WHERE equipo_id = 1"));
}

void test_modificar_eliminar_jugador_cancelado(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);
    sembrar_jugador(1, 7, "Beto", 1, 1);

    mono_guion(modificar_equipo, "1\n4\n3\n7\nn\n\n\n");

    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1 AND numero = 7"));
}

void test_modificar_eliminar_jugador_inexistente(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);
    sembrar_jugador(1, 7, "Beto", 1, 1);

    mono_guion(modificar_equipo, "1\n4\n3\n77\n\n\n");

    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "no encontrado"));
}

void test_modificar_cambiar_capitan(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 1, 1);
    sembrar_jugador(1, 9, "Beto", 1, 0);

    mono_guion(modificar_equipo, "1\n4\n4\n9\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT es_capitan FROM jugador WHERE equipo_id = 1 AND numero = 9"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT es_capitan FROM jugador WHERE equipo_id = 1 AND numero = 5"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1 AND es_capitan = 1"));
}

void test_modificar_cambiar_capitan_inexistente(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 1, 1);
    sembrar_jugador(1, 9, "Beto", 1, 0);

    mono_guion(modificar_equipo, "1\n4\n4\n77\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT es_capitan FROM jugador WHERE equipo_id = 1 AND numero = 5"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT es_capitan FROM jugador WHERE equipo_id = 1 AND numero = 9"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "no encontrado"));
}

void test_modificar_jugador_nombre(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);
    sembrar_jugador(1, 7, "Beto", 1, 1);

    mono_guion(modificar_equipo, "1\n4\n1\n5\n1\nCarla\n\n\n");

    TEST_ASSERT_EQUAL_STRING("Carla",
                             entorno_texto("SELECT nombre FROM jugador WHERE equipo_id = 1 AND numero = 5"));
    TEST_ASSERT_EQUAL_STRING("Beto", entorno_texto("SELECT nombre FROM jugador WHERE equipo_id = 1 AND numero = 7"));
}

void test_modificar_jugador_numero_repetido(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);
    sembrar_jugador(1, 7, "Beto", 1, 1);

    mono_guion(modificar_equipo, "1\n4\n1\n5\n2\n7\n\n\n\n");

    TEST_ASSERT_EQUAL_INT(5, (int)entorno_entero("SELECT numero FROM jugador WHERE nombre = 'Ana'"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE numero = 7"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "ya esta en uso"));
}

void test_modificar_jugador_posicion_invalida(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);
    sembrar_jugador(1, 7, "Beto", 1, 1);

    mono_guion(modificar_equipo, "1\n4\n1\n7\n3\n9\n\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT posicion FROM jugador WHERE equipo_id = 1 AND numero = 7"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Posicion invalida"));
}

void test_modificar_jugador_posicion_arquero_ocupado(void)
{
    sembrar_equipo(1, "Verde", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);
    sembrar_jugador(1, 7, "Beto", 1, 1);

    mono_guion(modificar_equipo, "1\n4\n1\n7\n3\n1\n\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT posicion FROM jugador WHERE equipo_id = 1 AND numero = 7"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1 AND posicion = 0"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Solo se permite uno"));
}

void test_modificar_jugador_toggle_capitan(void)
{
    /* Ningun jugador es capitan para no depender del defecto de doble capitan. */
    sembrar_equipo(1, "Verde", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);
    sembrar_jugador(1, 7, "Beto", 1, 0);

    mono_guion(modificar_equipo, "1\n4\n1\n7\n4\n\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT es_capitan FROM jugador WHERE equipo_id = 1 AND numero = 7"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT es_capitan FROM jugador WHERE equipo_id = 1 AND numero = 5"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1 AND es_capitan = 1"));
}

void test_modificar_jugadores_sin_jugadores(void)
{
    sembrar_equipo(1, "Vacio", 1, 0, 1);

    mono_guion(modificar_equipo, "1\n4\n\n\n");

    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Seleccione que desea hacer"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "jugadores registrados"));
}

/* ------------------------------ eliminar_equipo ----------------------------- */

void test_eliminar_equipo_borra_sus_jugadores(void)
{
    sembrar_equipo(1, "Rojo", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);
    sembrar_jugador(1, 7, "Beto", 1, 1);
    sembrar_equipo(2, "Azul", 1, 1, 1);
    sembrar_jugador(2, 3, "Carla", 2, 0);

    mono_guion(eliminar_equipo, "1\ns\n\n");

    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM equipo WHERE id = 2"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 2"));
}

void test_eliminar_equipo_cancelado(void)
{
    sembrar_equipo(1, "Rojo", 1, 2, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);
    sembrar_jugador(1, 7, "Beto", 1, 1);

    mono_guion(eliminar_equipo, "1\nn\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM equipo WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "cancelada"));
}

void test_eliminar_equipo_cancelar_con_cero(void)
{
    sembrar_equipo(1, "Rojo", 1, 1, 1);
    sembrar_jugador(1, 5, "Ana", 0, 0);

    mono_guion(eliminar_equipo, "0\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM equipo WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM jugador WHERE equipo_id = 1"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "seguro"));
}

/* ------------------------- funciones de presentacion ------------------------ */

void test_mostrar_equipo_imprime_datos(void)
{
    armar_equipo_demo();

    mono_guion(envolver_mostrar_equipo, "");

    const char *s = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(s, "Nombre: Los Pibes"));
    TEST_ASSERT_NOT_NULL(strstr(s, "Tipo: Fijo"));
    TEST_ASSERT_NOT_NULL(strstr(s, "Tipo de Futbol: Futbol 5"));
    TEST_ASSERT_NOT_NULL(strstr(s, "Numero de Jugadores: 2"));
    TEST_ASSERT_NOT_NULL(strstr(s, "Asignado a Partido: No"));
    TEST_ASSERT_NOT_NULL(strstr(s, "1. Ana (Numero: 7, Posicion: Defensor)"));
    TEST_ASSERT_NOT_NULL(strstr(s, "2. Beto (Numero: 9, Posicion: Arquero) [CAPITAN]"));
}

void test_mostrar_equipo_asignado_a_partido(void)
{
    armar_equipo_demo();
    g_equipo.tipo = MOMENTANEO;
    g_equipo.partido_id = 4;
    g_equipo.num_jugadores = 0;

    mono_guion(envolver_mostrar_equipo, "");

    const char *s = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(s, "Tipo: Momentaneo"));
    TEST_ASSERT_NOT_NULL(strstr(s, "Asignado a Partido: Si"));
    TEST_ASSERT_NULL(strstr(s, "Ana"));
}

void test_imprimir_alineacion_equipo(void)
{
    armar_equipo_demo();

    mono_guion(envolver_alineacion, "");

    const char *s = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(s, "EQUIPO LOCAL (Los Pibes):"));
    TEST_ASSERT_NOT_NULL(strstr(s, "7. Ana"));
    TEST_ASSERT_NOT_NULL(strstr(s, "9. Beto (C)"));
}

void test_imprimir_alineacion_titulo_nulo(void)
{
    armar_equipo_demo();

    mono_guion(envolver_alineacion_sin_titulo, "");

    TEST_ASSERT_NULL(strstr(mono_salida(), "Los Pibes"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Ana"));
}

void test_nombres_de_posicion_y_tipo(void)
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

/* ----------------------------------- main ----------------------------------- */

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

/* No estan en equipo.h: las usan los menus de equipos momentaneos. */
void eliminar_jugador_momentaneo(Equipo *equipo);
int manejar_gol_local(const Equipo *equipo_local, int minuto_actual, int *goles_local,
                      int goles_jugadores_local[], int asistencias_jugadores_local[]);
int manejar_gol_visitante(const Equipo *equipo_visitante, int minuto_actual, int *goles_visitante,
                          int goles_jugadores_visitante[], int asistencias_jugadores_visitante[]);

static Equipo g_momentaneo;

static void eliminar_del_momentaneo(void)
{
    eliminar_jugador_momentaneo(&g_momentaneo);
}

static void test_eliminar_jugador_momentaneo_corre_los_demas(void)
{
    g_momentaneo = (Equipo){.nombre = "M", .num_jugadores = 3,
                            .jugadores = {{.nombre = "Uno"}, {.nombre = "Dos"}, {.nombre = "Tres"}}};
    mono_guion(eliminar_del_momentaneo, "0\n\n");
    mono_guion(eliminar_del_momentaneo, "4\n\n");
    TEST_ASSERT_EQUAL_INT(3, g_momentaneo.num_jugadores);
    mono_guion(eliminar_del_momentaneo, "1\ns\n\n");
    TEST_ASSERT_EQUAL_INT(2, g_momentaneo.num_jugadores);
    TEST_ASSERT_EQUAL_STRING("Dos", g_momentaneo.jugadores[0].nombre);
    TEST_ASSERT_EQUAL_STRING("Tres", g_momentaneo.jugadores[1].nombre);
}

static void test_gol_simulado_suma_gol_y_asistencia_de_otro(void)
{
    const Equipo dos = {.nombre = "D", .num_jugadores = 2, .jugadores = {{.nombre = "A"}, {.nombre = "B"}}};
    const Equipo solo = {.nombre = "S", .num_jugadores = 1, .jugadores = {{.nombre = "A"}}};
    for (int lado = 0; lado < 2; lado++)
    {
        int (*gol)(const Equipo *, int, int *, int[], int[]) =
            lado ? manejar_gol_visitante : manejar_gol_local;
        int total = 0;
        int goles[11] = {0};
        int asistencias[11] = {0};
        for (int i = 0; i < 30; i++)
        {
            gol(&dos, i, &total, goles, asistencias);
            /* Con dos jugadores, el que asiste es siempre el otro. */
            TEST_ASSERT_EQUAL_INT(goles[0], asistencias[1]);
            TEST_ASSERT_EQUAL_INT(goles[1], asistencias[0]);
        }
        TEST_ASSERT_EQUAL_INT(30, total);
        TEST_ASSERT_EQUAL_INT(30, goles[0] + goles[1]);
        gol(&solo, 90, &total, goles, asistencias);
        TEST_ASSERT_EQUAL_INT(31, total);
        TEST_ASSERT_EQUAL_INT(30, asistencias[0] + asistencias[1]);
    }
}

int main(void)
{
    if (!entorno_abrir("equipo_gestion"))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_listar_equipos_muestra_equipo_y_jugadores);
    RUN_TEST(test_listar_equipos_omite_inactivos);
    RUN_TEST(test_listar_equipos_vacio_no_lista);
    RUN_TEST(test_modificar_nombre_reintenta_por_vacio);
    RUN_TEST(test_modificar_id_inexistente);
    RUN_TEST(test_modificar_cancelar_con_cero);
    RUN_TEST(test_modificar_tipo_futbol_cambia);
    RUN_TEST(test_modificar_tipo_futbol_invalido);
    RUN_TEST(test_modificar_asignar_a_partido);
    RUN_TEST(test_modificar_quitar_asignacion);
    RUN_TEST(test_modificar_agregar_jugador);
    RUN_TEST(test_modificar_agregar_jugador_numero_repetido);
    RUN_TEST(test_modificar_agregar_segundo_arquero);
    RUN_TEST(test_modificar_agregar_jugador_limite);
    RUN_TEST(test_modificar_eliminar_jugador);
    RUN_TEST(test_modificar_eliminar_jugador_cancelado);
    RUN_TEST(test_modificar_eliminar_jugador_inexistente);
    RUN_TEST(test_modificar_cambiar_capitan);
    RUN_TEST(test_modificar_cambiar_capitan_inexistente);
    RUN_TEST(test_modificar_jugador_nombre);
    RUN_TEST(test_modificar_jugador_numero_repetido);
    RUN_TEST(test_modificar_jugador_posicion_invalida);
    RUN_TEST(test_modificar_jugador_posicion_arquero_ocupado);
    RUN_TEST(test_modificar_jugador_toggle_capitan);
    RUN_TEST(test_modificar_jugadores_sin_jugadores);
    RUN_TEST(test_eliminar_equipo_borra_sus_jugadores);
    RUN_TEST(test_eliminar_equipo_cancelado);
    RUN_TEST(test_eliminar_equipo_cancelar_con_cero);
    RUN_TEST(test_mostrar_equipo_imprime_datos);
    RUN_TEST(test_mostrar_equipo_asignado_a_partido);
    RUN_TEST(test_imprimir_alineacion_equipo);
    RUN_TEST(test_imprimir_alineacion_titulo_nulo);
    RUN_TEST(test_nombres_de_posicion_y_tipo);
    RUN_TEST(test_eliminar_jugador_momentaneo_corre_los_demas);
    RUN_TEST(test_gol_simulado_suma_gol_y_asistencia_de_otro);
    int fallos = UNITY_END();

    entorno_cerrar();
    return fallos;
}
