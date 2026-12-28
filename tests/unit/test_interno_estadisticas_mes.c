/* estadisticas_mes.c por dentro: el texto no se sale del buffer. */
#include "helpers/entorno.h"
#include "mocks/mock_memoria.h"

#include "../../estadisticas_mes.c" // NOSONAR: es la forma de llegar a sus funciones static

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static size_t armar(char *buf, size_t tam)
{
    sqlite3_stmt *stmt = NULL;
    size_t pos = 0;
    preparar_consulta(&stmt);
    TEST_ASSERT_NOT_NULL(stmt);
    procesar_resultados_a_buf(stmt, buf, tam, &pos);
    sqlite3_finalize(stmt);
    return pos;
}

static void dos_meses(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(1, 1, '2026-01-02 10:00', 2, 1, 1),"
                "(2, 1, '2026-02-02 10:00', 3, 0, 1)");
}

static void test_un_bloque_por_mes_del_mas_nuevo_al_mas_viejo(void)
{
    char buf[1024];
    dos_meses();
    size_t pos = armar(buf, sizeof(buf));
    TEST_ASSERT_EQUAL_size_t(strlen(buf), pos);
    TEST_ASSERT_EQUAL_STRING(
        "Mes: 2026-02\n----------------------------------------\n"
        "Roja                           | PJ: 1 | G: 3 | A: 0 | G/P: 3.00 | A/P: 0.00\n\n"
        "Mes: 2026-01\n----------------------------------------\n"
        "Roja                           | PJ: 1 | G: 2 | A: 1 | G/P: 2.00 | A/P: 1.00\n",
        buf);
}

static void test_lo_que_no_entra_se_corta_dentro_del_buffer(void)
{
    char buf[16];
    dos_meses();
    memset(buf, '#', sizeof(buf));
    TEST_ASSERT_EQUAL_size_t(7, armar(buf, 8));
    TEST_ASSERT_EQUAL_STRING("Mes: 20", buf);
    TEST_ASSERT_EQUAL_CHAR('#', buf[8]);
    TEST_ASSERT_EQUAL_size_t(0, armar(NULL, 0));
}

static void test_sin_partidos(void)
{
    char buf[64];
    size_t pos = armar(buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("No hay estadisticas registradas.\n", buf);
    TEST_ASSERT_EQUAL_size_t(strlen(buf), pos);
    TEST_ASSERT_EQUAL_size_t(0, armar(NULL, 0));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_estadisticas_mes"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_un_bloque_por_mes_del_mas_nuevo_al_mas_viejo);
    RUN_TEST(test_lo_que_no_entra_se_corta_dentro_del_buffer);
    RUN_TEST(test_sin_partidos);
    entorno_cerrar();
    return UNITY_END();
}
