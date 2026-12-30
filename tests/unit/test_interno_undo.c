/* undo.c por dentro: limites del historial, archivos dañados y fallas al deshacer. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "undo.h"
#include "db.h"
#include "utils.h"
#include "cJSON.h"
#include "menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Todas las columnas de texto llegan vacias (NULL). */
static const unsigned char *falso_sqlite3_column_text(sqlite3_stmt *stmt, int columna)
{
    return FALLA(column_text) ? NULL : sqlite3_column_text(stmt, columna);
}

#define sqlite3_column_text falso_sqlite3_column_text
#include "../../undo.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef sqlite3_column_text

/* ------------------------------------------------------------------ ayudas */

static void ruta_historial(char *ruta, size_t tam)
{
    TEST_ASSERT_TRUE(undo_obtener_ruta(ruta, tam));
}

static void historial_en_disco(const char *texto)
{
    char ruta[1024];
    FILE *f = NULL;
    ruta_historial(ruta, sizeof(ruta));
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, ruta, "wb"));
    fputs(texto, f);
    fclose(f);
}

static void tabla(void)
{
    entorno_sql("CREATE TABLE t_undo(id INTEGER PRIMARY KEY, nombre TEXT, peso REAL, n INTEGER)");
    entorno_sql("INSERT INTO t_undo VALUES(1, 'Ana', 1.5, 7), (2, NULL, 2.0, 0)");
}

static int filas(void)
{
    return (int)entorno_entero("SELECT COUNT(*) FROM t_undo");
}

static void *sin_memoria_malloc(size_t n)
{
    (void)n;
    return NULL;
}

static int g_res;

static void ejecutar(void)
{
    g_res = undo_ejecutar();
}

static void deshacer(void)
{
    g_res = -1;
    mono_guion(ejecutar, "s\n\n");
}

