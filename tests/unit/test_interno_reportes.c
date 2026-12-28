/* reportes.c por dentro: reportes que no se pueden crear o cerrar, y su estado en la lista. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"

#include "utils.h"
#include <stdio.h>
#include <stdlib.h>

static errno_t falso_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    if (FALLA(fopen_s))
    {
        *f = NULL;
        return 13;
    }
    if (FALLA(sin_archivo))
    {
        *f = NULL;
        return 0;
    }
    return fopen_s(f, ruta, modo);
}

static int falso_app_cerrar_exportacion(FILE *f, const char *ruta, const char *prefijo)
{
    if (FALLA(app_cerrar_exportacion))
    {
        fclose(f);
        return 0;
    }
    return app_cerrar_exportacion(f, ruta, prefijo);
}

#define fopen_s falso_fopen_s
#define app_cerrar_exportacion falso_app_cerrar_exportacion
#include "../../reportes.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef fopen_s
#undef app_cerrar_exportacion

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static long long generados(void)
{
    return entorno_entero("SELECT COUNT(*) FROM reporte_generado");
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    g_falla = NULL;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void (*const REPORTES[])(void) = {generar_reporte_general_html,
                                         generar_reporte_rendimiento_txt};

static void test_un_reporte_que_no_se_puede_crear_no_se_registra(void)
{
    const char *fallas[] = {"fopen_s", "sin_archivo"};
    for (int i = 0; i < 2; i++)
    {
        for (int j = 0; j < 2; j++)
        {
            g_falla = fallas[j];
            mono_guion(REPORTES[i], "\n");
            TEST_ASSERT_TRUE(contiene("Error al crear archivo: "));
            TEST_ASSERT_FALSE(contiene("generado: "));
        }
    }
    TEST_ASSERT_EQUAL_INT64(0, generados());
}

static void test_un_reporte_que_no_se_termina_de_escribir_no_se_registra(void)
{
    g_falla = "app_cerrar_exportacion";
    mono_guion(REPORTES[0], "\n");
    mono_guion(REPORTES[1], "\n");
    TEST_ASSERT_EQUAL_INT64(0, generados());
    g_falla = NULL;
    mono_guion(REPORTES[0], "\n");
    mono_guion(REPORTES[1], "\n");
    TEST_ASSERT_EQUAL_INT64(2, generados());
}

static void test_la_lista_dice_si_esta_activo(void)
{
    entorno_sql("DELETE FROM reporte_config;"
                "INSERT INTO reporte_config(id, nombre, descripcion, periodicidad, habilitado) "
                "VALUES(1, 'Uno', 'a', 'diario', 1), (2, 'Dos', 'b', 'mensual', 0)");
    mono_guion(listar_reportes_config, "\n");
    TEST_ASSERT_TRUE(contiene("1. Uno [diario] ACTIVO"));
    TEST_ASSERT_TRUE(contiene("2. Dos [mensual] INACTIVO"));
}

/* Se agrupaba por "02/01/2", o sea por dia. */
static void test_el_rendimiento_se_agrupa_por_mes(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "resultado) VALUES(1, 1, '02/01/2026 10:00', 1, 0, 1, 1), "
                "(2, 1, '15/01/2026 10:00', 1, 0, 1, 2), (3, 1, '2026-02-01 10:00', 1, 0, 1, 3)");
    mono_guion(generar_reporte_rendimiento_txt, "\n");
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, "SELECT archivo FROM reporte_generado "
                          "ORDER BY id DESC", -1, &stmt, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    char *texto = entorno_leer(get_export_path((const char *)sqlite3_column_text(stmt, 0)), NULL);
    sqlite3_finalize(stmt);
    TEST_ASSERT_NOT_NULL(texto);
    const char *febrero = strstr(texto, "2026-02        1     0     0     1");
    const char *enero = strstr(texto, "2026-01        2     1     1     0");
    TEST_ASSERT_TRUE(febrero && enero && febrero < enero);
    free(texto);
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_reportes"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_un_reporte_que_no_se_puede_crear_no_se_registra);
    RUN_TEST(test_un_reporte_que_no_se_termina_de_escribir_no_se_registra);
    RUN_TEST(test_la_lista_dice_si_esta_activo);
    RUN_TEST(test_el_rendimiento_se_agrupa_por_mes);
    entorno_cerrar();
    return UNITY_END();
}
