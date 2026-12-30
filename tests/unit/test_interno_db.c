/* db.c por dentro: rutas que no se pueden armar, copias que fallan y migraciones que se
 * cortan. Ante cada falla la base anterior tiene que seguir entera y con sus datos. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_archivos.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "export.h"
#include "settings.h"
#include "utils.h"
#include <direct.h>
#include <unistd.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/utime.h>
#include <time.h>
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#include <ShlObj.h>

/* Un sqlite3_exec que falla sin dar mensaje (sin memoria ni para el texto). */
static int falso_sqlite3_exec(sqlite3 *base, const char *sql,
                              int (*fila)(void *, int, char **, char **), void *ctx, char **error)
{
    if (FALLA(exec_mudo))
    {
        return SQLITE_NOMEM;
    }
    return sqlite3_exec(base, sql, fila, ctx, error);
}

static int falso_sqlite3_busy_timeout(sqlite3 *base, int ms)
{
    return FALLA(busy_timeout) ? SQLITE_MISUSE : sqlite3_busy_timeout(base, ms);
}

static char *falso_sqlite3_mprintf(const char *formato, ...) // NOSONAR: misma firma que sqlite3_mprintf
{
    if (FALLA(mprintf))
    {
        return NULL;
    }
    va_list args;
    va_start(args, formato);
    char *texto = sqlite3_vmprintf(formato, args);
    va_end(args);
    return texto;
}

static sqlite3_backup *falso_sqlite3_backup_init(sqlite3 *destino, const char *a, sqlite3 *origen,
        const char *b)
{
    return FALLA(backup_init) ? NULL : sqlite3_backup_init(destino, a, origen, b);
}

/* Cuantas veces seguidas contesta "ocupado" la copia (-1: siempre) y con que codigo. */
static int g_ocupado;
static int g_codigo_ocupado = SQLITE_BUSY;
static int g_esperas;

static int falso_sqlite3_backup_step(sqlite3_backup *copia, int paginas)
{
    if (FALLA(backup_step) && g_ocupado != 0)
    {
        g_ocupado -= g_ocupado > 0;
        return g_codigo_ocupado;
    }
    return sqlite3_backup_step(copia, paginas);
}

static int falso_sqlite3_sleep(int ms)
{
    g_esperas++;
    return ms;
}

static int falso_sqlite3_table_column_metadata(sqlite3 *base, const char *esquema, // NOSONAR: misma firma que SQLite
        const char *tabla, const char *columna,
        char const **tipo, char const **orden, int *no_nulo,
        int *clave, int *autoinc)
{
    if (FALLA(metadata))
    {
        return SQLITE_BUSY;
    }
    return sqlite3_table_column_metadata(base, esquema, tabla, columna, tipo, orden, no_nulo, clave,
                                         autoinc);
}

static sqlite3_vfs *falso_sqlite3_vfs_find(const char *nombre)
{
    return FALLA(vfs_find) ? NULL : sqlite3_vfs_find(nombre);
}

static const unsigned char *falso_sqlite3_column_text(sqlite3_stmt *stmt, int columna)
{
    return FALLA(column_text) ? NULL : sqlite3_column_text(stmt, columna);
}

static time_t falso_time(time_t *t)
{
    return FALLA(time) ? (time_t)-1 : time(t);
}

/* Deja pasar rutas que Windows no podria crear. */
static int falso__mkdir(const char *ruta)
{
    return FALLA(_mkdir) ? 0 : _mkdir(ruta);
}

static const char *falso_get_export_path(const char *nombre)
{
    return FALLA(get_export_path) ? NULL : get_export_path(nombre);
}

#define get_export_path falso_get_export_path
#define sqlite3_exec falso_sqlite3_exec
#define sqlite3_busy_timeout falso_sqlite3_busy_timeout
#define sqlite3_mprintf falso_sqlite3_mprintf
#define sqlite3_backup_init falso_sqlite3_backup_init
#define sqlite3_backup_step falso_sqlite3_backup_step
#define sqlite3_sleep falso_sqlite3_sleep
#define sqlite3_table_column_metadata falso_sqlite3_table_column_metadata
#define sqlite3_vfs_find falso_sqlite3_vfs_find
#define sqlite3_column_text falso_sqlite3_column_text
#define time falso_time
#define _mkdir falso__mkdir
#include "../../db.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef sqlite3_exec
#undef sqlite3_busy_timeout
#undef sqlite3_mprintf
#undef sqlite3_backup_init
#undef sqlite3_backup_step
#undef sqlite3_sleep
#undef sqlite3_table_column_metadata
#undef sqlite3_vfs_find
#undef sqlite3_column_text
#undef time
#undef _mkdir

/* ------------------------------------------------------------------ ayudas */

/* Ruta dentro del sandbox. */
static const char *en_sandbox(const char *nombre)
{
    static char ruta[4][1100];
    static int turno;
    turno = (turno + 1) % 4;
    char *r = ruta[turno];
    snprintf(r, sizeof(ruta[0]), "%s\\%s", mock_sandbox(), nombre);
    return r;
}

static int existe(const char *ruta)
{
    return GetFileAttributesA(ruta) != INVALID_FILE_ATTRIBUTES;
}

static void texto_de(const char *ruta, const char *esperado)
{
    char *t = entorno_leer(ruta, NULL);
    TEST_ASSERT_NOT_NULL_MESSAGE(t, ruta);
    TEST_ASSERT_EQUAL_STRING(esperado, t);
    free(t);
}

static void envejecer(const char *ruta)
{
    struct _utimbuf antes = {1000000000, 1000000000};
    TEST_ASSERT_EQUAL_INT(0, _utime(ruta, &antes));
}

/* Lo escrito en el log desde la ultima marca. */
static long g_marca;

static long largo_log(void)
{
    struct stat st;
    app_log_close();
    return stat(LOG_PATH, &st) == 0 ? st.st_size : 0;
}

static int en_log(const char *parte)
{
    static char texto[1 << 20];
    app_log_close();
    FILE *f = NULL;
    if (fopen_s(&f, LOG_PATH, "rb") != 0 || !f)
    {
        return 0;
    }
    fseek(f, g_marca, SEEK_SET);
    texto[fread(texto, 1, sizeof(texto) - 1, f)] = '\0';
    fclose(f);
    return strstr(texto, parte) != NULL;
}

static void olvidar_carpetas(void)
{
    EXPORT_DIR[0] = '\0';
    IMPORT_DIR[0] = '\0';
    IMAGES_DIR[0] = '\0';
    BACKUPS_DIR[0] = '\0';
}

/* Un nombre de archivo de mas de 260 caracteres. */
static const char *nombre_demasiado_largo(void)
{
    static char largo[400];
    memset(largo, 'a', 300);
    return largo;
}

static void sembrar(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
}

static void datos_intactos(void)
{
    TEST_ASSERT_EQUAL_INT(1, sqlite3_get_autocommit(db));
    TEST_ASSERT_EQUAL_STRING("Roja", entorno_texto("SELECT group_concat(nombre) FROM camiseta"));
    TEST_ASSERT_TRUE(entorno_base_integra());
}

