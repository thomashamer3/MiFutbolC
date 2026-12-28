/* equipo.c por dentro: guardas de datos invalidos, opciones de menu y errores de la base. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"

#include <stdio.h>
#include <string.h>

static int falso_feof(FILE *f)
{
    return FALLA(feof) ? 1 : feof(f);
}

/* Un fallo que no deja mensaje en err. */
static int falso_sqlite3_exec(sqlite3 *base, const char *sql,
                              int (*fila)(void *, int, char **, char **), void *ctx, char **err)
{
    if (g_falla && strcmp(g_falla, sql) == 0)
    {
        return SQLITE_BUSY;
    }
    return sqlite3_exec(base, sql, fila, ctx, err);
}

#define feof falso_feof
#define sqlite3_exec falso_sqlite3_exec
#include "../../equipo.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef feof
#undef sqlite3_exec

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_sistema.dialogo = NULL;
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* Equipo 1 con el arquero (capitan, numero 1) y un defensor (numero 2). */
static void sembrar_equipo(void)
{
    entorno_sql("INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES(1, 'Uno', 0, 0, 2);"
                "INSERT INTO jugador(id, equipo_id, nombre, numero, posicion, es_capitan) "
                "VALUES(1, 1, 'Ana', 1, 0, 1), (2, 1, 'Beto', 2, 1, 0)");
}

static void sembrar_partido(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'C');"
                "INSERT INTO camiseta(id, nombre) VALUES(1, 'R');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(7, 1, '2025-01-01 10:00', 0, 0, 1)");
}

static long long jugador(const char *columna, int id)
{
    char sql[128];
    snprintf(sql, sizeof(sql), "SELECT %s FROM jugador WHERE id = %d", columna, id);
    return entorno_entero(sql);
}

static Equipo momentaneo(void)
{
    Equipo e = {0};
    snprintf(e.nombre, sizeof(e.nombre), "Veloz");
    e.tipo = MOMENTANEO;
    e.tipo_futbol = FUTBOL_5;
    e.partido_id = -1;
    e.num_jugadores = 2;
    snprintf(e.jugadores[0].nombre, sizeof(e.jugadores[0].nombre), "Ana");
    e.jugadores[0].numero = 1;
    e.jugadores[0].posicion = ARQUERO;
    e.jugadores[0].es_capitan = 1;
    snprintf(e.jugadores[1].nombre, sizeof(e.jugadores[1].nombre), "Beto");
    e.jugadores[1].numero = 2;
    e.jugadores[1].posicion = DEFENSOR;
    return e;
}

static Equipo g_eq;
static int g_res;

/* ------------------------------------------------------------------ guardas */

static void test_no_se_abre_una_imagen_sin_ruta_segura_y_existente(void)
{
    char ruta[1100];
    TEST_ASSERT_EQUAL_INT(0, abrir_imagen_en_sistema(NULL));
    TEST_ASSERT_EQUAL_INT(0, abrir_imagen_en_sistema(""));
    TEST_ASSERT_EQUAL_INT(0, abrir_imagen_en_sistema("no_existe.png"));
    snprintf(ruta, sizeof(ruta), "%s\\a&b.png", mock_sandbox());
    entorno_escribir(ruta, "x", 1);
    TEST_ASSERT_EQUAL_INT(0, abrir_imagen_en_sistema(ruta));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
    remove(ruta);
}

static void test_ruta_de_imagen_sin_lugar(void)
{
    char ruta[20] = "antes";
    TEST_ASSERT_EQUAL_INT(0, construir_ruta_absoluta_imagen_equipo_por_id(1, NULL, 20));
    TEST_ASSERT_EQUAL_INT(0, construir_ruta_absoluta_imagen_equipo_por_id(1, ruta, 0));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
}

static void test_cancelar_al_ver_la_imagen(void)
{
    sembrar_equipo();
    /* La primera linea es la pausa del listado. */
    mono_guion(ver_imagen_equipo, "\n0\n");
    TEST_ASSERT_FALSE(contiene("ID inexistente"));
    TEST_ASSERT_FALSE(contiene("No se encontro imagen"));
}

static void test_una_consulta_que_no_se_puede_preparar_no_actualiza(void)
{
    sembrar_equipo();
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(0, ejecutar_update_id("DELETE FROM jugador WHERE id = ?", 1));
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM jugador"));
}