static int dijo(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_sql("DROP TABLE IF EXISTS t_undo");
    char ruta[1024];
    ruta_historial(ruta, sizeof(ruta));
    remove(ruta);
    undo_init();
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_memoria_fallar(0, 0);
    entorno_sql("DROP TABLE IF EXISTS t_undo");
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* ------------------------------------------------------------------- piezas */

static void test_sin_base_o_con_base_en_memoria_no_hay_historial(void)
{
    char ruta[1024];
    sqlite3 *real = db;
    undo_count = 1;
    db = NULL;
    int sin_base = undo_obtener_ruta(ruta, sizeof(ruta));
    const char *foto = undo_tomar_snapshot("t_undo", 1);
    undo_guardar();
    undo_cargar();
    int quedaron = undo_count;
    sqlite3 *memoria = NULL;
    sqlite3_open(":memory:", &memoria);
    db = memoria;
    int en_memoria = undo_obtener_ruta(ruta, sizeof(ruta));
    db = real;
    sqlite3_close(memoria);
    TEST_ASSERT_FALSE(sin_base);
    TEST_ASSERT_NULL(foto);
    TEST_ASSERT_EQUAL_INT(0, quedaron);
    TEST_ASSERT_FALSE(en_memoria);
    char corta[4];
    TEST_ASSERT_FALSE(undo_obtener_ruta(corta, sizeof(corta)));
}

static void test_borrar_una_entrada_que_no_existe_no_hace_nada(void)
{
    undo_registrar(UNDO_DELETE, "a", 1, "uno", NULL, NULL);
    undo_eliminar_entrada(-1);
    undo_eliminar_entrada(1);
    TEST_ASSERT_EQUAL_INT(1, undo_count);
    undo_eliminar_entrada(0);
    TEST_ASSERT_EQUAL_INT(0, undo_count);
}

static void test_nombres_de_los_tipos(void)
{
    TEST_ASSERT_EQUAL_STRING("CREAR", undo_tipo_str(UNDO_CREATE));
    TEST_ASSERT_EQUAL_STRING("MODIFICAR", undo_tipo_str(UNDO_UPDATE));
    TEST_ASSERT_EQUAL_STRING("ELIMINAR", undo_tipo_str(UNDO_DELETE));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", undo_tipo_str(3));
    TEST_ASSERT_EQUAL_STRING("Creacion", undo_tipo_pasado_str(UNDO_CREATE));
    TEST_ASSERT_EQUAL_STRING("Modificacion", undo_tipo_pasado_str(UNDO_UPDATE));
    TEST_ASSERT_EQUAL_STRING("Eliminacion", undo_tipo_pasado_str(UNDO_DELETE));
    TEST_ASSERT_EQUAL_STRING("Desconocida", undo_tipo_pasado_str(3));
}

static void test_se_leen_hasta_128_columnas(void)
{
    static char sql[4096] = "CREATE TABLE t_undo(id INTEGER PRIMARY KEY";
    static char columnas[128][128];
    size_t n = strlen(sql);
    for (int i = 1; i < 130; i++)
    {
        n += (size_t)snprintf(sql + n, sizeof(sql) - n, ", c%d", i);
    }
    snprintf(sql + n, sizeof(sql) - n, ")");
    entorno_sql(sql);
    int cuantas = 0;
    TEST_ASSERT_TRUE(descubrir_columnas_tabla("t_undo", columnas, &cuantas));
    TEST_ASSERT_EQUAL_INT(128, cuantas);
    TEST_ASSERT_EQUAL_STRING("c127", columnas[127]);
    cuantas = 0;
    TEST_ASSERT_TRUE(descubrir_columnas_pragma("t_undo", columnas, &cuantas));
    TEST_ASSERT_EQUAL_INT(128, cuantas);
}

static void test_columnas_sin_nombre_no_sirven(void)
{
    static char columnas[128][128];
    int cuantas = 9;
    tabla();
    g_falla = "column_text";
    TEST_ASSERT_FALSE(descubrir_columnas_tabla("t_undo", columnas, &cuantas));
    TEST_ASSERT_EQUAL_INT(0, cuantas);
    TEST_ASSERT_FALSE(descubrir_columnas_pragma("t_undo", columnas, &cuantas));
    TEST_ASSERT_NULL(undo_tomar_snapshot("t_undo", 1));
}

static void test_vincular_respeta_cada_tipo_de_valor(void)
{
    static char columnas[8][128] = {"a", "b", "falta", "c", "d", "e", "f", "g"};
    int tiene[128] = {1, 1, 1, 1, 1, 1, 1, 1};
    cJSON *json = cJSON_Parse("{\"a\":null,\"b\":true,\"c\":false,\"d\":3,\"e\":2.5,"
                              "\"f\":\"x\",\"g\":[1]}");
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_prepare_v2(db, "SELECT ?,?,?,?,?,?,?,?", -1, &stmt, NULL));
    vincular_valores_snapshot(stmt, json, columnas, tiene, 8, 9, 0);
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    TEST_ASSERT_EQUAL_INT(SQLITE_NULL, sqlite3_column_type(stmt, 0));
    TEST_ASSERT_EQUAL_INT(1, sqlite3_column_int(stmt, 1));
    TEST_ASSERT_EQUAL_INT(SQLITE_INTEGER, sqlite3_column_type(stmt, 2));
    TEST_ASSERT_EQUAL_INT(0, sqlite3_column_int(stmt, 2));
    TEST_ASSERT_EQUAL_INT(SQLITE_INTEGER, sqlite3_column_type(stmt, 3));
    TEST_ASSERT_EQUAL_INT(SQLITE_FLOAT, sqlite3_column_type(stmt, 4));
    TEST_ASSERT_EQUAL_STRING("x", (const char *)sqlite3_column_text(stmt, 5));
    TEST_ASSERT_EQUAL_STRING("[1]", (const char *)sqlite3_column_text(stmt, 6));
    /* La columna que no vino no ocupa lugar: el ID queda a continuacion. */
    TEST_ASSERT_EQUAL_INT(9, sqlite3_column_int(stmt, 7));
    sqlite3_finalize(stmt);
    cJSON_Delete(json);
}

