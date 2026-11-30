#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

/*
 * Uso de Modificar y Eliminar en camiseta, cancha, lesion y botin: ficha y
 * "Actual:" antes de pedir, 0 cancela sin cambios, el nombre vacio del botin se
 * vuelve a pedir, Modificar Lesion sin la pausa de mas del listado y estados de
 * lesion con un solo texto. Usa un perfil propio (mifutbol_test_modificar_ux.db)
 * y lo borra al terminar.
 */

#include "test_db_fixture.h"
#include "botin.h"
#include "camiseta.h"
#include "cancha.h"
#include "lesion.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#define fd_dup _dup
#define fd_dup2 _dup2
#define fd_close _close
#define fd_fileno _fileno
#else
#include <unistd.h>
#define fd_dup dup
#define fd_dup2 dup2
#define fd_close close
#define fd_fileno fileno
#endif

#define PERFIL_TEST "test_modificar_ux"
#define EXITO "OPERACION EXITOSA"

/* Modificar Lesion: salir del listado (0), la lesion 1 y la pausa de su ficha.
 * Antes hacia falta un ENTER mas entre el listado y el ID: con este guion fallaba. */
#define LESION_INICIO "0\n1\n\n"

static char g_entrada_path[1024];
static char g_salida_path[1024];

/* Igual que en test_partido_modificar.c: corre @p accion con stdin leyendo
 * @p guion y stdout a un archivo; devuelve la salida (malloc). */
static char *correr_con_guion(void (*accion)(void), const char *guion)
{
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, g_entrada_path, "wb"));
    fputs(guion, f);
    fclose(f);

    fflush(stdout);
    int stdin_guardado = fd_dup(fd_fileno(stdin));
    int stdout_guardado = fd_dup(fd_fileno(stdout));
    TEST_ASSERT_TRUE(stdin_guardado >= 0 && stdout_guardado >= 0);
    int redirigido = freopen(g_entrada_path, "r", stdin) != NULL &&
                     freopen(g_salida_path, "w", stdout) != NULL;
    if (redirigido)
    {
        accion();
    }
    fflush(stdout);
    fd_dup2(stdout_guardado, fd_fileno(stdout));
    fd_dup2(stdin_guardado, fd_fileno(stdin));
    fd_close(stdout_guardado);
    fd_close(stdin_guardado);
    clearerr(stdin);
    clearerr(stdout);
    remove(g_entrada_path);

    TEST_ASSERT_TRUE(redirigido);
    return leer_y_borrar(g_salida_path, NULL);
}

#define ASSERT_CONTIENE(salida, texto) TEST_ASSERT_NOT_NULL_MESSAGE(strstr((salida), (texto)), (texto))
#define ASSERT_NO_CONTIENE(salida, texto) TEST_ASSERT_NULL_MESSAGE(strstr((salida), (texto)), (texto))

/* Corre el guion y comprueba que la salida tenga @p debe y no tenga @p no_debe. */
static void correr(void (*accion)(void), const char *guion, const char *debe, const char *no_debe)
{
    char *salida = correr_con_guion(accion, guion);
    if (debe)
    {
        ASSERT_CONTIENE(salida, debe);
    }
    if (no_debe)
    {
        ASSERT_NO_CONTIENE(salida, no_debe);
    }
    free(salida);
}

static void texto_de(const char *sql, char *out, size_t size)
{
    sqlite3_stmt *stmt = NULL;
    out[0] = '\0';
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, sql, -1, &stmt, NULL));
    if (sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_text(stmt, 0))
    {
        snprintf(out, size, "%s", (const char *)sqlite3_column_text(stmt, 0));
    }
    sqlite3_finalize(stmt);
}

#define ASSERT_TEXTO(esperado, sql)                                                                \
    do                                                                                             \
    {                                                                                              \
        char texto_leido[256];                                                                     \
        texto_de((sql), texto_leido, sizeof(texto_leido));                                         \
        TEST_ASSERT_EQUAL_STRING((esperado), texto_leido);                                         \
    } while (0)