static void test_el_propio_arquero_no_cuenta(void)
{
    const int posiciones[] = {DEFENSOR, ARQUERO};
    TEST_ASSERT_EQUAL_INT(1, ya_hay_arquero(posiciones, 2, 0));
    TEST_ASSERT_EQUAL_INT(0, ya_hay_arquero(posiciones, 2, 1));
    TEST_ASSERT_EQUAL_INT(0, ya_hay_arquero(posiciones, 1, -1));
    Equipo e = momentaneo();
    TEST_ASSERT_EQUAL_INT(1, ya_hay_arquero_en_equipo(&e, 2, 1));
    TEST_ASSERT_EQUAL_INT(0, ya_hay_arquero_en_equipo(&e, 2, 0));
}

static void test_contextos_de_arquero_sin_datos(void)
{
    const int sin[] = {DEFENSOR};
    const int con[] = {DEFENSOR, ARQUERO};
    PosicionesCtx vacio = {NULL, 3};
    PosicionesCtx a = {sin, 1};
    PosicionesCtx b = {con, 2};
    TEST_ASSERT_EQUAL_INT(0, hay_arquero_posiciones(NULL));
    TEST_ASSERT_EQUAL_INT(0, hay_arquero_posiciones(&vacio));
    TEST_ASSERT_EQUAL_INT(0, hay_arquero_posiciones(&a));
    TEST_ASSERT_EQUAL_INT(1, hay_arquero_posiciones(&b));
    TEST_ASSERT_EQUAL_INT(0, hay_arquero_en_equipo(NULL));
}

static void test_un_tamano_enorme_se_recorta_a_int(void)
{
    TEST_ASSERT_EQUAL_INT(INT_MAX, size_t_to_int_checked((size_t)INT_MAX));
    TEST_ASSERT_EQUAL_INT(INT_MAX, size_t_to_int_checked((size_t)INT_MAX + 1));
    TEST_ASSERT_EQUAL_INT(INT_MAX - 1, size_t_to_int_checked((size_t)INT_MAX - 1));
}

static void progreso(void)
{
    mostrar_progreso_creacion_equipo(&g_eq, 2, "");
}

static void test_el_progreso_marca_al_capitan(void)
{
    g_eq = momentaneo();
    mono_guion(progreso, "");
    TEST_ASSERT_TRUE(contiene("- Ana (N:1, Arquero) [CAPITAN]"));
    TEST_ASSERT_TRUE(contiene("- Beto (N:2, Defensor)"));
    TEST_ASSERT_FALSE(contiene("Defensor) [CAPITAN]"));
}

static void leer_nombre(void)
{
    input_nombre_jugador(g_eq.jugadores[0].nombre, sizeof(g_eq.jugadores[0].nombre));
}

static void test_un_nombre_vacio_se_vuelve_a_pedir(void)
{
    mono_guion(leer_nombre, "\nPepe\n");
    TEST_ASSERT_TRUE(contiene("El nombre no puede estar vacio"));
    TEST_ASSERT_EQUAL_STRING("Pepe", g_eq.jugadores[0].nombre);
}

static void posicion_sin_control(void)
{
    g_res = seleccionar_posicion_con_check(NULL, NULL);
}

static void test_elegir_posicion(void)
{
    mono_guion(posicion_sin_control, "1\n");
    TEST_ASSERT_EQUAL_INT(ARQUERO, g_res);
    mono_guion(posicion_sin_control, "4\n");
    TEST_ASSERT_EQUAL_INT(DELANTERO, g_res);
    TEST_ASSERT_FALSE(contiene("Posicion invalida"));
}

static void test_tipo_desconocido_cuenta_como_futbol_cinco(void)
{
    TEST_ASSERT_EQUAL_INT(5, get_num_jugadores_por_tipo(FUTBOL_INVALIDO));
}

/* ------------------------------------------------------- jugadores en la base */

static void nacimiento(void)
{
    modificar_nacimiento_jugador(1);
}

