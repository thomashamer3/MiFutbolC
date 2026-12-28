/* torneo.c por dentro: limites de formato, fixture, resultados a medias y reportes sin datos. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* SQLite devuelve NULL si no tiene memoria para convertir un texto. */
static const unsigned char *falso_column_text(sqlite3_stmt *stmt, int columna)
{
    return FALLA(sqlite3_column_text) ? NULL : sqlite3_column_text(stmt, columna);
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

#define sqlite3_column_text falso_column_text
#define sqlite3_exec falso_sqlite3_exec
#include "../../torneo.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef sqlite3_column_text
#undef sqlite3_exec

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

/* Torneo 1 (liga) con los equipos 1 "Uno" (jugador Ana) y 2 "Dos" (jugador Beto). */
void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
    entorno_sql("INSERT INTO torneo(id, nombre, tiene_equipo_fijo, equipo_fijo_id, cantidad_equipos, "
                "tipo_torneo, formato_torneo) VALUES(1, 'Copa', 0, -1, 2, 1, 2);"
                "INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES(1, 'Uno', 0, 0, 1), (2, 'Dos', 0, 0, 1);"
                "INSERT INTO jugador(id, equipo_id, nombre, numero, posicion, es_capitan) "
                "VALUES(1, 1, 'Ana', 1, 0, 0), (2, 2, 'Beto', 2, 1, 0);"
                "INSERT INTO equipo_torneo VALUES(1, 1), (1, 2)");
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static long long n(const char *sql)
{
    return entorno_entero(sql);
}

static void trabar(const char *evento)
{
    char sql[256];
    snprintf(sql, sizeof(sql),
             "CREATE TEMP TRIGGER no BEFORE %s BEGIN SELECT RAISE(ABORT, 'trabado'); END", evento);
    entorno_sql(sql);
}

/* ----------------------------------------------------------------- formatos */

static void formato_nuevo(void)
{
    aplicar_actualizacion_formato(1, IDA_Y_VUELTA, 3);
}

static void test_cambiar_el_formato_que_la_base_no_guarda(void)
{
    mock_base_fallar(1, 0);
    mono_guion(formato_nuevo, "\n");
    TEST_ASSERT_FALSE(contiene("actualizados"));
    trabar("UPDATE ON torneo");
    mono_guion(formato_nuevo, "\n");
    TEST_ASSERT_TRUE(contiene("Error al actualizar formato: trabado"));
    TEST_ASSERT_EQUAL_INT(2, n("SELECT formato_torneo FROM torneo"));
    entorno_sql("DROP TRIGGER no");
    mono_guion(formato_nuevo, "\n");
    TEST_ASSERT_EQUAL_INT(3, n("SELECT formato_torneo FROM torneo"));
}

static void test_nombre_de_un_formato_fuera_de_rango(void)
{
    TEST_ASSERT_EQUAL_STRING("Desconocido", get_nombre_formato_torneo((FormatoTorneos) -1));
    TEST_ASSERT_EQUAL_STRING("Desconocido", get_nombre_formato_torneo((FormatoTorneos)11));
    TEST_ASSERT_EQUAL_STRING("Eliminacion directa por fases",
                             get_nombre_formato_torneo((FormatoTorneos)10));
    TEST_ASSERT_EQUAL_STRING("Round-robin (sistema liga)",
                             get_nombre_formato_torneo((FormatoTorneos)0));
}

static void test_cada_cantidad_tiene_sus_formatos(void)
{
    static const struct
    {
        int cantidad;
        int opcion;
        TipoTorneos tipo;
        FormatoTorneos formato;
    } casos[] =
    {
        {3, 2, SOLO_IDA, LIGA_SIMPLE},
        {4, 2, GRUPOS_Y_ELIMINACION, MINI_GRUPO_CON_FINAL},
        {6, 1, IDA_Y_VUELTA, ROUND_ROBIN},
        {7, 2, IDA_Y_VUELTA, LIGA_DOBLE},
        {12, 4, ELIMINACION_DIRECTA, COPA_SIMPLE},
        {13, 1, GRUPOS_Y_ELIMINACION, GRUPOS_ELIMINACION},
        {20, 3, IDA_Y_VUELTA, LIGA_GRANDE},
        {21, 1, GRUPOS_Y_ELIMINACION, MULTIPLES_GRUPOS},
        {21, 2, ELIMINACION_DIRECTA, ELIMINACION_FASES},
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        TipoTorneos tipo = TIPO_TORNEO_INVALIDO;
        FormatoTorneos formato = (FormatoTorneos)99;
        obtener_formato_por_cantidad(casos[i].opcion, casos[i].cantidad, &tipo, &formato);
        TEST_ASSERT_EQUAL_INT_MESSAGE(casos[i].tipo, tipo, "tipo");
        TEST_ASSERT_EQUAL_INT_MESSAGE(casos[i].formato, formato, "formato");
    }
}

/* ------------------------------------------------------ equipos del torneo */

static void un_nombre(void)
{
    agregar_equipo_nombre_torneo(1);
}

static void test_agregar_un_equipo_por_nombre(void)
{
    mono_guion(un_nombre, "\n\n");
    TEST_ASSERT_TRUE(contiene("El nombre no puede estar vacio"));
    mock_base_fallar_sql("INSERT INTO equipo_torneo_nombre");
    mono_guion(un_nombre, "Rayo\n\n");
    TEST_ASSERT_FALSE(contiene("agregado al torneo"));
    mock_base_fallar_sql(NULL);
    trabar("INSERT ON equipo_torneo_nombre");
    mono_guion(un_nombre, "Rayo\n\n");
    TEST_ASSERT_TRUE(contiene("Error al agregar equipo: trabado"));
    TEST_ASSERT_EQUAL_INT(0, n("SELECT COUNT(*) FROM equipo_torneo_nombre"));
    entorno_sql("DROP TRIGGER no");
    /* Sin poder comprobar el duplicado no se agrega. */
    mock_base_fallar_sql("SELECT COUNT(*) FROM equipo_torneo_nombre");
    mono_guion(un_nombre, "Rayo\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE(contiene("No se pudo comprobar"));
    TEST_ASSERT_EQUAL_INT(0, n("SELECT COUNT(*) FROM equipo_torneo_nombre"));
    mono_guion(un_nombre, "Rayo\n\n");
    TEST_ASSERT_TRUE(contiene("agregado al torneo"));
    mono_guion(un_nombre, "Rayo\n\n");
    TEST_ASSERT_TRUE(contiene("Ya existe un equipo"));
    TEST_ASSERT_EQUAL_INT(1, n("SELECT COUNT(*) FROM equipo_torneo_nombre"));
    mock_base_fallar(2, 0);
    mono_guion(un_nombre, "Sol\n\n");
    TEST_ASSERT_TRUE(contiene("agregado al torneo"));
}

static void varios_nombres(void)
{
    agregar_equipos_nombres_torneo(1);
}

static void test_cargar_nombres_hasta_cerrar_la_entrada(void)
{
    mono_guion(varios_nombres, "Rayo\r\nSol\n");
    TEST_ASSERT_EQUAL_INT(2, n("SELECT COUNT(*) FROM equipo_torneo_nombre "
                               "WHERE nombre IN ('Rayo', 'Sol')"));
}

static void test_un_equipo_fijo_sin_elegir_no_se_asocia(void)
{
    Torneo t = {0};
    snprintf(t.nombre, sizeof(t.nombre), "Nuevo");
    t.tiene_equipo_fijo = 1;
    t.equipo_fijo_id = -1;
    int id = save_torneo_to_db(&t);
    TEST_ASSERT_EQUAL_INT(2, id);
    TEST_ASSERT_EQUAL_INT(0, n("SELECT COUNT(*) FROM equipo_torneo WHERE torneo_id = 2"));
}

static void test_volver_sin_modificar_el_torneo(void)
{
    /* "0" sale de la pausa del listado si la hubiera; el 8 vuelve. */
    mono_guion(modificar_torneo, "1\n8\n\n");
    TEST_ASSERT_FALSE(contiene("Opcion invalida"));
    TEST_ASSERT_EQUAL_STRING("Copa", entorno_texto("SELECT nombre FROM torneo"));
    TEST_ASSERT_TRUE(contiene("8. Volver"));
}

static void equipo_fijo(void)
{
    actualizar_equipo_fijo(1);
}

static void test_equipo_fijo_que_no_se_guarda(void)
{
    mock_base_fallar_sql("SET tiene_equipo_fijo = 0");
    mono_guion(equipo_fijo, "n\n");
    TEST_ASSERT_FALSE(contiene("removido"));
    mock_base_fallar_sql("SET tiene_equipo_fijo = ?");
    mono_guion(equipo_fijo, "s\n1\n");
    TEST_ASSERT_FALSE(contiene("actualizado"));
    mock_base_fallar_sql(NULL);
    trabar("UPDATE ON torneo");
    mono_guion(equipo_fijo, "n\n");
    TEST_ASSERT_TRUE(contiene("Error al remover el equipo fijo: trabado"));
    mono_guion(equipo_fijo, "s\n1\n");
    TEST_ASSERT_TRUE(contiene("Error al actualizar el equipo fijo: trabado"));
    TEST_ASSERT_EQUAL_INT(-1, n("SELECT equipo_fijo_id FROM torneo"));
}

/* ------------------------------------------------------------------ textos */

static void asociados(void)
{
    listar_equipos_asociados(1);
}

static void test_un_nombre_que_no_se_puede_leer(void)
{
    char nombre[16] = "antes";
    g_falla = "sqlite3_column_text";
    TEST_ASSERT_EQUAL_STRING("Desconocido", get_equipo_nombre(1));
    obtener_nombre_torneo_db(1, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("antes", nombre);
    char goleador[16] = "x";
    int goles = 9;
    entorno_sql("INSERT INTO jugador_estadisticas(jugador_id, torneo_id, equipo_id, goles) "
                "VALUES(1, 1, 1, 3)");
    obtener_mejor_goleador_equipo(1, 1, goleador, sizeof(goleador), &goles);
    TEST_ASSERT_EQUAL_STRING("", goleador);
    TEST_ASSERT_EQUAL_INT(0, goles);
}

static void proximos(void)
{
    print_fixture_match(1, "A", "B", 3, 1, "Jugado", NULL);
    print_fixture_match(2, "A", "B", 0, 0, "Otro", "02/03");
    print_fixture_match(3, "A", "B", 0, 0, NULL, "");
    print_fixture_match(4, "A", "B", 0, 0, NULL, NULL);
    print_proximo_partido(5, 1, 2, "02/03");
    print_proximo_partido(6, 1, 2, "");
    print_proximo_partido(7, 1, 2, NULL);
}

static void test_como_se_escribe_cada_partido(void)
{
    mono_guion(proximos, "");
    TEST_ASSERT_TRUE(contiene("Partido 1: A 3 - 1 B (Jugado)"));
    TEST_ASSERT_TRUE(contiene("Partido 2: A vs B (Fecha: 02/03)"));
    TEST_ASSERT_TRUE(contiene("Partido 3: A vs B (Pendiente)"));
    TEST_ASSERT_TRUE(contiene("Partido 4: A vs B (Pendiente)"));
    TEST_ASSERT_TRUE(contiene("Partido 5: Uno vs Dos (02/03)"));
    TEST_ASSERT_TRUE(contiene("Partido 6: Uno vs Dos\r\n") || contiene("Partido 6: Uno vs Dos\n"));
    TEST_ASSERT_TRUE(contiene("Partido 7: Uno vs Dos\r\n") || contiene("Partido 7: Uno vs Dos\n"));
}

/* ----------------------------------------------------------------- fixture */

static void fixture(void)
{
    generar_fixture(1);
}

#define PARTIDOS "SELECT COUNT(*) FROM partido_torneo"

/* Equipos 3 a 101, para llegar al tope. */
static void sembrar_ciento_un_equipos(void)
{
    entorno_sql("WITH RECURSIVE c(i) AS (SELECT 3 UNION ALL SELECT i + 1 FROM c WHERE i < 101) "
                "INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) "
                "SELECT i, 'E' || i, 0, 0, 0 FROM c");
}

static void test_rotar_una_lista_de_uno_no_la_toca(void)
{
    int lista[3] = {5, 6, 7};
    rotate_circle(lista, 1);
    rotate_circle(lista, 0);
    TEST_ASSERT_EQUAL_INT(5, lista[0]);
    TEST_ASSERT_EQUAL_INT(6, lista[1]);
}

static void test_fixture_solo_de_uno_a_cien_equipos(void)
{
    int equipos[101];
    for (int i = 0; i < 101; i++)
    {
        equipos[i] = i + 1;
    }
    sembrar_ciento_un_equipos();
    TEST_ASSERT_EQUAL_INT(0, generate_round_robin_fixture(1, equipos, 0, SOLO_IDA));
    TEST_ASSERT_EQUAL_INT(0, generate_round_robin_fixture(1, equipos, 101, SOLO_IDA));
    TEST_ASSERT_EQUAL_INT(0, n(PARTIDOS));
    TEST_ASSERT_EQUAL_INT(4950, generate_round_robin_fixture(1, equipos, 100, SOLO_IDA));
    TEST_ASSERT_EQUAL_INT(4950, n(PARTIDOS));
}

/* Con mas de 100 inscriptos solo entran los primeros 100. */
static void test_fixture_con_mas_inscriptos_que_el_tope(void)
{
    sembrar_ciento_un_equipos();
    entorno_sql("INSERT INTO equipo_torneo SELECT 1, id FROM equipo WHERE id > 2");
    mono_guion(fixture, "\n");
    TEST_ASSERT_EQUAL_INT(4950, n(PARTIDOS));
    TEST_ASSERT_EQUAL_INT(0, n(PARTIDOS " WHERE equipo1_id = 101 OR equipo2_id = 101"));
}

static void test_un_fixture_que_falla_conserva_el_anterior(void)
{
    entorno_sql("INSERT INTO partido_torneo(id, torneo_id, equipo1_id, equipo2_id) VALUES(50, 1, 2, 1)");
    static const struct
    {
        const char *sql;
        const char *aviso;
    } casos[] =
    {
        {"BEGIN IMMEDIATE", "No se pudo iniciar la transaccion del fixture: database is locked"},
        {"DELETE FROM partido_torneo", "No se pudo generar el fixture"},
        {"INSERT INTO partido_torneo", "No se pudo generar el fixture"},
        {"COMMIT", "No se pudo confirmar el fixture: database is locked"},
    };
    for (size_t i = 0; i < 4; i++)
    {
        mock_base_fallar_sql(casos[i].sql);
        mono_guion(fixture, "\n");
        mock_base_fallar_sql(NULL);
        TEST_ASSERT_TRUE_MESSAGE(contiene(casos[i].aviso), casos[i].sql);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, n(PARTIDOS " WHERE id = 50"), casos[i].sql);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, n(PARTIDOS), casos[i].sql);
    }
    g_falla = "BEGIN IMMEDIATE";
    mono_guion(fixture, "\n");
    TEST_ASSERT_TRUE(contiene("No se pudo iniciar la transaccion del fixture: "));
    g_falla = "COMMIT";
    mono_guion(fixture, "\n");
    TEST_ASSERT_TRUE(contiene("No se pudo confirmar el fixture: "));
    g_falla = NULL;
    TEST_ASSERT_EQUAL_INT(1, n(PARTIDOS " WHERE id = 50"));
    /* Partidos que la base rechaza no cuentan, ni de ida ni de vuelta. */
    entorno_sql("UPDATE torneo SET tipo_torneo = 0");
    trabar("INSERT ON partido_torneo");
    mono_guion(fixture, "\n");
    TEST_ASSERT_TRUE(contiene("No se pudo generar el fixture"));
    TEST_ASSERT_EQUAL_INT(1, n(PARTIDOS));
}

/* -------------------------------------------------------------- resultados */

static void resultado(void)
{
    ingresar_resultado(1);
}

static void sembrar_pendiente(void)
{
    entorno_sql("INSERT INTO partido_torneo(id, torneo_id, equipo1_id, equipo2_id) VALUES(1, 1, 1, 2);"
                "INSERT INTO equipo_fase(torneo_id, equipo_id, fase_id) VALUES(1, 1, 1), (1, 2, 1)");
}

static void sin_cambios(const char *caso)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, n(PARTIDOS " WHERE estado = 'Jugado'"), caso);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, n("SELECT COUNT(*) FROM equipo_torneo_estadisticas"), caso);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, n("SELECT COUNT(*) FROM jugador_estadisticas"), caso);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, n("SELECT SUM(eliminado + clasificado) FROM equipo_fase"), caso);
}