void setUp(void)
{
    abrir_base_limpia();
    exec_ok("INSERT INTO camiseta(id, nombre, marca) VALUES(1, 'Titular', 'Umbro');");
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(2, 'Suplente');");
}

void tearDown(void)
{
    cerrar_y_borrar_base();
}

/* ---------- Camiseta ---------- */

static void test_camiseta_ficha_actual_y_cancelar(void)
{
    char *salida = correr_con_guion(editar_camiseta, "1\n0\n");
    ASSERT_CONTIENE(salida, "Marca              : Umbro");
    ASSERT_CONTIENE(salida, "Estado             : ACTIVA");
    ASSERT_CONTIENE(salida, "Actual: Titular");
    ASSERT_CONTIENE(salida, "Nuevo nombre (0 para cancelar): ");
    ASSERT_NO_CONTIENE(salida, EXITO);
    free(salida);
    ASSERT_TEXTO("Titular", "SELECT nombre FROM camiseta WHERE id = 1;");

    correr(editar_camiseta, "0\n", "ID a editar (0 para cancelar): ", EXITO);
    correr(eliminar_camiseta, "0\n", "ID a eliminar (0 para cancelar): ", EXITO);
    TEST_ASSERT_EQUAL_INT(2, consultar_int("SELECT COUNT(*) FROM camiseta;"));
}

static void test_camiseta_modificar_guarda(void)
{
    correr(editar_camiseta, "1\nCasaca\n\n", EXITO, NULL);
    ASSERT_TEXTO("Casaca", "SELECT nombre FROM camiseta WHERE id = 1;");
}

/* ---------- Botin ---------- */

static void preparar_botin(void)
{
    exec_ok("INSERT INTO botin(id, nombre) VALUES(1, 'Nike');");
    exec_ok("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
            "mes_anio, resultado, diferencia_gol, precio, botin_id) "
            "VALUES(1, 1, '2025-10-01 10:00', 1, 0, 1, '2025-10', 1, 0, 0, 1);");
}

static void test_botin_ficha_actual_y_cancelar(void)
{
    preparar_botin();

    char *salida = correr_con_guion(editar_botin, "1\n0\n");
    ASSERT_CONTIENE(salida, "Nombre          : Nike");
    ASSERT_CONTIENE(salida, "Estado          : ACTIVO");
    ASSERT_CONTIENE(salida, "Usado en        : 1 partido(s)");
    ASSERT_CONTIENE(salida, "Predeterminado  : NO");
    ASSERT_CONTIENE(salida, "Actual: Nike");
    ASSERT_NO_CONTIENE(salida, EXITO);
    free(salida);
    ASSERT_TEXTO("Nike", "SELECT nombre FROM botin WHERE id = 1;");

    correr(editar_botin, "0\n", "ID a editar (0 para cancelar): ", EXITO);
    correr(eliminar_botin, "0\n", "ID a eliminar (0 para cancelar): ", EXITO);
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM botin;"));
}

/* Antes un nombre vacio cortaba la edicion; ahora se vuelve a pedir. */
static void test_botin_nombre_vacio_se_vuelve_a_pedir(void)
{
    preparar_botin();

    char *salida = correr_con_guion(editar_botin, "1\n\n   \nAdidas\n\n");
    ASSERT_CONTIENE(salida, "El nombre no puede estar vacio.");
    ASSERT_CONTIENE(salida, EXITO);
    free(salida);
    ASSERT_TEXTO("Adidas", "SELECT nombre FROM botin WHERE id = 1;");
}

/* ---------- Cancha ---------- */

static void test_cancha_cancelar_y_modificar(void)
{
    exec_ok("INSERT INTO cancha(id, nombre, telefono) VALUES(1, 'Vieja', '111');");

    correr(modificar_cancha, "0\n", "ID Cancha a Modificar (0 para cancelar): ", "Campo actualizado");
    correr(modificar_cancha, "1\n0\n", "2) Numero de telefono: 111", "Campo actualizado");
    correr(eliminar_cancha, "0\n", "ID Cancha a Eliminar (0 para cancelar): ", EXITO);
    ASSERT_TEXTO("111", "SELECT telefono FROM cancha WHERE id = 1;");
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM cancha;"));

    correr(modificar_cancha, "1\n2\n4444\n\n0\n", "Campo actualizado correctamente.", NULL);
    ASSERT_TEXTO("4444", "SELECT telefono FROM cancha WHERE id = 1;");
}

