/*
 * Base de datos: el esquema que crea la app, tabla por tabla. Los tests son
 * genericos: leen las restricciones de SQLite y comprueban que se cumplen, asi
 * que una tabla nueva queda cubierta sin tocar nada.
 */
#include "helpers/entorno.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void (*PorTabla)(const char *tabla);

static void por_tabla(PorTabla hacer)
{
    char nombres[128][64];
    int n = 0;
    sqlite3_stmt *stmt = NULL;
    sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type = 'table' AND name NOT LIKE "
                       "'sqlite_%' ORDER BY name", -1, &stmt, NULL);
    while (n < 128 && sqlite3_step(stmt) == SQLITE_ROW)
    {
        snprintf(nombres[n++], sizeof(nombres[0]), "%s", (const char *)sqlite3_column_text(stmt, 0));
    }
    sqlite3_finalize(stmt);
    TEST_ASSERT_GREATER_THAN_INT(60, n);
    for (int i = 0; i < n; i++)
    {
        hacer(nombres[i]);
    }
}

/* Ejecuta y deshace; devuelve el codigo extendido de SQLite. */
static int probar(char *sql)
{
    sqlite3_exec(db, "SAVEPOINT prueba", NULL, NULL, NULL);
    sqlite3_exec(db, sql, NULL, NULL, NULL);
    int codigo = sqlite3_extended_errcode(db);
    sqlite3_exec(db, "ROLLBACK TO prueba; RELEASE prueba", NULL, NULL, NULL);
    sqlite3_free(sql);
    return codigo;
}

/* El codigo del ultimo error se pierde al preparar otra cosa: se consulta antes. */
static int cantidad(const char *tabla)
{
    char *sql = sqlite3_mprintf("SELECT COUNT(*) FROM \"%w\"", tabla);
    int n = (int)entorno_entero(sql);
    sqlite3_free(sql);
    return n;
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

/* ---------- el esquema no cambia sin querer ---------- */

static size_t escribir_esquema(char *out, size_t tam)
{
    size_t n = 0;
    sqlite3_stmt *stmt = NULL;
    sqlite3_prepare_v2(db,
                       "SELECT m.name || '.' || c.name || ' ' || c.type || "
                       "CASE WHEN c.\"notnull\" THEN ' NOT NULL' ELSE '' END || "
                       "IFNULL(' DEFAULT ' || c.dflt_value, '') || "
                       "CASE WHEN c.pk THEN ' PK' ELSE '' END "
                       "FROM sqlite_master m JOIN pragma_table_info(m.name) c "
                       "WHERE m.type = 'table' AND m.name NOT LIKE 'sqlite_%' "
                       "UNION ALL SELECT type || ' ' || name FROM sqlite_master "
                       "WHERE type IN ('index', 'trigger', 'view') AND name NOT LIKE 'sqlite_%' "
                       "ORDER BY 1", -1, &stmt, NULL);
    while (sqlite3_step(stmt) == SQLITE_ROW && n < tam - 300)
    {
        n += (size_t)snprintf(out + n, tam - n, "%s\n", (const char *)sqlite3_column_text(stmt, 0));
    }
    sqlite3_finalize(stmt);
    return n;
}

static char g_esquema[65536];

/* Si el cambio es a proposito: ACTUALIZAR_ESQUEMA=1 ./test_esquema */
static void test_esquema_igual_al_guardado(void)
{
    size_t largo = escribir_esquema(g_esquema, sizeof(g_esquema));
    if (getenv("ACTUALIZAR_ESQUEMA")) // NOSONAR: estandar; el aviso es solo de MSVC
    {
        entorno_escribir(TESTS_DIR "/database/esquema.txt", g_esquema, largo);
    }
    char *guardado = entorno_leer(TESTS_DIR "/database/esquema.txt", NULL);
    TEST_ASSERT_NOT_NULL(guardado);
    const char *a = guardado;
    const char *b = g_esquema;
    while (*a && *b)
    {
        size_t la = strcspn(a, "\n");
        size_t lb = strcspn(b, "\n");
        char ma[300];
        char mb[300];
        snprintf(ma, sizeof(ma), "%.*s", (int)la, a);
        snprintf(mb, sizeof(mb), "%.*s", (int)lb, b);
        TEST_ASSERT_EQUAL_STRING(ma, mb);
        a += la + 1;
        b += lb + 1;
    }
    TEST_ASSERT_EQUAL_STRING(a, b);
    free(guardado);
}

/* ---------- restricciones ---------- */

static int g_comprobadas;

static void not_null_se_cumple(const char *tabla)
{
    char *sql = sqlite3_mprintf("SELECT name FROM pragma_table_info(%Q) WHERE \"notnull\"", tabla);
    char columnas[64][64];
    int n = 0;
    sqlite3_stmt *stmt = NULL;
    sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    sqlite3_free(sql);
    while (n < 64 && sqlite3_step(stmt) == SQLITE_ROW)
    {
        snprintf(columnas[n++], sizeof(columnas[0]), "%s", (const char *)sqlite3_column_text(stmt, 0));
    }
    sqlite3_finalize(stmt);
    if (!cantidad(tabla))
    {
        n = 0; /* tablas internas que entorno_sembrar no llena */
    }
    for (int i = 0; i < n; i++)
    {
        int codigo = probar(sqlite3_mprintf("UPDATE \"%w\" SET \"%w\" = NULL", tabla, columnas[i]));
        TEST_ASSERT_EQUAL_INT_MESSAGE(SQLITE_CONSTRAINT_NOTNULL, codigo, tabla);
        g_comprobadas++;
    }
}

static void test_not_null(void)
{
    TEST_ASSERT_TRUE(entorno_sembrar(3));
    g_comprobadas = 0;
    por_tabla(not_null_se_cumple);
    TEST_ASSERT_GREATER_THAN_INT(100, g_comprobadas);
}

static void clave_repetida_se_rechaza(const char *tabla)
{
    if (!cantidad(tabla))
    {
        return;
    }
    int codigo = probar(sqlite3_mprintf("INSERT INTO \"%w\" SELECT * FROM \"%w\" LIMIT 1", tabla,
                                        tabla));
    char *sql = sqlite3_mprintf("SELECT (SELECT COUNT(*) FROM pragma_table_info(%Q) WHERE pk) + "
                                "(SELECT COUNT(*) FROM pragma_index_list(%Q) WHERE \"unique\")", tabla,
                                tabla);
    int con_clave = entorno_entero(sql) > 0;
    sqlite3_free(sql);
    if (con_clave)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(SQLITE_CONSTRAINT, codigo & 0xFF, tabla);
        g_comprobadas++;
    }
}

