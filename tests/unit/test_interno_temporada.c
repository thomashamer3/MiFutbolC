/* temporada.c por dentro: datos invalidos, cancelaciones y archivos o consultas que fallan. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"

#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* SQLite devuelve NULL si no tiene memoria para convertir un texto. */
static const unsigned char *falso_column_text(sqlite3_stmt *stmt, int columna)
{
    return FALLA(sqlite3_column_text) ? NULL : sqlite3_column_text(stmt, columna);
}

/* Un fopen_s que dice que abrio y no da nada, y otro que devuelve el error. */
static errno_t falso_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    if (FALLA(fopen_s))
    {
        *f = NULL;
        return 0;
    }
    if (FALLA(fopen_s_error))
    {
        *f = NULL;
        return 13;
    }
    return fopen_s(f, ruta, modo);
}

static int falso_cerrar(FILE *f)
{
    int ok = app_fclose_escritura(f);
    return FALLA(app_fclose_escritura) ? 0 : ok;
}

#define sqlite3_column_text falso_column_text
#define fopen_s falso_fopen_s
#define app_fclose_escritura falso_cerrar
#include "../../temporada.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef sqlite3_column_text
#undef fopen_s
#undef app_fclose_escritura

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
    entorno_sql("INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin, estado, descripcion) "
                "VALUES(1, 'Liga', 2025, '2025-01-01', '2025-12-31', 'Planificada', 'vieja')");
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

static const char *temporada(const char *columna)
{
    char sql[128];
    snprintf(sql, sizeof(sql), "SELECT %s FROM temporada WHERE id = 1", columna);
    return entorno_texto(sql);
}

static void trabar(const char *evento)
{
    char sql[256];
    snprintf(sql, sizeof(sql),
             "CREATE TEMP TRIGGER no BEFORE %s BEGIN SELECT RAISE(ABORT, 'trabado'); END", evento);
    entorno_sql(sql);
}

static const char *ruta_exportada(const char *nombre)
{
    static char ruta[1200];
    snprintf(ruta, sizeof(ruta), "%s" PATH_SEP "%s", get_export_dir(), nombre);
    return ruta;
}

static const char *leer_exportado(const char *nombre)
{
    static char texto[4096];
    size_t largo = 0;
    char *datos = entorno_leer(ruta_exportada(nombre), &largo);
    TEST_ASSERT_NOT_NULL_MESSAGE(datos, nombre);
    snprintf(texto, sizeof(texto), "%s", datos);
    free(datos);
    remove(ruta_exportada(nombre));
    return texto;
}

/* ------------------------------------------------------------------ nombres */

