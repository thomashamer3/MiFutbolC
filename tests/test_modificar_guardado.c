#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

/*
 * Modificar y eliminar informan exito solo si el cambio se guardo: un UPDATE o
 * DELETE rechazado (trigger RAISE) o sobre un id inexistente tiene que avisar el
 * error. Tambien cubre las opciones de Modificar Cancha que no funcionaban.
 * Usa un perfil propio (mifutbol_test_modificar_guardado.db) y lo borra al terminar.
 */

#include "test_db_fixture.h"
#include "botin.h"
#include "camiseta.h"
#include "cancha.h"
#include "lesion.h"
#include "settings.h"
#include "utils.h"
#include <math.h>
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

#define PERFIL_TEST "test_modificar_guardado"
#define EXITO "OPERACION EXITOSA"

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

/* Corre el guion y comprueba que la salida tenga @p debe y no tenga @p no_debe. */
static void correr(void (*accion)(void), const char *guion, const char *debe, const char *no_debe)
{
    char *salida = correr_con_guion(accion, guion);
    if (debe)
    {
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(salida, debe), debe);
    }
    if (no_debe)
    {
        TEST_ASSERT_NULL_MESSAGE(strstr(salida, no_debe), no_debe);
    }
    free(salida);
}

static double consultar_double(const char *sql)
{
    sqlite3_stmt *stmt = NULL;
    double valor = -999.0;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, sql, -1, &stmt, NULL));
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        valor = sqlite3_column_double(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return valor;
}

/* Unity se compila sin soporte de double: se compara con tolerancia. */
#define ASSERT_COORD(esperado, sql) \
    TEST_ASSERT_TRUE_MESSAGE(fabs(consultar_double(sql) - (esperado)) < 1e-6, (sql))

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

static void rechazar(const char *evento, const char *tabla)
{
    char sql[256];
    snprintf(sql, sizeof(sql),
             "CREATE TRIGGER rechazo_%s_%s BEFORE %s ON %s BEGIN SELECT RAISE(ABORT, 'rechazado'); "
             "END;",
             evento, tabla, evento, tabla);
    exec_ok(sql);
}

void setUp(void)
{
    abrir_base_limpia();
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Titular');");
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(2, 'Suplente');");
}

void tearDown(void)
{
    cerrar_y_borrar_base();
}

static void test_db_actualizar_texto_por_id(void)
{
    const char *sql = "UPDATE camiseta SET nombre=? WHERE id=?";

    TEST_ASSERT_EQUAL_INT(1, db_actualizar_texto_por_id(sql, "Nueva", 1));
    ASSERT_TEXTO("Nueva", "SELECT nombre FROM camiseta WHERE id = 1;");

    TEST_ASSERT_EQUAL_INT(0, db_actualizar_texto_por_id(sql, "Nada", 99));

    rechazar("UPDATE", "camiseta");
    TEST_ASSERT_EQUAL_INT(0, db_actualizar_texto_por_id(sql, "Otra", 1));
    ASSERT_TEXTO("Nueva", "SELECT nombre FROM camiseta WHERE id = 1;");
}

static void test_camiseta_y_botin_rechazados(void)
{
    exec_ok("INSERT INTO botin(id, nombre) VALUES(1, 'Nike');");
    rechazar("UPDATE", "camiseta");
    rechazar("UPDATE", "botin");

    correr(editar_camiseta, "1\nOtra\n\n", "rechazado", EXITO);
    correr(editar_botin, "1\nAdidas\n\n", "rechazado", EXITO);

    ASSERT_TEXTO("Titular", "SELECT nombre FROM camiseta WHERE id = 1;");
    ASSERT_TEXTO("Nike", "SELECT nombre FROM botin WHERE id = 1;");
}

static void test_camiseta_eliminar_rechazado(void)
{
    rechazar("DELETE", "camiseta");

    correr(eliminar_camiseta, "1\ns\nBORRAR CAMISETA 1\n\n", "rechazado", EXITO);

    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM camiseta WHERE id = 1;"));
}

/* En una base nueva la fila de settings puede no existir: fijar igual la crea. */
static void test_botin_fijar_predeterminado(void)
{
    exec_ok("INSERT INTO botin(id, nombre) VALUES(1, 'Nike');");
    exec_ok("DELETE FROM settings;");

    correr(fijar_botin_predeterminado, "1\n\n", EXITO, NULL);
    TEST_ASSERT_EQUAL_INT(1,
                          consultar_int("SELECT botin_predeterminado FROM settings WHERE id = 1;"));

    rechazar("UPDATE", "settings");
    correr(fijar_botin_predeterminado, "0\n\n", "rechazado", "predeterminado eliminado");
    TEST_ASSERT_EQUAL_INT(1,
                          consultar_int("SELECT botin_predeterminado FROM settings WHERE id = 1;"));
}