static void test_claves_primarias_y_unicas(void)
{
    TEST_ASSERT_TRUE(entorno_sembrar(3));
    g_comprobadas = 0;
    por_tabla(clave_repetida_se_rechaza);
    TEST_ASSERT_GREATER_THAN_INT(55, g_comprobadas);
}

static void relaciones_apuntan_a_algo(const char *tabla)
{
    char *sql = sqlite3_mprintf(
                    "SELECT f.\"table\" || '.' || IFNULL(f.\"to\", 'id') FROM pragma_foreign_key_list(%Q) f "
                    "WHERE NOT EXISTS (SELECT 1 FROM pragma_table_info(f.\"table\") c "
                    "WHERE c.name = IFNULL(f.\"to\", 'id'))", tabla);
    const char *mala = entorno_texto(sql);
    sqlite3_free(sql);
    char motivo[200];
    snprintf(motivo, sizeof(motivo), "%s -> %s", tabla, mala);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", mala, motivo);
}

static void test_claves_foraneas_bien_declaradas(void)
{
    por_tabla(relaciones_apuntan_a_algo);
}

static void test_claves_foraneas_activadas(void)
{
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("PRAGMA foreign_keys"));
    TEST_ASSERT_EQUAL_INT(SQLITE_CONSTRAINT_FOREIGNKEY,
                          probar(sqlite3_mprintf("INSERT INTO equipo_torneo(torneo_id, equipo_id) "
                                  "VALUES(99, 99)")));
}

/* Una base al dia no se revisa al abrir: si el esquema cambia sin subir la version, las
 * bases que ya existen se quedan sin el cambio. */
static void test_un_cambio_de_esquema_sube_la_version(void)
{
    static const char *const FIRMA = "19:3753420505";
    unsigned firma = 2166136261u;
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(
                              db, "SELECT sql FROM sqlite_master WHERE sql IS NOT NULL AND name NOT "
                              "LIKE 'sqlite_%' ORDER BY type, name", -1, &stmt, NULL));
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        for (const unsigned char *c = sqlite3_column_text(stmt, 0); *c; c++)
        {
            firma = (firma ^ *c) * 16777619u;
        }
    }
    sqlite3_finalize(stmt);
    char actual[40];
    snprintf(actual, sizeof(actual), "%lld:%u", entorno_entero("PRAGMA user_version"), firma);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(FIRMA, actual, "si cambio el esquema, subir "
                                     "DB_VERSION_CURRENT en db.c y poner aca la firma nueva");
}