static void test_un_resultado_que_falla_no_queda_a_medias(void)
{
    sembrar_pendiente();
    entorno_sql("UPDATE torneo SET tipo_torneo = 2");
    static const struct
    {
        const char *sql;
        const char *aviso;
    } casos[] =
    {
        {"BEGIN IMMEDIATE", "No se pudo iniciar la transaccion: database is locked"},
        {"UPDATE partido_torneo", "Presione ENTER"},
        {"INSERT INTO equipo_torneo_estadisticas", "El resultado no se registro"},
        {"INSERT OR IGNORE INTO jugador_estadisticas", "El resultado no se registro"},
        {"UPDATE jugador_estadisticas", "El resultado no se registro"},
        {"SET eliminado = 1", "El resultado no se registro"},
        {"SET clasificado = 1", "El resultado no se registro"},
        {"COMMIT", "No se pudo confirmar el resultado: database is locked"},
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        mock_base_fallar_sql(casos[i].sql);
        mono_guion(resultado, "1\n2\n1\n\n\n");
        mock_base_fallar_sql(NULL);
        TEST_ASSERT_TRUE_MESSAGE(contiene(casos[i].aviso), casos[i].sql);
        TEST_ASSERT_FALSE_MESSAGE(contiene("Resultado registrado"), casos[i].sql);
        sin_cambios(casos[i].sql);
    }
    g_falla = "BEGIN IMMEDIATE";
    mono_guion(resultado, "1\n2\n1\n\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo iniciar la transaccion: "));
    g_falla = "COMMIT";
    mono_guion(resultado, "1\n2\n1\n\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo confirmar el resultado: "));
    g_falla = NULL;
    sin_cambios("sin mensaje");
    trabar("UPDATE ON partido_torneo");
    mono_guion(resultado, "1\n2\n1\n\n\n");
    TEST_ASSERT_TRUE(contiene("Error al registrar resultado: trabado"));
    sin_cambios("trabado");
}

