/* colecciones.c por dentro: backup JSON (leer, importar, exportar), ids y datos incompletos. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "cJSON.h"
#include "db.h"
#include "export.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fseek_falla_en;
static long g_largo_falso;
static int g_calloc_falla_en;

static int falso_fseek(FILE *f, long desde, int origen)
{
    if (FALLA(fseek))
    {
        g_fseek_falla_en--;
        if (g_fseek_falla_en == 0)
        {
            return -1;
        }
    }
    return fseek(f, desde, origen);
}

static long falso_ftell(FILE *f)
{
    return FALLA(ftell) ? g_largo_falso : ftell(f);
}

static size_t falso_fread(void *p, size_t tam, size_t n, FILE *f)
{
    size_t leidos = fread(p, tam, n, f);
    return (FALLA(fread) && leidos > 0) ? leidos - 1 : leidos;
}

static void *falso_malloc(size_t n)
{
    return FALLA(malloc) ? NULL : malloc(n);
}

static void *falso_calloc(size_t n, size_t tam)
{
    if (FALLA(calloc))
    {
        g_calloc_falla_en--;
        if (g_calloc_falla_en == 0)
        {
            return NULL;
        }
    }
    return calloc(n, tam);
}

static const char *falso_get_import_dir(void)
{
    return FALLA(get_import_dir) ? NULL : get_import_dir();
}

static int falso_app_fclose_escritura(FILE *f)
{
    int ok = app_fclose_escritura(f);
    return FALLA(app_fclose_escritura) ? 0 : ok;
}

static int g_columna;
static const char *g_texto;

/* Sin memoria, SQLite devuelve NULL aunque la consulta use COALESCE. */
static const unsigned char *falso_column_text(sqlite3_stmt *stmt, int columna)
{
    if (FALLA(column_text) && (g_columna < 0 || columna == g_columna))
    {
        return (const unsigned char *)g_texto;
    }
    return sqlite3_column_text(stmt, columna);
}

#define sqlite3_column_text falso_column_text
#define fseek falso_fseek
#define ftell falso_ftell
#define fread falso_fread
#define malloc falso_malloc
#define calloc falso_calloc
#define get_import_dir falso_get_import_dir
#define app_fclose_escritura falso_app_fclose_escritura
#include "../../colecciones.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef fseek
#undef ftell
#undef fread
#undef malloc
#undef calloc
#undef get_import_dir
#undef app_fclose_escritura

static int contiene(const char *texto)
{
    return strstr(mono_salida(), texto) != NULL;
}

static int numero(const char *sql)
{
    return (int)entorno_entero(sql);
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    /* La base nueva trae colecciones de ejemplo. */
    entorno_sql("DELETE FROM coleccion_inventario; DELETE FROM inventario_item; DELETE FROM coleccion");
}