/* Una copia de la base actual con otra camiseta; @p antes se ejecuta sobre la copia. */
static const char *base_aparte(const char *nombre, const char *antes, const char *camiseta)
{
    const char *ruta = en_sandbox(nombre);
    remove(ruta);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(ruta));
    sqlite3 *otra = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(ruta, &otra));
    char sql[600];
    snprintf(sql, sizeof(sql), "%s UPDATE camiseta SET nombre = '%s'", antes, camiseta);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(otra, sql, NULL, NULL, NULL));
    sqlite3_close(otra);
    return ruta;
}

void setUp(void)
{
    g_falla = NULL;
    g_ocupado = 0;
    g_codigo_ocupado = SQLITE_BUSY;
    g_esperas = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
    g_marca = largo_log();
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_archivos_fallar(0, 0);
    mock_sistema.carpeta_falla = 0;
    db_test_fijar_export_dir(NULL);
    olvidar_carpetas();
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* ------------------------------------------------------- nombres y carpetas */

static void test_que_es_un_directorio(void)
{
    const char *archivo = en_sandbox("un_archivo");
    entorno_escribir(archivo, "x", 1);
    TEST_ASSERT_FALSE(directorio_existe(NULL));
    TEST_ASSERT_FALSE(directorio_existe(""));
    TEST_ASSERT_FALSE(directorio_existe(archivo));
    TEST_ASSERT_FALSE(directorio_existe(en_sandbox("no_esta")));
    TEST_ASSERT_TRUE(directorio_existe(mock_sandbox()));
}

static void test_el_nombre_de_usuario_no_sale_de_la_carpeta(void)
{
    char nombre[] = "a-Z_9 \\..";
    sanitize_filename_token(nombre);
    TEST_ASSERT_EQUAL_STRING("a-Z_9____", nombre);
    sanitize_filename_token(NULL);
}

static void test_sin_reloj_la_fecha_es_la_inicial(void)
{
    char fecha[32] = "antes";
    build_timestamp(NULL, sizeof(fecha));
    build_timestamp(fecha, 0);
    TEST_ASSERT_EQUAL_STRING("antes", fecha);
    g_falla = "time";
    build_timestamp(fecha, sizeof(fecha));
    TEST_ASSERT_EQUAL_STRING("1970-01-01 00:00:00", fecha);
    g_falla = NULL;
    build_timestamp(fecha, sizeof(fecha));
    TEST_ASSERT_EQUAL_INT(19, strlen(fecha));
    TEST_ASSERT_EQUAL_STRING_LEN("20", fecha, 2);
}

static void test_una_linea_de_log_por_evento(void)
{
    long antes = largo_log();
    app_log_write(NULL, "C", "m");
    app_log_write("L", NULL, "m");
    app_log_write("L", "C", NULL);
    TEST_ASSERT_EQUAL_INT(antes, largo_log());
    app_log_event("PRUEBA", "uno\rdos\ntres");
    TEST_ASSERT_TRUE(en_log("[INFO] [PRUEBA] uno dos tres"));
}

static void test_abrir_sin_ruta_o_sin_modo(void)
{
    TEST_ASSERT_NULL(app_fopen(NULL, "rb"));
    TEST_ASSERT_NULL(app_fopen(entorno_ruta_db(), NULL));
}

static void test_sin_documentos_no_hay_carpeta(void)
{
    char dir[1024] = "antes";
    mock_sistema.carpeta_falla = 1;
    TEST_ASSERT_FALSE(configurar_directorio_documentos("Sub", dir, sizeof(dir), "a", "b"));
    TEST_ASSERT_EQUAL_STRING("antes", dir);
    TEST_ASSERT_TRUE(en_log("No se pudo resolver Documents path"));
    mock_sistema.carpeta_falla = 0;

    mock_archivos_fallar(1, 0);
    TEST_ASSERT_FALSE(configurar_directorio_documentos("Sub", dir, sizeof(dir), "principal", "b"));
    TEST_ASSERT_EQUAL_STRING("antes", dir);
    TEST_ASSERT_TRUE(en_log("No se pudo crear directorio principal"));

    mock_archivos_fallar(2, 0);
    TEST_ASSERT_FALSE(configurar_directorio_documentos("Sub", dir, sizeof(dir), "a", "secundario"));
    TEST_ASSERT_TRUE(en_log("No se pudo crear directorio secundario"));
    mock_archivos_fallar(0, 0);

    TEST_ASSERT_TRUE(configurar_directorio_documentos("Sub", dir, sizeof(dir), "a", "b"));
    TEST_ASSERT_EQUAL_STRING(en_sandbox("Documentos\\MiFutbolC\\Sub"), dir);
    TEST_ASSERT_TRUE(directorio_existe(dir));
}

static void test_orden_de_las_carpetas_del_usuario(void)
{
    char dir[1024] = "";
    char preferida[1024];
    char vieja[1024];
    snprintf(preferida, sizeof(preferida), "%s", en_sandbox("preferida"));
    snprintf(vieja, sizeof(vieja), "%s", en_sandbox("vieja"));
    rmdir(preferida);
    _mkdir(vieja);

    TEST_ASSERT_FALSE(configurar_directorio_usuario(preferida, vieja, "Sub", NULL, sizeof(dir), "n"));
    TEST_ASSERT_FALSE(configurar_directorio_usuario(preferida, vieja, "Sub", dir, 0, "n"));
    TEST_ASSERT_EQUAL_STRING("", dir);
    TEST_ASSERT_FALSE(existe(preferida));

    TEST_ASSERT_TRUE(configurar_directorio_usuario(preferida, vieja, "Sub", dir, sizeof(dir), "n"));
    TEST_ASSERT_EQUAL_STRING(preferida, dir);
    TEST_ASSERT_TRUE(directorio_existe(preferida));
    /* Ya resuelta, no se vuelve a buscar. */
    TEST_ASSERT_TRUE(configurar_directorio_usuario(vieja, NULL, NULL, dir, sizeof(dir), "n"));
    TEST_ASSERT_EQUAL_STRING(preferida, dir);

    dir[0] = '\0';
    mock_archivos_fallar(1, 0);
    TEST_ASSERT_TRUE(configurar_directorio_usuario(preferida, vieja, "Sub", dir, sizeof(dir), "n"));
    TEST_ASSERT_EQUAL_STRING(vieja, dir);

    /* Ni la preferida ni la vieja: se va a Documentos. */
    dir[0] = '\0';
    mock_archivos_fallar(1, 0);
    TEST_ASSERT_TRUE(configurar_directorio_usuario("", vieja, "Sub", dir, sizeof(dir), "n"));
    mock_archivos_fallar(0, 0);
    TEST_ASSERT_EQUAL_STRING(en_sandbox("Documentos\\MiFutbolC\\Sub"), dir);

    dir[0] = '\0';
    TEST_ASSERT_FALSE(configurar_directorio_usuario(NULL, en_sandbox("no_esta"), NULL, dir,
                      sizeof(dir), "n"));
    TEST_ASSERT_FALSE(configurar_directorio_usuario(NULL, "", "", dir, sizeof(dir), "n"));
    TEST_ASSERT_EQUAL_STRING("", dir);
    TEST_ASSERT_FALSE(existe(en_sandbox("no_esta")));
}

static void test_una_carpeta_que_no_se_puede_crear(void)
{
    mock_sistema.carpeta_falla = 1;
    olvidar_carpetas();
    TEST_ASSERT_NULL(get_images_dir());
    TEST_ASSERT_NULL(get_backups_dir());
    TEST_ASSERT_NULL(resolver_directorio_config(NULL));
}

static void test_copiar_un_archivo(void)
{
    char origen[1100];
    char destino[1100];
    snprintf(origen, sizeof(origen), "%s", en_sandbox("origen.bin"));
    snprintf(destino, sizeof(destino), "%s", en_sandbox("destino.bin"));
    entorno_escribir(destino, "viejo", 5);
    remove(origen);
    TEST_ASSERT_EQUAL_INT(COPY_SRC_ERROR, copiar_archivo(origen, destino));
    texto_de(destino, "viejo");
    entorno_escribir(origen, "nuevo", 5);
    TEST_ASSERT_EQUAL_INT(COPY_DST_ERROR, copiar_archivo(origen, en_sandbox("no\\hay\\d.bin")));
    TEST_ASSERT_EQUAL_INT(COPY_OK, copiar_archivo(origen, destino));
    texto_de(destino, "nuevo");
}

static void test_sumar_texto_hasta_llenar(void)
{
    char texto[8] = "abc";
    size_t usado = 3;
    TEST_ASSERT_FALSE(append_str(texto, &usado, 6, "def"));
    TEST_ASSERT_EQUAL_STRING("abc", texto);
    TEST_ASSERT_EQUAL_INT(3, usado);
    TEST_ASSERT_TRUE(append_str(texto, &usado, 7, "def"));
    TEST_ASSERT_EQUAL_STRING("abcdef", texto);
    TEST_ASSERT_EQUAL_INT(6, usado);
}

/* ------------------------------------------------------------- consultas */

static void test_ejecutar_con_textos(void)
{
    const char *uno[] = {"Azul"};
    const char *nulo[] = {NULL};
    int cambios = -5;
    sembrar();
    TEST_ASSERT_FALSE(ejecutar_stmt_texto(NULL, uno, 1, &cambios));
    sqlite3 *real = db;
    db = NULL;
    int sin_base = ejecutar_stmt_texto("DELETE FROM camiseta", NULL, 0, &cambios);
    char texto[10] = "antes";
    int consulta_sin_base = db_query_single_text("SELECT 'x'", texto, sizeof(texto));
    db = real;
    TEST_ASSERT_FALSE(sin_base);
    TEST_ASSERT_FALSE(consulta_sin_base);
    TEST_ASSERT_EQUAL_STRING("antes", texto);
    /* Mas datos que lugares: no se ejecuta a medias. */
    TEST_ASSERT_FALSE(ejecutar_stmt_texto("DELETE FROM camiseta", uno, 1, &cambios));
    TEST_ASSERT_EQUAL_INT(-5, cambios);
    datos_intactos();

    TEST_ASSERT_TRUE(ejecutar_stmt_texto("UPDATE camiseta SET nombre = ?", uno, 1, &cambios));
    TEST_ASSERT_EQUAL_INT(1, cambios);
    TEST_ASSERT_EQUAL_STRING("Azul", entorno_texto("SELECT nombre FROM camiseta"));
    TEST_ASSERT_TRUE(ejecutar_stmt_texto("UPDATE camiseta SET marca = 'm' || ?", nulo, 1, NULL));
    TEST_ASSERT_EQUAL_STRING("m", entorno_texto("SELECT marca FROM camiseta"));
    TEST_ASSERT_TRUE(ejecutar_stmt_texto("UPDATE camiseta SET modelo = 'n' || ?", NULL, 1, NULL));
    TEST_ASSERT_EQUAL_STRING("n", entorno_texto("SELECT modelo FROM camiseta"));
}

static void test_leer_un_solo_texto(void)
{
    char texto[4] = "ant";
    TEST_ASSERT_FALSE(db_query_single_text(NULL, texto, sizeof(texto)));
    TEST_ASSERT_EQUAL_STRING("ant", texto);
    TEST_ASSERT_TRUE(db_query_single_text("SELECT 'abc'", texto, sizeof(texto)));
    TEST_ASSERT_EQUAL_STRING("abc", texto);
    TEST_ASSERT_FALSE(db_query_single_text("SELECT NULL", texto, sizeof(texto)));
    TEST_ASSERT_EQUAL_STRING("", texto);
    TEST_ASSERT_TRUE(db_query_single_text("SELECT 'abc'", NULL, sizeof(texto)));
    texto[0] = 'z';
    TEST_ASSERT_TRUE(db_query_single_text("SELECT 'abc'", texto, 0));
    TEST_ASSERT_EQUAL_CHAR('z', texto[0]);
    TEST_ASSERT_FALSE(db_query_single_text("SELECT 1 WHERE 0", NULL, 0));
}

static void test_ejecutar_una_lista(void)
{
    const char *const mala[] = {"SELECT 1", "esto no es SQL", NULL};
    int cual = 7;
    TEST_ASSERT_TRUE(execute_sql_statements(NULL, &cual));
    TEST_ASSERT_EQUAL_INT(-1, cual);
    TEST_ASSERT_TRUE(execute_sql_statements(NULL, NULL));
    mock_base_fallar_sql("esto no es SQL");
    TEST_ASSERT_FALSE(execute_sql_statements(mala, NULL));
    TEST_ASSERT_FALSE(execute_sql_statements(mala, &cual));
    TEST_ASSERT_EQUAL_INT(1, cual);
    TEST_ASSERT_FALSE(get_user_version(NULL));
}

/* ------------------------------------------------------------ migraciones */

/* Contra una base sin las tablas: "no such table" es lo esperado. */
static void test_las_migraciones_solo_avisan_lo_inesperado(void)
{
    const char *const grupo[] = {"ALTER TABLE no_hay ADD COLUMN x TEXT", NULL};
    sqlite3 *real = db;
    sqlite3 *vacia = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(":memory:", &vacia));

    long antes = largo_log();
    db = vacia;
    ejecutar_alter_table_group(grupo, "prueba");
    drop_settings_music_columns();
    drop_removed_module_tables();
    db = real;
    TEST_ASSERT_EQUAL_INT_MESSAGE(antes, largo_log(), "no habia nada que avisar");

    /* Sin mensaje de SQLite no hay que escribir. */
    db = vacia;
    g_falla = "exec_mudo";
    ejecutar_alter_table_group(grupo, "prueba");
    drop_settings_music_columns();
    drop_removed_module_tables();
    g_falla = NULL;
    db = real;
    TEST_ASSERT_EQUAL_INT(antes, largo_log());

    db = vacia;
    mock_base_fallar(1, 1);
    ejecutar_alter_table_group(grupo, "prueba");
    drop_settings_music_columns();
    drop_removed_module_tables();
    mock_base_fallar(0, 0);
    db = real;
    sqlite3_close(vacia);
    TEST_ASSERT_TRUE(en_log("Migracion prueba con error"));
    TEST_ASSERT_TRUE(en_log("Migracion drop_music con error"));
    TEST_ASSERT_TRUE(en_log("Migracion drop_removed con error"));
    /* Las consultas contra la base vacia no compilan a proposito. */
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

static void test_una_columna_de_musica_vieja_se_quita(void)
{
    entorno_sql("ALTER TABLE settings ADD COLUMN music_volume INTEGER DEFAULT 5");
    long antes = largo_log();
    drop_settings_music_columns();
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM pragma_table_info('settings') "
                                            "WHERE name = 'music_volume'"));
    TEST_ASSERT_EQUAL_INT(antes, largo_log());
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

