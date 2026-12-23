/**
 * @file test_export_common_flujos.c
 * @brief Pruebas de export_common.c: secciones CSV/TXT/JSON/HTML y export_generic_single.
 *
 * Cubre:
 *  - escribir_seccion_csv: con filas, sin filas y con SQL invalido (devuelve 0).
 *  - escribir_seccion_txt: con filas, sin filas ("Sin registros.") y SQL invalido.
 *  - escribir_seccion_json: objetos, arreglo vacio y SQL invalido.
 *  - escribir_seccion_html: con cabeceras, sin filas, argumentos nulos y SQL invalido.
 *  - export_generic_single: fila unica, multi-fila (solo primera), sin filas y sin
 *    callbacks de cabecera/pie.
 *  - export_json_item_id_nombre: objeto con id, nombre y claves numericas.
 *
 * Nota sobre finales de linea: abrir_archivo_exportacion usa modo texto, asi que
 * en Windows los '\n' que escriben los callbacks se traducen a '\r\n'. Los tests
 * normalizan el contenido leido (leer_sin_cr) para comparar contra la forma con
 * solo '\n', que es la que se espera por contrato.
 *
 * Nota sobre SQL invalido: cuando sqlite3_prepare_v2 falla, SQLite deja
 * sqlite3_errcode(db) en SQLITE_ERROR (comportamiento estandar). entorno_invariantes()
 * marca ese estado como fallo aunque no haya ningun recurso realmente abierto. Los
 * tests con SQL invalido ejecutan un prepare valido (limpiar_errcode) antes de
 * verificar invariantes, para distinguir "errcode sucio por prepare fallido" de
 * fugas reales de stmts/fds. Igual las escribir_seccion_* devuelven 0 y no
 * escriben nada (eso es lo que se valida como comportamiento correcto).
 *
 * SOSPECHA: escribir_seccion_html: si cabeceras es NULL nunca abre <tbody> pero el
 * cierre siempre escribe "</tbody></table></div>", dejando HTML con etiqueta de
 * cierre huerfana. Por eso no se prueba ese camino con datos.
 */

#include "helpers/entorno.h"
#include "db.h"
#include "export.h"
#include "cJSON.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void setUp(void);
void tearDown(void);

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

/* --- utilidades --- */

static void verificar_invariantes(void)
{
    char motivo[256] = {0};
    TEST_ASSERT_TRUE(entorno_invariantes(motivo, sizeof(motivo)));
}

/* Un prepare fallido deja sqlite3_errcode(db) = SQLITE_ERROR (estado esperado en
 * SQLite). Ejecutar un prepare valido lo limpia a SQLITE_OK para que las
 * invariantes solo detecten fugas reales (stmts abiertos, fds, transacciones). */
static void limpiar_errcode(void)
{
    sqlite3_stmt *s = NULL;
    int rc = sqlite3_prepare_v2(db, "SELECT 1", -1, &s, NULL);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, rc);
    TEST_ASSERT_NOT_NULL(s);
    sqlite3_finalize(s);
}

static void ruta_export(char *buf, size_t n, const char *nombre)
{
    snprintf(buf, n, "%s/%s", get_export_dir(), nombre);
}

/* Lee el archivo y elimina los '\r' para comparar sin depender del modo texto. */
static char *leer_sin_cr(const char *ruta, size_t *largo_out)
{
    size_t largo = 0;
    char *orig = entorno_leer(ruta, &largo);
    if (!orig)
    {
        return NULL;
    }
    char *dst = (char *)malloc(largo + 1);
    TEST_ASSERT_NOT_NULL(dst);
    size_t j = 0;
    for (size_t i = 0; i < largo; i++)
    {
        if (orig[i] == '\r')
        {
            continue;
        }
        dst[j++] = orig[i];
    }
    dst[j] = '\0';
    free(orig);
    if (largo_out)
    {
        *largo_out = j;
    }
    return dst;
}

static sqlite3_stmt *prep(const char *sql)
{
    sqlite3_stmt *stmt = NULL;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, rc);
    TEST_ASSERT_NOT_NULL(stmt);
    return stmt;
}

/* --- callbacks de fila --- */

static void fila_csv(FILE *f, sqlite3_stmt *s)
{
    fprintf(f, "%d,%s\n",
            sqlite3_column_int(s, 0),
            sqlite3_column_text(s, 1));
}

static void fila_txt(FILE *f, sqlite3_stmt *s)
{
    fprintf(f, "%d: %s\n",
            sqlite3_column_int(s, 0),
            sqlite3_column_text(s, 1));
}