static void test_fecha_de_nacimiento(void)
{
    sembrar_equipo();
    mono_guion(nacimiento, "05/03/2000\n");
    TEST_ASSERT_EQUAL_STRING("2000-03-05",
                             entorno_texto("SELECT fecha_nacimiento FROM jugador WHERE id = 1"));
    mono_guion(nacimiento, "99/99/2000\n");
    TEST_ASSERT_TRUE(contiene("Fecha invalida"));
    mock_base_fallar_sql("SET fecha_nacimiento");
    mono_guion(nacimiento, "\n");
    TEST_ASSERT_TRUE(contiene("No se pudo guardar la fecha"));
    mock_base_fallar_sql(NULL);
    g_falla = "feof";
    mono_guion(nacimiento, "\n");
    g_falla = NULL;
    TEST_ASSERT_EQUAL_STRING("2000-03-05",
                             entorno_texto("SELECT fecha_nacimiento FROM jugador WHERE id = 1"));
    mono_guion(nacimiento, "\n");
    TEST_ASSERT_EQUAL_STRING("",
                             entorno_texto("SELECT fecha_nacimiento FROM jugador WHERE id = 1"));
}

static EquipoPlayerInfo g_info = {
    .jugadores_ids = {1, 2},
    .jugadores_nombres = {"Ana", "Beto"},
    .jugadores_numeros = {1, 2},
    .jugadores_capitanes = {1, 0},
    .jugador_count = 2
};

static void capitan(void)
{
    cambiar_capitan_equipo(1, &g_info);
}

static void test_cambiar_capitan_avisa_si_no_se_guarda(void)
{
    sembrar_equipo();
    mock_base_fallar_sql("SET es_capitan = 1");
    mono_guion(capitan, "2\n\n");
    TEST_ASSERT_TRUE(contiene("Error al cambiar el capitan"));
    TEST_ASSERT_EQUAL_INT(0, jugador("es_capitan", 2));
}

static void asignar(void)
{
    assign_team_to_party(1);
}

static void quitar(void)
{
    remove_team_from_party(1);
}

static void test_asignar_y_quitar_partido(void)
{
    sembrar_equipo();
    sembrar_partido();
    mono_guion(asignar, "0\n0\n");
    mono_guion(asignar, "0\n-1\n");
    mono_guion(asignar, "0\n8\n");
    TEST_ASSERT_EQUAL_INT(-1, entorno_entero("SELECT partido_id FROM equipo"));
    TEST_ASSERT_FALSE(contiene("exitosamente"));
    mono_guion(asignar, "0\n7\n");
    TEST_ASSERT_EQUAL_INT(7, entorno_entero("SELECT partido_id FROM equipo"));
    mock_base_fallar_sql("SET partido_id = -1");
    mono_guion(quitar, "");
    TEST_ASSERT_TRUE(contiene("Error al remover asignacion de partido"));
    TEST_ASSERT_EQUAL_INT(7, entorno_entero("SELECT partido_id FROM equipo"));
}

static void asignacion_al_guardar(void)
{
    handle_party_assignment(1);
}

static void test_asignar_partido_al_guardar(void)
{
    sembrar_equipo();
    sembrar_partido();
    mono_guion(asignacion_al_guardar, "s\n0\n0\n");
    mono_guion(asignacion_al_guardar, "s\n0\n8\n");
    TEST_ASSERT_EQUAL_INT(-1, entorno_entero("SELECT partido_id FROM equipo"));
    mock_base_fallar_sql("UPDATE equipo SET partido_id");
    mono_guion(asignacion_al_guardar, "s\n0\n7\n");
    TEST_ASSERT_FALSE(contiene("exitosamente"));
    mock_base_fallar_sql(NULL);
    entorno_sql("CREATE TEMP TRIGGER no BEFORE UPDATE ON equipo BEGIN "
                "SELECT RAISE(ABORT, 'trabado'); END");
    mono_guion(asignacion_al_guardar, "s\n0\n7\n");
    TEST_ASSERT_TRUE(contiene("Error al asignar equipo a partido: trabado"));
    entorno_sql("DROP TRIGGER no");
    mono_guion(asignacion_al_guardar, "s\n0\n7\n");
    TEST_ASSERT_TRUE(contiene("Equipo asignado al partido 7"));
    TEST_ASSERT_EQUAL_INT(7, entorno_entero("SELECT partido_id FROM equipo"));
}

static void tipo(void)
{
    handle_modify_team_type(1);
}