static const char *const NOT_NULL_LESION =
    "SELECT \"notnull\" FROM pragma_table_info('lesion') WHERE name = 'camiseta_id'";

/* La base tal como la dejaba la version 17: camiseta_id obligatoria en lesion. */
static void version_17_sin_migrar(void)
{
    sembrar();
    entorno_sql("PRAGMA writable_schema = ON; UPDATE sqlite_master SET sql = replace(sql, "
                "'camiseta_id INTEGER,', 'camiseta_id INTEGER NOT NULL,') WHERE name = 'lesion'; "
                "PRAGMA writable_schema = RESET; PRAGMA user_version = 17;");
    /* Al reabrir la conexion, SQLite lee el esquema nuevo. */
    db_close();
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(DB_PATH, &db));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_exec(db, "INSERT INTO lesion(id, jugador, tipo, descripcion, "
                                       "fecha, camiseta_id) VALUES(1, 'a', 't', 'd', '2026-01-01', 0)",
                                       NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero(NOT_NULL_LESION));
}

static void sigue_en_la_17(void)
{
    TEST_ASSERT_EQUAL_INT(1, sqlite3_get_autocommit(db));
    TEST_ASSERT_EQUAL_INT(17, entorno_entero("PRAGMA user_version"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero(NOT_NULL_LESION));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT camiseta_id FROM lesion"));
    datos_intactos();
}

static void test_si_el_commit_falla_se_deshace(void)
{
    version_17_sin_migrar();
    mock_base_fallar_sql("COMMIT");
    TEST_ASSERT_FALSE(permitir_lesion_sin_camiseta());
    mock_base_fallar_sql(NULL);
    sigue_en_la_17();

    mock_base_fallar_sql("BEGIN IMMEDIATE");
    TEST_ASSERT_FALSE(permitir_lesion_sin_camiseta());
    mock_base_fallar_sql(NULL);
    sigue_en_la_17();

    TEST_ASSERT_TRUE(permitir_lesion_sin_camiseta());
    TEST_ASSERT_EQUAL_INT(1, sqlite3_get_autocommit(db));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero(NOT_NULL_LESION));
    datos_intactos();
}