static void test_no_se_aceptan_goles_negativos(void)
{
    sembrar_pendiente();
    mono_guion(resultado, "1\n2\n-3\n\n");
    TEST_ASSERT_TRUE(contiene("Los goles no pueden ser negativos"));
    mono_guion(resultado, "1\n-3\n2\n\n");
    TEST_ASSERT_TRUE(contiene("Los goles no pueden ser negativos"));
    sin_cambios("negativos");
}

static void test_tabla_de_posiciones_que_no_se_puede_actualizar(void)
{
    TEST_ASSERT_EQUAL_INT(1, update_single_team_standings(1, 1, 2, 0));
    mock_base_fallar_sql("UPDATE equipo_torneo_estadisticas");
    TEST_ASSERT_EQUAL_INT(0, update_single_team_standings(1, 1, 2, 0));
    TEST_ASSERT_EQUAL_INT(3, n("SELECT puntos FROM equipo_torneo_estadisticas"));
    mock_base_fallar_sql("INSERT INTO equipo_torneo_estadisticas");
    TEST_ASSERT_EQUAL_INT(0, update_single_team_standings(1, 2, 0, 2));
    TEST_ASSERT_EQUAL_INT(0, actualizar_tabla_posiciones(1, 2, 1, 0, 2));
    mock_base_fallar_sql(NULL);
    /* Si no se puede saber si ya existe la fila, insertar choca y no suma. */
    mock_base_fallar_sql("SELECT COUNT(*) FROM equipo_torneo_estadisticas");
    TEST_ASSERT_EQUAL_INT(0, update_single_team_standings(1, 1, 2, 0));
    mock_base_fallar_sql(NULL);
    mock_base_fallar(2, 0);
    TEST_ASSERT_EQUAL_INT(0, update_single_team_standings(1, 1, 2, 0));
    TEST_ASSERT_EQUAL_INT(3, n("SELECT puntos FROM equipo_torneo_estadisticas"));
    TEST_ASSERT_EQUAL_INT(1, n("SELECT COUNT(*) FROM equipo_torneo_estadisticas"));
}