/* Guion de modificar_lesion: salir del listado (0), la lesion 1, la pausa de su ficha y la opcion. */
#define LESION_INICIO "0\n1\n\n"
/* Eliminar muestra la ficha sin pausa: la confirmacion va justo debajo. */
#define ELIMINAR_LESION_INICIO "0\n1\n"

static void preparar_lesion(void)
{
    exec_ok("INSERT INTO lesion(id, jugador, tipo, descripcion, fecha, camiseta_id, estado) "
            "VALUES(1, 'Yo', 'Esguince', 'Tobillo', '2025-01-01 10:00', 1, 'ACTIVA');");
}

static void test_lesion_rechazada_no_informa_exito(void)
{
    preparar_lesion();
    rechazar("UPDATE", "lesion");
    rechazar("DELETE", "lesion");

    /* Cada error consume una pausa y despues el menu vuelve a pedir opcion (0). */
    correr(modificar_lesion, LESION_INICIO "1\nOtro\n\n0\n", "rechazado", EXITO);
    correr(modificar_lesion, LESION_INICIO "4\n0\n2\n\n0\n", "rechazado", EXITO);
    correr(modificar_lesion, LESION_INICIO "6\nn\n\n0\n", "rechazado", EXITO);
    correr(modificar_lesion, LESION_INICIO "7\nOtro\nOtra\n\n2\n1\n\n0\n", "rechazado", EXITO);
    correr(eliminar_lesion, ELIMINAR_LESION_INICIO "s\n\n", "rechazado", EXITO);

    ASSERT_TEXTO("Esguince", "SELECT tipo FROM lesion WHERE id = 1;");
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT camiseta_id FROM lesion WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM lesion WHERE id = 1;"));
}

static void test_lesion_modificar_normal(void)
{
    preparar_lesion();

    correr(modificar_lesion, LESION_INICIO "1\nOtro\n\n0\n", "Tipo Modificado", NULL);
    ASSERT_TEXTO("Otro", "SELECT tipo FROM lesion WHERE id = 1;");

    correr(eliminar_lesion, ELIMINAR_LESION_INICIO "s\n\n", "Eliminada", NULL);
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM lesion;"));
}

static void preparar_cancha(void)
{
    exec_ok("INSERT INTO cancha(id, nombre, tiene_marcador, tiene_grabacion, latitud, longitud) "
            "VALUES(1, 'Vieja', 1, 0, -34.5, -58.4);");
}

/* Guion de modificar_cancha: cancha 1, la opcion y sus datos, la pausa y 0 para salir. */
static void test_cancha_grabacion_y_marcador(void)
{
    preparar_cancha();

    correr(modificar_cancha, "1\n21\n1\n\n0\n", "Campo actualizado correctamente.", NULL);
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT tiene_grabacion FROM cancha WHERE id = 1;"));

    /* Un valor invalido se vuelve a pedir; con EOF despues no se guarda nada. */
    correr(modificar_cancha, "1\n22\n7\n", "Opcion invalida.", "Campo actualizado");
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT tiene_marcador FROM cancha WHERE id = 1;"));

    correr(modificar_cancha, "1\n22\n7\n2\n\n0\n", "Campo actualizado correctamente.", NULL);
    TEST_ASSERT_EQUAL_INT(2, consultar_int("SELECT tiene_marcador FROM cancha WHERE id = 1;"));
}

static void test_cancha_cantidad_invalida_se_vuelve_a_pedir(void)
{
    preparar_cancha();

    correr(modificar_cancha, "1\n17\n0\n-3\n4\n\n0\n", "La cantidad debe ser mayor a 0.", NULL);
    TEST_ASSERT_EQUAL_INT(4, consultar_int("SELECT cantidad_canchas FROM cancha WHERE id = 1;"));

    correr(modificar_cancha, "1\n17\n0\n", "La cantidad debe ser mayor a 0.", "Campo actualizado");
    TEST_ASSERT_EQUAL_INT(4, consultar_int("SELECT cantidad_canchas FROM cancha WHERE id = 1;"));
}