static void test_la_foto_guarda_cada_tipo(void)
{
    tabla();
    char *foto = undo_tomar_snapshot("t_undo", 1);
    TEST_ASSERT_EQUAL_STRING("{\"id\":1,\"nombre\":\"Ana\",\"peso\":1.5,\"n\":7}", foto);
    cJSON_free(foto);
    foto = undo_tomar_snapshot("t_undo", 2);
    TEST_ASSERT_EQUAL_STRING("{\"id\":2,\"nombre\":null,\"peso\":2,\"n\":0}", foto);
    cJSON_free(foto);
    g_falla = NULL;
    TEST_ASSERT_NULL(undo_tomar_snapshot(NULL, 1));
    TEST_ASSERT_NULL(undo_tomar_snapshot("t_undo", 0));
    TEST_ASSERT_NULL(undo_tomar_snapshot("t_undo", 3));
    TEST_ASSERT_NULL(undo_tomar_snapshot("no_hay", 1));
    mock_base_fallar_sql("PRAGMA");
    TEST_ASSERT_NULL(undo_tomar_snapshot("t_undo", 1));
    mock_base_fallar_sql("SELECT \"id\"");
    TEST_ASSERT_NULL(undo_tomar_snapshot("t_undo", 1));
}

static void test_un_texto_que_no_se_pudo_leer_queda_vacio(void)
{
    static const char columnas[1][128] = {"nombre"};
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, "SELECT 'x'", -1, &stmt, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    g_falla = "column_text";
    cJSON *json = resultset_a_json(stmt, columnas, 1);
    TEST_ASSERT_EQUAL_STRING("", cJSON_GetObjectItem(json, "nombre")->valuestring);
    cJSON_Delete(json);
    sqlite3_finalize(stmt);
}

/* ---------------------------------------------------------------- registrar */

static void test_lo_que_no_se_registra(void)
{
    static char enorme[UNDO_SNAPSHOT_MAX + 1];
    memset(enorme, 'x', UNDO_SNAPSHOT_MAX);
    undo_registrar(UNDO_DELETE, NULL, 1, "d", "{}", NULL);
    undo_registrar(UNDO_DELETE, "t", 0, "d", "{}", NULL);
    undo_registrar(UNDO_DELETE, "t", 1, "d", enorme, NULL);
    TEST_ASSERT_EQUAL_INT(0, undo_count);
    enorme[UNDO_SNAPSHOT_MAX - 1] = '\0';
    undo_registrar(UNDO_UPDATE, "t", 1, NULL, enorme, "despues");
    TEST_ASSERT_EQUAL_INT(1, undo_count);
    TEST_ASSERT_EQUAL_INT(UNDO_SNAPSHOT_MAX - 1, strlen(undo_history[0].snapshot_before));
    TEST_ASSERT_EQUAL_STRING("", undo_history[0].descripcion);
    TEST_ASSERT_EQUAL_STRING("despues", undo_history[0].snapshot_after);
}

static void test_al_llenarse_se_descarta_la_mas_antigua(void)
{
    for (int i = 1; i <= MAX_UNDO_HISTORY; i++)
    {
        undo_registrar(UNDO_DELETE, "t", i, "d", "{}", NULL);
    }
    TEST_ASSERT_EQUAL_INT(MAX_UNDO_HISTORY, undo_count);
    TEST_ASSERT_EQUAL_INT(1, undo_history[0].registro_id);
    undo_registrar(UNDO_DELETE, "t", 51, "d", "{}", NULL);
    TEST_ASSERT_EQUAL_INT(MAX_UNDO_HISTORY, undo_count);
    TEST_ASSERT_EQUAL_INT(2, undo_history[0].registro_id);
    TEST_ASSERT_EQUAL_INT(51, undo_history[49].registro_id);
    undo_init();
    TEST_ASSERT_EQUAL_INT(MAX_UNDO_HISTORY, undo_count);
    TEST_ASSERT_EQUAL_INT(52, undo_next_id);
}