static void test_cambiar_el_tipo_de_futbol(void)
{
    sembrar_equipo();
    mono_guion(tipo, "4\n");
    TEST_ASSERT_EQUAL_INT(FUTBOL_11, entorno_entero("SELECT tipo_futbol FROM equipo"));
    mono_guion(tipo, "1\n");
    TEST_ASSERT_EQUAL_INT(FUTBOL_5, entorno_entero("SELECT tipo_futbol FROM equipo"));
    mono_guion(tipo, "2\n");
    TEST_ASSERT_EQUAL_INT(FUTBOL_7, entorno_entero("SELECT tipo_futbol FROM equipo"));
    mono_guion(tipo, "3\n");
    TEST_ASSERT_EQUAL_INT(FUTBOL_8, entorno_entero("SELECT tipo_futbol FROM equipo"));
    mock_base_fallar_sql("SET tipo_futbol");
    mono_guion(tipo, "4\n\n");
    TEST_ASSERT_TRUE(contiene("Error al actualizar el tipo de futbol"));
    TEST_ASSERT_EQUAL_INT(FUTBOL_8, entorno_entero("SELECT tipo_futbol FROM equipo"));
}

static void nombre(void)
{
    handle_modify_player_name(2);
}

static void numero(void)
{
    const int numeros[] = {1, 2};
    handle_modify_player_number(2, numeros, 2, 1);
}

static void posicion_del_defensor(void)
{
    const int posiciones[] = {ARQUERO, DEFENSOR};
    handle_modify_player_position(2, posiciones, 2, 1);
}

static void capitania(void)
{
    handle_toggle_player_captain(2);
}

static void test_cambios_de_un_jugador_que_no_se_guardan(void)
{
    sembrar_equipo();
    mock_base_fallar_sql("UPDATE jugador");
    mono_guion(nombre, "Nuevo\n");
    TEST_ASSERT_TRUE(contiene("Error al actualizar el nombre"));
    mono_guion(numero, "9\n");
    TEST_ASSERT_TRUE(contiene("Error al actualizar el numero"));
    mono_guion(posicion_del_defensor, "3\n");
    TEST_ASSERT_TRUE(contiene("Error al actualizar la posicion"));
    mono_guion(capitania, "");
    TEST_ASSERT_TRUE(contiene("Error al actualizar el estado de capitan"));
    TEST_ASSERT_EQUAL_STRING("Beto", entorno_texto("SELECT nombre FROM jugador WHERE id = 2"));
    TEST_ASSERT_EQUAL_INT(2, jugador("numero", 2));
    TEST_ASSERT_EQUAL_INT(DEFENSOR, jugador("posicion", 2));
    TEST_ASSERT_EQUAL_INT(0, jugador("es_capitan", 2));
}

static void test_cambiar_la_posicion_en_la_base(void)
{
    sembrar_equipo();
    mono_guion(posicion_del_defensor, "3\n");
    TEST_ASSERT_EQUAL_INT(MEDIOCAMPISTA, jugador("posicion", 2));
    mono_guion(posicion_del_defensor, "4\n");
    TEST_ASSERT_EQUAL_INT(DELANTERO, jugador("posicion", 2));
    mono_guion(posicion_del_defensor, "2\n");
    TEST_ASSERT_EQUAL_INT(DEFENSOR, jugador("posicion", 2));
    mono_guion(posicion_del_defensor, "1\n\n");
    TEST_ASSERT_TRUE(contiene("Ya hay un arquero"));
    TEST_ASSERT_EQUAL_INT(DEFENSOR, jugador("posicion", 2));
}

static void test_estado_de_capitan_que_no_se_puede_leer(void)
{
    sembrar_equipo();
    TEST_ASSERT_EQUAL_INT(1, get_player_captain_status(1));
    TEST_ASSERT_EQUAL_INT(-1, get_player_captain_status(99));
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(-1, get_player_captain_status(1));
    mock_base_fallar_sql("SELECT es_capitan");
    mono_guion(capitania, "");
    TEST_ASSERT_TRUE(contiene("Error al obtener el estado actual de capitan"));
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, jugador("es_capitan", 2));
}

static char g_nombres[2][50] = {"Ana", "Beto"};