static void test_cancha_coordenadas(void)
{
    preparar_cancha();

    correr(modificar_cancha, "1\n23\n95, 10\n\n0\n", "Coordenadas invalidas", "Campo actualizado");
    correr(modificar_cancha, "1\n23\n-34.6, 200\n\n0\n", "Coordenadas invalidas",
           "Campo actualizado");
    correr(modificar_cancha, "1\n23\nabc, -58\n\n0\n", "Coordenadas invalidas",
           "Campo actualizado");
    ASSERT_COORD(-34.5, "SELECT latitud FROM cancha WHERE id = 1;");
    ASSERT_COORD(-58.4, "SELECT longitud FROM cancha WHERE id = 1;");

    correr(modificar_cancha, "1\n23\n-31.42, -64.18\n\n0\n", "Campo actualizado correctamente.",
           NULL);
    ASSERT_COORD(-31.42, "SELECT latitud FROM cancha WHERE id = 1;");
    ASSERT_COORD(-64.18, "SELECT longitud FROM cancha WHERE id = 1;");
}

/* Completar Informacion (24) en una cancha que solo tiene nombre, con coordenadas. */
#define COMPLETAR_GUION                                                                            \
    "222\nCalle 1\nCentro\n5\n2\n1\n1\n08:00\n23:00\n100\n150\n1\n2\n2\n1\n3\nhabilitada\n"      \
    "Linda\nWhatsApp 123\n1\n1\n"

static void test_cancha_completar_informacion(void)
{
    exec_ok("INSERT INTO cancha(id, nombre) VALUES(1, 'Vieja');");
    ModeType modo_original = settings_get()->mode;
    settings_get()->mode = MODE_ADVANCED;

    correr(modificar_cancha, "1\n24\n" COMPLETAR_GUION "-31.42, -64.18\n\n0\n",
           "Campo actualizado correctamente.", "Opcion invalida.");

    ASSERT_TEXTO("222", "SELECT telefono FROM cancha WHERE id = 1;");
    ASSERT_TEXTO("Centro", "SELECT localidad FROM cancha WHERE id = 1;");
    TEST_ASSERT_EQUAL_INT(3, consultar_int("SELECT cantidad_canchas FROM cancha WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT tiene_grabacion FROM cancha WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT tiene_marcador FROM cancha WHERE id = 1;"));
    ASSERT_COORD(-31.42, "SELECT latitud FROM cancha WHERE id = 1;");
    ASSERT_COORD(-64.18, "SELECT longitud FROM cancha WHERE id = 1;");

    settings_get()->mode = modo_original;
}

/* Coordenadas invalidas al completar: se guarda el resto y se conservan las anteriores. */
static void test_cancha_completar_coordenadas_invalidas(void)
{
    exec_ok("INSERT INTO cancha(id, nombre, latitud, longitud) VALUES(1, 'Vieja', -34.5, -58.4);");
    ModeType modo_original = settings_get()->mode;
    settings_get()->mode = MODE_ADVANCED;

    correr(modificar_cancha, "1\n24\n" COMPLETAR_GUION "95, 10\n\n0\n", "Coordenadas invalidas",
           NULL);

    ASSERT_TEXTO("222", "SELECT telefono FROM cancha WHERE id = 1;");
    ASSERT_COORD(-34.5, "SELECT latitud FROM cancha WHERE id = 1;");
    ASSERT_COORD(-58.4, "SELECT longitud FROM cancha WHERE id = 1;");

    settings_get()->mode = modo_original;
}

static void test_cancha_eliminar(void)
{
    preparar_cancha();

    correr(eliminar_cancha, "0\n", NULL, "no existe");
    correr(eliminar_cancha, "9\n\n", "no existe", NULL);

    rechazar("DELETE", "cancha");
    correr(eliminar_cancha, "1\ns\nBORRAR CANCHA 1\n\n", "rechazado", EXITO);
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM cancha WHERE id = 1;"));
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

    RUN_TEST(test_db_actualizar_texto_por_id);
    RUN_TEST(test_camiseta_y_botin_rechazados);
    RUN_TEST(test_camiseta_eliminar_rechazado);
    RUN_TEST(test_botin_fijar_predeterminado);
    RUN_TEST(test_lesion_rechazada_no_informa_exito);
    RUN_TEST(test_lesion_modificar_normal);
    RUN_TEST(test_cancha_grabacion_y_marcador);
    RUN_TEST(test_cancha_cantidad_invalida_se_vuelve_a_pedir);
    RUN_TEST(test_cancha_coordenadas);
    RUN_TEST(test_cancha_completar_informacion);
    RUN_TEST(test_cancha_completar_coordenadas_invalidas);
    RUN_TEST(test_cancha_eliminar);

    return fixture_terminar();
}