static void test_borrar_una_fila_la_anota_solo_si_existia(void)
{
    tabla();
    TEST_ASSERT_FALSE(undo_borrar_fila("t_undo", 9, "no esta"));
    TEST_ASSERT_EQUAL_INT(0, undo_count);
    mock_base_fallar_sql("DELETE");
    TEST_ASSERT_FALSE(undo_borrar_fila("t_undo", 1, "falla"));
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(2, filas());
    TEST_ASSERT_EQUAL_INT(0, undo_count);
    TEST_ASSERT_TRUE(undo_borrar_fila("t_undo", 1, "Ana"));
    TEST_ASSERT_EQUAL_INT(1, filas());
    TEST_ASSERT_EQUAL_INT(1, undo_count);
    TEST_ASSERT_EQUAL_STRING("Ana", undo_history[0].descripcion);
}

/* ----------------------------------------------------------------- deshacer */

static void test_deshacer_una_eliminacion_devuelve_la_fila(void)
{
    tabla();
    TEST_ASSERT_TRUE(undo_borrar_fila("t_undo", 1, "Ana"));
    deshacer();
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_TRUE(dijo("Eliminacion de t_undo ID 1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                              "SELECT COUNT(*) FROM t_undo WHERE id = 1 AND nombre = 'Ana' "
                              "AND peso = 1.5 AND n = 7"));
    TEST_ASSERT_EQUAL_INT(0, undo_count);
}

static void test_una_falla_al_deshacer_deja_los_datos_y_el_historial(void)
{
    tabla();
    TEST_ASSERT_TRUE(undo_borrar_fila("t_undo", 1, "Ana"));
    const char *const fallas[] = {"sqlite_master", "PRAGMA", "INSERT INTO \"t_undo\""};
    for (int i = 0; i < 3; i++)
    {
        mock_base_fallar_sql(fallas[i]);
        deshacer();
        mock_base_fallar_sql(NULL);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_res, fallas[i]);
        TEST_ASSERT_TRUE(dijo("No se pudo deshacer"));
        TEST_ASSERT_EQUAL_INT(1, filas());
        TEST_ASSERT_EQUAL_INT(1, undo_count);
    }
    /* El INSERT se prepara pero no puede guardarse. */
    entorno_sql("CREATE TRIGGER t_undo_no BEFORE INSERT ON t_undo "
                "BEGIN SELECT RAISE(ABORT, 'no'); END");
    deshacer();
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(dijo("Error al restaurar snapshot"));
    TEST_ASSERT_EQUAL_INT(1, filas());
    TEST_ASSERT_EQUAL_INT(1, undo_count);
}

static void test_deshacer_una_creacion(void)
{
    tabla();
    undo_registrar(UNDO_CREATE, "t_undo", 1, "Ana", "{\"id\":\"texto\"}", NULL);
    mock_base_fallar_sql("DELETE");
    deshacer();
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_INT(2, filas());
    entorno_sql("CREATE TRIGGER t_undo_no BEFORE DELETE ON t_undo "
                "BEGIN SELECT RAISE(ABORT, 'no'); END");
    deshacer();
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(dijo("Error al deshacer creacion"));
    TEST_ASSERT_EQUAL_INT(2, filas());
    TEST_ASSERT_EQUAL_INT(1, undo_count);
    entorno_sql("DROP TRIGGER t_undo_no");
    /* Un "id" que no es numero: vale el del registro. */
    deshacer();
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT id FROM t_undo"));
}