/* ---------- Lesion ---------- */

static void preparar_lesion(void)
{
    exec_ok("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
            "mes_anio, resultado, diferencia_gol, precio) "
            "VALUES(1, 1, '2025-10-01 10:00', 1, 0, 1, '2025-10', 1, 0, 0);");
    exec_ok("INSERT INTO lesion(id, jugador, tipo, descripcion, fecha, camiseta_id, estado, "
            "partido_id) VALUES(1, 'Yo', 'Esguince', 'Tobillo', '2025-01-01 10:00', 1, "
            "'EN TRATAMIENTO', 1);");
}

static void assert_lesion_sin_cambios(void)
{
    ASSERT_TEXTO("Esguince", "SELECT tipo FROM lesion WHERE id = 1;");
    ASSERT_TEXTO("Tobillo", "SELECT descripcion FROM lesion WHERE id = 1;");
    ASSERT_TEXTO("2025-01-01 10:00", "SELECT fecha FROM lesion WHERE id = 1;");
    ASSERT_TEXTO("EN TRATAMIENTO", "SELECT estado FROM lesion WHERE id = 1;");
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT camiseta_id FROM lesion WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT partido_id FROM lesion WHERE id = 1;"));
}

/* El guion sin el ENTER del listado llega a la ficha y a la opcion elegida. */
static void test_lesion_ficha_y_actual(void)
{
    preparar_lesion();

    char *salida = correr_con_guion(modificar_lesion, LESION_INICIO "1\n0\n0\n");
    ASSERT_CONTIENE(salida, "--- Lesion 1 (valores actuales) ---");
    ASSERT_CONTIENE(salida, "Jugador: Yo");
    ASSERT_CONTIENE(salida, "Descripcion: Tobillo");
    ASSERT_CONTIENE(salida, "Fecha: 01/01/2025 10:00");
    ASSERT_CONTIENE(salida, "Estado: En tratamiento");
    ASSERT_CONTIENE(salida, "Camiseta: Titular");
    ASSERT_CONTIENE(salida, "Partido: ID 1 (01/10/2025 10:00)");
    ASSERT_CONTIENE(salida, "Actual: Esguince");
    free(salida);

    correr(modificar_lesion, LESION_INICIO "2\n0\n0\n", "Actual: Tobillo", EXITO);
    correr(modificar_lesion, LESION_INICIO "3\n0\n0\n", "Actual: 01/01/2025 10:00", EXITO);
    correr(modificar_lesion, LESION_INICIO "4\n0\n0\n0\n", "Actual: Titular", EXITO);
    correr(modificar_lesion, LESION_INICIO "5\n0\n0\n", "Actual: En tratamiento", EXITO);
    correr(modificar_lesion, LESION_INICIO "6\n0\n0\n", "Actual: ID 1 (01/10/2025 10:00)", EXITO);
    assert_lesion_sin_cambios();
}

/* 0 cancela en cada pedido de Modificar Todo, incluida la camiseta. */
static void test_lesion_modificar_todo_cancela(void)
{
    preparar_lesion();

    correr(modificar_lesion, LESION_INICIO "7\n0\n0\n", "Nuevo tipo de lesion (0 para cancelar)",
           EXITO);
    correr(modificar_lesion, LESION_INICIO "7\nOtro\n0\n0\n", "Nueva descripcion (0 para cancelar)",
           EXITO);
    correr(modificar_lesion, LESION_INICIO "7\nOtro\nOtra\n0\n0\n", "Enter=ahora, 0 para cancelar): ",
           EXITO);
    correr(modificar_lesion, LESION_INICIO "7\nOtro\nOtra\n\n0\n0\n",
           "Nuevo ID de la Camiseta Asociada (0 para cancelar): ", EXITO);
    correr(modificar_lesion, LESION_INICIO "7\nOtro\nOtra\n\n2\n0\n0\n",
           "Seleccione estado (1-5, 0 para cancelar): ", EXITO);
    assert_lesion_sin_cambios();
}