static void test_estadisticas_que_no_se_pueden_guardar(void)
{
    trabar("INSERT ON jugador_estadisticas");
    TEST_ASSERT_EQUAL_INT(0, actualizar_estadisticas_jugadores(1, 1, 2, 1, 0));
    entorno_sql("DROP TRIGGER no");
    trabar("UPDATE ON jugador_estadisticas");
    TEST_ASSERT_EQUAL_INT(0, actualizar_estadisticas_jugadores(1, 1, 2, 1, 0));
    TEST_ASSERT_EQUAL_INT(0, n("SELECT SUM(goles) FROM jugador_estadisticas"));
}

static void test_en_eliminacion_pasa_el_que_gana(void)
{
    sembrar_pendiente();
    entorno_sql("UPDATE torneo SET tipo_torneo = 2");
    TEST_ASSERT_EQUAL_INT(1, actualizar_fase_torneo(1, 1, 2, 0, 1));
    TEST_ASSERT_EQUAL_INT(1, n("SELECT eliminado FROM equipo_fase WHERE equipo_id = 1"));
    TEST_ASSERT_EQUAL_INT(0, n("SELECT clasificado FROM equipo_fase WHERE equipo_id = 1"));
    TEST_ASSERT_EQUAL_INT(1, n("SELECT clasificado FROM equipo_fase WHERE equipo_id = 2"));
    TEST_ASSERT_EQUAL_INT(0, n("SELECT eliminado FROM equipo_fase WHERE equipo_id = 2"));
    trabar("UPDATE OF eliminado ON equipo_fase");
    TEST_ASSERT_EQUAL_INT(0, actualizar_fase_torneo(1, 1, 2, 1, 0));
    entorno_sql("DROP TRIGGER no");
    trabar("UPDATE OF clasificado ON equipo_fase");
    TEST_ASSERT_EQUAL_INT(0, actualizar_fase_torneo(1, 1, 2, 1, 0));
    /* Sin poder leer el tipo se trata como liga: no toca las fases. */
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(1, actualizar_fase_torneo(1, 1, 2, 1, 0));
    mock_base_fallar(2, 0);
    TEST_ASSERT_EQUAL_INT(1, actualizar_fase_torneo(1, 1, 2, 1, 0));
}