static void test_un_historial_tocado_a_mano_no_rompe_nada(void)
{
    static UndoEntry e;
    tabla();
    TEST_ASSERT_FALSE(restaurar_desde_snapshot(NULL));
    memset(&e, 0, sizeof(e));
    e.tipo = UNDO_UPDATE;
    e.registro_id = 1;
    strcpy_s(e.tabla, sizeof(e.tabla), "t_undo");
    TEST_ASSERT_FALSE(restaurar_desde_snapshot(&e));
    const char *const malas[] = {"{roto", "{\"id\":1}", "{}"};
    for (int i = 0; i < 3; i++)
    {
        strcpy_s(e.snapshot_before, sizeof(e.snapshot_before), malas[i]);
        TEST_ASSERT_FALSE_MESSAGE(restaurar_desde_snapshot(&e), malas[i]);
    }
    strcpy_s(e.tabla, sizeof(e.tabla), "no_hay");
    strcpy_s(e.snapshot_before, sizeof(e.snapshot_before), "{\"n\":1}");
    TEST_ASSERT_FALSE(restaurar_desde_snapshot(&e));
    TEST_ASSERT_EQUAL_INT(2, filas());
    /* Sin "id" en la foto se usa el del historial. */
    strcpy_s(e.tabla, sizeof(e.tabla), "t_undo");
    TEST_ASSERT_TRUE(restaurar_desde_snapshot(&e));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT n FROM t_undo WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT n FROM t_undo WHERE id = 2"));
}

/* ------------------------------------------------------------------ archivo */

static void test_un_archivo_inservible_deja_el_historial_vacio(void)
{
    const char *const malos[] = {"", "{roto", "{\"a\":1}", "7"};
    for (int i = 0; i < 4; i++)
    {
        historial_en_disco(malos[i]);
        undo_count = 3;
        undo_cargar();
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, undo_count, malos[i]);
    }
    historial_en_disco("[{\"id\":1}]");
    undo_count = 3;
    mock_memoria_fallar(1, 0);
    undo_cargar();
    mock_memoria_fallar(0, 0);
    TEST_ASSERT_EQUAL_INT(0, undo_count);
}

static void test_se_cargan_como_mucho_50_entradas(void)
{
    static char json[4096] = "[";
    size_t n = 1;
    for (int i = 1; i <= MAX_UNDO_HISTORY + 1; i++)
    {
        n += (size_t)snprintf(json + n, sizeof(json) - n, "%s{\"registro_id\":%d}",
                              i > 1 ? "," : "", i);
    }
    snprintf(json + n, sizeof(json) - n, "]");
    historial_en_disco(json);
    undo_cargar();
    TEST_ASSERT_EQUAL_INT(MAX_UNDO_HISTORY, undo_count);
    TEST_ASSERT_EQUAL_INT(50, undo_history[49].registro_id);
}

static void test_campos_que_faltan_o_de_otro_tipo_toman_el_valor_por_defecto(void)
{
    historial_en_disco("[{\"id\":5,\"tipo\":2,\"registro_id\":3,\"tabla\":\"t\"},"
                       "{\"id\":2,\"tipo\":\"x\",\"registro_id\":null,\"tabla\":7},{}]");
    undo_cargar();
    TEST_ASSERT_EQUAL_INT(3, undo_count);
    TEST_ASSERT_EQUAL_INT(UNDO_DELETE, undo_history[0].tipo);
    TEST_ASSERT_EQUAL_INT(2, undo_history[1].id);
    TEST_ASSERT_EQUAL_INT(UNDO_CREATE, undo_history[1].tipo);
    TEST_ASSERT_EQUAL_INT(0, undo_history[1].registro_id);
    TEST_ASSERT_EQUAL_STRING("", undo_history[1].tabla);
    TEST_ASSERT_EQUAL_INT(6, undo_history[2].id);
    TEST_ASSERT_EQUAL_INT(7, undo_next_id);
}