static void test_lesion_modificar_todo_guarda(void)
{
    preparar_lesion();

    correr(modificar_lesion, LESION_INICIO "7\nDistension\nGemelo\n05/06/2025 18:30\n2\n3\n\n0\n",
           EXITO, NULL);
    ASSERT_TEXTO("Distension", "SELECT tipo FROM lesion WHERE id = 1;");
    ASSERT_TEXTO("Gemelo", "SELECT descripcion FROM lesion WHERE id = 1;");
    ASSERT_TEXTO("2025-06-05 18:30", "SELECT fecha FROM lesion WHERE id = 1;");
    TEST_ASSERT_EQUAL_INT(2, consultar_int("SELECT camiseta_id FROM lesion WHERE id = 1;"));
    ASSERT_TEXTO("MEJORANDO", "SELECT estado FROM lesion WHERE id = 1;");
}

/* Se muestra el texto legible, pero en la base se sigue guardando el mismo valor. */
static void test_lesion_estados_unificados(void)
{
    preparar_lesion();

    char *salida = correr_con_guion(modificar_lesion, LESION_INICIO "5\n5\n\n0\n");
    ASSERT_CONTIENE(salida, "Estado: En tratamiento");
    ASSERT_CONTIENE(salida, "1. Activa - Lesion reciente, jugador NO apto");
    ASSERT_CONTIENE(salida, "2. En tratamiento - Esta en rehabilitacion");
    ASSERT_CONTIENE(salida, "5. Recaida - Vuelve la lesion");
    ASSERT_CONTIENE(salida, "Detalle  : Recaida");
    ASSERT_NO_CONTIENE(salida, "EN TRATAMIENTO");
    ASSERT_NO_CONTIENE(salida, "EN_TRATAMIENTO");
    ASSERT_NO_CONTIENE(salida, "RECAiDA");
    free(salida);
    ASSERT_TEXTO("RECAIDA", "SELECT estado FROM lesion WHERE id = 1;");

    salida = correr_con_guion(modificar_lesion, LESION_INICIO "7\n0\n0\n");
    ASSERT_CONTIENE(salida, "Estado: Recaida");
    ASSERT_NO_CONTIENE(salida, "RECAIDA");
    free(salida);
}

static void test_lesion_eliminar_ficha_y_cancelar(void)
{
    preparar_lesion();

    correr(eliminar_lesion, "0\n0\n", "ID a eliminar (0 para cancelar): ", EXITO);
    correr(eliminar_lesion, "0\n1\nn\n", "--- Lesion 1 (valores actuales) ---", EXITO);
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM lesion;"));

    correr(modificar_lesion, "0\n0\n", "ID Lesion a Modificar (0 para cancelar): ", EXITO);
    assert_lesion_sin_cambios();
}

int main(void)
{
    if (!fixture_iniciar(PERFIL_TEST, g_entrada_path, sizeof(g_entrada_path), "_entrada.txt"))
    {
        return 1;
    }
    snprintf(g_salida_path, sizeof(g_salida_path), "%s" TEST_SEP "%s_salida.txt", get_data_dir(),
             PERFIL_TEST);

    UNITY_BEGIN();

    RUN_TEST(test_camiseta_ficha_actual_y_cancelar);
    RUN_TEST(test_camiseta_modificar_guarda);
    RUN_TEST(test_botin_ficha_actual_y_cancelar);
    RUN_TEST(test_botin_nombre_vacio_se_vuelve_a_pedir);
    RUN_TEST(test_cancha_cancelar_y_modificar);
    RUN_TEST(test_lesion_ficha_y_actual);
    RUN_TEST(test_lesion_modificar_todo_cancela);
    RUN_TEST(test_lesion_modificar_todo_guarda);
    RUN_TEST(test_lesion_estados_unificados);
    RUN_TEST(test_lesion_eliminar_ficha_y_cancelar);

    return fixture_terminar();
}