/* Bases hasta la version 17: 0 era "sin camiseta" y los borrados dejaban restos. */
static void test_una_base_vieja_pasa_a_relaciones_activas(void)
{
    entorno_sql("PRAGMA writable_schema = ON; UPDATE sqlite_master SET sql = replace(sql, "
                "'camiseta_id INTEGER,', 'camiseta_id INTEGER NOT NULL,') WHERE name = 'lesion'; "
                "PRAGMA writable_schema = RESET; PRAGMA user_version = 17;");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT \"notnull\" FROM pragma_table_info('lesion') "
                                            "WHERE name = 'camiseta_id'"));
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO lesion(id, jugador, tipo, descripcion, fecha, camiseta_id) VALUES"
                "(1, 'a', 't', 'd', '2026-01-01', 0), (2, 'a', 't', 'd', '2026-01-01', 1);"
                "INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, goles, asistencias) "
                "VALUES(1, 77, 1, '2026-01-01 10:00', 1, 0)");
    TEST_ASSERT_TRUE(entorno_reabrir());

    TEST_ASSERT_EQUAL_INT(19, entorno_entero("PRAGMA user_version"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("PRAGMA foreign_keys"));
    TEST_ASSERT_TRUE(entorno_base_integra());
    TEST_ASSERT_EQUAL_STRING("1:sin,2:1", entorno_texto("SELECT group_concat(id || ':' || "
                             "IFNULL(camiseta_id, 'sin')) FROM lesion"));
    /* El partido de una cancha que ya no existe se conserva. */
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM partido"));

    char copia[1200];
    char nombre[260];
    char archivo[300];
    TEST_ASSERT_TRUE(app_get_file_name_from_path(entorno_ruta_db(), nombre, sizeof(nombre)));
    snprintf(archivo, sizeof(archivo), "antes_v18_%s", nombre);
    app_build_path(copia, sizeof(copia), get_backups_dir(), archivo);
    char *bytes = entorno_leer(copia, NULL);
    TEST_ASSERT_NOT_NULL_MESSAGE(bytes, copia);
    free(bytes);
}

static void test_check_de_fila_unica(void)
{
    static const char *const tablas[] = {"bienestar_salud", "carrera_identidad",
                                         "partido_id_secuencia"
                                        };
    for (int i = 0; i < 3; i++)
    {
        int codigo = probar(sqlite3_mprintf("INSERT INTO %s(id) VALUES(2)", tablas[i]));
        TEST_ASSERT_EQUAL_INT_MESSAGE(SQLITE_CONSTRAINT_CHECK, codigo, tablas[i]);
    }
}

/* ---------- transacciones ---------- */

static void test_rollback_deshace_todo(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    int pendientes = (int)entorno_entero("SELECT COUNT(*) FROM sync_dirty");
    entorno_sql("BEGIN IMMEDIATE");
    entorno_sql("UPDATE camiseta SET nombre = 'Azul'");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(2, 'Verde')");
    entorno_sql("ROLLBACK");
    TEST_ASSERT_EQUAL_STRING("Roja", entorno_texto("SELECT group_concat(nombre) FROM camiseta"));
    TEST_ASSERT_EQUAL_INT(pendientes, entorno_entero("SELECT COUNT(*) FROM sync_dirty"));
}

static void test_savepoint_deshace_solo_su_parte(void)
{
    entorno_sql("BEGIN");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    entorno_sql("SAVEPOINT a");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(2, 'Azul')");
    entorno_sql("ROLLBACK TO a");
    entorno_sql("COMMIT");
    TEST_ASSERT_EQUAL_STRING("Roja", entorno_texto("SELECT group_concat(nombre) FROM camiseta"));
}

static void test_lo_confirmado_sobrevive_al_cierre(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    db_close();
    TEST_ASSERT_TRUE(db_init());
    TEST_ASSERT_EQUAL_STRING("Roja", entorno_texto("SELECT nombre FROM camiseta WHERE id = 1"));
}

/* ---------- migraciones ---------- */