static void test_un_arranque_que_no_puede_confirmar_no_abre(void)
{
    version_17_sin_migrar();
    db_close();
    mock_base_fallar_sql("COMMIT");
    TEST_ASSERT_FALSE(db_init());
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE(en_log("Fallo al preparar las relaciones"));
    sigue_en_la_17();
    db_close();
    TEST_ASSERT_TRUE(db_init());
    TEST_ASSERT_EQUAL_INT(DB_VERSION_CURRENT, entorno_entero("PRAGMA user_version"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT camiseta_id IS NULL FROM lesion"));
    datos_intactos();
}

/* Marcar la version sin la columna impediria repararla en el proximo arranque. */
static void test_sin_la_columna_nueva_se_reintenta(void)
{
    sembrar();
    entorno_sql("ALTER TABLE jugador DROP COLUMN fecha_nacimiento; PRAGMA user_version = 18;");
    db_close();
    mock_base_fallar_sql("ALTER TABLE jugador");
    TEST_ASSERT_TRUE(db_init());
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(18, entorno_entero("PRAGMA user_version"));
    db_close();
    TEST_ASSERT_TRUE(db_init());
    TEST_ASSERT_EQUAL_INT(DB_VERSION_CURRENT, entorno_entero("PRAGMA user_version"));
    entorno_sql("SELECT fecha_nacimiento FROM jugador;");
    datos_intactos();
}

static void test_sin_memoria_no_se_sueltan_referencias(void)
{
    sembrar();
    entorno_sql("INSERT INTO inventario_item(id, tipo, camiseta_id) VALUES(1, 1, 99)");
    g_falla = "mprintf";
    TEST_ASSERT_FALSE(soltar_referencias_rotas());
    g_falla = NULL;
    TEST_ASSERT_EQUAL_INT(99, entorno_entero("SELECT camiseta_id FROM inventario_item"));
    TEST_ASSERT_TRUE(soltar_referencias_rotas());
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT camiseta_id IS NULL FROM inventario_item"));
    datos_intactos();
}

static void test_copia_previa_a_migrar(void)
{
    /* Sin datos no hace falta ninguna carpeta. */
    mock_sistema.carpeta_falla = 1;
    olvidar_carpetas();
    TEST_ASSERT_TRUE(copiar_antes_de_migrar());
    sembrar();
    TEST_ASSERT_FALSE(copiar_antes_de_migrar());
    mock_sistema.carpeta_falla = 0;

    char ruta[1024];
    strcpy_s(ruta, sizeof(ruta), DB_PATH);
    strcpy_s(DB_PATH, sizeof(DB_PATH), nombre_demasiado_largo());
    int sin_nombre = copiar_antes_de_migrar();
    strcpy_s(DB_PATH, sizeof(DB_PATH), ruta);
    TEST_ASSERT_FALSE(sin_nombre);

    TEST_ASSERT_TRUE(copiar_antes_de_migrar());
    TEST_ASSERT_TRUE(existe(en_sandbox("Documentos\\MiFutbolC\\Backups\\antes_v18_mifutbol_interno_db.db")));
}

/* ----------------------------------------------------------------- arranque */

static void test_el_perfil_sin_usuario_usa_la_base_general(void)
{
    char usuario[128];
    strcpy_s(usuario, sizeof(usuario), ACTIVE_USER);
    ACTIVE_USER[0] = '\0';
    int ok = setup_database_paths();
    char base[1024];
    char log[1024];
    strcpy_s(base, sizeof(base), DB_PATH);
    strcpy_s(log, sizeof(log), LOG_PATH);

    mock_sistema.carpeta_falla = 1;
    int sin_appdata = setup_database_paths();
    mock_sistema.carpeta_falla = 0;
    char despues[1024];
    strcpy_s(despues, sizeof(despues), DB_PATH);

    strcpy_s(ACTIVE_USER, sizeof(ACTIVE_USER), usuario);
    setup_database_paths();

    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_EQUAL_STRING(en_sandbox("AppData\\MiFutbolC\\data\\mifutbol.db"), base);
    TEST_ASSERT_EQUAL_STRING(en_sandbox("AppData\\MiFutbolC\\data\\mifutbol.log"), log);
    TEST_ASSERT_FALSE(sin_appdata);
    TEST_ASSERT_EQUAL_STRING(base, despues);
}

static void test_una_base_que_no_abre_no_toca_la_otra(void)
{
    char usuario[128];
    sembrar();
    db_close();
    strcpy_s(usuario, sizeof(usuario), ACTIVE_USER);
    const char *carpeta = en_sandbox("AppData\\MiFutbolC\\data\\mifutbol_ocupado.db");
    _mkdir(carpeta);
    TEST_ASSERT_TRUE(db_set_active_user("ocupado"));
    int abrio = db_init();
    char otro_log[1024];
    strcpy_s(otro_log, sizeof(otro_log), LOG_PATH);
    db_close();
    app_log_close();
    TEST_ASSERT_TRUE(db_set_active_user(usuario));
    TEST_ASSERT_TRUE(db_init());
    TEST_ASSERT_FALSE(abrio);
    char *t = entorno_leer(otro_log, NULL);
    TEST_ASSERT_NOT_NULL(t);
    TEST_ASSERT_NOT_NULL(strstr(t, "Error abriendo DB"));
    TEST_ASSERT_NOT_NULL(strstr(t, "Fallo create_database_connection"));
    free(t);
    datos_intactos();
}

static void test_sin_tiempo_de_espera_no_arranca(void)
{
    sembrar();
    db_close();
    g_falla = "busy_timeout";
    TEST_ASSERT_FALSE(db_init());
    g_falla = NULL;
    TEST_ASSERT_TRUE(en_log("No se pudo configurar busy timeout"));
    TEST_ASSERT_TRUE(en_log("Fallo apply_database_tuning"));
    db_close();
    TEST_ASSERT_TRUE(db_init());
    datos_intactos();
}

/* ------------------------------------------------------------------ copias */

static void test_dos_momentos_del_mismo_dia(void)
{
    time_t ahora = time(NULL);
    TEST_ASSERT_TRUE(mismo_dia(ahora, ahora));
    TEST_ASSERT_FALSE(mismo_dia(ahora, ahora - 86400));
    /* Mismo dia del anio, un anio antes. */
    struct tm t = {.tm_year = 101, .tm_mon = 0, .tm_mday = 1, .tm_hour = 12, .tm_isdst = -1};
    time_t a = mktime(&t);
    t.tm_year = 102;
    TEST_ASSERT_FALSE(mismo_dia(a, mktime(&t)));
}

static void test_el_historial_no_se_toca_sin_carpeta(void)
{
    char dir[1024];
    char ultimo[1100];
    char hist[1100];
    snprintf(dir, sizeof(dir), "%s", en_sandbox("rotar"));
    _mkdir(dir);
    snprintf(ultimo, sizeof(ultimo), "%s\\sinext", dir);
    snprintf(hist, sizeof(hist), "%s\\Historial\\sinext.1.db", dir);
    remove(hist);
    entorno_escribir(ultimo, "ayer", 4);
    envejecer(ultimo);
    /* Las dos primeras llamadas leen las fechas; la tercera crea la carpeta. */
    mock_archivos_fallar(3, 0);
    rotar_historial_backup(dir, "sinext", ultimo);
    mock_archivos_fallar(0, 0);
    texto_de(ultimo, "ayer");
    TEST_ASSERT_FALSE(existe(hist));

    rotar_historial_backup(dir, "sinext", ultimo);
    texto_de(hist, "ayer");
    TEST_ASSERT_FALSE(existe(ultimo));
}

static void test_copia_de_inicio_sin_ruta(void)
{
    sembrar();
    mock_sistema.carpeta_falla = 1;
    olvidar_carpetas();
    backup_al_iniciar();
    TEST_ASSERT_TRUE(en_log("Backup de inicio: no se pudo resolver la ruta"));
    mock_sistema.carpeta_falla = 0;

    g_marca = largo_log();
    char ruta[1024];
    strcpy_s(ruta, sizeof(ruta), DB_PATH);
    strcpy_s(DB_PATH, sizeof(DB_PATH), nombre_demasiado_largo());
    backup_al_iniciar();
    strcpy_s(DB_PATH, sizeof(DB_PATH), ruta);
    TEST_ASSERT_TRUE(en_log("Backup de inicio: no se pudo resolver la ruta"));
    datos_intactos();
}

static void test_copia_de_inicio_que_no_se_puede_escribir(void)
{
    sembrar();
    const char *dest = en_sandbox("Documentos\\MiFutbolC\\Backups\\mifutbol_interno_db.db");
    TEST_ASSERT_NOT_NULL(get_backups_dir());
    remove(dest);
    TEST_ASSERT_EQUAL_INT(0, _mkdir(dest));
    backup_al_iniciar();
    int fallo = en_log("Backup de inicio fallo rc=");
    rmdir(dest);
    TEST_ASSERT_TRUE(fallo);
    datos_intactos();

    g_marca = largo_log();
    backup_al_iniciar();
    TEST_ASSERT_TRUE(en_log("Backup de inicio guardado en"));
    TEST_ASSERT_TRUE(existe(dest));
}

static void test_ofrecer_la_copia_de_inicio(void)
{
    char ruta[1024] = "antes";
    int partidos = 7;
    const char *dest = en_sandbox("Documentos\\MiFutbolC\\Backups\\mifutbol_interno_db.db");
    TEST_ASSERT_NOT_NULL(get_backups_dir());
    remove(dest);
    TEST_ASSERT_FALSE(db_backup_inicio_para_restaurar(NULL, sizeof(ruta), &partidos));
    TEST_ASSERT_FALSE(db_backup_inicio_para_restaurar(ruta, 0, &partidos));
    sqlite3 *real = db;
    db = NULL;
    int sin_base = db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos);
    db = real;
    TEST_ASSERT_FALSE(sin_base);
    TEST_ASSERT_EQUAL_STRING("antes", ruta);

    mock_sistema.carpeta_falla = 1;
    olvidar_carpetas();
    TEST_ASSERT_FALSE(db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos));
    mock_sistema.carpeta_falla = 0;
    char base[1024];
    strcpy_s(base, sizeof(base), DB_PATH);
    strcpy_s(DB_PATH, sizeof(DB_PATH), nombre_demasiado_largo());
    int sin_nombre = db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos);
    strcpy_s(DB_PATH, sizeof(DB_PATH), base);
    TEST_ASSERT_FALSE(sin_nombre);
    TEST_ASSERT_EQUAL_STRING("antes", ruta);

    /* No hay copia: no se crea una vacia al mirar. */
    TEST_ASSERT_FALSE(db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos));
    TEST_ASSERT_EQUAL_STRING(dest, ruta);
    TEST_ASSERT_FALSE(existe(dest));
    TEST_ASSERT_EQUAL_INT(7, partidos);
    /* Algo que no se puede abrir como base. */
    TEST_ASSERT_EQUAL_INT(0, _mkdir(dest));
    int con_carpeta = db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos);
    rmdir(dest);
    TEST_ASSERT_FALSE(con_carpeta);
    TEST_ASSERT_EQUAL_INT(7, partidos);

    /* Una copia sin datos no se ofrece. */
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(dest));
    TEST_ASSERT_FALSE(db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos));
    TEST_ASSERT_EQUAL_INT(7, partidos);

    entorno_sql("INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, goles, asistencias) "
                "VALUES(1, 1, 1, '2026-01-01 10:00', 1, 0), (2, 1, 1, '2026-01-02 10:00', 0, 0)");
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(dest));
    entorno_sql("DELETE FROM partido");

    mock_base_fallar(0, 0);
    TEST_ASSERT_TRUE(db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos));
    long llamadas = mock_base_llamadas();
    TEST_ASSERT_EQUAL_INT(2, partidos);
    TEST_ASSERT_TRUE(db_backup_inicio_para_restaurar(ruta, sizeof(ruta), NULL));
    /* La ultima llamada es la lectura de la cantidad. */
    mock_base_fallar(llamadas, 0);
    TEST_ASSERT_TRUE(db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos));
    TEST_ASSERT_EQUAL_INT(0, partidos);
    mock_base_fallar(0, 0);
    partidos = 7;
    mock_base_fallar_sql("COUNT(*) FROM partido");
    TEST_ASSERT_TRUE(db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos));
    TEST_ASSERT_EQUAL_INT(0, partidos);
}