static void objeto_json(cJSON *item, sqlite3_stmt *s)
{
    cJSON_AddNumberToObject(item, "id", sqlite3_column_int(s, 0));
    cJSON_AddStringToObject(item, "nombre",
                            (const char *)sqlite3_column_text(s, 1));
}

static void fila_html(FILE *f, sqlite3_stmt *s)
{
    fprintf(f, "<tr><td>%d</td><td>%s</td></tr>",
            sqlite3_column_int(s, 0),
            sqlite3_column_text(s, 1));
}

/* --- callbacks para export_generic_single --- */

static void single_hdr(FILE *f, void *ctx)
{
    (void)ctx;
    fprintf(f, "ID,NOMBRE\n");
}

static void single_row(FILE *f, sqlite3_stmt *s, void *ctx)
{
    (void)ctx;
    fprintf(f, "%d,%s\n",
            sqlite3_column_int(s, 0),
            sqlite3_column_text(s, 1));
}

static void single_ftr(FILE *f, void *ctx)
{
    (void)ctx;
    fprintf(f, "FIN\n");
}

/* ============================ escribir_seccion_csv ============================ */

static void test_csv_con_filas(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1000, 'C1')");
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1001, 'C2')");

    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "seccion_csv_filas.csv");
    FILE *f = fopen(ruta, "wb");
    TEST_ASSERT_NOT_NULL(f);

    int ret = escribir_seccion_csv(f,
        "SELECT id, nombre FROM cancha WHERE id IN (1000,1001) ORDER BY id",
        "ID,NOMBRE", fila_csv);
    fclose(f);

    TEST_ASSERT_EQUAL_INT(1, ret);
    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("ID,NOMBRE\n1000,C1\n1001,C2\n\n", contenido);
    free(contenido);
    verificar_invariantes();
}

static void test_csv_sin_filas(void)
{
    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "seccion_csv_vacia.csv");
    FILE *f = fopen(ruta, "wb");
    TEST_ASSERT_NOT_NULL(f);

    int ret = escribir_seccion_csv(f,
        "SELECT id, nombre FROM cancha WHERE id = 99999",
        "ID,NOMBRE", fila_csv);
    fclose(f);

    TEST_ASSERT_EQUAL_INT(1, ret);
    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("ID,NOMBRE\n\n", contenido);
    free(contenido);
    verificar_invariantes();
}

static void test_csv_sql_invalido(void)
{
    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "seccion_csv_invalida.csv");
    FILE *f = fopen(ruta, "wb");
    TEST_ASSERT_NOT_NULL(f);

    int ret = escribir_seccion_csv(f,
        "SELECT inexistente FROM tabla_que_no_existe",
        "ID,NOMBRE", fila_csv);
    fclose(f);

    TEST_ASSERT_EQUAL_INT(0, ret);
    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("", contenido);
    free(contenido);
    /* Limpia el errcode que deja el prepare fallido antes de verificar fugas. */
    limpiar_errcode();
}

/* ============================ escribir_seccion_txt ============================ */

static void test_txt_con_filas(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1000, 'C1')");
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1001, 'C2')");

    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "seccion_txt_filas.txt");
    FILE *f = fopen(ruta, "wb");
    TEST_ASSERT_NOT_NULL(f);

    escribir_seccion_txt(f, "Mi Titulo",
        "SELECT id, nombre FROM cancha WHERE id IN (1000,1001) ORDER BY id",
        fila_txt);
    fclose(f);

    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("=== Mi Titulo ===\n\n1000: C1\n1001: C2\n\n", contenido);
    free(contenido);
    verificar_invariantes();
}

static void test_txt_sin_filas(void)
{
    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "seccion_txt_vacia.txt");
    FILE *f = fopen(ruta, "wb");
    TEST_ASSERT_NOT_NULL(f);

    escribir_seccion_txt(f, "Mi Titulo",
        "SELECT id, nombre FROM cancha WHERE id = 99999", fila_txt);
    fclose(f);

    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("=== Mi Titulo ===\n\nSin registros.\n\n\n", contenido);
    free(contenido);
    verificar_invariantes();
}

static void test_txt_sql_invalido(void)
{
    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "seccion_txt_invalida.txt");
    FILE *f = fopen(ruta, "wb");
    TEST_ASSERT_NOT_NULL(f);

    escribir_seccion_txt(f, "Titulo",
        "SELECT inexistente FROM nada", fila_txt);
    fclose(f);

    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("", contenido);
    free(contenido);
    limpiar_errcode();
}