/* Una base de las primeras versiones: pocas tablas y pocas columnas. */
static void test_migrar_base_antigua_conserva_los_datos(void)
{
    escribir_esquema(g_esquema, sizeof(g_esquema));
    char ruta[1200];
    snprintf(ruta, sizeof(ruta), "%s", entorno_ruta_db());
    db_close();
    static const char *const sufijos[] = {"", "-wal", "-shm"};
    for (int i = 0; i < 3; i++)
    {
        char aux[1300];
        snprintf(aux, sizeof(aux), "%s%s", ruta, sufijos[i]);
        remove(aux);
    }
    sqlite3 *vieja = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(ruta, &vieja));
    char *error = NULL;
    sqlite3_exec(vieja,
                 "CREATE TABLE camiseta(id INTEGER PRIMARY KEY, nombre TEXT NOT NULL);"
                 "CREATE TABLE cancha(id INTEGER PRIMARY KEY, nombre TEXT NOT NULL);"
                 "CREATE TABLE partido(id INTEGER PRIMARY KEY, cancha_id INTEGER NOT NULL, "
                 "fecha_hora TEXT NOT NULL, goles INTEGER NOT NULL, asistencias INTEGER NOT NULL, "
                 "camiseta_id INTEGER NOT NULL);"
                 "CREATE TABLE lesion(id INTEGER PRIMARY KEY, jugador TEXT NOT NULL, tipo TEXT NOT "
                 "NULL, descripcion TEXT NOT NULL, fecha TEXT NOT NULL);"
                 "INSERT INTO camiseta VALUES(4, 'Roja'); INSERT INTO cancha VALUES(2, 'Norte');"
                 "INSERT INTO partido VALUES(7, 2, '15/02/2020 10:00', 3, 1, 4);"
                 "INSERT INTO lesion VALUES(1, 'Ana', 'Esguince', 'Tobillo', '16/02/2020');",
                 NULL, NULL, &error);
    TEST_ASSERT_NULL_MESSAGE(error, error);
    sqlite3_close(vieja);

    if (!entorno_reabrir())
    {
        printf("sqlite: %s\n", sqlite3_errmsg(db));
        app_log_close();
        snprintf(strrchr(ruta, '.'), 5, ".log");
        char *log = entorno_leer(ruta, NULL);
        size_t largo = log ? strlen(log) : 0;
        size_t desde = largo > 1500 ? largo - 1500 : 0;
        printf("%s\n", log ? log + desde : "sin registro");
        free(log);
        TEST_FAIL_MESSAGE("no abre una base antigua");
    }
    TEST_ASSERT_EQUAL_INT(3, entorno_entero("SELECT goles FROM partido WHERE id = 7"));
    TEST_ASSERT_EQUAL_STRING("2020-02", entorno_texto("SELECT mes_anio FROM partido"));
    TEST_ASSERT_EQUAL_STRING("Tobillo", entorno_texto("SELECT descripcion FROM lesion"));
    TEST_ASSERT_TRUE(entorno_base_integra());

    /* Todas las columnas de una base nueva tienen que existir tambien en la migrada. */
    char *linea = g_esquema;
    while (*linea)
    {
        size_t largo = strcspn(linea, "\n");
        const char *punto = memchr(linea, '.', largo);
        if (punto && strncmp(linea, "index ", 6) != 0 && strncmp(linea, "trigger ", 8) != 0)
        {
            int columna = (int)strcspn(punto + 1, " ");
            char *sql = sqlite3_mprintf("SELECT COUNT(*) FROM pragma_table_info('%.*q') "
                                        "WHERE name = '%.*q'", (int)(punto - linea), linea, columna, punto + 1);
            char motivo[200];
            snprintf(motivo, sizeof(motivo), "falta %.*s", (int)largo, linea);
            TEST_ASSERT_EQUAL_INT_MESSAGE(1, entorno_entero(sql), motivo);
            sqlite3_free(sql);
        }
        linea += largo + 1;
    }
    db_close();
    TEST_ASSERT_TRUE_MESSAGE(db_init(), "abrir dos veces la base migrada");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM partido"));
}