static void test_ruta_de_una_imagen_guardada(void)
{
    char ruta[8] = "antes";
    entorno_sql("CREATE TEMP TABLE con_guion(id INTEGER PRIMARY KEY, imagen_ruta TEXT);"
                "INSERT INTO con_guion VALUES(1, 'a.png'), (2, NULL), (3, ''), (4, '1234567.png')");
    TEST_ASSERT_FALSE(db_get_image_path_by_id("con_guion WHERE 1", 1, ruta, sizeof(ruta)));
    TEST_ASSERT_FALSE(db_get_image_path_by_id("con_guion", 2, ruta, sizeof(ruta)));
    TEST_ASSERT_FALSE(db_get_image_path_by_id("con_guion", 3, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
    TEST_ASSERT_FALSE_MESSAGE(db_get_image_path_by_id("con_guion", 4, ruta, sizeof(ruta)),
                              "una ruta cortada no sirve");
    TEST_ASSERT_TRUE(db_get_image_path_by_id("con_guion", 1, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("a.png", ruta);
}

static void test_resolver_una_imagen(void)
{
    char ruta[1024] = "antes";
    TEST_ASSERT_FALSE(db_resolve_image_absolute_path("a.png", ruta, 0));
    TEST_ASSERT_FALSE(db_resolve_image_absolute_path("a.png", NULL, sizeof(ruta)));
    TEST_ASSERT_FALSE(db_resolve_image_absolute_path(nombre_demasiado_largo(), ruta, sizeof(ruta)));
    mock_sistema.carpeta_falla = 1;
    olvidar_carpetas();
    TEST_ASSERT_FALSE(db_resolve_image_absolute_path("a.png", ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
}

static void test_copiar_una_base_ocupada_reintenta(void)
{
    sqlite3 *destino = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(":memory:", &destino));
    sembrar();
    g_falla = "backup_step";

    g_ocupado = 50;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, copiar_bd_con_backup_api(destino, db));
    TEST_ASSERT_EQUAL_INT(50, g_esperas);

    g_ocupado = 51;
    g_esperas = 0;
    TEST_ASSERT_EQUAL_INT(SQLITE_BUSY, copiar_bd_con_backup_api(destino, db));
    TEST_ASSERT_EQUAL_INT(50, g_esperas);

    g_ocupado = 2;
    g_esperas = 0;
    g_codigo_ocupado = SQLITE_LOCKED;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, copiar_bd_con_backup_api(destino, db));
    TEST_ASSERT_EQUAL_INT(2, g_esperas);

    g_falla = "backup_init";
    TEST_ASSERT_EQUAL_INT(SQLITE_ERROR, copiar_bd_con_backup_api(destino, db));
    g_falla = NULL;
    /* Copiarse sobre si misma: SQLite explica por que no. */
    TEST_ASSERT_EQUAL_INT(SQLITE_ERROR, copiar_bd_con_backup_api(destino, destino));
    sqlite3_close(destino);
    datos_intactos();
}

static void test_no_saber_si_hay_sincronizacion_es_un_error(void)
{
    sembrar();
    g_falla = "metadata";
    TEST_ASSERT_EQUAL_INT(SQLITE_BUSY, quitar_sesion_sync(db, db));
    TEST_ASSERT_FALSE(dejar_solo_la_sesion_propia(0));
    TEST_ASSERT_EQUAL_INT(SQLITE_BUSY, db_backup_a_archivo(en_sandbox("sin_sync.db")));
    g_falla = NULL;
    TEST_ASSERT_FALSE(existe(en_sandbox("sin_sync.db")));
    TEST_ASSERT_FALSE(existe(en_sandbox("sin_sync.db.tmp")));
    datos_intactos();
}

static void test_renombrar_una_ruta_imposible(void)
{
    char larga[1300];
    memset(larga, 'a', sizeof(larga) - 1);
    larga[sizeof(larga) - 1] = '\0';
    const char *archivo = en_sandbox("renombrar.bin");
    entorno_escribir(archivo, "x", 1);
    TEST_ASSERT_FALSE(renombrar_reemplazando(larga, archivo));
    TEST_ASSERT_FALSE(renombrar_reemplazando(archivo, larga));
    texto_de(archivo, "x");
}

static char g_borrado[1300];
static int g_borrados;

static int anotar_borrado([[maybe_unused]] sqlite3_vfs *vfs, const char *ruta,
                          [[maybe_unused]] int sync)
{
    g_borrados++;
    snprintf(g_borrado, sizeof(g_borrado), "%s", ruta);
    return SQLITE_OK;
}

static void test_no_se_borra_un_nombre_cortado(void)
{
    sqlite3_vfs vfs = {.xDelete = anotar_borrado};
    char larga[1300];
    memset(larga, 'a', sizeof(larga));
    g_borrados = 0;
    larga[1199] = '\0';
    borrar_con_sufijo(&vfs, larga, "-");
    borrar_con_sufijo(&vfs, "", "");
    TEST_ASSERT_EQUAL_INT(0, g_borrados);
    larga[1198] = '\0';
    borrar_con_sufijo(&vfs, larga, "-");
    TEST_ASSERT_EQUAL_INT(1, g_borrados);
    TEST_ASSERT_EQUAL_INT(1199, strlen(g_borrado));
}

static void test_una_copia_sin_destino_valido(void)
{
    char larga[1200];
    memset(larga, 'a', sizeof(larga));
    larga[1096] = '\0';
    sembrar();
    TEST_ASSERT_EQUAL_INT(SQLITE_MISUSE, db_backup_de(NULL, en_sandbox("x.db")));
    TEST_ASSERT_EQUAL_INT(SQLITE_MISUSE, db_backup_de(db, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_MISUSE, db_backup_de(db, ""));
    g_falla = "vfs_find";
    TEST_ASSERT_EQUAL_INT(SQLITE_MISUSE, db_backup_de(db, en_sandbox("x.db")));
    g_falla = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_CANTOPEN, db_backup_de(db, larga));
    datos_intactos();
}

static void test_copiar_sin_conexion_abierta(void)
{
    char destino[1100];
    char base[1024];
    snprintf(destino, sizeof(destino), "%s", en_sandbox("cerrada.db"));
    remove(destino);
    sembrar();
    db_close();
    strcpy_s(base, sizeof(base), DB_PATH);
    strcpy_s(DB_PATH, sizeof(DB_PATH), en_sandbox("no_esta.db"));
    int sin_base = db_backup_a_archivo(destino);
    strcpy_s(DB_PATH, sizeof(DB_PATH), base);
    TEST_ASSERT_EQUAL_INT(SQLITE_CANTOPEN, sin_base);
    TEST_ASSERT_FALSE(existe(destino));
    TEST_ASSERT_FALSE(existe(en_sandbox("no_esta.db")));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(destino));
    TEST_ASSERT_TRUE(db_init());
    datos_intactos();
    char detalle[64];
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_OK,
                          db_restaurar_desde_archivo(destino, detalle, sizeof(detalle)));
    datos_intactos();
}

/* ---------------------------------------------------------------- restaurar */

static void test_integridad_que_no_es_ok(void)
{
    char detalle[128] = "";
    sqlite3 *otra = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(":memory:", &otra));
    TEST_ASSERT_TRUE(verificar_integridad_conexion(otra, detalle, sizeof(detalle)));
    TEST_ASSERT_EQUAL_STRING("ok", detalle);
    g_falla = "column_text";
    TEST_ASSERT_FALSE(verificar_integridad_conexion(otra, detalle, sizeof(detalle)));
    g_falla = NULL;
    TEST_ASSERT_EQUAL_STRING("(sin resultado)", detalle);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_exec(otra, "CREATE TABLE t(x CHECK(x > 0));"
                                       "PRAGMA ignore_check_constraints = ON;"
                                       "INSERT INTO t VALUES(-1); PRAGMA ignore_check_constraints = OFF", NULL, NULL, NULL));
    TEST_ASSERT_FALSE(verificar_integridad_conexion(otra, detalle, sizeof(detalle)));
    TEST_ASSERT_NOT_NULL(strstr(detalle, "CHECK"));
    sqlite3_close(otra);
}