void tearDown(void)
{
    char motivo[256] = "";
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* ---------------- leer el archivo ---------------- */

static const char *ruta_prueba(void)
{
    static char ruta[1100];
    snprintf(ruta, sizeof(ruta), "%s\\leer.json", mock_sandbox());
    return ruta;
}

static void test_leer_un_archivo_entero_o_nada(void)
{
    entorno_escribir(ruta_prueba(), "{}x", 3);
    char *texto = leer_archivo_completo(ruta_prueba());
    TEST_ASSERT_EQUAL_STRING("{}x", texto);
    free(texto);

    const char *fallas[] = {"fseek", "fseek", "malloc", "fread"};
    const int cual[] = {1, 2, 0, 0};
    for (int i = 0; i < 4; i++)
    {
        g_falla = fallas[i];
        g_fseek_falla_en = cual[i];
        TEST_ASSERT_NULL_MESSAGE(leer_archivo_completo(ruta_prueba()), fallas[i]);
    }
    g_falla = "ftell";
    g_largo_falso = -1;
    TEST_ASSERT_NULL(leer_archivo_completo(ruta_prueba()));
}

static void test_un_archivo_vacio_o_de_mas_de_10_mb_no_se_lee(void)
{
    entorno_escribir(ruta_prueba(), "", 0);
    TEST_ASSERT_NULL(leer_archivo_completo(ruta_prueba()));

    size_t tope = 10u * 1024u * 1024u;
    char *datos = malloc(tope + 1);
    TEST_ASSERT_NOT_NULL(datos);
    memset(datos, 'a', tope + 1);
    entorno_escribir(ruta_prueba(), datos, tope);
    char *texto = leer_archivo_completo(ruta_prueba());
    TEST_ASSERT_NOT_NULL(texto);
    TEST_ASSERT_EQUAL_size_t(tope, strlen(texto));
    free(texto);
    entorno_escribir(ruta_prueba(), datos, tope + 1);
    TEST_ASSERT_NULL(leer_archivo_completo(ruta_prueba()));
    free(datos);
    remove(ruta_prueba());
}

/* ---------------- ids y textos ---------------- */

static void test_un_id_sin_mapa_o_un_texto_sin_valor(void)
{
    IdMap mapa[] = {{5, 50}};
    TEST_ASSERT_EQUAL_INT(0, map_get_new_id(NULL, 1, 5));
    TEST_ASSERT_EQUAL_INT(50, map_get_new_id(mapa, 1, 5));
    TEST_ASSERT_EQUAL_INT(0, map_get_new_id(mapa, 0, 5));

    cJSON *obj = cJSON_CreateObject();
    cJSON_AddItemToObject(obj, "n", cJSON_CreateStringReference(NULL));
    TEST_ASSERT_EQUAL_STRING("def", cjson_obj_string_or(obj, "n", "def"));
    cJSON_Delete(obj);

    TEST_ASSERT_EQUAL_STRING("Camiseta", tipo_inventario_a_texto(1));
    TEST_ASSERT_EQUAL_STRING("Desconocido", tipo_inventario_a_texto(0));
    TEST_ASSERT_EQUAL_STRING("Desconocido", tipo_inventario_a_texto(4));
    TEST_ASSERT_EQUAL_INT(0, normalizar_estado_inventario(-1));
    TEST_ASSERT_EQUAL_INT(1, normalizar_estado_inventario(1));
    TEST_ASSERT_EQUAL_INT(0, normalizar_estado_inventario(2));
    TEST_ASSERT_EQUAL_STRING("", texto_seguro(NULL));
}

static void test_buscar_ids_que_no_estan_o_no_se_pueden_consultar(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(3, 'T');"
                "INSERT INTO coleccion(id, nombre) VALUES(4, 'Mia');"
                "INSERT INTO inventario_item(id, tipo, camiseta_id) VALUES(8, 1, 3)");
    TEST_ASSERT_EQUAL_INT(4, obtener_id_coleccion_por_nombre("Mia"));
    TEST_ASSERT_EQUAL_INT(0, obtener_id_coleccion_por_nombre("Otra"));
    TEST_ASSERT_EQUAL_INT(8, obtener_id_inventario_por_camiseta(3));
    TEST_ASSERT_EQUAL_INT(0, obtener_id_inventario_por_camiseta(9));
    mock_base_fallar_sql("FROM coleccion WHERE nombre");
    TEST_ASSERT_EQUAL_INT(0, obtener_id_coleccion_por_nombre("Mia"));
    mock_base_fallar_sql("SELECT id FROM inventario_item WHERE camiseta_id");
    TEST_ASSERT_EQUAL_INT(0, obtener_id_inventario_por_camiseta(3));
}

/* ---------------- guardar lo importado ---------------- */

static void test_una_coleccion_importada_sin_datos(void)
{
    int id = guardar_coleccion_importada("Mia", NULL, NULL);
    TEST_ASSERT_TRUE(id > 0);
    TEST_ASSERT_EQUAL_STRING("", entorno_texto("SELECT descripcion FROM coleccion"));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT length(fecha_creacion) > 0 FROM coleccion"));
    TEST_ASSERT_EQUAL_INT(id, guardar_coleccion_importada("Mia", "nueva", "2020-01-01"));
    TEST_ASSERT_EQUAL_STRING("nueva", entorno_texto("SELECT descripcion FROM coleccion"));
}