static void modificar_existente(void)
{
    const int ids[] = {1, 2};
    const int numeros[] = {1, 2};
    const int posiciones[] = {ARQUERO, DEFENSOR};
    const int capitanes[] = {1, 0};
    modificar_jugador_existente(ids, g_nombres, numeros, posiciones, capitanes, 2);
}

static void test_modificar_un_numero_o_campo_que_no_existe(void)
{
    sembrar_equipo();
    mono_guion(modificar_existente, "9\n\n");
    TEST_ASSERT_TRUE(contiene("Numero de jugador no encontrado"));
    TEST_ASSERT_FALSE(contiene("Modificando jugador"));
    mono_guion(modificar_existente, "2\n9\n\n");
    TEST_ASSERT_TRUE(contiene("Modificando jugador: Beto"));
    TEST_ASSERT_TRUE(contiene("Opcion invalida"));
    TEST_ASSERT_EQUAL_STRING("Beto", entorno_texto("SELECT nombre FROM jugador WHERE id = 2"));
}

static void agregar(void)
{
    const int numeros[] = {1, 2};
    const int posiciones[] = {ARQUERO, DEFENSOR};
    agregar_nuevo_jugador(1, 2, numeros, posiciones);
}

static void test_agregar_un_jugador_que_la_base_rechaza(void)
{
    sembrar_equipo();
    mock_base_fallar_sql("INSERT INTO jugador");
    mono_guion(agregar, "Caro\n5\n2\n");
    TEST_ASSERT_FALSE(contiene("Agregado"));
    mock_base_fallar_sql(NULL);
    entorno_sql("CREATE TEMP TRIGGER no BEFORE INSERT ON jugador BEGIN "
                "SELECT RAISE(ABORT, 'trabado'); END");
    mono_guion(agregar, "Caro\n5\n2\n\n");
    TEST_ASSERT_TRUE(contiene("Error al agregar el jugador: trabado"));
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM jugador"));
}

static void eliminar(void)
{
    const int ids[] = {1, 2};
    const int numeros[] = {1, 2};
    eliminar_jugador_existente(ids, numeros, 2);
}

static void test_eliminar_solo_con_confirmacion_y_si_la_base_deja(void)
{
    sembrar_equipo();
    mono_guion(eliminar, "2\nn\n\n");
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM jugador"));
    mock_base_fallar_sql("DELETE FROM jugador WHERE id");
    mono_guion(eliminar, "2\ns\n\n");
    TEST_ASSERT_FALSE(contiene("Eliminado del Equipo"));
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM jugador"));
    mock_base_fallar_sql(NULL);
    mono_guion(eliminar, "2\ns\n\n");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM jugador"));
}

static void reactivar(void)
{
    reactivar_equipo();
}

static void test_cancelar_al_desactivar(void)
{
    sembrar_equipo();
    mono_guion(reactivar, "0\n");
    TEST_ASSERT_FALSE(contiene("ID de equipo invalido"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT activa FROM equipo"));
}

/* ------------------------------------------------------------------ guardado */

static void elegir_capitan_nulo(void)
{
    g_res = select_capitan(NULL);
}

static void elegir_capitan(void)
{
    g_res = select_capitan(&g_eq);
}

static void test_elegir_capitan_sin_jugadores_validos(void)
{
    mono_guion(elegir_capitan_nulo, "");
    TEST_ASSERT_EQUAL_INT(-1, g_res);
    g_eq = momentaneo();
    g_eq.num_jugadores = 0;
    mono_guion(elegir_capitan, "1\n");
    TEST_ASSERT_EQUAL_INT(-1, g_res);
    g_eq.num_jugadores = 12;
    mono_guion(elegir_capitan, "1\n");
    TEST_ASSERT_EQUAL_INT(-1, g_res);
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    g_eq.num_jugadores = 11;
    mono_guion(elegir_capitan, "11\n");
    TEST_ASSERT_EQUAL_INT(10, g_res);
}

static void guardar(void)
{
    save_equipo_to_db(&g_eq);
}

static void test_un_fallo_sin_mensaje_de_la_base_al_guardar(void)
{
    g_eq = momentaneo();
    g_falla = "BEGIN IMMEDIATE";
    mono_guion(guardar, "");
    TEST_ASSERT_TRUE(contiene("No se pudo iniciar transaccion de equipo: "));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM equipo"));
    g_falla = "COMMIT";
    mono_guion(guardar, "");
    TEST_ASSERT_TRUE(contiene("No se pudo confirmar guardado de equipo: "));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM equipo"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM jugador"));
}