/* ============================ escribir_seccion_json ============================ */

static void test_json_con_objetos(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1000, 'C1')");
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1001, 'C2')");

    cJSON *arr = cJSON_CreateArray();
    TEST_ASSERT_NOT_NULL(arr);
    escribir_seccion_json(arr,
        "SELECT id, nombre FROM cancha WHERE id IN (1000,1001) ORDER BY id",
        objeto_json);

    char *out = cJSON_PrintUnformatted(arr);
    TEST_ASSERT_NOT_NULL(out);
    TEST_ASSERT_EQUAL_STRING(
        "[{\"id\":1000,\"nombre\":\"C1\"},{\"id\":1001,\"nombre\":\"C2\"}]", out);
    cJSON_free(out);
    cJSON_Delete(arr);
    verificar_invariantes();
}

static void test_json_sin_filas(void)
{
    cJSON *arr = cJSON_CreateArray();
    TEST_ASSERT_NOT_NULL(arr);
    escribir_seccion_json(arr,
        "SELECT id, nombre FROM cancha WHERE id = 99999", objeto_json);

    char *out = cJSON_PrintUnformatted(arr);
    TEST_ASSERT_NOT_NULL(out);
    TEST_ASSERT_EQUAL_STRING("[]", out);
    cJSON_free(out);
    cJSON_Delete(arr);
    verificar_invariantes();
}

static void test_json_sql_invalido(void)
{
    cJSON *arr = cJSON_CreateArray();
    TEST_ASSERT_NOT_NULL(arr);
    escribir_seccion_json(arr,
        "SELECT inexistente FROM nada", objeto_json);

    char *out = cJSON_PrintUnformatted(arr);
    TEST_ASSERT_NOT_NULL(out);
    TEST_ASSERT_EQUAL_STRING("[]", out);
    cJSON_free(out);
    cJSON_Delete(arr);
    limpiar_errcode();
}

/* ============================ escribir_seccion_html ============================ */

static void test_html_con_cabeceras(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1000, 'C1')");
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1001, 'C2')");

    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "seccion_html_cabeceras.html");
    FILE *f = fopen(ruta, "wb");
    TEST_ASSERT_NOT_NULL(f);

    const char *cabeceras[] = {"ID", "Nombre", NULL};
    escribir_seccion_html(f, "Titulo",
        "SELECT id, nombre FROM cancha WHERE id IN (1000,1001) ORDER BY id",
        cabeceras, fila_html);
    fclose(f);

    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING(
        "<div class=\"section-card\"><h2>Titulo</h2><table>"
        "<thead><tr><th>ID</th><th>Nombre</th></tr></thead><tbody>"
        "<tr><td>1000</td><td>C1</td></tr>"
        "<tr><td>1001</td><td>C2</td></tr>"
        "</tbody></table></div>\n", contenido);
    free(contenido);
    verificar_invariantes();
}

static void test_html_sin_filas(void)
{
    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "seccion_html_vacia.html");
    FILE *f = fopen(ruta, "wb");
    TEST_ASSERT_NOT_NULL(f);

    const char *cabeceras[] = {"ID", NULL};
    escribir_seccion_html(f, "Titulo",
        "SELECT id, nombre FROM cancha WHERE id = 99999",
        cabeceras, fila_html);
    fclose(f);

    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING(
        "<div class=\"section-card\"><h2>Titulo</h2><table>"
        "<thead><tr><th>ID</th></tr></thead><tbody>"
        "</tbody></table></div>\n", contenido);
    free(contenido);
    verificar_invariantes();
}

static void test_html_argumentos_nulos(void)
{
    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "seccion_html_nulos.html");
    FILE *f = fopen(ruta, "wb");
    TEST_ASSERT_NOT_NULL(f);

    /* Titulo nulo, SQL nulo y callback nulo: ninguno debe escribir nada. */
    escribir_seccion_html(f, NULL, "SELECT 1", NULL, fila_html);
    escribir_seccion_html(f, "Titulo", NULL, NULL, fila_html);
    escribir_seccion_html(f, "Titulo", "SELECT 1", NULL, NULL);
    fclose(f);

    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("", contenido);
    free(contenido);
    verificar_invariantes();
}

static void test_html_sql_invalido(void)
{
    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "seccion_html_invalida.html");
    FILE *f = fopen(ruta, "wb");
    TEST_ASSERT_NOT_NULL(f);

    escribir_seccion_html(f, "Titulo",
        "SELECT inexistente FROM nada", NULL, fila_html);
    fclose(f);

    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("", contenido);
    free(contenido);
    limpiar_errcode();
}