static void test_una_coleccion_que_no_se_puede_guardar(void)
{
    const char *consultas[] = {"INSERT OR IGNORE INTO coleccion(", "UPDATE coleccion SET descripcion"};
    for (int i = 0; i < 2; i++)
    {
        mock_base_fallar_sql(consultas[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, guardar_coleccion_importada("Mia", "d", "f"), consultas[i]);
        mock_base_fallar_sql(NULL);
    }
    entorno_sql("DELETE FROM coleccion;"
                "CREATE TRIGGER no_col BEFORE INSERT ON coleccion BEGIN SELECT RAISE(ABORT, 'x'); END");
    TEST_ASSERT_EQUAL_INT(0, guardar_coleccion_importada("Mia", "d", "f"));
    entorno_sql("DROP TRIGGER no_col; INSERT INTO coleccion(nombre, descripcion) VALUES('Mia', 'vieja');"
                "CREATE TRIGGER no_up BEFORE UPDATE ON coleccion BEGIN SELECT RAISE(ABORT, 'x'); END");
    TEST_ASSERT_EQUAL_INT(0, guardar_coleccion_importada("Mia", "d", "f"));
    TEST_ASSERT_EQUAL_STRING("vieja", entorno_texto("SELECT descripcion FROM coleccion"));
}

static void test_botines_y_accesorios_importados_no_se_repiten(void)
{
    int id = guardar_item_inventario_importado(&(ItemImportado){INV_TIPO_BOTINES, "Predator", 1, 10.5, "2024-01-01", 0}, NULL, 0);
    TEST_ASSERT_TRUE(id > 0);
    TEST_ASSERT_EQUAL_INT(id, guardar_item_inventario_importado(&(ItemImportado){INV_TIPO_BOTINES, "Predator", 1, 10.5, "2024-01-01", 0}, NULL, 0));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT COUNT(*) FROM inventario_item"));
    TEST_ASSERT_EQUAL_STRING("Predator|1|10.5|2024-01-01",
                             entorno_texto("SELECT nombre||'|'||estado||'|'||valor||'|'||fecha_compra "
                                           "FROM inventario_item"));
    /* Cualquier diferencia es otro item. */
    TEST_ASSERT_NOT_EQUAL(id, guardar_item_generico_importado(3, "Predator", 1, 10.5, "2024-01-01", NULL, 0));
    TEST_ASSERT_NOT_EQUAL(id, guardar_item_generico_importado(2, "Copa", 1, 10.5, "2024-01-01", NULL, 0));
    TEST_ASSERT_NOT_EQUAL(id, guardar_item_generico_importado(2, "Predator", 0, 10.5, "2024-01-01", NULL, 0));
    TEST_ASSERT_NOT_EQUAL(id, guardar_item_generico_importado(2, "Predator", 1, 10.6, "2024-01-01", NULL, 0));
    TEST_ASSERT_NOT_EQUAL(id, guardar_item_generico_importado(2, "Predator", 1, 10.5, NULL, NULL, 0));
    TEST_ASSERT_EQUAL_INT(6, numero("SELECT COUNT(*) FROM inventario_item"));
    TEST_ASSERT_EQUAL_INT(0, obtener_item_inventario_equivalente(2, NULL, 1, 10.5, NULL, NULL, 0));
}

static void test_un_item_generico_sin_nombre_recibe_uno(void)
{
    int a = guardar_item_generico_importado(3, NULL, 0, 0, NULL, NULL, 0);
    TEST_ASSERT_EQUAL_STRING("Item importado", entorno_texto("SELECT nombre FROM inventario_item"));
    TEST_ASSERT_EQUAL_INT(a, guardar_item_generico_importado(3, "", 0, 0, "", NULL, 0));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT COUNT(*) FROM inventario_item"));
    TEST_ASSERT_EQUAL_INT(a, obtener_item_inventario_equivalente(3, "Item importado", 0, 0, NULL, NULL, 0));
    mock_base_fallar_sql("camiseta_id IS NULL");
    TEST_ASSERT_EQUAL_INT(0, obtener_item_inventario_equivalente(3, "Item importado", 0, 0, "", NULL, 0));
}

static void test_un_item_generico_que_no_se_puede_guardar(void)
{
    mock_base_fallar_sql("VALUES(?, ?, ?, ?, ?, NULL)");
    TEST_ASSERT_EQUAL_INT(0, guardar_item_generico_importado(2, "B", 0, 1, "", NULL, 0));
    mock_base_fallar_sql(NULL);
    entorno_sql("CREATE TRIGGER no_item BEFORE INSERT ON inventario_item "
                "BEGIN SELECT RAISE(ABORT, 'x'); END");
    TEST_ASSERT_EQUAL_INT(0, guardar_item_generico_importado(2, "B", 0, 1, "", NULL, 0));
    TEST_ASSERT_EQUAL_INT(0, numero("SELECT COUNT(*) FROM inventario_item"));
}

static void test_una_camiseta_importada_tiene_que_existir(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(3, 'T')");
    TEST_ASSERT_EQUAL_INT(0, guardar_item_camiseta_importado(0, 1, "", 0));
    TEST_ASSERT_EQUAL_INT(0, guardar_item_camiseta_importado(0, 1, "", -3));
    TEST_ASSERT_EQUAL_INT(0, guardar_item_camiseta_importado(0, 1, "", 4));
    mock_base_fallar_sql("ON CONFLICT(camiseta_id)");
    TEST_ASSERT_EQUAL_INT(0, guardar_item_camiseta_importado(0, 1, "", 3));
    mock_base_fallar_sql(NULL);
    entorno_sql("CREATE TRIGGER no_item BEFORE INSERT ON inventario_item "
                "BEGIN SELECT RAISE(ABORT, 'x'); END");
    TEST_ASSERT_EQUAL_INT(0, guardar_item_camiseta_importado(0, 1, "", 3));
    TEST_ASSERT_EQUAL_INT(0, numero("SELECT COUNT(*) FROM inventario_item"));
    entorno_sql("DROP TRIGGER no_item");

    int id = guardar_item_inventario_importado(&(ItemImportado){INV_TIPO_CAMISETA, "", 7, 5, NULL, 3}, NULL, 0);
    TEST_ASSERT_TRUE(id > 0);
    TEST_ASSERT_EQUAL_INT(id, guardar_item_inventario_importado(&(ItemImportado){1, "", 1, 9, "2024-02-02", 3}, NULL, 0));
    TEST_ASSERT_EQUAL_STRING("1|9.0|2024-02-02",
                             entorno_texto("SELECT estado||'|'||valor||'|'||fecha_compra FROM inventario_item"));
    TEST_ASSERT_EQUAL_INT(0, guardar_item_inventario_importado(&(ItemImportado){0, "x", 0, 0, "", 0}, NULL, 0));
    TEST_ASSERT_EQUAL_INT(0, guardar_item_inventario_importado(&(ItemImportado){4, "x", 0, 0, "", 0}, NULL, 0));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT COUNT(*) FROM inventario_item"));
    TEST_ASSERT_TRUE(guardar_item_inventario_importado(&(ItemImportado){INV_TIPO_ACCESORIO, "x", 0, 0, "", 0}, NULL, 0) > 0);
    TEST_ASSERT_EQUAL_INT(2, numero("SELECT COUNT(*) FROM inventario_item"));
}

/* ---------------- importar listas ---------------- */

static void test_el_mapa_de_ids_no_se_desborda_y_salta_lo_invalido(void)
{
    cJSON *cols = cJSON_Parse("[7, {\"id\":1}, {\"id\":2,\"nombre\":\"A\"}, {\"id\":3,\"nombre\":\"B\"}]");
    IdMap mapa[2] = {{0, 0}, {-9, -9}};
    TEST_ASSERT_EQUAL_INT(1, importar_colecciones_desde_json(cols, mapa, 1));
    TEST_ASSERT_EQUAL_INT(2, mapa[0].old_id);
    TEST_ASSERT_EQUAL_INT(-9, mapa[1].old_id);
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT COUNT(*) FROM coleccion"));
    cJSON_Delete(cols);

    cJSON *items = cJSON_Parse("[7, {\"id\":1,\"tipo\":9}, {\"id\":2,\"tipo\":2,\"nombre\":\"A\"},"
                               "{\"id\":3,\"tipo\":2,\"nombre\":\"B\"}]");
    TEST_ASSERT_EQUAL_INT(1, importar_inventario_desde_json(items, mapa, 1));
    TEST_ASSERT_EQUAL_INT(2, mapa[0].old_id);
    TEST_ASSERT_EQUAL_INT(-9, mapa[1].old_id);
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT COUNT(*) FROM inventario_item"));
    cJSON_Delete(items);
}

static void test_sin_lista_no_se_importa_nada(void)
{
    IdMap mapa[1];
    TEST_ASSERT_EQUAL_INT(0, importar_colecciones_desde_json(NULL, mapa, 1));
    TEST_ASSERT_EQUAL_INT(0, importar_inventario_desde_json(NULL, mapa, 1));
    TEST_ASSERT_EQUAL_INT(0, importar_relaciones_desde_json(NULL, mapa, 0, mapa, 0));
}

static void test_una_coleccion_rechazada_no_entra_al_mapa(void)
{
    mock_base_fallar_sql("INSERT OR IGNORE INTO coleccion(");
    cJSON *cols = cJSON_Parse("[{\"id\":2,\"nombre\":\"A\"}]");
    IdMap mapa[1];
    TEST_ASSERT_EQUAL_INT(0, importar_colecciones_desde_json(cols, mapa, 1));
    cJSON_Delete(cols);
}

static void test_relaciones_con_ids_propios_o_que_fallan(void)
{
    entorno_sql("INSERT INTO coleccion(id, nombre) VALUES(1, 'C');"
                "INSERT INTO inventario_item(id, tipo, nombre) VALUES(2, 2, 'B')");
    IdMap vacio[1] = {{0, 0}};
    cJSON *rel = cJSON_Parse("[5, {\"coleccion_id\":1,\"inventario_id\":9},"
                             "{\"coleccion_id\":9,\"inventario_id\":2},"
                             "{\"coleccion_id\":1,\"inventario_id\":2}]");
    mock_base_fallar_sql("INSERT OR IGNORE INTO coleccion_inventario");
    TEST_ASSERT_EQUAL_INT(0, importar_relaciones_desde_json(rel, vacio, 0, vacio, 0));
    mock_base_fallar_sql(NULL);
    entorno_sql("CREATE TRIGGER no_rel BEFORE INSERT ON coleccion_inventario "
                "BEGIN SELECT RAISE(ABORT, 'x'); END");
    TEST_ASSERT_EQUAL_INT(0, importar_relaciones_desde_json(rel, vacio, 0, vacio, 0));
    entorno_sql("DROP TRIGGER no_rel");
    TEST_ASSERT_EQUAL_INT(1, importar_relaciones_desde_json(rel, vacio, 0, vacio, 0));
    TEST_ASSERT_EQUAL_INT(0, importar_relaciones_desde_json(rel, vacio, 0, vacio, 0));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT COUNT(*) FROM coleccion_inventario"));
    cJSON_Delete(rel);
}

/* ---------------- importar y exportar ---------------- */

static void backup_para_importar(const char *json)
{
    char ruta[1100];
    app_build_path(ruta, sizeof(ruta), get_import_dir(), COLECCIONES_BACKUP_DEFAULT);
    entorno_escribir(ruta, json, strlen(json));
}

#define BACKUP_BUENO                                                                               \
    "{\"colecciones\":[{\"id\":1,\"nombre\":\"C\"}],"                                              \
    "\"inventario\":[{\"id\":1,\"tipo\":2,\"nombre\":\"B\"}],"                                     \
    "\"relaciones\":[{\"coleccion_id\":1,\"inventario_id\":1}]}"

static void importar(void)
{
    mono_guion(importar_backup_colecciones_json, "\n\n");
}

static void nada_importado(void)
{
    TEST_ASSERT_EQUAL_INT(0, numero("SELECT (SELECT COUNT(*) FROM coleccion) + "
                                    "(SELECT COUNT(*) FROM inventario_item)"));
}

static void test_importar_un_backup_completo(void)
{
    backup_para_importar(BACKUP_BUENO);
    importar();
    TEST_ASSERT_TRUE(contiene("Colecciones procesadas: 1 | Items procesados: 1 | Relaciones nuevas: 1"));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT COUNT(*) FROM coleccion_inventario"));
}

static void test_un_backup_vacio_se_importa_sin_nada(void)
{
    backup_para_importar("{\"colecciones\":[],\"inventario\":[],\"relaciones\":[]}");
    importar();
    TEST_ASSERT_TRUE(contiene("Colecciones procesadas: 0 | Items procesados: 0"));
}

static void test_un_backup_con_una_lista_que_falta_se_rechaza(void)
{
    const char *malos[] =
    {
        "{\"inventario\":[],\"relaciones\":[]}",
        "{\"colecciones\":[{\"nombre\":\"C\"}],\"relaciones\":[]}",
        "{\"colecciones\":[{\"nombre\":\"C\"}],\"inventario\":[]}"
    };
    for (int i = 0; i < 3; i++)
    {
        backup_para_importar(malos[i]);
        importar();
        TEST_ASSERT_TRUE(contiene("Formato de backup no compatible."));
        nada_importado();
    }
}

static void test_importar_sin_carpeta_ni_memoria_ni_base(void)
{
    backup_para_importar(BACKUP_BUENO);
    g_falla = "get_import_dir";
    importar();
    TEST_ASSERT_TRUE(contiene("No se pudo resolver la carpeta de importaciones."));
    nada_importado();

    for (int i = 1; i <= 2; i++)
    {
        g_falla = "calloc";
        g_calloc_falla_en = i;
        importar();
        TEST_ASSERT_TRUE(contiene("Memoria insuficiente para importar backup."));
        nada_importado();
    }
    g_falla = NULL;

    mock_base_fallar_sql("BEGIN IMMEDIATE");
    importar();
    TEST_ASSERT_TRUE(contiene("No se pudo empezar a guardar"));
    TEST_ASSERT_FALSE(contiene("Importacion completada"));
    nada_importado();

    mock_base_fallar_sql("COMMIT");
    importar();
    TEST_ASSERT_TRUE(contiene("No se guardaron los cambios"));
    TEST_ASSERT_FALSE(contiene("Importacion completada"));
    nada_importado();
}

static void exportar(void)
{
    mono_guion(exportar_backup_colecciones_json, "salida.json\n\n");
}

static void test_un_backup_que_no_se_termina_de_escribir_se_avisa(void)
{
    g_falla = "app_fclose_escritura";
    exportar();
    TEST_ASSERT_TRUE(contiene("no se pudo escribir el archivo"));
    TEST_ASSERT_FALSE(contiene("Backup exportado"));
}

/* ---------------- pantallas ---------------- */

static int g_id;
static int g_res;
static char g_nombre[32];
static size_t g_tam;
static int g_sin_id;
static int g_sin_nombre;

static void pantalla_elegir(void)
{
    g_res = seleccionar_coleccion_valida("ID: ", g_sin_id ? NULL : &g_id,
                                         g_sin_nombre ? NULL : g_nombre, g_tam);
}

static void test_elegir_coleccion_con_o_sin_donde_guardarla(void)
{
    entorno_sql("INSERT INTO coleccion(id, nombre) VALUES(4, 'Mia')");
    g_id = 0;
    g_sin_id = 0;
    g_sin_nombre = 0;
    g_tam = sizeof(g_nombre);
    snprintf(g_nombre, sizeof(g_nombre), "antes");
    mono_guion(pantalla_elegir, "0\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("antes", g_nombre);
    mono_guion(pantalla_elegir, "4\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_INT(4, g_id);
    TEST_ASSERT_EQUAL_STRING("Mia", g_nombre);

    g_tam = 0;
    snprintf(g_nombre, sizeof(g_nombre), "antes");
    mono_guion(pantalla_elegir, "4\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("antes", g_nombre);

    g_sin_id = 1;
    g_sin_nombre = 1;
    g_tam = sizeof(g_nombre);
    g_id = 0;
    mono_guion(pantalla_elegir, "4\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_INT(0, g_id);
}

static void test_cancelar_no_toca_el_inventario(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(3, 'T');"
                "INSERT INTO coleccion(id, nombre) VALUES(1, 'C');"
                "INSERT INTO inventario_item(id, tipo, nombre) VALUES(1, 2, 'B');"
                "INSERT INTO inventario_item(id, tipo, nombre) VALUES(2, 2, 'D');"
                "INSERT INTO coleccion_inventario(coleccion_id, inventario_id) VALUES(1, 1)");
    mono_guion(crear_item_inventario, "1\n0\n5\n\n0\n");
    TEST_ASSERT_EQUAL_INT(2, numero("SELECT COUNT(*) FROM inventario_item"));
    TEST_ASSERT_FALSE(contiene("inexistente"));
    mono_guion(agregar_item_a_coleccion, "0\n");
    TEST_ASSERT_FALSE(contiene("Items disponibles"));
    mono_guion(agregar_item_a_coleccion, "1\n0\n");
    TEST_ASSERT_FALSE(contiene("inexistente"));
    mono_guion(quitar_item_de_coleccion, "1\n0\n");
    TEST_ASSERT_FALSE(contiene("No existia"));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT COUNT(*) FROM coleccion_inventario"));
}

static void test_un_filtro_de_coleccion_negativo_busca_en_todas(void)
{
    entorno_sql("INSERT INTO inventario_item(id, tipo, nombre) VALUES(1, 2, 'Predator')");
    mono_guion(filtrar_buscar_inventario, "0\n-1\ns\n-5\n\n\n");
    TEST_ASSERT_TRUE(contiene("Predator"));
    TEST_ASSERT_FALSE(contiene("inexistente"));
}

static void test_una_camiseta_sin_nombre_se_lista_igual(void)
{
    entorno_sql("PRAGMA foreign_keys=OFF; PRAGMA legacy_alter_table=ON;"
                "CREATE TABLE copia AS SELECT * FROM camiseta; DROP TABLE camiseta;"
                "ALTER TABLE copia RENAME TO camiseta;"
                "INSERT INTO camiseta(id, nombre) VALUES(3, NULL)");
    mono_guion(listar_camisetas_para_inventario, "");
    TEST_ASSERT_TRUE(contiene("3 - (Sin nombre)"));
    TEST_ASSERT_FALSE(contiene("YA EN INVENTARIO"));
}

static void test_una_descripcion_vacia_no_deja_renglon(void)
{
    entorno_sql("INSERT INTO coleccion(nombre, descripcion) VALUES('A', ''), ('B', 'detalle')");
    mono_guion(listar_colecciones_completo, "\n");
    TEST_ASSERT_TRUE(contiene("  detalle"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Items:0\n  \n"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "Items:0\r\n  \r\n"));
}

static void test_los_items_iguales_de_un_backup_se_conservan(void)
{
    backup_para_importar("{\"colecciones\":[{\"id\":1,\"nombre\":\"C\"}],"
                         "\"inventario\":[{\"id\":1,\"tipo\":2,\"nombre\":\"B\"},"
                         "{\"id\":2,\"tipo\":2,\"nombre\":\"B\"}],"
                         "\"relaciones\":[{\"coleccion_id\":1,\"inventario_id\":1},"
                         "{\"coleccion_id\":1,\"inventario_id\":2}]}");
    importar();
    TEST_ASSERT_EQUAL_INT(2, numero("SELECT COUNT(*) FROM inventario_item"));
    TEST_ASSERT_EQUAL_INT(2, numero("SELECT COUNT(*) FROM coleccion_inventario"));
    /* Importar otra vez lo mismo no los duplica. */
    importar();
    TEST_ASSERT_EQUAL_INT(2, numero("SELECT COUNT(*) FROM inventario_item"));
    TEST_ASSERT_EQUAL_INT(2, numero("SELECT COUNT(*) FROM coleccion_inventario"));
}

static void test_una_descripcion_que_no_se_pudo_leer_no_se_muestra(void)
{
    entorno_sql("INSERT INTO coleccion(id, nombre, descripcion) VALUES(1, 'Retro', 'del 86')");
    mono_guion(listar_colecciones_completo, "\n");
    TEST_ASSERT_TRUE(contiene("  del 86"));
    g_falla = "column_text";
    g_columna = 2;
    mono_guion(listar_colecciones_completo, "\n");
    TEST_ASSERT_TRUE(contiene("ID:1 | Retro | Items:0"));
    TEST_ASSERT_FALSE(contiene("del 86"));
}

int main(void)
{
    if (!entorno_abrir("interno_colecciones"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_leer_un_archivo_entero_o_nada);
    RUN_TEST(test_un_archivo_vacio_o_de_mas_de_10_mb_no_se_lee);
    RUN_TEST(test_un_id_sin_mapa_o_un_texto_sin_valor);
    RUN_TEST(test_buscar_ids_que_no_estan_o_no_se_pueden_consultar);
    RUN_TEST(test_una_coleccion_importada_sin_datos);
    RUN_TEST(test_una_coleccion_que_no_se_puede_guardar);
    RUN_TEST(test_botines_y_accesorios_importados_no_se_repiten);
    RUN_TEST(test_un_item_generico_sin_nombre_recibe_uno);
    RUN_TEST(test_un_item_generico_que_no_se_puede_guardar);
    RUN_TEST(test_una_camiseta_importada_tiene_que_existir);
    RUN_TEST(test_el_mapa_de_ids_no_se_desborda_y_salta_lo_invalido);
    RUN_TEST(test_sin_lista_no_se_importa_nada);
    RUN_TEST(test_una_coleccion_rechazada_no_entra_al_mapa);
    RUN_TEST(test_relaciones_con_ids_propios_o_que_fallan);
    RUN_TEST(test_importar_un_backup_completo);
    RUN_TEST(test_un_backup_vacio_se_importa_sin_nada);
    RUN_TEST(test_un_backup_con_una_lista_que_falta_se_rechaza);
    RUN_TEST(test_importar_sin_carpeta_ni_memoria_ni_base);
    RUN_TEST(test_un_backup_que_no_se_termina_de_escribir_se_avisa);
    RUN_TEST(test_elegir_coleccion_con_o_sin_donde_guardarla);
    RUN_TEST(test_cancelar_no_toca_el_inventario);
    RUN_TEST(test_un_filtro_de_coleccion_negativo_busca_en_todas);
    RUN_TEST(test_una_camiseta_sin_nombre_se_lista_igual);
    RUN_TEST(test_una_descripcion_vacia_no_deja_renglon);
    RUN_TEST(test_los_items_iguales_de_un_backup_se_conservan);
    RUN_TEST(test_una_descripcion_que_no_se_pudo_leer_no_se_muestra);
    entorno_cerrar();
    return UNITY_END();
}