static void test_restaurar_sin_lugar_para_el_detalle(void)
{
    char detalle[4] = "abc";
    sqlite3 *real = db;
    db = NULL;
    DbRestaurarResultado sin_texto = db_restaurar_desde_archivo("x", NULL, sizeof(detalle));
    DbRestaurarResultado sin_lugar = db_restaurar_desde_archivo("x", detalle, 0);
    char texto[64] = "";
    DbRestaurarResultado sin_base = db_restaurar_desde_archivo("x", texto, sizeof(texto));
    db = real;
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_SIN_CONEXION, sin_texto);
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_SIN_CONEXION, sin_lugar);
    TEST_ASSERT_EQUAL_STRING("abc", detalle);
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_SIN_CONEXION, sin_base);
    TEST_ASSERT_EQUAL_STRING("No hay conexion abierta", texto);
}

static void test_una_copia_que_falla_deja_la_base_como_estaba(void)
{
    char origen[1100];
    char detalle[128] = "";
    snprintf(origen, sizeof(origen), "%s", base_aparte("otra.db", "", "Azul"));
    sembrar();
    g_falla = "backup_init";
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_FALLO_COPIA,
                          db_restaurar_desde_archivo(origen, detalle, sizeof(detalle)));
    g_falla = NULL;
    TEST_ASSERT_EQUAL_STRING_LEN("SQLite backup rc=1 (", detalle, 20);
    datos_intactos();
}

