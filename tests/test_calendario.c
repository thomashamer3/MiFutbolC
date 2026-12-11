#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

/*
 * Consultas del calendario por mes y por dia, y busqueda de partidos por
 * botin. Usa un perfil propio (mifutbol_test_calendario.db) y lo borra al
 * terminar.
 */

#include "test_db_fixture.h"
#include "calendario.h"
#include <string.h>

#define PERFIL_TEST "test_calendario"

static void insertar_partido(long long id, const char *fecha)
{
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
             "mes_anio) VALUES(%lld, 1, '%s', 0, 0, 1, '');",
             id, fecha);
    exec_ok(sql);
}

void setUp(void)
{
    abrir_base_limpia();
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Titular');");
    exec_ok("INSERT INTO cancha(id, nombre) VALUES(1, 'Cancha');");
    insertar_partido(1, "2019-02-28 23:59");
    insertar_partido(2, "2019-03-01 10:00");
    insertar_partido(3, "2019-03-15 09:00");
    insertar_partido(4, "2019-03-15 20:00");
    insertar_partido(5, "2019-03-31 23:59");
    insertar_partido(6, "2019-04-01 00:00");
    insertar_partido(7, "15/03/2019 10:00"); /* formato viejo: el calendario no lo muestra */
    insertar_partido(8, "2019-03");          /* sin dia: no marca ningun dia */
}

void tearDown(void)
{
    cerrar_y_borrar_base();
}

/* Solo los dias de marzo con partido, sin pasarse a febrero ni a abril. */
static void test_dias_con_partido_del_mes(void)
{
    unsigned esperado = (1U << 0) | (1U << 14) | (1U << 30);
    TEST_ASSERT_EQUAL_HEX32(esperado, calendario_test_dias_partido(3, 2019));
    TEST_ASSERT_EQUAL_HEX32(1U << 27, calendario_test_dias_partido(2, 2019));
    TEST_ASSERT_EQUAL_HEX32(1U << 0, calendario_test_dias_partido(4, 2019));
    TEST_ASSERT_EQUAL_HEX32(0, calendario_test_dias_partido(5, 2019));
    /* Septiembre: el limite superior del rango pasa de '9' al caracter siguiente. */
    insertar_partido(9, "2019-09-30 10:00");
    insertar_partido(10, "2019-10-01 10:00");
    TEST_ASSERT_EQUAL_HEX32(1U << 29, calendario_test_dias_partido(9, 2019));
}

static void test_partidos_de_un_dia(void)
{
    TEST_ASSERT_EQUAL_INT(2, calendario_test_partidos_del_dia("2019-03-15"));
    TEST_ASSERT_EQUAL_INT(1, calendario_test_partidos_del_dia("2019-03-01"));
    TEST_ASSERT_EQUAL_INT(1, calendario_test_partidos_del_dia("2019-03-31"));
    TEST_ASSERT_EQUAL_INT(0, calendario_test_partidos_del_dia("2019-03-16"));
}

static void assert_busca_con_indice(const char *sql)
{
    sqlite3_stmt *stmt = NULL;
    char plan[512] = "";
    size_t usado = 0;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, sql, -1, &stmt, NULL));
    while (sqlite3_step(stmt) == SQLITE_ROW && usado < sizeof(plan) - 1)
    {
        const char *paso = (const char *)sqlite3_column_text(stmt, 3);
        int escrito = snprintf(plan + usado, sizeof(plan) - usado, "%s", paso ? paso : "");
        usado += escrito > 0 ? (size_t)escrito : 0;
    }
    sqlite3_finalize(stmt);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(plan, "SEARCH partido USING"), plan);
}

/* Borrar o listar un botin cuenta sus partidos: sin indice recorria la tabla entera. */
static void test_busqueda_por_botin_usa_indice(void)
{
    assert_busca_con_indice("EXPLAIN QUERY PLAN SELECT COUNT(*) FROM partido WHERE botin_id = 1;");
}

static void test_busqueda_del_mes_usa_indice(void)
{
    assert_busca_con_indice(calendario_test_sql_mes());
}

int main(void)
{
    if (!fixture_iniciar(PERFIL_TEST, NULL, 0, NULL))
    {
        return 1;
    }
    db_close();

    UNITY_BEGIN();

    RUN_TEST(test_dias_con_partido_del_mes);
    RUN_TEST(test_partidos_de_un_dia);
    RUN_TEST(test_busqueda_por_botin_usa_indice);
    RUN_TEST(test_busqueda_del_mes_usa_indice);

    return fixture_terminar();
}