static void test_nombre_de_una_temporada_que_no_se_puede_leer(void)
{
    char nombre[32];
    obtener_nombre_temporada(1, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Liga", nombre);
    obtener_nombre_temporada(9, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Desconocida", nombre);
    strcpy_s(nombre, sizeof(nombre), "x");
    mock_base_fallar(1, 0);
    obtener_nombre_temporada(1, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Desconocida", nombre);
    strcpy_s(nombre, sizeof(nombre), "x");
    g_falla = "sqlite3_column_text";
    obtener_nombre_temporada(1, nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Desconocida", nombre);
}

static void test_el_id_nuevo_es_el_primer_libre(void)
{
    TEST_ASSERT_EQUAL_INT(2, calcular_nuevo_id_temporada());
    /* Si la ultima consulta no responde queda el 1. */
    mock_base_fallar(6, 0);
    TEST_ASSERT_EQUAL_INT(1, calcular_nuevo_id_temporada());
    mock_base_fallar(0, 0);
    /* Sin poder contar y sin temporadas, el minimo es NULL: tambien el 1. */
    entorno_sql("DELETE FROM temporada");
    mock_base_fallar_sql("SELECT COUNT(*) FROM temporada");
    TEST_ASSERT_EQUAL_INT(1, calcular_nuevo_id_temporada());
}

static void test_un_ano_no_positivo_se_vuelve_a_pedir(void)
{
    mono_guion(crear_temporada, "Copa\n0\n-3\n2026\n01/02/2026\n01/03/2026\nnueva\n\n\n\n");
    TEST_ASSERT_TRUE(contiene("Ano invalido"));
    TEST_ASSERT_EQUAL_INT(2026, n("SELECT anio FROM temporada WHERE nombre = 'Copa'"));
}

static void fases(void)
{
    crear_fases_temporada_defecto(1);
}

/* Las fases salen del anio, no de las fechas. */
static void test_fases_sin_fechas_legibles(void)
{
    g_falla = "sqlite3_column_text";
    mono_guion(fases, "\n\n");
    g_falla = NULL;
    TEST_ASSERT_EQUAL_INT(3, n("SELECT COUNT(*) FROM temporada_fase WHERE temporada_id = 1 "
                               "AND fecha_inicio LIKE '2025-%' AND fecha_fin LIKE '2025-%'"));
}

/* ---------------------------------------------------------------- modificar */

static void fechas(void)
{
    actualizar_fechas_temporada(1);
}

static void descripcion(void)
{
    actualizar_descripcion_temporada(1);
}

static void estado(void)
{
    actualizar_estado_temporada(1);
}

static void test_la_fecha_de_fin_no_puede_ser_anterior(void)
{
    mono_guion(fechas, "10/03/2026\n09/03/2026\n10/03/2026\n");
    TEST_ASSERT_TRUE(contiene("La fecha de fin no puede ser anterior"));
    TEST_ASSERT_EQUAL_STRING("2026-03-10", temporada("fecha_inicio"));
    TEST_ASSERT_EQUAL_STRING("2026-03-10", temporada("fecha_fin"));
}

static void test_cambios_que_la_base_no_guarda(void)
{
    static const struct
    {
        void (*accion)(void);
        const char *guion;
        const char *sql;
        const char *aviso;
    } casos[] =
    {
        {descripcion, "nueva\n", "UPDATE temporada SET descripcion", "Descripcion actualizada"},
        {estado, "2\n", "UPDATE temporada SET estado", "Estado actualizado"},
    };
    for (size_t i = 0; i < 2; i++)
    {
        mock_base_fallar_sql(casos[i].sql);
        mono_guion(casos[i].accion, casos[i].guion);
        mock_base_fallar_sql(NULL);
        TEST_ASSERT_FALSE_MESSAGE(contiene(casos[i].aviso), casos[i].sql);
        trabar("UPDATE ON temporada");
        mono_guion(casos[i].accion, casos[i].guion);
        entorno_sql("DROP TRIGGER no");
        TEST_ASSERT_FALSE_MESSAGE(contiene(casos[i].aviso), casos[i].sql);
    }
    TEST_ASSERT_EQUAL_STRING("vieja", temporada("descripcion"));
    TEST_ASSERT_EQUAL_STRING("Planificada", temporada("estado"));
}

static void test_con_cero_se_cancela(void)
{
    /* La primera linea es la pausa del listado. */
    static void (*const acciones[])(void) =
    {
        modificar_temporada, eliminar_temporada, administrar_temporada,
        seleccionar_comparar_temporadas
    };
    for (size_t i = 0; i < 4; i++)
    {
        mono_guion(acciones[i], "\n0\n");
        TEST_ASSERT_FALSE(contiene("ID de temporada invalido"));
        TEST_ASSERT_FALSE(contiene("Seleccione que"));
        TEST_ASSERT_FALSE(contiene("Dashboard de Temporada"));
    }
    mono_guion(seleccionar_comparar_temporadas, "\n1\n0\n");
    TEST_ASSERT_FALSE(contiene("ID de temporada invalido"));
    TEST_ASSERT_FALSE(contiene("dos temporadas diferentes"));
    TEST_ASSERT_EQUAL_INT(1, n("SELECT COUNT(*) FROM temporada"));
}

/* ----------------------------------------------------------------- torneos */

static void asociar(void)
{
    asociar_torneo_temporada(0);
}

static void asociar_cinco(void)
{
    asociar_torneo_temporada(5);
}

#define ASOCIADOS "SELECT COUNT(*) FROM torneo_temporada"

static void sembrar_torneo(void)
{
    entorno_sql("INSERT INTO torneo(id, nombre, tiene_equipo_fijo, cantidad_equipos, tipo_torneo, "
                "formato_torneo) VALUES(5, 'Copa', 0, 2, 0, 0)");
}

static void test_elegir_el_torneo_a_asociar(void)
{
    mono_guion(asociar, "\n");
    TEST_ASSERT_TRUE(contiene("torneos disponibles para asociar"));
    TEST_ASSERT_FALSE(contiene("ID del torneo"));
    sembrar_torneo();
    mono_guion(asociar, "0\n");
    TEST_ASSERT_TRUE(contiene("5. Copa"));
    TEST_ASSERT_FALSE(contiene("ID de la temporada"));
    TEST_ASSERT_EQUAL_INT(0, n(ASOCIADOS));
    mono_guion(asociar, "5\n\n1\n\n");
    TEST_ASSERT_EQUAL_INT(1, n(ASOCIADOS " WHERE torneo_id = 5 AND temporada_id = 1"));
    /* Ya asociado: no se vuelve a ofrecer. */
    mono_guion(asociar, "\n");
    TEST_ASSERT_TRUE(contiene("torneos disponibles para asociar"));
}

static void test_sin_poder_listar_torneos_y_cancelando_no_se_asocia_nada(void)
{
    mock_base_fallar_sql("FROM torneo WHERE id NOT IN");
    /* Seguia sin torneo elegido y pedia la temporada. */
    mono_guion(asociar, "\n1\n\n");
    TEST_ASSERT_FALSE(contiene("TORNEOS DISPONIBLES"));
    TEST_ASSERT_TRUE(contiene("No se pudieron leer los torneos"));
    TEST_ASSERT_FALSE(contiene("ID de la temporada"));
    TEST_ASSERT_EQUAL_INT(0, n(ASOCIADOS));
}

static void test_asociar_a_una_temporada_invalida_o_sin_poder_guardar(void)
{
    sembrar_torneo();
    mono_guion(asociar_cinco, "\n9\n\n");
    TEST_ASSERT_TRUE(contiene("ID de temporada invalido"));
    mock_base_fallar_sql("INSERT INTO torneo_temporada");
    mono_guion(asociar_cinco, "\n1\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_FALSE(contiene("Torneo Asociado"));
    trabar("INSERT ON torneo_temporada");
    mono_guion(asociar_cinco, "\n1\n\n");
    TEST_ASSERT_TRUE(contiene("Error al asociar torneo: trabado"));
    TEST_ASSERT_EQUAL_INT(0, n(ASOCIADOS));
}

/* -------------------------------------------------------------------- menu */

static void test_las_opciones_de_resumen_mensual_del_menu(void)
{
    /* pausa del listado, temporada, opcion 8, mes, pausas, opcion 9, pausa, 0 */
    mono_guion(administrar_temporada, "\n1\n8\n2025-03\n\n\n9\n\n0\n");
    TEST_ASSERT_NOT_NULL(strstr(leer_exportado("resumen_mensual_Liga_2025-03.txt"),
                                "RESUMEN MENSUAL: Liga - 2025-03"));
    TEST_ASSERT_TRUE(contiene("torneos disponibles para asociar"));
    TEST_ASSERT_FALSE(contiene("Opcion invalida"));
}

/* ---------------------------------------------------------------- archivos */

static void resumen(void)
{
    exportar_resumen_temporada(1);
}

static void mensual(void)
{
    exportar_resumen_mensual(1, "2025-03");
}

static void test_un_resumen_que_no_se_puede_crear_o_escribir(void)
{
    static const struct
    {
        void (*accion)(void);
        const char *crear;
        const char *archivo;
    } casos[] =
    {
        {resumen, "Error al crear archivo de resumen.", "resumen_temporada_Liga.txt"},
        {mensual, "Error al crear archivo de resumen mensual.", "resumen_mensual_Liga_2025-03.txt"},
    };
    for (size_t i = 0; i < 2; i++)
    {
        static const char *const fallas[] = {"fopen_s", "fopen_s_error"};
        for (size_t j = 0; j < 2; j++)
        {
            g_falla = fallas[j];
            mono_guion(casos[i].accion, "\n");
            TEST_ASSERT_TRUE_MESSAGE(contiene(casos[i].crear), fallas[j]);
            TEST_ASSERT_FALSE_MESSAGE(contiene("Exportado"), fallas[j]);
        }
        g_falla = "app_fclose_escritura";
        mono_guion(casos[i].accion, "\n");
        TEST_ASSERT_TRUE(contiene("Error: no se pudo escribir el archivo"));
        TEST_ASSERT_FALSE(contiene("Exportado"));
        g_falla = NULL;
        remove(ruta_exportada(casos[i].archivo));
    }
}

#define MENSUAL "INSERT INTO mensual_resumen(temporada_id, mes_anio, total_partidos, " \
    "mejor_equipo_mes, peor_equipo_mes, fecha_generacion) VALUES(1, '2025-03', 4, "

static void listado(void)
{
    listar_resumenes_mensuales(1);
}

static void listado_inexistente(void)
{
    listar_resumenes_mensuales(9);
}

static void test_listar_resumenes_mensuales(void)
{
    mono_guion(listado, "\n");
    TEST_ASSERT_TRUE(contiene("TEMPORADA: Liga"));
    TEST_ASSERT_TRUE(contiene("resumenes mensuales disponibles"));
    entorno_sql(MENSUAL "NULL, NULL, '')");
    mono_guion(listado, "\n");
    TEST_ASSERT_TRUE(contiene("2025-03  | 4"));
    TEST_ASSERT_FALSE(contiene("resumenes mensuales disponibles"));
    mono_guion(listado_inexistente, "\n");
    TEST_ASSERT_FALSE(contiene("TEMPORADA: Liga"));
    TEST_ASSERT_TRUE(contiene("resumenes mensuales disponibles"));
}

static void test_los_equipos_destacados_del_mes(void)
{
    entorno_sql("INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES(1, 'Uno', 0, 0, 0), (2, 'Dos', 0, 0, 0)");
    entorno_sql(MENSUAL "1, 2, '')");
    mono_guion(mensual, "\n");
    const char *t = leer_exportado("resumen_mensual_Liga_2025-03.txt");
    TEST_ASSERT_NOT_NULL(strstr(t, "Mejor equipo del mes: Uno"));
    TEST_ASSERT_NOT_NULL(strstr(t, "Peor equipo del mes: Dos"));
    entorno_sql("UPDATE mensual_resumen SET mejor_equipo_mes = 0, peor_equipo_mes = 0");
    mono_guion(mensual, "\n");
    t = leer_exportado("resumen_mensual_Liga_2025-03.txt");
    TEST_ASSERT_NOT_NULL(strstr(t, "Partidos jugados: 4"));
    TEST_ASSERT_NULL(strstr(t, "equipo del mes:"));
}

static void test_exportar_el_mes_con_consultas_que_fallan(void)
{
    entorno_sql(MENSUAL "NULL, NULL, '')");
    mock_base_fallar_sql("SELECT * FROM mensual_resumen");
    mono_guion(mensual, "\n");
    TEST_ASSERT_NULL(strstr(leer_exportado("resumen_mensual_Liga_2025-03.txt"), "Partidos jugados"));
    mock_base_fallar_sql(NULL);
    mock_base_fallar(1, 0);
    mono_guion(mensual, "\n");
    TEST_ASSERT_NOT_NULL(strstr(leer_exportado("resumen_mensual__2025-03.txt"), "Partidos jugados: 4"));
    mock_base_fallar(2, 0);
    mono_guion(mensual, "\n");
    TEST_ASSERT_NOT_NULL(strstr(leer_exportado("resumen_mensual__2025-03.txt"), "RESUMEN MENSUAL:  - "));
}

int main(void)
{
    if (!entorno_abrir("interno_temporada"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_nombre_de_una_temporada_que_no_se_puede_leer);
    RUN_TEST(test_el_id_nuevo_es_el_primer_libre);
    RUN_TEST(test_un_ano_no_positivo_se_vuelve_a_pedir);
    RUN_TEST(test_fases_sin_fechas_legibles);
    RUN_TEST(test_la_fecha_de_fin_no_puede_ser_anterior);
    RUN_TEST(test_cambios_que_la_base_no_guarda);
    RUN_TEST(test_con_cero_se_cancela);
    RUN_TEST(test_elegir_el_torneo_a_asociar);
    RUN_TEST(test_sin_poder_listar_torneos_y_cancelando_no_se_asocia_nada);
    RUN_TEST(test_asociar_a_una_temporada_invalida_o_sin_poder_guardar);
    RUN_TEST(test_las_opciones_de_resumen_mensual_del_menu);
    RUN_TEST(test_un_resumen_que_no_se_puede_crear_o_escribir);
    RUN_TEST(test_listar_resumenes_mensuales);
    RUN_TEST(test_los_equipos_destacados_del_mes);
    RUN_TEST(test_exportar_el_mes_con_consultas_que_fallan);
    entorno_cerrar();
    return UNITY_END();
}