static void test_restaurar_una_base_con_otro_tamano_de_pagina(void)
{
    char origen[1100];
    char detalle[128] = "";
    sembrar();
    snprintf(origen, sizeof(origen), "%s",
             base_aparte("pagina.db", "PRAGMA journal_mode = DELETE; PRAGMA page_size = 1024; VACUUM;",
                         "Azul"));
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_OK,
                          db_restaurar_desde_archivo(origen, detalle, sizeof(detalle)));
    TEST_ASSERT_EQUAL_STRING("Azul", entorno_texto("SELECT group_concat(nombre) FROM camiseta"));
    TEST_ASSERT_EQUAL_STRING("wal", entorno_texto("PRAGMA journal_mode"));
    TEST_ASSERT_TRUE(entorno_base_integra());
}

/* --------------------------------------------------- exportar, copiar e importar */

static void test_ruta_de_una_copia_sin_lugar(void)
{
    char dir[] = "D";
    char ruta[200];
    char fecha[32];
    get_timestamp(fecha, sizeof(fecha));
    size_t f = strlen(fecha);
    /* "D\mifutbol_backup_" = 18; luego "m_", la fecha y ".db". */
    const struct
    {
        size_t tam;
        const char *aviso;
    } casos[] =
    {
        {1, "ruta base"}, {2, "ruta base"}, {18, "ruta base"},
        {19, "agregar motivo"}, {20, "agregar motivo"},
        {20 + f, "completar nombre"}, {20 + f + 3, "completar nombre"},
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        g_marca = largo_log();
        TEST_ASSERT_FALSE(construir_ruta_backup(ruta, casos[i].tam, dir, "m"));
        TEST_ASSERT_TRUE_MESSAGE(en_log(casos[i].aviso), casos[i].aviso);
    }
    TEST_ASSERT_TRUE(construir_ruta_backup(ruta, 20 + f + 4, dir, "m"));
    TEST_ASSERT_EQUAL_STRING_LEN("D\\mifutbol_backup_m_", ruta, 20);
    TEST_ASSERT_EQUAL_STRING(".db", ruta + 20 + f);
    TEST_ASSERT_TRUE(construir_ruta_backup(ruta, sizeof(ruta), dir, NULL));
    TEST_ASSERT_EQUAL_INT(18 + f + 3, strlen(ruta));
    TEST_ASSERT_TRUE(construir_ruta_backup(ruta, sizeof(ruta), dir, ""));
    TEST_ASSERT_EQUAL_INT(18 + f + 3, strlen(ruta));
    TEST_ASSERT_TRUE(construir_ruta_backup(ruta, sizeof(ruta), dir, "a/b"));
    TEST_ASSERT_EQUAL_STRING_LEN("D\\mifutbol_backup_a_b_", ruta, 22);
}

static int g_res;
static const char *g_motivo;

static void copiar_automatico(void)
{
    g_res = backup_base_datos_automatico(g_motivo);
}

static void test_copia_automatica_sin_carpeta_o_sin_nombre(void)
{
    sembrar();
    mock_sistema.carpeta_falla = 1;
    olvidar_carpetas();
    g_res = 1;
    g_motivo = NULL;
    mono_guion(copiar_automatico, "");
    TEST_ASSERT_FALSE(g_res);
    TEST_ASSERT_TRUE(en_log("Motivo: sin_motivo"));
    TEST_ASSERT_TRUE(en_log("No se pudo resolver directorio de exportacion"));
    mock_sistema.carpeta_falla = 0;

    g_marca = largo_log();
    char larga[1001];
    memset(larga, 'a', 1000);
    larga[1000] = '\0';
    db_test_fijar_export_dir(larga);
    g_falla = "_mkdir";
    g_res = 1;
    g_motivo = "";
    mono_guion(copiar_automatico, "");
    g_falla = NULL;
    TEST_ASSERT_FALSE(g_res);
    TEST_ASSERT_TRUE(en_log("Motivo: sin_motivo"));
    TEST_ASSERT_TRUE(en_log("No se pudo completar nombre") || en_log("No se pudo construir ruta") ||
                     en_log("No se pudo agregar motivo"));
    datos_intactos();
}