/* ---------------------------------------------------------------- listados */

static void sembrar_estadisticas(void)
{
    entorno_sql("INSERT INTO equipo_torneo_estadisticas(torneo_id, equipo_id, partidos_jugados, "
                "goles_favor, puntos, estado) VALUES(1, 1, 1, 2, 3, NULL);"
                "INSERT INTO jugador_estadisticas(jugador_id, torneo_id, equipo_id, goles, asistencias) "
                "VALUES(1, 1, 1, 2, 1);"
                "INSERT INTO equipo_historial(equipo_id, torneo_id, posicion_final, mejor_goleador) "
                "VALUES(1, 1, 1, '');"
                "INSERT INTO equipo_fase(torneo_id, equipo_id, fase_id, grupo) VALUES(1, 1, 1, 'A');"
                "INSERT INTO partido_torneo(torneo_id, equipo1_id, equipo2_id, estado) "
                "VALUES(1, 1, 2, NULL)");
}

static void tabla(void)
{
    ver_tabla_posiciones(1);
}

static void fases(void)
{
    mostrar_estado_por_fase(1);
}

static void estados(void)
{
    mostrar_estado_por_estadisticas(1);
}

static void del_equipo(void)
{
    mostrar_estadisticas_por_equipo(1, 1);
}

static void del_otro(void)
{
    mostrar_estadisticas_por_equipo(1, 2);
}

