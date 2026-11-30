#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

/*
 * Modificar de cancha, lesion, camiseta y botin con stdin que se cierra (EOF)
 * a mitad del flujo: la funcion tiene que volver (antes repetia para siempre) y
 * no guardar nada. Usa un perfil propio (mifutbol_test_modificar_eof.db en el
 * directorio de datos) y lo borra al terminar.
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

#define PERFIL_TEST "test_modificar_eof"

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

/* @p debe_mostrar prueba que el guion llego al pedido que se quiere cortar. */
static void correr(void (*accion)(void), const char *guion, const char *debe_mostrar)
{
    char *salida = correr_con_guion(accion, guion);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(salida, debe_mostrar), debe_mostrar);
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
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Titular');");
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(2, 'Suplente');");
}

void tearDown(void)
{
    cerrar_y_borrar_base();
}

/* Cada guion elige la cancha 1 y una opcion, y se corta en el pedido del valor. */
static void test_cancha_modificar_eof(void)
{
    exec_ok("INSERT INTO cancha(id, nombre, telefono, horario_apertura_min, "
            "techada_estado_codigo, tiene_iluminacion, precio_hora_dia_centavos) "
            "VALUES(1, 'Vieja', '111', 480, 1, 1, 5000);");

    correr(modificar_cancha, "1\n", "Opcion: ");
    correr(modificar_cancha, "1\n1\n", "Nuevo nombre: ");
    correr(modificar_cancha, "1\n2\nabc\n", "al menos un numero");
    correr(modificar_cancha, "1\n7\n", "Cancha techada:");
    correr(modificar_cancha, "1\n8\n", "Tiene iluminacion?");
    correr(modificar_cancha, "1\n9\n25:99\n", "Formato invalido");
    correr(modificar_cancha, "1\n11\n", "Precio por hora (Dia): ");

    ASSERT_TEXTO("Vieja", "SELECT nombre FROM cancha WHERE id = 1;");
    ASSERT_TEXTO("111", "SELECT telefono FROM cancha WHERE id = 1;");
    TEST_ASSERT_EQUAL_INT(480, consultar_int("SELECT horario_apertura_min FROM cancha WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT techada_estado_codigo FROM cancha WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT tiene_iluminacion FROM cancha WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(5000,
                          consultar_int("SELECT precio_hora_dia_centavos FROM cancha WHERE id = 1;"));
}

/* Con entrada completa el campo se sigue guardando. */
static void test_cancha_modificar_normal(void)
{
    exec_ok("INSERT INTO cancha(id, nombre) VALUES(1, 'Vieja');");

    correr(modificar_cancha, "1\n1\nNueva\n\n0\n", "Campo actualizado correctamente.");

    ASSERT_TEXTO("Nueva", "SELECT nombre FROM cancha WHERE id = 1;");
}

/* Guion de modificar_lesion: salir del listado (0), la lesion 1, la pausa de su ficha y la opcion. */
#define LESION_INICIO "0\n1\n\n"

static void preparar_lesion(void)
{
    exec_ok("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
            "mes_anio, resultado, diferencia_gol, precio) "
            "VALUES(1, 1, '2025-10-01 10:00', 1, 0, 1, '2025-10', 1, 0, 0);");
    exec_ok("INSERT INTO lesion(id, jugador, tipo, descripcion, fecha, camiseta_id, estado, "
            "partido_id) VALUES(1, 'Yo', 'Esguince', 'Tobillo', '2025-01-01 10:00', 1, 'ACTIVA', 1);");
}

static void test_lesion_modificar_eof(void)
{
    preparar_lesion();

    correr(modificar_lesion, LESION_INICIO "1\n", "Nuevo tipo de lesion (0 para cancelar): ");
    correr(modificar_lesion, LESION_INICIO "2\n", "Nueva descripcion (0 para cancelar): ");
    correr(modificar_lesion, LESION_INICIO "3\n", "Nueva fecha");
    correr(modificar_lesion, LESION_INICIO "4\n0\n9\n", "La camiseta no existe");
    correr(modificar_lesion, LESION_INICIO "5\n", "Seleccione nuevo estado");
    correr(modificar_lesion, LESION_INICIO "6\n", "asociar esta lesion");
    correr(modificar_lesion, LESION_INICIO "6\ns\n", "Nuevo ID del Partido");
    correr(modificar_lesion, LESION_INICIO "7\nOtro\nOtra\n\n9\n", "La camiseta no existe");

    ASSERT_TEXTO("Esguince", "SELECT tipo FROM lesion WHERE id = 1;");
    ASSERT_TEXTO("Tobillo", "SELECT descripcion FROM lesion WHERE id = 1;");
    ASSERT_TEXTO("2025-01-01 10:00", "SELECT fecha FROM lesion WHERE id = 1;");
    ASSERT_TEXTO("ACTIVA", "SELECT estado FROM lesion WHERE id = 1;");
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT camiseta_id FROM lesion WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT partido_id FROM lesion WHERE id = 1;"));
}

/* La fecha ahora pasa por input_date: se valida y se guarda en formato de base. */
static void test_lesion_modificar_fecha_normal(void)
{
    preparar_lesion();

    correr(modificar_lesion, LESION_INICIO "3\n05/06/2025 18:30\n\n0\n", "Fecha Modificada");
    ASSERT_TEXTO("2025-06-05 18:30", "SELECT fecha FROM lesion WHERE id = 1;");

    correr(modificar_lesion, LESION_INICIO "4\n0\n2\n\n0\n", "Camiseta Modificada");
    TEST_ASSERT_EQUAL_INT(2, consultar_int("SELECT camiseta_id FROM lesion WHERE id = 1;"));
}

static void test_camiseta_editar_eof(void)
{
    correr(editar_camiseta, "1\n", "Nuevo nombre (0 para cancelar): ");
    correr(editar_camiseta, "1\n\n", "El nombre no puede estar vacio.");

    ASSERT_TEXTO("Titular", "SELECT nombre FROM camiseta WHERE id = 1;");
}

static void test_botin_editar_eof(void)
{
    exec_ok("INSERT INTO botin(id, nombre) VALUES(1, 'Nike');");

    correr(editar_botin, "1\n", "Nuevo nombre (0 para cancelar): ");

    ASSERT_TEXTO("Nike", "SELECT nombre FROM botin WHERE id = 1;");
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

    RUN_TEST(test_cancha_modificar_eof);
    RUN_TEST(test_cancha_modificar_normal);
    RUN_TEST(test_lesion_modificar_eof);
    RUN_TEST(test_lesion_modificar_fecha_normal);
    RUN_TEST(test_camiseta_editar_eof);
    RUN_TEST(test_botin_editar_eof);

    return fixture_terminar();
}