static void test_sin_memoria_para_escribir_queda_el_historial_anterior(void)
{
    char ruta[1024];
    undo_registrar(UNDO_DELETE, "t", 1, "uno", "{}", NULL);
    ruta_historial(ruta, sizeof(ruta));
    char *antes = entorno_leer(ruta, NULL);
    TEST_ASSERT_NOT_NULL(antes);
    /* cJSON_Print no usa el malloc simulado: se le cambian los ganchos. */
    cJSON *array = cJSON_CreateArray();
    cJSON_Hooks sin_memoria = {0};
    sin_memoria.malloc_fn = sin_memoria_malloc;
    sin_memoria.free_fn = free;
    cJSON_InitHooks(&sin_memoria);
    undo_escribir_archivo_json(ruta, array);
    cJSON_InitHooks(NULL);
    char *ahora = entorno_leer(ruta, NULL);
    TEST_ASSERT_EQUAL_STRING(antes, ahora);
    free(antes);
    free(ahora);
}

/* Borrar sin poder guardar la foto dejaba la fila perdida para siempre. */
static void test_sin_foto_no_se_borra(void)
{
    tabla();
    mock_base_fallar_sql("SELECT \"id\"");
    TEST_ASSERT_FALSE(undo_borrar_fila("t_undo", 1, "Ana"));
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(2, filas());
    TEST_ASSERT_EQUAL_INT(0, undo_count);
}

/* Decia "deshecha exitosamente" sin haber cambiado nada. */
static void test_deshacer_un_cambio_de_una_fila_que_ya_no_esta(void)
{
    tabla();
    undo_registrar(UNDO_UPDATE, "t_undo", 1, "Ana", "{\"id\":1,\"nombre\":\"Ana\"}", NULL);
    entorno_sql("DELETE FROM t_undo WHERE id = 1");
    deshacer();
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(dijo("El registro ya no existe"));
    TEST_ASSERT_FALSE(dijo("exitosamente"));
    /* Se quita: si quedara, taparia las operaciones anteriores. */
    TEST_ASSERT_EQUAL_INT(0, undo_count);
    TEST_ASSERT_EQUAL_INT(1, filas());
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_undo"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sin_base_o_con_base_en_memoria_no_hay_historial);
    RUN_TEST(test_borrar_una_entrada_que_no_existe_no_hace_nada);
    RUN_TEST(test_nombres_de_los_tipos);
    RUN_TEST(test_se_leen_hasta_128_columnas);
    RUN_TEST(test_columnas_sin_nombre_no_sirven);
    RUN_TEST(test_vincular_respeta_cada_tipo_de_valor);
    RUN_TEST(test_la_foto_guarda_cada_tipo);
    RUN_TEST(test_un_texto_que_no_se_pudo_leer_queda_vacio);
    RUN_TEST(test_lo_que_no_se_registra);
    RUN_TEST(test_al_llenarse_se_descarta_la_mas_antigua);
    RUN_TEST(test_borrar_una_fila_la_anota_solo_si_existia);
    RUN_TEST(test_deshacer_una_eliminacion_devuelve_la_fila);
    RUN_TEST(test_una_falla_al_deshacer_deja_los_datos_y_el_historial);
    RUN_TEST(test_deshacer_una_creacion);
    RUN_TEST(test_un_historial_tocado_a_mano_no_rompe_nada);
    RUN_TEST(test_un_archivo_inservible_deja_el_historial_vacio);
    RUN_TEST(test_se_cargan_como_mucho_50_entradas);
    RUN_TEST(test_campos_que_faltan_o_de_otro_tipo_toman_el_valor_por_defecto);
    RUN_TEST(test_sin_memoria_para_escribir_queda_el_historial_anterior);
    RUN_TEST(test_sin_foto_no_se_borra);
    RUN_TEST(test_deshacer_un_cambio_de_una_fila_que_ya_no_esta);
    entorno_cerrar();
    return UNITY_END();
}