static void test_al_guardar_se_avisa_si_la_imagen_no_carga(void)
{
    g_eq = momentaneo();
    mono_guion(guardar, "s\nn\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo cargar la imagen en este momento"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM equipo"));
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM jugador"));
}

static void test_al_guardar_se_puede_cargar_la_imagen(void)
{
    static char ruta[1100];
    snprintf(ruta, sizeof(ruta), "%s\\escudo.png", mock_sandbox());
    entorno_escribir(ruta, "png", 3);
    mock_sistema.dialogo = ruta;
    g_eq = momentaneo();
    mono_guion(guardar, "s\nn\n\n");
    TEST_ASSERT_FALSE(contiene("No se pudo cargar la imagen"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM equipo "
                                            "WHERE imagen_ruta LIKE 'imagenes/equipo_%'"));
}

/* -------------------------------------------------------------- momentaneos */

static void agregar_momentaneo(void)
{
    agregar_jugador_momentaneo(&g_eq);
}

static void test_un_tipo_desconocido_no_admite_jugadores(void)
{
    g_eq = momentaneo();
    g_eq.tipo_futbol = FUTBOL_INVALIDO;
    mono_guion(agregar_momentaneo, "Caro\n5\n2\n\n");
    TEST_ASSERT_EQUAL_INT(2, g_eq.num_jugadores);
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
}

static void modificar_momentaneo(void)
{
    modificar_jugador_momentaneo(&g_eq);
}

static void test_elegir_fuera_del_plantel_no_modifica(void)
{
    g_eq = momentaneo();
    mono_guion(modificar_momentaneo, "3\n\n");
    TEST_ASSERT_TRUE(contiene("Seleccion invalida"));
    mono_guion(modificar_momentaneo, "0\n\n");
    TEST_ASSERT_TRUE(contiene("Seleccion invalida"));
    TEST_ASSERT_FALSE(contiene("Modificando jugador"));
}

static void test_cambiar_posicion_en_un_equipo_momentaneo(void)
{
    g_eq = momentaneo();
    mono_guion(modificar_momentaneo, "2\n3\n3\n\n");
    TEST_ASSERT_EQUAL_INT(MEDIOCAMPISTA, g_eq.jugadores[1].posicion);
    mono_guion(modificar_momentaneo, "2\n3\n4\n\n");
    TEST_ASSERT_EQUAL_INT(DELANTERO, g_eq.jugadores[1].posicion);
    mono_guion(modificar_momentaneo, "2\n3\n2\n\n");
    TEST_ASSERT_EQUAL_INT(DEFENSOR, g_eq.jugadores[1].posicion);
    mono_guion(modificar_momentaneo, "2\n3\n1\n\n");
    TEST_ASSERT_TRUE(contiene("Ya hay un arquero"));
    TEST_ASSERT_EQUAL_INT(DEFENSOR, g_eq.jugadores[1].posicion);
    mono_guion(modificar_momentaneo, "2\n3\n9\n\n");
    TEST_ASSERT_TRUE(contiene("Posicion invalida"));
    TEST_ASSERT_FALSE(contiene("Posicion actualizada"));
    TEST_ASSERT_EQUAL_INT(DEFENSOR, g_eq.jugadores[1].posicion);
    char antes[50];
    strcpy_s(antes, sizeof(antes), g_eq.jugadores[1].nombre);
    mono_guion(modificar_momentaneo, "2\n1\n\n\n");
    TEST_ASSERT_EQUAL_STRING(antes, g_eq.jugadores[1].nombre);
    TEST_ASSERT_FALSE(contiene("Nombre actualizado"));
    g_eq.jugadores[0].posicion = DELANTERO;
    mono_guion(modificar_momentaneo, "2\n3\n1\n\n");
    TEST_ASSERT_EQUAL_INT(ARQUERO, g_eq.jugadores[1].posicion);
}

static void individual_sin_nombre(void)
{
    gestionar_equipo_individual(&g_eq, NULL);
}

static void test_gestionar_sin_nombre_de_equipo(void)
{
    g_eq = momentaneo();
    mono_guion(individual_sin_nombre, "5\n");
    TEST_ASSERT_TRUE(contiene("Nombre: Veloz"));
    TEST_ASSERT_EQUAL_INT(2, g_eq.num_jugadores);
}

/* --------------------------------------------------------------- simulacion */

static void alineaciones_incompletas(void)
{
    imprimir_alineacion_equipo(NULL, &g_eq);
    imprimir_alineacion_equipo("T", NULL);
}

static void test_alineacion_sin_datos(void)
{
    g_eq = momentaneo();
    mono_guion(alineaciones_incompletas, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
}

static PartidoStats g_stats;

static void estadisticas(void)
{
    mostrar_estadisticas_jugadores(&g_eq, &g_eq, &g_stats);
}

static void test_estadisticas_con_solo_asistencias_o_nada(void)
{
    g_eq = momentaneo();
    inicializar_estadisticas_partido(&g_stats);
    mono_guion(estadisticas, "");
    TEST_ASSERT_TRUE(contiene("Sin goles ni asistencias"));
    TEST_ASSERT_FALSE(contiene("Ana (1)"));
    g_stats.asistencias_jugadores_local[0] = 1;
    g_stats.asistencias_jugadores_visitante[1] = 2;
    mono_guion(estadisticas, "");
    TEST_ASSERT_TRUE(contiene("Ana (1): 0 Goles, 1 Asistencias"));
    TEST_ASSERT_TRUE(contiene("Beto (2): 0 Goles, 2 Asistencias"));
    TEST_ASSERT_FALSE(contiene("Sin goles ni asistencias"));
}

int main(void)
{
    if (!entorno_abrir("interno_equipo"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_no_se_abre_una_imagen_sin_ruta_segura_y_existente);
    RUN_TEST(test_ruta_de_imagen_sin_lugar);
    RUN_TEST(test_cancelar_al_ver_la_imagen);
    RUN_TEST(test_una_consulta_que_no_se_puede_preparar_no_actualiza);
    RUN_TEST(test_el_propio_arquero_no_cuenta);
    RUN_TEST(test_contextos_de_arquero_sin_datos);
    RUN_TEST(test_un_tamano_enorme_se_recorta_a_int);
    RUN_TEST(test_el_progreso_marca_al_capitan);
    RUN_TEST(test_un_nombre_vacio_se_vuelve_a_pedir);
    RUN_TEST(test_elegir_posicion);
    RUN_TEST(test_tipo_desconocido_cuenta_como_futbol_cinco);
    RUN_TEST(test_fecha_de_nacimiento);
    RUN_TEST(test_cambiar_capitan_avisa_si_no_se_guarda);
    RUN_TEST(test_asignar_y_quitar_partido);
    RUN_TEST(test_asignar_partido_al_guardar);
    RUN_TEST(test_cambiar_el_tipo_de_futbol);
    RUN_TEST(test_cambios_de_un_jugador_que_no_se_guardan);
    RUN_TEST(test_cambiar_la_posicion_en_la_base);
    RUN_TEST(test_estado_de_capitan_que_no_se_puede_leer);
    RUN_TEST(test_modificar_un_numero_o_campo_que_no_existe);
    RUN_TEST(test_agregar_un_jugador_que_la_base_rechaza);
    RUN_TEST(test_eliminar_solo_con_confirmacion_y_si_la_base_deja);
    RUN_TEST(test_cancelar_al_desactivar);
    RUN_TEST(test_elegir_capitan_sin_jugadores_validos);
    RUN_TEST(test_un_fallo_sin_mensaje_de_la_base_al_guardar);
    RUN_TEST(test_al_guardar_se_avisa_si_la_imagen_no_carga);
    RUN_TEST(test_al_guardar_se_puede_cargar_la_imagen);
    RUN_TEST(test_un_tipo_desconocido_no_admite_jugadores);
    RUN_TEST(test_elegir_fuera_del_plantel_no_modifica);
    RUN_TEST(test_cambiar_posicion_en_un_equipo_momentaneo);
    RUN_TEST(test_gestionar_sin_nombre_de_equipo);
    RUN_TEST(test_alineacion_sin_datos);
    RUN_TEST(test_estadisticas_con_solo_asistencias_o_nada);
    entorno_cerrar();
    return UNITY_END();
}
