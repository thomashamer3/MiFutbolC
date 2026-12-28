#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

/*
 * Borrados de Camiseta, Cancha y Botin: no dejan huerfanos (lesiones,
 * inventario, gastos), preguntan por los gastos en Finanzas una sola vez y, si
 * algo falla a mitad, no borran nada.
 * Usa un perfil propio (mifutbol_test_borrados.db) y lo borra al terminar.
 */

#include "test_db_fixture.h"
#include "test_guion.h"
#include "botin.h"
#include "camiseta.h"
#include "cancha.h"
#include "mocks/mock_base.h"
#include "partido.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>

#define PERFIL_TEST "test_borrados"
#define EXITO "OPERACION EXITOSA"
#define PREGUNTA_GASTOS "gastos de cancha de esos 2 partido(s)"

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

#define CONTAR(esperado, sql) TEST_ASSERT_EQUAL_INT_MESSAGE((esperado), consultar_int(sql), (sql))

static void insertar_partido(int id, int cancha_id, int camiseta_id)
{
    char sql[320];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
             "mes_anio, resultado, diferencia_gol, precio) "
             "VALUES(%d, %d, '2025-10-01 10:00', 1, 0, %d, '2025-10', 1, 1, 500);",
             id, cancha_id, camiseta_id);
    exec_ok(sql);
}

/* Gasto de cancha del partido en Finanzas, con el formato que usa crear_transaccion_partido. */
static void insertar_gasto(int partido_id)
{
    char sql[320];
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento(fecha, tipo, categoria, descripcion, monto, "
             "item_especifico) VALUES('2025-10-01', 1, 5, 'Pago por alquiler de cancha', 500, "
             "'(%d |Cancha:A |Fecha:01/10/2025 10:00)');",
             partido_id);
    exec_ok(sql);
}

static void insertar_lesion(int id, int camiseta_id, int partido_id)
{
    char sql[320];
    snprintf(sql, sizeof(sql),
             "INSERT INTO lesion(id, jugador, tipo, descripcion, fecha, camiseta_id, partido_id) "
             "VALUES(%d, 'Yo', 'Esguince', 'Tobillo', '2025-10-01', %d, %d);",
             id, camiseta_id, partido_id);
    exec_ok(sql);
}

static void bloquear(const char *tabla, const char *condicion, const char *motivo)
{
    char sql[320];
    snprintf(sql, sizeof(sql),
             "CREATE TRIGGER bloqueo_%s BEFORE DELETE ON %s WHEN %s "
             "BEGIN SELECT RAISE(ABORT, '%s'); END;",
             tabla, tabla, condicion, motivo);
    exec_ok(sql);
}

/*
 * Camiseta 1: partidos 1 y 2 (con gasto), lesiones 1 y 2, e item de inventario.
 * Camiseta 2: partido 3 (con gasto) y lesion 3, que es del partido 1.
 * Cancha 1: partidos 1 y 2; cancha 2: partido 3.
 */
void setUp(void)
{
    abrir_base_limpia();
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Titular');");
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(2, 'Suplente');");
    exec_ok("INSERT INTO cancha(id, nombre) VALUES(1, 'Vieja');");
    exec_ok("INSERT INTO cancha(id, nombre) VALUES(2, 'Nueva');");
    insertar_partido(1, 1, 1);
    insertar_partido(2, 1, 1);
    insertar_partido(3, 2, 2);
    for (int id = 1; id <= 3; id++)
    {
        insertar_gasto(id);
    }
    insertar_lesion(1, 1, 1);
    insertar_lesion(2, 1, 2);
    insertar_lesion(3, 2, 1);
    exec_ok("INSERT INTO inventario_item(id, tipo, nombre, camiseta_id) VALUES(1, 1, 'Titular', "
            "1);");
}

void tearDown(void)
{
    cerrar_y_borrar_base();
}

/* Lo del setUp sigue en su lugar. */
static void assert_nada_borrado(void)
{
    CONTAR(2, "SELECT COUNT(*) FROM camiseta;");
    CONTAR(2, "SELECT COUNT(*) FROM cancha;");
    CONTAR(3, "SELECT COUNT(*) FROM partido;");
    CONTAR(3, "SELECT COUNT(*) FROM financiamiento;");
    CONTAR(3, "SELECT COUNT(*) FROM lesion WHERE partido_id IS NOT NULL;");
    CONTAR(1, "SELECT camiseta_id FROM inventario_item WHERE id = 1;");
}

