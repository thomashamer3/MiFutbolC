/*
 * Restaurar o importar una base con la conexion abierta: el archivo vivo no
 * se pisa, los datos importados se ven en la conexion y la base sigue integra.
 */
#include "unity/unity.h"
#include "compat_port.h"
#include "backup.h"
#include "db.h"
#include "test_db_fixture.h"
#include <stdio.h>

#define PERFIL_TEST "test_backup"

static char g_externa_path[1100];

void setUp(void)
{
    abrir_base_limpia();
}

void tearDown(void)
{
    cerrar_y_borrar_base();
    remove(g_externa_path);
}

static void test_restaurar_con_conexion_abierta_ve_los_datos(void)
{
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Importada');");
    char sql[1200];
    remove(g_externa_path);
    snprintf(sql, sizeof(sql), "VACUUM INTO '%s';", g_externa_path);
    exec_ok(sql);
    /* El borrado queda en el WAL de la base viva: pisar el archivo no lo veria. */
    exec_ok("DELETE FROM camiseta;");

    TEST_ASSERT_EQUAL_INT(1, backup_test_restaurar_base_desde(g_externa_path, g_db_path));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM camiseta WHERE nombre = 'Importada';"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM pragma_integrity_check"
                                           " WHERE integrity_check = 'ok';"));
}

static void test_restaurar_origen_invalido_no_toca_la_base(void)
{
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Actual');");
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, g_externa_path, "wb"));
    fputs("esto no es una base SQLite", f);
    fclose(f);

    TEST_ASSERT_EQUAL_INT(0, backup_test_restaurar_base_desde(g_externa_path, g_db_path));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM camiseta WHERE nombre = 'Actual';"));
}

int main(void)
{
    if (!fixture_iniciar(PERFIL_TEST, g_externa_path, sizeof(g_externa_path), "_externa.db"))
    {
        return 1;
    }

    UNITY_BEGIN();

    RUN_TEST(test_restaurar_con_conexion_abierta_ve_los_datos);
    RUN_TEST(test_restaurar_origen_invalido_no_toca_la_base);

    return fixture_terminar();
}