static void test_base_existente_recibe_la_fecha_de_nacimiento(void)
{
    /* La 18 se marcaba al dia sin la columna: tambien hay que repararla. */
    static const int versiones[] = {12, 17, 18};
    for (int i = 0; i < 3; i++)
    {
        char sql[400];
        TEST_ASSERT_TRUE(entorno_base_limpia());
        snprintf(sql, sizeof(sql),
                 "INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) VALUES(1, 'A', 1, 1, 1);"
                 "INSERT INTO jugador(id, equipo_id, nombre, numero, posicion, es_capitan) "
                 "VALUES(1, 1, 'Ana', 7, 0, 1);"
                 "ALTER TABLE jugador DROP COLUMN fecha_nacimiento; PRAGMA user_version = %d;",
                 versiones[i]);
        entorno_sql(sql);
        TEST_ASSERT_TRUE(entorno_reabrir());
        TEST_ASSERT_EQUAL_STRING("Ana:7:", entorno_texto("SELECT nombre || ':' || numero || ':' || "
                                 "fecha_nacimiento FROM jugador"));
    }
}

/* ---------- archivo danado ---------- */

static void test_archivo_que_no_es_una_base(void)
{
    char ruta[1200];
    snprintf(ruta, sizeof(ruta), "%s", entorno_ruta_db());
    db_close();
    char basura[8192];
    memset(basura, 'x', sizeof(basura));
    entorno_escribir(ruta, basura, sizeof(basura));
    TEST_ASSERT_FALSE(db_init());
    db_close();
    size_t largo = 0;
    char *despues = entorno_leer(ruta, &largo);
    TEST_ASSERT_EQUAL_INT_MESSAGE(sizeof(basura), largo, "no se pisa el archivo del usuario");
    free(despues);
}

static void test_base_con_paginas_danadas_no_se_cae(void)
{
    TEST_ASSERT_TRUE(entorno_sembrar(200));
    char ruta[1200];
    snprintf(ruta, sizeof(ruta), "%s", entorno_ruta_db());
    db_close();
    size_t largo = 0;
    char *datos = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(datos);
    for (size_t i = 40960; i < largo; i += 997)
    {
        datos[i] ^= 0x5A;
    }
    entorno_escribir(ruta, datos, largo);
    free(datos);
    if (db_init())
    {
        TEST_ASSERT_FALSE(entorno_base_integra());
        sqlite3_exec(db, "SELECT * FROM partido ORDER BY goles", NULL, NULL, NULL);
        sqlite3_exec(db, "DELETE FROM partido", NULL, NULL, NULL);
    }
}

/* ---------- indices ---------- */

static void usa_indice(const char *consulta)
{
    char *sql = sqlite3_mprintf("EXPLAIN QUERY PLAN %s", consulta);
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, sql, -1, &stmt, NULL));
    sqlite3_free(sql);
    int con_indice = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        con_indice |= strstr((const char *)sqlite3_column_text(stmt, 3), "USING") != NULL;
    }
    sqlite3_finalize(stmt);
    TEST_ASSERT_TRUE_MESSAGE(con_indice, consulta);
}

static void test_consultas_frecuentes_usan_indice(void)
{
    usa_indice("SELECT id FROM partido WHERE fecha_hora >= '2026-01' AND fecha_hora < '2026-02'");
    usa_indice("SELECT COUNT(*) FROM partido WHERE botin_id = 1");
    usa_indice("SELECT SUM(monto) FROM financiamiento WHERE substr(fecha, 1, 7) = '2026-01'");
}

int main(void)
{
    if (!entorno_abrir("esquema"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_esquema_igual_al_guardado);
    RUN_TEST(test_not_null);
    RUN_TEST(test_claves_primarias_y_unicas);
    RUN_TEST(test_claves_foraneas_bien_declaradas);
    RUN_TEST(test_claves_foraneas_activadas);
    RUN_TEST(test_un_cambio_de_esquema_sube_la_version);
    RUN_TEST(test_una_base_vieja_pasa_a_relaciones_activas);
    RUN_TEST(test_check_de_fila_unica);
    RUN_TEST(test_rollback_deshace_todo);
    RUN_TEST(test_savepoint_deshace_solo_su_parte);
    RUN_TEST(test_lo_confirmado_sobrevive_al_cierre);
    RUN_TEST(test_migrar_base_antigua_conserva_los_datos);
    RUN_TEST(test_base_existente_recibe_la_fecha_de_nacimiento);
    RUN_TEST(test_archivo_que_no_es_una_base);
    RUN_TEST(test_base_con_paginas_danadas_no_se_cae);
    RUN_TEST(test_consultas_frecuentes_usan_indice);
    entorno_cerrar();
    return UNITY_END();
}