/* Con lesiones (y sin partidos) el borrado simple no corre: se ofrece el menu. */
static void test_camiseta_con_lesiones_bloquea_borrado_simple(void)
{
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(3, 'Lesionada');");
    insertar_lesion(4, 3, 0);
    exec_ok("UPDATE lesion SET partido_id = NULL WHERE id = 4;");

    correr(eliminar_camiseta, "3\n0\n", "0 partido(s) y 1 lesion(es)", EXITO);

    CONTAR(1, "SELECT COUNT(*) FROM camiseta WHERE id = 3;");
    CONTAR(1, "SELECT COUNT(*) FROM lesion WHERE id = 4;");
}

/* Sin partidos ni lesiones se borra y el inventario queda sin camiseta. */
static void test_camiseta_sin_partidos_libera_inventario(void)
{
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(3, 'Sola');");
    exec_ok("INSERT INTO inventario_item(id, tipo, nombre, camiseta_id) VALUES(2, 1, 'Sola', 3);");

    correr(eliminar_camiseta, "3\ns\nBORRAR CAMISETA 3\n\n", EXITO, NULL);

    CONTAR(0, "SELECT COUNT(*) FROM camiseta WHERE id = 3;");
    CONTAR(1, "SELECT COUNT(*) FROM inventario_item WHERE id = 2 AND camiseta_id IS NULL;");
}

/* La respuesta por defecto (ENTER) conserva los gastos en Finanzas. */
static void test_camiseta_cascada_conserva_gastos(void)
{
    char *salida = correr_con_guion(eliminar_camiseta, "1\n2\ns\nBORRAR CAMISETA 1\n\n\n");
    TEST_ASSERT_NOT_NULL(strstr(salida, "2 partido(s) y 2 lesion(es)"));
    TEST_ASSERT_NOT_NULL(strstr(salida, PREGUNTA_GASTOS));
    TEST_ASSERT_NOT_NULL(strstr(salida, EXITO));
    free(salida);

    CONTAR(0, "SELECT COUNT(*) FROM camiseta WHERE id = 1;");
    CONTAR(0, "SELECT COUNT(*) FROM partido WHERE camiseta_id = 1;");
    CONTAR(0, "SELECT COUNT(*) FROM lesion WHERE camiseta_id = 1;");
    CONTAR(1, "SELECT COUNT(*) FROM inventario_item WHERE id = 1 AND camiseta_id IS NULL;");
    CONTAR(3, "SELECT COUNT(*) FROM financiamiento;");
    /* La lesion de otra camiseta queda sin partido, no se borra. */
    CONTAR(1, "SELECT COUNT(*) FROM lesion WHERE id = 3 AND partido_id IS NULL;");
    CONTAR(1, "SELECT COUNT(*) FROM partido WHERE id = 3;");
}

static void test_camiseta_cascada_borra_gastos(void)
{
    correr(eliminar_camiseta, "1\n2\ns\nBORRAR CAMISETA 1\nS\n\n", EXITO, NULL);

    CONTAR(0, "SELECT COUNT(*) FROM partido WHERE camiseta_id = 1;");
    CONTAR(1, "SELECT COUNT(*) FROM financiamiento;");
    CONTAR(1, "SELECT COUNT(*) FROM financiamiento WHERE item_especifico LIKE '(3 |%';");
}

/* Sin gastos asociados no se pregunta (el guion no trae la respuesta). */
static void test_camiseta_cascada_sin_gastos_no_pregunta(void)
{
    exec_ok("DELETE FROM financiamiento;");

    correr(eliminar_camiseta, "1\n2\ns\nBORRAR CAMISETA 1\n\n", EXITO, "Finanzas");

    CONTAR(0, "SELECT COUNT(*) FROM camiseta WHERE id = 1;");
}

/* El segundo partido no se puede borrar: el primero, los gastos y lo demas vuelven. */
static void test_camiseta_cascada_falla_en_partido(void)
{
    bloquear("partido", "OLD.id = 2", "partido bloqueado");

    correr(eliminar_camiseta, "1\n2\ns\nBORRAR CAMISETA 1\nS\n\n", "partido bloqueado", EXITO);

    assert_nada_borrado();
}