static void importar(void)
{
    importar_base_datos();
}

static const char *ruta_a_importar(void)
{
    return en_sandbox("Documentos\\MiFutbolC\\Importaciones\\mifutbol.db");
}

static void preparar_importacion(const char *camiseta)
{
    TEST_ASSERT_NOT_NULL(get_import_dir());
    remove(ruta_a_importar());
    if (camiseta)
    {
        const char *aparte = base_aparte("para_importar.db", "", camiseta);
        TEST_ASSERT_TRUE(CopyFileA(aparte, ruta_a_importar(), FALSE));
    }
}

static void test_importar_sin_carpeta_o_sin_archivo(void)
{
    sembrar();
    mock_sistema.carpeta_falla = 1;
    olvidar_carpetas();
    mono_guion(importar, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Error obteniendo directorio de importaciones"));
    mock_sistema.carpeta_falla = 0;
    preparar_importacion(NULL);
    mono_guion(importar, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No se encontro el archivo a importar"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "correctamente"));
    datos_intactos();
}

static void test_importar_algo_que_no_es_una_base(void)
{
    sembrar();
    preparar_importacion(NULL);
    entorno_escribir(ruta_a_importar(), "esto no es una base de datos, ni se parece", 42);
    mono_guion(importar, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "La base de datos actual no fue modificada."));
    TEST_ASSERT_NULL(strstr(mono_salida(), "correctamente"));
    TEST_ASSERT_TRUE(en_log("Importacion rechazada"));
    datos_intactos();
}

static void test_importar_con_la_base_abierta(void)
{
    sembrar();
    preparar_importacion("Azul");
    mono_guion(importar, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Base de datos importada correctamente."));
    TEST_ASSERT_EQUAL_STRING("Azul", entorno_texto("SELECT group_concat(nombre) FROM camiseta"));
    TEST_ASSERT_FALSE(en_log("migraciones pendientes"));
}

static void test_importar_con_una_migracion_pendiente_lo_anota(void)
{
    sembrar();
    preparar_importacion("Azul");
    mock_base_fallar_sql("CREATE TABLE IF NOT EXISTS botin");
    mono_guion(importar, "\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "correctamente"));
    TEST_ASSERT_TRUE(en_log("Importacion con migraciones pendientes"));
    TEST_ASSERT_EQUAL_STRING("Azul", entorno_texto("SELECT group_concat(nombre) FROM camiseta"));
}

static void test_importar_sin_conexion_copia_el_archivo(void)
{
    sembrar();
    db_close();
    preparar_importacion(NULL);
    mono_guion(importar, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No se encontro el archivo a importar"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "correctamente"));

    preparar_importacion("Azul");
    char base[1024];
    strcpy_s(base, sizeof(base), DB_PATH);
    strcpy_s(DB_PATH, sizeof(DB_PATH), en_sandbox("no\\hay\\destino.db"));
    mono_guion(importar, "\n");
    strcpy_s(DB_PATH, sizeof(DB_PATH), base);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No se pudo abrir la base de datos destino"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "correctamente"));
    TEST_ASSERT_TRUE(db_init());
    datos_intactos();

    db_close();
    mono_guion(importar, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "correctamente"));
    TEST_ASSERT_TRUE(db_init());
    TEST_ASSERT_EQUAL_STRING("Azul", entorno_texto("SELECT group_concat(nombre) FROM camiseta"));
}

static void test_exportar_sin_carpeta_avisa(void)
{
    g_falla = "get_export_path";
    mono_guion(exportar_base_datos, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No se pudo obtener la ruta de destino"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_db"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_que_es_un_directorio);
    RUN_TEST(test_el_nombre_de_usuario_no_sale_de_la_carpeta);
    RUN_TEST(test_sin_reloj_la_fecha_es_la_inicial);
    RUN_TEST(test_una_linea_de_log_por_evento);
    RUN_TEST(test_abrir_sin_ruta_o_sin_modo);
    RUN_TEST(test_sin_documentos_no_hay_carpeta);
    RUN_TEST(test_orden_de_las_carpetas_del_usuario);
    RUN_TEST(test_una_carpeta_que_no_se_puede_crear);
    RUN_TEST(test_copiar_un_archivo);
    RUN_TEST(test_sumar_texto_hasta_llenar);
    RUN_TEST(test_ejecutar_con_textos);
    RUN_TEST(test_leer_un_solo_texto);
    RUN_TEST(test_ejecutar_una_lista);
    RUN_TEST(test_las_migraciones_solo_avisan_lo_inesperado);
    RUN_TEST(test_una_columna_de_musica_vieja_se_quita);
    RUN_TEST(test_si_el_commit_falla_se_deshace);
    RUN_TEST(test_un_arranque_que_no_puede_confirmar_no_abre);
    RUN_TEST(test_sin_la_columna_nueva_se_reintenta);
    RUN_TEST(test_sin_memoria_no_se_sueltan_referencias);
    RUN_TEST(test_copia_previa_a_migrar);
    RUN_TEST(test_el_perfil_sin_usuario_usa_la_base_general);
    RUN_TEST(test_una_base_que_no_abre_no_toca_la_otra);
    RUN_TEST(test_sin_tiempo_de_espera_no_arranca);
    RUN_TEST(test_dos_momentos_del_mismo_dia);
    RUN_TEST(test_el_historial_no_se_toca_sin_carpeta);
    RUN_TEST(test_copia_de_inicio_sin_ruta);
    RUN_TEST(test_copia_de_inicio_que_no_se_puede_escribir);
    RUN_TEST(test_ofrecer_la_copia_de_inicio);
    RUN_TEST(test_ruta_de_una_imagen_guardada);
    RUN_TEST(test_resolver_una_imagen);
    RUN_TEST(test_copiar_una_base_ocupada_reintenta);
    RUN_TEST(test_no_saber_si_hay_sincronizacion_es_un_error);
    RUN_TEST(test_renombrar_una_ruta_imposible);
    RUN_TEST(test_no_se_borra_un_nombre_cortado);
    RUN_TEST(test_una_copia_sin_destino_valido);
    RUN_TEST(test_copiar_sin_conexion_abierta);
    RUN_TEST(test_integridad_que_no_es_ok);
    RUN_TEST(test_restaurar_sin_lugar_para_el_detalle);
    RUN_TEST(test_una_copia_que_falla_deja_la_base_como_estaba);
    RUN_TEST(test_restaurar_una_base_con_otro_tamano_de_pagina);
    RUN_TEST(test_ruta_de_una_copia_sin_lugar);
    RUN_TEST(test_copia_automatica_sin_carpeta_o_sin_nombre);
    RUN_TEST(test_importar_sin_carpeta_o_sin_archivo);
    RUN_TEST(test_importar_algo_que_no_es_una_base);
    RUN_TEST(test_importar_con_la_base_abierta);
    RUN_TEST(test_importar_con_una_migracion_pendiente_lo_anota);
    RUN_TEST(test_importar_sin_conexion_copia_el_archivo);
    RUN_TEST(test_exportar_sin_carpeta_avisa);
    entorno_cerrar();
    return UNITY_END();
}