static void goleadores(void)
{
    mostrar_goleadores_torneo(1);
}

static void historial(void)
{
    mostrar_historial_equipo(1);
}

static void test_listados_sin_nombres(void)
{
    sembrar_estadisticas();
    g_falla = "sqlite3_column_text";
    mono_guion(tabla, "\n");
    TEST_ASSERT_TRUE(contiene(" 1. ?"));
    mono_guion(fases, "");
    TEST_ASSERT_TRUE(contiene("  ?"));
    mono_guion(estados, "");
    TEST_ASSERT_TRUE(contiene("?"));
    TEST_ASSERT_TRUE(contiene("Estado: Activo"));
    mono_guion(del_equipo, "");
    TEST_ASSERT_TRUE(contiene("  ?"));
    mono_guion(goleadores, "");
    TEST_ASSERT_TRUE(contiene("(?"));
    mono_guion(historial, "\n");
    TEST_ASSERT_TRUE(contiene("Torneo: ?"));
    TEST_ASSERT_FALSE(contiene("Mejor goleador"));
    g_falla = NULL;
    mono_guion(historial, "\n");
    TEST_ASSERT_TRUE(contiene("Torneo: Copa"));
    TEST_ASSERT_FALSE(contiene("Mejor goleador"));
}

static void test_estadisticas_vacias_o_ilegibles(void)
{
    mono_guion(del_otro, "");
    TEST_ASSERT_TRUE(contiene("Jugadores de Dos:"));
    TEST_ASSERT_TRUE(contiene("Sin estadisticas registradas"));
    mono_guion(goleadores, "");
    TEST_ASSERT_TRUE(contiene("Sin estadisticas registradas"));
    mock_base_fallar(1, 0);
    mono_guion(del_equipo, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    mock_base_fallar(1, 0);
    mono_guion(goleadores, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
}

static void opcion_siete(void)
{
    ejecutar_opcion_torneo(7, 1);
}

static void test_la_opcion_siete_pide_el_equipo(void)
{
    sembrar_estadisticas();
    mono_guion(opcion_siete, "1\n\n");
    TEST_ASSERT_TRUE(contiene("(0 para todos)"));
    TEST_ASSERT_TRUE(contiene("Jugadores de Uno:"));
}

/* -------------------------------------------------------------- finalizar */

static void finalizar(void)
{
    finalizar_torneo(1);
}

#define HISTORIAL "SELECT COUNT(*) FROM equipo_historial"

static void test_finalizar_sin_poder_guardar(void)
{
    entorno_sql("INSERT INTO equipo_torneo_estadisticas(torneo_id, equipo_id, puntos) VALUES(1, 1, 3)");
    static const char *const fallas[] = {"FROM equipo_torneo_estadisticas", "BEGIN", "COMMIT"};
    for (size_t i = 0; i < 3; i++)
    {
        mock_base_fallar_sql(fallas[i]);
        mono_guion(finalizar, "s\n\n\n");
        mock_base_fallar_sql(NULL);
        TEST_ASSERT_FALSE_MESSAGE(contiene("Historial de"), fallas[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, n(HISTORIAL), fallas[i]);
    }
    mono_guion(finalizar, "s\n\n\n");
    TEST_ASSERT_TRUE(contiene("Historial de 1 equipo(s) guardado"));
    TEST_ASSERT_EQUAL_INT(1, n(HISTORIAL));
}

/* ---------------------------------------------------------------- reportes */

static const char *leer_exportado(const char *nombre)
{
    static char texto[4096];
    char ruta[1200];
    snprintf(ruta, sizeof(ruta), "%s/%s", get_export_dir(), nombre);
    size_t largo = 0;
    char *datos = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL_MESSAGE(datos, nombre);
    snprintf(texto, sizeof(texto), "%s", datos);
    free(datos);
    remove(ruta);
    return texto;
}

static void reporte(void)
{
    generar_reporte_torneo(1);
}

static void exportar_todas(void)
{
    exportar_estadisticas_jugadores(1, 0);
}

static void exportar_de_uno(void)
{
    exportar_estadisticas_jugadores(1, 1);
}

static void test_reportes_sin_nombres(void)
{
    sembrar_estadisticas();
    g_falla = "sqlite3_column_text";
    mono_guion(reporte, "\n");
    const char *t = leer_exportado("reporte_torneo_1.txt");
    TEST_ASSERT_NOT_NULL(strstr(t, "REPORTE DEL TORNEO: ?"));
    TEST_ASSERT_NOT_NULL(strstr(t, "1. ? - Pts:3"));
    TEST_ASSERT_NOT_NULL(strstr(t, "? (?) - 2 goles"));
    TEST_ASSERT_NOT_NULL(strstr(t, "Pendiente"));
    mono_guion(exportar_todas, "\n");
    TEST_ASSERT_NOT_NULL(strstr(leer_exportado("estadisticas_jugadores_1.txt"),
                                "? (?) - Goles:2 Asist:1"));
    mono_guion(exportar_de_uno, "\n");
    TEST_ASSERT_NOT_NULL(strstr(leer_exportado("estadisticas_jugadores_1_1.txt"),
                                "? - Goles:2 Asist:1"));
}

static void test_el_reporte_muestra_los_jugados(void)
{
    entorno_sql("INSERT INTO partido_torneo(torneo_id, equipo1_id, equipo2_id, goles_equipo1, "
                "goles_equipo2, estado) VALUES(1, 1, 2, 4, 1, 'Jugado'), (1, 2, 1, 0, 0, 'Otro')");
    mono_guion(reporte, "\n");
    const char *t = leer_exportado("reporte_torneo_1.txt");
    TEST_ASSERT_NOT_NULL(strstr(t, "Uno vs Dos - 4 - 1"));
    TEST_ASSERT_NOT_NULL(strstr(t, "Dos vs Uno - Pendiente"));
}

static void test_sin_la_consulta_no_hay_goleador(void)
{
    char goleador[16] = "x";
    int goles = 9;
    mock_base_fallar(1, 0);
    obtener_mejor_goleador_equipo(1, 1, goleador, sizeof(goleador), &goles);
    TEST_ASSERT_EQUAL_STRING("", goleador);
    TEST_ASSERT_EQUAL_INT(0, goles);
}

static void test_reportes_con_consultas_que_fallan(void)
{
    sembrar_estadisticas();
    mock_base_fallar_sql("jugador_estadisticas");
    mono_guion(exportar_todas, "\n");
    TEST_ASSERT_NULL(strstr(leer_exportado("estadisticas_jugadores_1.txt"), "Ana"));
    mono_guion(reporte, "\n");
    TEST_ASSERT_NULL(strstr(leer_exportado("reporte_torneo_1.txt"), "Ana"));
    mock_base_fallar_sql("goles_equipo2, estado");
    mono_guion(reporte, "\n");
    const char *t = leer_exportado("reporte_torneo_1.txt");
    TEST_ASSERT_NOT_NULL(strstr(t, "Ana (Uno) - 2 goles"));
    TEST_ASSERT_NULL(strstr(t, "Uno vs Dos"));
}

static void test_un_reporte_que_no_se_puede_crear(void)
{
    char ruta[1200];
    snprintf(ruta, sizeof(ruta), "%s/reporte_torneo_1.txt", get_export_dir());
    TEST_ASSERT_EQUAL_INT(0, mkdir(ruta));
    mono_guion(reporte, "\n");
    rmdir(ruta);
    TEST_ASSERT_TRUE(contiene("Error al crear archivo de reporte"));
    TEST_ASSERT_FALSE(contiene("Reporte generado"));
}

int main(void)
{
    if (!entorno_abrir("interno_torneo"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_cambiar_el_formato_que_la_base_no_guarda);
    RUN_TEST(test_nombre_de_un_formato_fuera_de_rango);
    RUN_TEST(test_cada_cantidad_tiene_sus_formatos);
    RUN_TEST(test_agregar_un_equipo_por_nombre);
    RUN_TEST(test_cargar_nombres_hasta_cerrar_la_entrada);
    RUN_TEST(test_un_equipo_fijo_sin_elegir_no_se_asocia);
    RUN_TEST(test_volver_sin_modificar_el_torneo);
    RUN_TEST(test_equipo_fijo_que_no_se_guarda);
    RUN_TEST(test_un_nombre_que_no_se_puede_leer);
    RUN_TEST(test_como_se_escribe_cada_partido);
    RUN_TEST(test_rotar_una_lista_de_uno_no_la_toca);
    RUN_TEST(test_fixture_solo_de_uno_a_cien_equipos);
    RUN_TEST(test_fixture_con_mas_inscriptos_que_el_tope);
    RUN_TEST(test_un_fixture_que_falla_conserva_el_anterior);
    RUN_TEST(test_un_resultado_que_falla_no_queda_a_medias);
    RUN_TEST(test_no_se_aceptan_goles_negativos);
    RUN_TEST(test_tabla_de_posiciones_que_no_se_puede_actualizar);
    RUN_TEST(test_estadisticas_que_no_se_pueden_guardar);
    RUN_TEST(test_en_eliminacion_pasa_el_que_gana);
    RUN_TEST(test_listados_sin_nombres);
    RUN_TEST(test_estadisticas_vacias_o_ilegibles);
    RUN_TEST(test_la_opcion_siete_pide_el_equipo);
    RUN_TEST(test_finalizar_sin_poder_guardar);
    RUN_TEST(test_reportes_sin_nombres);
    RUN_TEST(test_el_reporte_muestra_los_jugados);
    RUN_TEST(test_sin_la_consulta_no_hay_goleador);
    RUN_TEST(test_reportes_con_consultas_que_fallan);
    RUN_TEST(test_un_reporte_que_no_se_puede_crear);
    entorno_cerrar();
    return UNITY_END();
}