/* Las lesiones se borran despues de los partidos: el ROLLBACK devuelve los partidos. */
static void test_camiseta_cascada_falla_en_lesion(void)
{
    bloquear("lesion", "OLD.camiseta_id = 1", "lesion bloqueada");

    correr(eliminar_camiseta, "1\n2\ns\nBORRAR CAMISETA 1\nS\n\n", "lesion bloqueada", EXITO);

    assert_nada_borrado();
}

/* Reasignar mueve partidos y lesiones a la otra camiseta antes de borrar. */
static void test_camiseta_reasignar_mueve_lesiones(void)
{
    correr(eliminar_camiseta, "1\n1\n2\ns\nBORRAR CAMISETA 1\n\n", EXITO, NULL);

    CONTAR(0, "SELECT COUNT(*) FROM camiseta WHERE id = 1;");
    CONTAR(3, "SELECT COUNT(*) FROM partido WHERE camiseta_id = 2;");
    CONTAR(3, "SELECT COUNT(*) FROM lesion WHERE camiseta_id = 2;");
    CONTAR(3, "SELECT COUNT(*) FROM financiamiento;");
    CONTAR(1, "SELECT COUNT(*) FROM inventario_item WHERE id = 1 AND camiseta_id IS NULL;");
}

static void test_cancha_cascada_conserva_gastos(void)
{
    correr(eliminar_cancha, "1\n2\ns\nBORRAR CANCHA 1\n\n\n", PREGUNTA_GASTOS, NULL);

    CONTAR(0, "SELECT COUNT(*) FROM cancha WHERE id = 1;");
    CONTAR(0, "SELECT COUNT(*) FROM partido WHERE cancha_id = 1;");
    CONTAR(3, "SELECT COUNT(*) FROM financiamiento;");
    /* Las lesiones de esos partidos quedan sin partido. */
    CONTAR(3, "SELECT COUNT(*) FROM lesion;");
    CONTAR(3, "SELECT COUNT(*) FROM lesion WHERE partido_id IS NULL;");
}

static void test_cancha_cascada_borra_gastos(void)
{
    correr(eliminar_cancha, "1\n2\ns\nBORRAR CANCHA 1\nS\n\n", EXITO, NULL);

    CONTAR(0, "SELECT COUNT(*) FROM partido WHERE cancha_id = 1;");
    CONTAR(1, "SELECT COUNT(*) FROM financiamiento;");
    CONTAR(1, "SELECT COUNT(*) FROM partido WHERE id = 3;");
}

static void test_cancha_cascada_falla_a_mitad(void)
{
    bloquear("partido", "OLD.id = 2", "partido bloqueado");

    correr(eliminar_cancha, "1\n2\ns\nBORRAR CANCHA 1\nS\n\n", "partido bloqueado", EXITO);

    assert_nada_borrado();
}

/* El DELETE de la cancha va al final: si falla, los partidos y gastos vuelven. */
static void test_cancha_cascada_falla_en_cancha(void)
{
    bloquear("cancha", "OLD.id = 1", "cancha bloqueada");

    correr(eliminar_cancha, "1\n2\ns\nBORRAR CANCHA 1\nS\n\n", "cancha bloqueada", EXITO);

    assert_nada_borrado();
}

static void preparar_botin_predeterminado(void)
{
    exec_ok("INSERT INTO botin(id, nombre) VALUES(1, 'Nike');");
    exec_ok("INSERT OR IGNORE INTO settings(id, theme, language, mode, text_size, image_viewer) "
            "VALUES(1, 0, 0, 0, 1, '');");
    exec_ok("UPDATE settings SET botin_predeterminado = 1 WHERE id = 1;");
    CONTAR(1, "SELECT botin_predeterminado FROM settings WHERE id = 1;");
}

static void test_botin_eliminar_limpia_predeterminado(void)
{
    preparar_botin_predeterminado();

    correr(eliminar_botin, "1\ns\n\n", EXITO, NULL);

    CONTAR(0, "SELECT COUNT(*) FROM botin;");
    CONTAR(0, "SELECT botin_predeterminado FROM settings WHERE id = 1;");
}