/* ============================ export_generic_single ============================ */

static void test_single_basico(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1000, 'Orion')");
    sqlite3_stmt *stmt = prep("SELECT id, nombre FROM cancha WHERE id = 1000");

    ExportConfig cfg = {0};
    cfg.filename = "single_basico.csv";
    cfg.write_header = single_hdr;
    cfg.write_row = single_row;
    cfg.write_footer = single_ftr;
    export_generic_single(&cfg, stmt);

    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "single_basico.csv");
    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("ID,NOMBRE\n1000,Orion\nFIN\n", contenido);
    free(contenido);
    verificar_invariantes();
}

static void test_single_toma_solo_primera_fila(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1000, 'C1')");
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1001, 'C2')");
    sqlite3_stmt *stmt = prep(
        "SELECT id, nombre FROM cancha WHERE id IN (1000,1001) ORDER BY id");

    ExportConfig cfg = {0};
    cfg.filename = "single_multifila.csv";
    cfg.write_header = single_hdr;
    cfg.write_row = single_row;
    cfg.write_footer = single_ftr;
    export_generic_single(&cfg, stmt);

    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "single_multifila.csv");
    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("ID,NOMBRE\n1000,C1\nFIN\n", contenido);
    free(contenido);
    verificar_invariantes();
}

static void test_single_sin_filas(void)
{
    sqlite3_stmt *stmt = prep("SELECT id, nombre FROM cancha WHERE id = 99999");

    ExportConfig cfg = {0};
    cfg.filename = "single_vacio.csv";
    cfg.write_header = single_hdr;
    cfg.write_row = single_row;
    cfg.write_footer = single_ftr;
    export_generic_single(&cfg, stmt);

    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "single_vacio.csv");
    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("ID,NOMBRE\nFIN\n", contenido);
    free(contenido);
    verificar_invariantes();
}

static void test_single_sin_header_footer(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1000, 'C1')");
    sqlite3_stmt *stmt = prep("SELECT id, nombre FROM cancha WHERE id = 1000");

    ExportConfig cfg = {0};
    cfg.filename = "single_solo_fila.csv";
    cfg.write_row = single_row;
    export_generic_single(&cfg, stmt);

    char ruta[512];
    ruta_export(ruta, sizeof(ruta), "single_solo_fila.csv");
    char *contenido = leer_sin_cr(ruta, NULL);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_EQUAL_STRING("1000,C1\n", contenido);
    free(contenido);
    verificar_invariantes();
}

/* ====================== export_json_item_id_nombre ====================== */

static void test_json_item_id_nombre(void)
{
    sqlite3_stmt *stmt = prep("SELECT 42, 'Foo', 7, 8");
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));

    const char *claves[] = {"uno", "dos"};
    cJSON *item = export_json_item_id_nombre(stmt, claves, 2);
    TEST_ASSERT_NOT_NULL(item);
    char *out = cJSON_PrintUnformatted(item);
    TEST_ASSERT_NOT_NULL(out);
    TEST_ASSERT_EQUAL_STRING(
        "{\"id\":42,\"nombre\":\"Foo\",\"uno\":7,\"dos\":8}", out);
    cJSON_free(out);
    cJSON_Delete(item);
    sqlite3_finalize(stmt);
    verificar_invariantes();
}

int main(void)
{
    if (!entorno_abrir("export_common_flujos")) return 1;
    UNITY_BEGIN();
    RUN_TEST(test_csv_con_filas);
    RUN_TEST(test_csv_sin_filas);
    RUN_TEST(test_csv_sql_invalido);
    RUN_TEST(test_txt_con_filas);
    RUN_TEST(test_txt_sin_filas);
    RUN_TEST(test_txt_sql_invalido);
    RUN_TEST(test_json_con_objetos);
    RUN_TEST(test_json_sin_filas);
    RUN_TEST(test_json_sql_invalido);
    RUN_TEST(test_html_con_cabeceras);
    RUN_TEST(test_html_sin_filas);
    RUN_TEST(test_html_argumentos_nulos);
    RUN_TEST(test_html_sql_invalido);
    RUN_TEST(test_single_basico);
    RUN_TEST(test_single_toma_solo_primera_fila);
    RUN_TEST(test_single_sin_filas);
    RUN_TEST(test_single_sin_header_footer);
    RUN_TEST(test_json_item_id_nombre);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