/* Si el DELETE del botin falla, el predeterminado vuelve con el ROLLBACK. */
static void test_botin_eliminar_rechazado_conserva_predeterminado(void)
{
    preparar_botin_predeterminado();
    bloquear("botin", "1", "rechazado");

    correr(eliminar_botin, "1\ns\n\n", "rechazado", EXITO);

    CONTAR(1, "SELECT COUNT(*) FROM botin;");
    CONTAR(1, "SELECT botin_predeterminado FROM settings WHERE id = 1;");
}

/* Sin poder contar sus partidos no se sabe si se puede borrar: no se borra. */
static void test_botin_error_al_contar_no_borra(void)
{
    preparar_botin_predeterminado();
    exec_ok("DROP TABLE partido;");

    correr(eliminar_botin, "1\ns\n\n", "No se pudo verificar", EXITO);

    CONTAR(1, "SELECT COUNT(*) FROM botin;");
    CONTAR(1, "SELECT botin_predeterminado FROM settings WHERE id = 1;");
}

/* RELEASE es el que guarda: si la base esta ocupada, no se borra nada, se avisa y la
 * transaccion no queda abierta (se llevaria lo que se guarde despues). */
static void test_si_no_se_puede_guardar_no_se_borra(void)
{
    static const struct
    {
        void (*accion)(void);
        const char *guion;
        const char *aviso;
    } casos[] =
    {
        {eliminar_botin, "1\ns\n\n", "Error al eliminar el botin: No se pudo guardar"},
        {eliminar_camiseta, "1\n2\ns\nBORRAR CAMISETA 1\nS\n\n", "No se pudo guardar"},
        {eliminar_cancha, "1\n2\ns\nBORRAR CANCHA 1\nS\n\n", "No se pudo guardar"}
    };
    preparar_botin_predeterminado();
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        mock_base_fallar_sql("RELEASE");
        char *salida = correr_con_guion(casos[i].accion, casos[i].guion);
        mock_base_fallar_sql(NULL);
        TEST_ASSERT_TRUE_MESSAGE(sqlite3_get_autocommit(db), "transaccion abierta");
        TEST_ASSERT_NULL_MESSAGE(strstr(salida, EXITO), salida);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(salida, casos[i].aviso), salida);
        free(salida);
        assert_nada_borrado();
        CONTAR(1, "SELECT COUNT(*) FROM botin;");
    }

    mock_base_fallar_sql("RELEASE");
    int solo = partido_eliminar_por_id(1);
    int con_gasto = partido_eliminar_con_transaccion(2, 1);
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, solo);
    TEST_ASSERT_EQUAL_INT(0, con_gasto);
    TEST_ASSERT_TRUE(sqlite3_get_autocommit(db));
    TEST_ASSERT_NOT_NULL(strstr(partido_error_eliminar(), "No se pudo guardar"));
    assert_nada_borrado();
}

int main(void)
{
    if (!guion_iniciar(PERFIL_TEST))
    {
        return 1;
    }

    UNITY_BEGIN();

    RUN_TEST(test_camiseta_con_lesiones_bloquea_borrado_simple);
    RUN_TEST(test_camiseta_sin_partidos_libera_inventario);
    RUN_TEST(test_camiseta_cascada_conserva_gastos);
    RUN_TEST(test_camiseta_cascada_borra_gastos);
    RUN_TEST(test_camiseta_cascada_sin_gastos_no_pregunta);
    RUN_TEST(test_camiseta_cascada_falla_en_partido);
    RUN_TEST(test_camiseta_cascada_falla_en_lesion);
    RUN_TEST(test_camiseta_reasignar_mueve_lesiones);
    RUN_TEST(test_cancha_cascada_conserva_gastos);
    RUN_TEST(test_cancha_cascada_borra_gastos);
    RUN_TEST(test_cancha_cascada_falla_a_mitad);
    RUN_TEST(test_cancha_cascada_falla_en_cancha);
    RUN_TEST(test_botin_eliminar_limpia_predeterminado);
    RUN_TEST(test_botin_eliminar_rechazado_conserva_predeterminado);
    RUN_TEST(test_botin_error_al_contar_no_borra);
    RUN_TEST(test_si_no_se_puede_guardar_no_se_borra);

    return fixture_terminar();
}
