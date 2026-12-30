#include "db.h"
#include "export.h"
#include "settings.h"
#include "utils.h"
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif
#include <time.h>
#ifdef _WIN32
#include <ShlObj.h>
#include <direct.h>
#include <windows.h>
#else
#include "compat_windows.h"
#include "direct.h"
#endif

#ifdef _WIN32
#define MKDIR(path) _mkdir(path)
#define DB_PATH_SEP "\\"

static int directorio_existe(const char *path)
{
    if (!path || path[0] == '\0')
    {
        return 0;
    }

    DWORD attrs = GetFileAttributesA(path);
    return (attrs != INVALID_FILE_ATTRIBUTES) && (attrs & FILE_ATTRIBUTE_DIRECTORY);
}
#else
#define MKDIR(path) mkdir(path, 0700)
#define DB_PATH_SEP "/"

static int directorio_existe(const char *path)
{
    struct stat st;
    return path && stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}
#endif

static void sanitize_filename_token(char *token)
{
    if (!token)
    {
        return;
    }

    for (size_t i = 0; token[i] != '\0'; i++)
    {
        unsigned char signo = (unsigned char)token[i];
        if (!(isalnum(signo) || signo == '_' || signo == '-'))
        {
            token[i] = '_';
        }
    }
}

#ifdef _WIN32
static char error_buf[256];
#endif

/** Puntero global a la base de datos SQLite */
sqlite3 *db = NULL;

/** Directorio donde se almacena la base de datos */
static char DB_DIR[1024];

/** Ruta completa al archivo de la base de datos */
static char DB_PATH[1024];

/** Ruta completa al archivo de log */
static char LOG_PATH[1024];

/** Directorio de exportaciones */
static char EXPORT_DIR[1024];

/** Directorio de importaciones */
static char IMPORT_DIR[1024];

/** Directorio de imagenes */
static char IMAGES_DIR[1024];

/** Directorio del backup automatico de inicio (Documentos\MiFutbolC\Backups) */
static char BACKUPS_DIR[1024];

/** Usuario local activo para enrutar la base por perfil */
static char ACTIVE_USER[128];

typedef enum
{
    COPY_OK = 0,
    COPY_SRC_ERROR,
    COPY_DST_ERROR
} CopyResult;

static void build_timestamp(char *buffer, size_t size)
{
    if (!buffer || size == 0)
    {
        return;
    }

    time_t now = time(NULL);
    if (now == (time_t)-1)
    {
        snprintf(buffer, size, "%s", "1970-01-01 00:00:00");
        return;
    }

    struct tm local_tm;
#ifdef _WIN32
    if (localtime_s(&local_tm, &now) != 0)
    {
        snprintf(buffer, size, "%s", "1970-01-01 00:00:00");
        return;
    }
#else
    if (!localtime_r(&now, &local_tm))
    {
        snprintf(buffer, size, "%s", "1970-01-01 00:00:00");
        return;
    }
#endif

    strftime(buffer, size, "%Y-%m-%d %H:%M:%S", &local_tm);
}

static FILE *app_fopen(const char *path, const char *mode);
static int execute_sql_statements(const char *const *statements, int *failed_index);

static FILE *g_log_fp = NULL;
static int g_log_initialized = 0;

void app_log_init(void)
{
    if (g_log_initialized)
    {
        return;
    }
    g_log_initialized = 1;
    if (LOG_PATH[0] == '\0')
    {
        return;
    }
    g_log_fp = app_fopen(LOG_PATH, "a");
    if (g_log_fp)
    {
        setvbuf(g_log_fp, NULL, _IOLBF, 256);
    }
}

void app_log_close(void)
{
    if (g_log_fp)
    {
        fclose(g_log_fp);
        g_log_fp = NULL;
    }
    g_log_initialized = 0;
}

static void app_log_write(const char *level, const char *component, const char *message)
{
    if (!level || !component || !message)
    {
        return;
    }

    if (!g_log_initialized)
    {
        app_log_init();
    }

    if (!g_log_fp)
    {
        return;
    }

    char timestamp[32] = {0};
    build_timestamp(timestamp, sizeof(timestamp));
    fprintf(g_log_fp, "[%s] [%s] [%s] ", timestamp, level, component);
    /* Una linea por evento: un dato con saltos no puede inventar otra. */
    for (const char *p = message; *p; p++)
    {
        fputc(*p == '\n' || *p == '\r' ? ' ' : *p, g_log_fp);
    }
    fputc('\n', g_log_fp);
}

void app_log_event(const char *component, const char *message)
{
    app_log_write("INFO", component, message);
}

static char log_buf_[1024];

#define LOG_ERROR_FMT(component, fmt, ...)                                                         \
    do                                                                                             \
    {                                                                                              \
        printf(fmt "\n", __VA_ARGS__);                                                             \
        snprintf(log_buf_, sizeof(log_buf_), fmt, __VA_ARGS__);                                    \
        app_log_write("ERROR", component, log_buf_);                                               \
    } while (0)

#define LOG_ERROR_CONSOLE_LOG_FMT(component, console_fmt, log_fmt, ...)                            \
    do                                                                                             \
    {                                                                                              \
        printf(console_fmt "\n", __VA_ARGS__);                                                     \
        snprintf(log_buf_, sizeof(log_buf_), log_fmt, __VA_ARGS__);                                \
        app_log_write("ERROR", component, log_buf_);                                               \
    } while (0)

#define LOG_ERROR_MSG(component, console_msg, log_msg)                                             \
    do                                                                                             \
    {                                                                                              \
        printf("%s\n", console_msg);                                                               \
        snprintf(log_buf_, sizeof(log_buf_), "%s", log_msg);                                       \
        app_log_write("ERROR", component, log_buf_);                                               \
    } while (0)

#define LOG_ERROR_CONSOLE_MSG_LOG_FMT(component, console_msg, log_fmt, ...)                        \
    do                                                                                             \
    {                                                                                              \
        printf("%s\n", console_msg);                                                               \
        snprintf(log_buf_, sizeof(log_buf_), log_fmt, __VA_ARGS__);                                \
        app_log_write("ERROR", component, log_buf_);                                               \
    } while (0)

static int asegurar_directorio(const char *path, const char *nombre)
{
    errno = 0;
    int mkdir_rc = MKDIR(path);
    int already_exists = (mkdir_rc != 0 && errno == EEXIST);

    if (mkdir_rc != 0 && !already_exists)
    {
#ifdef _WIN32
        strerror_s(error_buf, sizeof(error_buf), errno);
        ui_error("Error creando directorio %s: %s\n", nombre, error_buf);
        snprintf(log_buf_, sizeof(log_buf_), "No se pudo crear directorio %.120s (%.420s): %.420s",
                 nombre, path, error_buf);
        app_log_write("ERROR", "FS", log_buf_);
#else
        ui_error("Error creando directorio %s: %s\n", nombre, strerror(errno));
        snprintf(log_buf_, sizeof(log_buf_), "No se pudo crear directorio %.120s (%.420s): %.420s",
                 nombre, path, strerror(errno));
        app_log_write("ERROR", "FS", log_buf_);
#endif
        return 0;
    }
#ifndef _WIN32
    if (already_exists)
    {
        /* Las versiones anteriores las creaban legibles para todos. Se cambia la
         * carpeta ya abierta y no por su nombre, que podria apuntar a otra. */
        int carpeta = open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (carpeta >= 0)
        {
            (void)fchmod(carpeta, 0700);
            close(carpeta);
        }
    }
#endif
    if (!already_exists)
    {
        snprintf(log_buf_, sizeof(log_buf_), "Directorio disponible: %.120s (%.860s)", nombre,
                 path);
        app_log_write("INFO", "FS", log_buf_);
    }
    return 1;
}

static FILE *app_fopen(const char *path, const char *mode)
{
    if (!path || !mode)
    {
        return NULL;
    }

#ifdef _WIN32
    FILE *file = NULL;
    if (fopen_s(&file, path, mode) != 0)
    {
        return NULL;
    }
    return file;
#else
    return fopen(path, mode);
#endif
}

static void ejecutar_alter_table_group(const char *const *statements, const char *component)
{
    const char *dup_col_msg = "duplicate column name";
    const char *no_table_msg = "no such table";
    for (int i = 0; statements[i] != NULL; i++)
    {
        char *errmsg = NULL;
        int flag = sqlite3_exec(db, statements[i], NULL, NULL, &errmsg);
        int error_esperado = (errmsg != NULL) && ((strstr(errmsg, dup_col_msg) != NULL) ||
                             (strstr(errmsg, no_table_msg) != NULL));
        if (flag != SQLITE_OK && errmsg != NULL && !error_esperado)
        {
            snprintf(log_buf_, sizeof(log_buf_), "Migracion %s con error: %.320s | %.520s",
                     component, statements[i], errmsg);
            app_log_write("WARN", "DB", log_buf_);
        }
        sqlite3_free(errmsg);
    }
}

#ifdef _WIN32
static int configurar_directorio_documentos(const char *subdir, char *out_dir, size_t out_size,
        const char *nombre_principal, const char *nombre_subdir)
{
    char documents_path[MAX_PATH];
    /*
     * Se utiliza SHGetFolderPathA con CSIDL_PERSONAL para obtener la ruta a "Mis
     * Documentos". Esta ubicacion se reserva para archivos que el usuario debe
     * manipular manualmente, como las exportaciones e importaciones de datos.
     */
    if (SHGetFolderPathA(NULL, CSIDL_PERSONAL, NULL, 0, documents_path) != S_OK)
    {
        ui_error("Error obteniendo Documents path\n");
        app_log_write("ERROR", "PATHS", "No se pudo resolver Documents path");
        return 0;
    }

    char base_path[MAX_PATH];
    strcpy_s(base_path, sizeof(base_path), documents_path);
    strcat_s(base_path, sizeof(base_path), "\\MiFutbolC");
    if (!asegurar_directorio(base_path, nombre_principal))
    {
        return 0;
    }

    memset(out_dir, 0, out_size);
    strcpy_s(out_dir, out_size, documents_path);
    strcat_s(out_dir, out_size, "\\MiFutbolC\\");
    strcat_s(out_dir, out_size, subdir);

    if (!asegurar_directorio(out_dir, nombre_subdir))
    {
        return 0;
    }

    return 1;
}
#endif

static int configurar_directorio_usuario(const char *dir_preferido_local,
        const char *dir_legado_local,
        const char *subdir_documentos, char *out_dir,
        size_t out_size, const char *nombre_subdir)
{
    if (!out_dir || out_size == 0)
    {
        return 0;
    }

    if (out_dir[0] != '\0')
    {
        return 1;
    }

    if (dir_preferido_local && dir_preferido_local[0] != '\0')
    {
        strcpy_s(out_dir, out_size, dir_preferido_local);
        if (asegurar_directorio(out_dir, nombre_subdir))
        {
            return 1;
        }
        out_dir[0] = '\0';
    }

    if (dir_legado_local && dir_legado_local[0] != '\0' && directorio_existe(dir_legado_local))
    {
        strcpy_s(out_dir, out_size, dir_legado_local);
        if (asegurar_directorio(out_dir, nombre_subdir))
        {
            return 1;
        }
        out_dir[0] = '\0';
    }

#ifdef _WIN32
    if (subdir_documentos && subdir_documentos[0] != '\0')
    {
        return configurar_directorio_documentos(subdir_documentos, out_dir, out_size,
                                                "MiFutbolC en Documents", nombre_subdir);
    }
    return 0;
#else
    return 0;
#endif
}

static CopyResult copiar_archivo(const char *source_path, const char *dest_path)
{
    if (!app_validate_file_exists(source_path))
    {
        return COPY_SRC_ERROR;
    }
    /* Copia atomica: si falla, el destino (que puede ser la base) queda intacto. */
    return app_copy_binary_file(source_path, dest_path) ? COPY_OK : COPY_DST_ERROR;
}

static int append_str(char *dest, size_t *used, size_t cap, const char *str)
{
    size_t len = strlen_s(str, cap - *used);
    if (*used + len >= cap)
    {
        return 0;
    }

    memcpy(dest + *used, str, len); // NOSONAR: len entra: se comprobo arriba
    *used += len;
    dest[*used] = '\0';
    return 1;
}

static int ejecutar_stmt_texto(const char *sql, const char *const *params, size_t params_count,
                               int *rows_changed)
{
    sqlite3_stmt *stmt = NULL;

    if (!sql || !db)
    {
        return 0;
    }

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
    {
        return 0;
    }

    for (size_t i = 0; i < params_count; i++)
    {
        const char *valor = (params && params[i]) ? params[i] : "";
        if (sqlite3_bind_text(stmt, (int)i + 1, valor, -1, SQLITE_STATIC) != SQLITE_OK)
        {
            sqlite3_finalize(stmt);
            return 0;
        }
    }

    int flag = (sqlite3_step(stmt) == SQLITE_DONE);
    if (flag && rows_changed)
    {
        *rows_changed = sqlite3_changes(db);
    }

    sqlite3_finalize(stmt);
    return flag;
}

static int db_query_single_text(const char *sql, char *out, size_t out_size)
{
    sqlite3_stmt *stmt = NULL;
    int flag = 0;

    if (!sql || !db)
    {
        return 0;
    }

    if (out && out_size > 0)
    {
        out[0] = '\0';
    }

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
    {
        return 0;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *valor = (const char *)sqlite3_column_text(stmt, 0);
        if (valor)
        {
            if (out && out_size > 0)
            {
                flag = (strncpy_s(out, out_size, valor, _TRUNCATE) == 0);
            }
            else
            {
                flag = 1;
            }
        }
    }

    sqlite3_finalize(stmt);
    return flag;
}

int db_set_active_user(const char *username)
{
    size_t len;

    if (!username)
    {
        return 0;
    }

    len = strlen_s(username, sizeof(ACTIVE_USER));
    if (len == 0 || len >= sizeof(ACTIVE_USER))
    {
        return 0;
    }

    memset(ACTIVE_USER, 0, sizeof(ACTIVE_USER));
    strcpy_s(ACTIVE_USER, sizeof(ACTIVE_USER), username);
    sanitize_filename_token(ACTIVE_USER);
    return ACTIVE_USER[0] != '\0';
}

const char *db_get_active_user(void)
{
    return ACTIVE_USER;
}

static int setup_database_paths(void)
{
    char db_filename[256];
    char log_filename[256];

    if (ACTIVE_USER[0] != '\0')
    {
        snprintf(db_filename, sizeof(db_filename), "mifutbol_%s.db", ACTIVE_USER);
        snprintf(log_filename, sizeof(log_filename), "mifutbol_%s.log", ACTIVE_USER);
    }
    else
    {
        strcpy_s(db_filename, sizeof(db_filename), "mifutbol.db");
        strcpy_s(log_filename, sizeof(log_filename), "mifutbol.log");
    }

#ifdef _WIN32
    // Usar AppData\Local para la base de datos (oculta, interna)
    char appdata_path[MAX_PATH];
    /*
     * La base de datos se almacena en CSIDL_LOCAL_APPDATA para garantizar que
     * no sea borrada accidentalmente por el usuario y que el sistema tenga
     * permisos de escritura consistentes sin requerir privilegios de
     * administrador.
     */
    if (SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, appdata_path) != S_OK)
    {
        ui_error("Error obteniendo AppData path\n");
        return 0;
    }
    snprintf(DB_DIR, sizeof(DB_DIR), "%s\\MiFutbolC\\data", appdata_path);
    snprintf(DB_PATH, sizeof(DB_PATH), "%s\\MiFutbolC\\data\\%s", appdata_path, db_filename);
    snprintf(LOG_PATH, sizeof(LOG_PATH), "%s\\MiFutbolC\\data\\%s", appdata_path, log_filename);

    // Crear directorios si no existen
    char temp_path[1024];
    snprintf(temp_path, sizeof(temp_path), "%s\\MiFutbolC", appdata_path);
    if (!asegurar_directorio(temp_path, "MiFutbolC"))
    {
        return 0;
    }

    if (!asegurar_directorio(DB_DIR, "data"))
    {
        return 0;
    }
#else
    // Para otros sistemas operativos, usar directorio actual
    snprintf(DB_DIR, sizeof(DB_DIR), "./data");
    snprintf(DB_PATH, sizeof(DB_PATH), "./data/%s", db_filename);
    snprintf(LOG_PATH, sizeof(LOG_PATH), "./data/%s", log_filename);

    // Crear directorio si no existe
    if (!asegurar_directorio(DB_DIR, "data"))
    {
        return 0;
    }
#endif

    snprintf(log_buf_, sizeof(log_buf_), "Ruta de datos: %.1000s", DB_DIR);
    app_log_write("INFO", "PATHS", log_buf_);
    snprintf(log_buf_, sizeof(log_buf_), "Ruta de DB: %.1003s", DB_PATH);
    app_log_write("INFO", "PATHS", log_buf_);
    snprintf(log_buf_, sizeof(log_buf_), "Ruta de log: %.1002s", LOG_PATH);
    app_log_write("INFO", "PATHS", log_buf_);
    return 1;
}

/* Las estadisticas usan SQRT, que SQLite solo trae si se compila con
 * SQLITE_ENABLE_MATH_FUNCTIONS. Registrarla aca sirve para todos los builds. */
static void sql_raiz(sqlite3_context *ctx, [[maybe_unused]] int total, sqlite3_value **valores)
{
    double x = sqlite3_value_double(valores[0]);
    if (sqlite3_value_type(valores[0]) == SQLITE_NULL || x < 0)
    {
        sqlite3_result_null(ctx);
        return;
    }
    sqlite3_result_double(ctx, sqrt(x));
}

static int create_database_connection(void)
{
    if (sqlite3_open(DB_PATH, &db) != SQLITE_OK)
    {
        ui_error("Error abriendo DB: %s\n", sqlite3_errmsg(db));
        snprintf(log_buf_, sizeof(log_buf_), "Error abriendo DB %.700s: %.280s", DB_PATH,
                 sqlite3_errmsg(db));
        app_log_write("ERROR", "DB", log_buf_);
        return 0;
    }
    sqlite3_create_function(db, "sqrt", 1, SQLITE_UTF8 | SQLITE_DETERMINISTIC, NULL, sql_raiz, NULL,
                            NULL);
    snprintf(log_buf_, sizeof(log_buf_), "Conexion SQLite abierta en %.996s", DB_PATH);
    app_log_write("INFO", "DB", log_buf_);
    return 1;
}

static int apply_database_tuning(void)
{
    if (sqlite3_busy_timeout(db, 5000) != SQLITE_OK)
    {
        snprintf(log_buf_, sizeof(log_buf_), "No se pudo configurar busy timeout: %s",
                 sqlite3_errmsg(db));
        app_log_write("ERROR", "DB", log_buf_);
        return 0;
    }

    const char *pragma_statements[] = {"PRAGMA journal_mode = WAL;",
                                       "PRAGMA synchronous = NORMAL;",
                                       "PRAGMA temp_store = MEMORY;",
                                       "PRAGMA cache_size = -32768;",
                                       "PRAGMA mmap_size = 268435456;",
                                       "PRAGMA journal_size_limit = 4194304;",
                                       "PRAGMA cache_spill = OFF;",
                                       "PRAGMA automatic_index = ON;",
                                       NULL
                                      };

    int failed_index = -1;
    if (!execute_sql_statements(pragma_statements, &failed_index))
    {
        snprintf(log_buf_, sizeof(log_buf_), "Fallo PRAGMA '%s': %s",
                 pragma_statements[failed_index], sqlite3_errmsg(db));
        app_log_write("ERROR", "DB", log_buf_);
        return 0;
    }

    return 1;
}

static int execute_sql_statements(const char *const *statements, int *failed_index)
{
    if (failed_index)
    {
        *failed_index = -1;
    }

    if (!statements)
    {
        return 1;
    }

    for (int i = 0; statements[i] != NULL; i++)
    {
        if (sqlite3_exec(db, statements[i], NULL, NULL, NULL) != SQLITE_OK)
        {
            if (failed_index)
            {
                *failed_index = i;
            }
            return 0;
        }
    }

    return 1;
}

enum
{
    DB_VERSION_SCHEMA = 1,
    DB_VERSION_CAMISETA_COLS = 2,
    DB_VERSION_CANCHA_COLS = 3,
    DB_VERSION_PARTIDO_COLS = 4,
    DB_VERSION_INDEXES = 5,
    DB_VERSION_CANCHA_GRABACION = 6,
    DB_VERSION_ADDITIONAL_INDEXES = 7,
    DB_VERSION_PERFORMANCE_INDEXES = 8,
    DB_VERSION_PARTIDO_ATAJASTE = 9,
    DB_VERSION_PARTIDO_ATAJASTE_FIX = 10,
    DB_VERSION_CANCHA_CLIMA_REAL = 11,
    DB_VERSION_BOTIN = 12,
    DB_VERSION_CANCHA_MARCADOR = 13,
    DB_VERSION_PARTIDO_DIFERENCIA = 14,
    DB_VERSION_BOTIN_SORTEADA = 15,
    DB_VERSION_DROP_MUSIC_COLS = 16,
    DB_VERSION_DROP_REMOVED_MODULES = 17,
    DB_VERSION_RELACIONES = 18,
    DB_VERSION_JUGADOR_NACIMIENTO = 19,
    /* Subirla con cada cambio de esquema: una base que ya esta en esta version no
     * se vuelve a revisar al abrir. test_esquema falla si se olvida. */
    DB_VERSION_CURRENT = 19
};

static int get_user_version(int *out_version)
{
    sqlite3_stmt *stmt = NULL;
    if (!out_version)
    {
        return 0;
    }

    *out_version = 0;
    if (sqlite3_prepare_v2(db, "PRAGMA user_version;", -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        *out_version = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return 1;
}

static int set_user_version(int version)
{
    char sql[64];
    snprintf(sql, sizeof(sql), "PRAGMA user_version = %d;", version);
    return sqlite3_exec(db, sql, NULL, NULL, NULL) == SQLITE_OK;
}

static void backfill_mes_anio_once(void)
{
    int current_version = 0;
    if (!get_user_version(&current_version))
    {
        app_log_write("WARN", "DB",
                      "No se pudo leer PRAGMA user_version; se omite backfill de mes_anio");
        return;
    }

    if (current_version >= DB_VERSION_SCHEMA)
    {
        return;
    }

    if (sqlite3_exec(db,
                     "UPDATE partido SET mes_anio = "
                     "CASE "
                     "WHEN length(fecha_hora) >= 10 AND substr(fecha_hora, 5, 1) = '-' "
                     "THEN substr(fecha_hora, 1, 7) "
                     "ELSE substr(fecha_hora, 7, 4) || '-' || substr(fecha_hora, 4, 2) "
                     "END "
                     "WHERE (mes_anio = '' OR mes_anio IS NULL) AND length(fecha_hora) >= "
                     "7;",
                     NULL, NULL, NULL) != SQLITE_OK)
    {
        snprintf(log_buf_, sizeof(log_buf_), "Fallo backfill mes_anio: %s", sqlite3_errmsg(db));
        app_log_write("WARN", "DB", log_buf_);
        return;
    }

    if (!set_user_version(DB_VERSION_SCHEMA))
    {
        snprintf(log_buf_, sizeof(log_buf_),
                 "No se pudo actualizar user_version tras backfill mes_anio: %s",
                 sqlite3_errmsg(db));
        app_log_write("WARN", "DB", log_buf_);
        return;
    }

    app_log_write("INFO", "DB", "Backfill mes_anio aplicado una sola vez");
}

/* Deja user_version en DB_VERSION_CURRENT al final de la inicializacion.
 * Las migraciones y backfills leen la version vieja antes de llegar aca, asi
 * que corren primero; despues se marca la version para que no se repitan en
 * el proximo arranque. */
static void marcar_version_actual(void)
{
    int current_version = 0;
    if (!get_user_version(&current_version))
    {
        app_log_write("WARN", "DB", "No se pudo leer PRAGMA user_version al finalizar migraciones");
        return;
    }

    if (current_version >= DB_VERSION_CURRENT)
    {
        return;
    }

    /* Con la base ocupada el ALTER pudo fallar: sin marcarla, el proximo arranque reintenta. */
    if (sqlite3_table_column_metadata(db, "main", "jugador", "fecha_nacimiento", NULL, NULL, NULL,
                                      NULL, NULL) != SQLITE_OK)
    {
        app_log_write("WARN", "DB", "Falta jugador.fecha_nacimiento: se reintenta al abrir");
        return;
    }

    if (!set_user_version(DB_VERSION_CURRENT))
    {
        snprintf(log_buf_, sizeof(log_buf_), "No se pudo actualizar user_version a %d: %s",
                 DB_VERSION_CURRENT, sqlite3_errmsg(db));
        app_log_write("WARN", "DB", log_buf_);
        return;
    }

    snprintf(log_buf_, sizeof(log_buf_), "user_version actualizado de %d a %d", current_version,
             DB_VERSION_CURRENT);
    app_log_write("INFO", "DB", log_buf_);
}

/* Definiciones compartidas para evitar duplicar columnas entre CREATE TABLE y
 * ALTER TABLE. */
#define COL_CAMISETA_COLOR_PRINCIPAL "color_principal TEXT DEFAULT ''"
#define COL_CAMISETA_COLOR_SECUNDARIO "color_secundario TEXT DEFAULT ''"
#define COL_CAMISETA_MARCA "marca TEXT DEFAULT ''"
#define COL_CAMISETA_MODELO "modelo TEXT DEFAULT ''"
#define COL_CAMISETA_TEMPORADA "temporada TEXT DEFAULT ''"
#define COL_CAMISETA_ESTADO_FISICO "estado_fisico TEXT DEFAULT ''"
#define COL_CAMISETA_FECHA_COMPRA "fecha_compra TEXT DEFAULT ''"
#define COL_CAMISETA_COSTO_CENTAVOS "costo_centavos INTEGER DEFAULT 0"
#define COL_CAMISETA_OBSERVACIONES "observaciones TEXT DEFAULT ''"
#define COL_CAMISETA_PROVEEDOR "proveedor TEXT DEFAULT ''"
#define COL_CAMISETA_FUE_REGALO "fue_regalo INTEGER DEFAULT 0"
#define COL_CAMISETA_REGALO_DE "regalo_de TEXT DEFAULT ''"
#define COL_CAMISETA_IMAGEN_RUTA "imagen_ruta TEXT DEFAULT ''"
#define COL_CAMISETA_SORTEADA "sorteada INTEGER DEFAULT 0"
#define COL_CAMISETA_ACTIVA "activa INTEGER DEFAULT 1"

#define COL_CANCHA_TELEFONO "telefono TEXT DEFAULT ''"
#define COL_CANCHA_DIRECCION "direccion TEXT DEFAULT ''"
#define COL_CANCHA_LOCALIDAD "localidad TEXT DEFAULT ''"
#define COL_CANCHA_TIPO_CANCHA_CODIGO "tipo_cancha_codigo INTEGER DEFAULT 0"
#define COL_CANCHA_SUPERFICIE_CODIGO "superficie_codigo INTEGER DEFAULT 0"
#define COL_CANCHA_TECHADA_ESTADO_CODIGO "techada_estado_codigo INTEGER DEFAULT 2"
#define COL_CANCHA_TIENE_ILUMINACION "tiene_iluminacion INTEGER DEFAULT 0"
#define COL_CANCHA_HORARIO_APERTURA_MIN "horario_apertura_min INTEGER DEFAULT -1"
#define COL_CANCHA_HORARIO_CIERRE_MIN "horario_cierre_min INTEGER DEFAULT -1"
#define COL_CANCHA_PRECIO_HORA_DIA_CENTAVOS "precio_hora_dia_centavos INTEGER DEFAULT 0"
#define COL_CANCHA_PRECIO_HORA_NOCHE_CENTAVOS "precio_hora_noche_centavos INTEGER DEFAULT 0"
#define COL_CANCHA_TIENE_VESTUARIOS "tiene_vestuarios INTEGER DEFAULT 0"
#define COL_CANCHA_TIENE_DUCHAS "tiene_duchas INTEGER DEFAULT 0"
#define COL_CANCHA_TIENE_BUFFET "tiene_buffet INTEGER DEFAULT 0"
#define COL_CANCHA_TIENE_ESTACIONAMIENTO "tiene_estacionamiento INTEGER DEFAULT 0"
#define COL_CANCHA_CANTIDAD_CANCHAS "cantidad_canchas INTEGER DEFAULT 1"
#define COL_CANCHA_ESTADO "estado TEXT DEFAULT ''"
#define COL_CANCHA_DESCRIPCION "descripcion TEXT DEFAULT ''"
#define COL_CANCHA_DIRECCION_CALLE "direccion_calle TEXT DEFAULT ''"
#define COL_CANCHA_DIRECCION_ZONA "direccion_zona TEXT DEFAULT ''"
#define COL_CANCHA_TIPO_CANCHA "tipo_cancha TEXT DEFAULT ''"
#define COL_CANCHA_PRECIO_HORA "precio_hora REAL DEFAULT 0"
#define COL_CANCHA_SUPERFICIE "superficie TEXT DEFAULT ''"
#define COL_CANCHA_TECHADA_ESTADO "techada_estado TEXT DEFAULT 'NO SE'"
#define COL_CANCHA_HORARIO "horario TEXT DEFAULT ''"
#define COL_CANCHA_CONTACTO_ALT "contacto_alt TEXT DEFAULT ''"
#define COL_CANCHA_IMAGEN_RUTA "imagen_ruta TEXT DEFAULT ''"
#define COL_CANCHA_ACTIVA "activa INTEGER DEFAULT 1"
#define COL_CANCHA_TIENE_GRABACION "tiene_grabacion INTEGER DEFAULT 0"
#define COL_CANCHA_LATITUD "latitud REAL DEFAULT NULL"
#define COL_CANCHA_LONGITUD "longitud REAL DEFAULT NULL"
#define COL_CANCHA_TIENE_MARCADOR "tiene_marcador INTEGER DEFAULT 2"

#define COL_PARTIDO_RESULTADO "resultado INTEGER DEFAULT 0"
#define COL_PARTIDO_RENDIMIENTO_GENERAL "rendimiento_general INTEGER DEFAULT 0"
#define COL_PARTIDO_CANSANCIO "cansancio INTEGER DEFAULT 0"
#define COL_PARTIDO_ESTADO_ANIMO "estado_animo INTEGER DEFAULT 0"
#define COL_PARTIDO_COMENTARIO_PERSONAL "comentario_personal TEXT DEFAULT ''"
#define COL_PARTIDO_CLIMA "clima INTEGER DEFAULT 0"
#define COL_PARTIDO_DIA "dia INTEGER DEFAULT 0"
#define COL_PARTIDO_PRECIO "precio INTEGER DEFAULT 0"
#define COL_PARTIDO_TIPO_PARTIDO "tipo_partido INTEGER DEFAULT 1"
#define COL_PARTIDO_RIVAL_NOMBRE "rival_nombre TEXT DEFAULT ''"
#define COL_PARTIDO_TIPO_RIVAL "tipo_rival TEXT DEFAULT ''"
#define COL_PARTIDO_POSICION_JUGADA "posicion_jugada TEXT DEFAULT ''"
#define COL_PARTIDO_MINUTOS_JUGADOS "minutos_jugados INTEGER DEFAULT 0"
#define COL_PARTIDO_INTENSIDAD "intensidad INTEGER DEFAULT 0"
#define COL_PARTIDO_ESFUERZO_PERCIBIDO "esfuerzo_percibido INTEGER DEFAULT 0"
#define COL_PARTIDO_CONDICION_CANCHA "condicion_cancha TEXT DEFAULT ''"
#define COL_PARTIDO_ARBITRAJE "arbitraje TEXT DEFAULT ''"
#define COL_PARTIDO_EVENTOS_CLAVE "eventos_clave TEXT DEFAULT ''"
#define COL_PARTIDO_RATING_TECNICO "rating_tecnico INTEGER DEFAULT 0"
#define COL_PARTIDO_RATING_FISICO "rating_fisico INTEGER DEFAULT 0"
#define COL_PARTIDO_RATING_MENTAL "rating_mental INTEGER DEFAULT 0"
#define COL_PARTIDO_ESTADO_CANCHA "estado_cancha INTEGER DEFAULT 0"
#define COL_PARTIDO_GOLES_EQUIPO "goles_equipo INTEGER DEFAULT -1"
#define COL_PARTIDO_GOLES_RIVAL "goles_rival INTEGER DEFAULT -1"
#define COL_PARTIDO_FORMATO "formato_partido TEXT DEFAULT ''"
#define COL_PARTIDO_TARJETA "tarjeta INTEGER DEFAULT 1"
#define COL_PARTIDO_GOLES_EN_CONTRA "goles_en_contra INTEGER DEFAULT 0"
#define COL_PARTIDO_DOLOR_FISICO "dolor_fisico INTEGER DEFAULT 0"
#define COL_PARTIDO_TEMPERATURA_C "temperatura_c REAL DEFAULT NULL"
#define COL_PARTIDO_ARBITRAJE_SCORE "arbitraje_score INTEGER DEFAULT 0"
#define COL_PARTIDO_LO_MEJOR "lo_mejor TEXT DEFAULT ''"
#define COL_PARTIDO_QUE_MEJORAR "que_mejorar TEXT DEFAULT ''"
#define COL_PARTIDO_TAGS "tags TEXT DEFAULT ''"
#define COL_PARTIDO_GOLES_DETALLE "goles_detalle TEXT DEFAULT ''"
#define COL_PARTIDO_ASISTENCIAS_DETALLE "asistencias_detalle TEXT DEFAULT ''"
#define COL_PARTIDO_ATAJASTE_TODO "atajaste_todo_el_partido INTEGER DEFAULT 1"
#define COL_PARTIDO_PRECIP_MM "precip_mm REAL DEFAULT NULL"
#define COL_PARTIDO_WIND_KMH "wind_kmh REAL DEFAULT NULL"
#define COL_PARTIDO_WEATHER_CODE "weather_code INTEGER DEFAULT NULL"
#define COL_PARTIDO_CLIMA_JSON "clima_json TEXT DEFAULT ''"
#define COL_PARTIDO_APPARENT_TEMP "apparent_temp_c REAL DEFAULT NULL"
#define COL_PARTIDO_BOTIN_ID "botin_id INTEGER DEFAULT NULL"
#define COL_PARTIDO_DIFERENCIA_GOL "diferencia_gol INTEGER DEFAULT 0"
#define COL_BOTIN_SORTEADA "sorteada INTEGER DEFAULT 0"

static int create_database_schema(void)
{
    const char *schema_statements[] =
    {
        "CREATE TABLE IF NOT EXISTS camiseta ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " " COL_CAMISETA_COLOR_PRINCIPAL ","
        " " COL_CAMISETA_COLOR_SECUNDARIO ","
        " " COL_CAMISETA_MARCA ","
        " " COL_CAMISETA_MODELO ","
        " " COL_CAMISETA_TEMPORADA ","
        " " COL_CAMISETA_ESTADO_FISICO ","
        " " COL_CAMISETA_FECHA_COMPRA ","
        " " COL_CAMISETA_COSTO_CENTAVOS ","
        " " COL_CAMISETA_OBSERVACIONES ","
        " " COL_CAMISETA_PROVEEDOR ","
        " " COL_CAMISETA_FUE_REGALO ","
        " " COL_CAMISETA_REGALO_DE ","
        " " COL_CAMISETA_IMAGEN_RUTA ","
        " " COL_CAMISETA_SORTEADA ","
        " " COL_CAMISETA_ACTIVA ");",

        "CREATE TABLE IF NOT EXISTS botin ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " " COL_BOTIN_SORTEADA ","
        " activa INTEGER DEFAULT 1);",

        "CREATE TABLE IF NOT EXISTS coleccion ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL UNIQUE,"
        " descripcion TEXT DEFAULT '',"
        " fecha_creacion TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP);",

        "CREATE TABLE IF NOT EXISTS inventario_item ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " tipo INTEGER NOT NULL,"
        " nombre TEXT DEFAULT '',"
        " estado INTEGER NOT NULL DEFAULT 0,"
        " valor REAL DEFAULT 0,"
        " fecha_compra TEXT DEFAULT '',"
        " camiseta_id INTEGER UNIQUE,"
        " CHECK(tipo IN (1, 2, 3)),"
        " CHECK(estado IN (0, 1)),"
        " FOREIGN KEY(camiseta_id) REFERENCES camiseta(id) ON DELETE SET NULL);",

        "CREATE TABLE IF NOT EXISTS coleccion_inventario ("
        " coleccion_id INTEGER NOT NULL,"
        " inventario_id INTEGER NOT NULL,"
        " fecha_asociacion TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        " PRIMARY KEY(coleccion_id, inventario_id),"
        " FOREIGN KEY(coleccion_id) REFERENCES coleccion(id) ON DELETE CASCADE,"
        " FOREIGN KEY(inventario_id) REFERENCES inventario_item(id) ON DELETE "
        "CASCADE);",

        "CREATE INDEX IF NOT EXISTS idx_inventario_tipo ON "
        "inventario_item(tipo);",
        "CREATE INDEX IF NOT EXISTS idx_coleccion_inventario_item ON "
        "coleccion_inventario(inventario_id);",

        "INSERT OR IGNORE INTO coleccion(nombre, descripcion) VALUES"
        " ('Equipamiento actual', 'Items que usas actualmente.'),"
        " ('Historico', 'Coleccion de items de temporadas anteriores.'),"
        " ('Vendidos', 'Items vendidos o fuera del inventario activo.');",

        "CREATE TABLE IF NOT EXISTS cancha ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " " COL_CANCHA_TELEFONO ","
        " " COL_CANCHA_DIRECCION ","
        " " COL_CANCHA_LOCALIDAD ","
        " " COL_CANCHA_TIPO_CANCHA_CODIGO ","
        " " COL_CANCHA_SUPERFICIE_CODIGO ","
        " " COL_CANCHA_TECHADA_ESTADO_CODIGO ","
        " " COL_CANCHA_TIENE_ILUMINACION ","
        " " COL_CANCHA_HORARIO_APERTURA_MIN ","
        " " COL_CANCHA_HORARIO_CIERRE_MIN ","
        " " COL_CANCHA_PRECIO_HORA_DIA_CENTAVOS ","
        " " COL_CANCHA_PRECIO_HORA_NOCHE_CENTAVOS ","
        " " COL_CANCHA_TIENE_VESTUARIOS ","
        " " COL_CANCHA_TIENE_DUCHAS ","
        " " COL_CANCHA_TIENE_BUFFET ","
        " " COL_CANCHA_TIENE_ESTACIONAMIENTO ","
        " " COL_CANCHA_CANTIDAD_CANCHAS ","
        " " COL_CANCHA_ESTADO ","
        " " COL_CANCHA_DESCRIPCION ","
        " " COL_CANCHA_DIRECCION_CALLE ","
        " " COL_CANCHA_DIRECCION_ZONA ","
        " " COL_CANCHA_TIPO_CANCHA ","
        " " COL_CANCHA_PRECIO_HORA ","
        " " COL_CANCHA_SUPERFICIE ","
        " " COL_CANCHA_TECHADA_ESTADO ","
        " " COL_CANCHA_HORARIO ","
        " " COL_CANCHA_CONTACTO_ALT ","
        " " COL_CANCHA_IMAGEN_RUTA ","
        " " COL_CANCHA_TIENE_GRABACION ","
        " " COL_CANCHA_ACTIVA ","
        " " COL_CANCHA_TIENE_MARCADOR ");",

        "CREATE TABLE IF NOT EXISTS partido ("
        " id INTEGER PRIMARY KEY,"
        " cancha_id INTEGER NOT NULL,"
        " fecha_hora TEXT NOT NULL,"
        " goles INTEGER NOT NULL,"
        " asistencias INTEGER NOT NULL,"
        " camiseta_id INTEGER NOT NULL,"
        " " COL_PARTIDO_RESULTADO ","
        " " COL_PARTIDO_RENDIMIENTO_GENERAL ","
        " " COL_PARTIDO_CANSANCIO ","
        " " COL_PARTIDO_ESTADO_ANIMO ","
        " " COL_PARTIDO_COMENTARIO_PERSONAL ","
        " " COL_PARTIDO_CLIMA ","
        " " COL_PARTIDO_DIA ","
        " " COL_PARTIDO_PRECIO ","
        " " COL_PARTIDO_TIPO_PARTIDO ","
        " " COL_PARTIDO_RIVAL_NOMBRE ","
        " " COL_PARTIDO_TIPO_RIVAL ","
        " " COL_PARTIDO_POSICION_JUGADA ","
        " " COL_PARTIDO_MINUTOS_JUGADOS ","
        " " COL_PARTIDO_INTENSIDAD ","
        " " COL_PARTIDO_ESFUERZO_PERCIBIDO ","
        " " COL_PARTIDO_CONDICION_CANCHA ","
        " " COL_PARTIDO_ARBITRAJE ","
        " " COL_PARTIDO_EVENTOS_CLAVE ","
        " " COL_PARTIDO_RATING_TECNICO ","
        " " COL_PARTIDO_RATING_FISICO ","
        " " COL_PARTIDO_RATING_MENTAL ","
        " " COL_PARTIDO_ESTADO_CANCHA ","
        " " COL_PARTIDO_GOLES_EQUIPO ","
        " " COL_PARTIDO_GOLES_RIVAL ","
        " " COL_PARTIDO_FORMATO ","
        " " COL_PARTIDO_TARJETA ","
        " " COL_PARTIDO_GOLES_EN_CONTRA ","
        " " COL_PARTIDO_DOLOR_FISICO ","
        " " COL_PARTIDO_TEMPERATURA_C ","
        " " COL_PARTIDO_ARBITRAJE_SCORE ","
        " " COL_PARTIDO_LO_MEJOR ","
        " " COL_PARTIDO_QUE_MEJORAR ","
        " " COL_PARTIDO_TAGS ","
        " " COL_PARTIDO_GOLES_DETALLE ","
        " " COL_PARTIDO_ASISTENCIAS_DETALLE ","
        " " COL_PARTIDO_ATAJASTE_TODO ","
        " " COL_PARTIDO_BOTIN_ID ","
        " " COL_PARTIDO_DIFERENCIA_GOL ","
        " FOREIGN KEY(cancha_id) REFERENCES cancha(id),"
        " FOREIGN KEY(camiseta_id) REFERENCES camiseta(id));",

        "CREATE TABLE IF NOT EXISTS lesion ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " jugador TEXT NOT NULL,"
        " tipo TEXT NOT NULL,"
        " descripcion TEXT NOT NULL,"
        " fecha TEXT NOT NULL,"
        " camiseta_id INTEGER,"
        " estado TEXT DEFAULT 'Activa',"
        " FOREIGN KEY(camiseta_id) REFERENCES camiseta(id));",

        "CREATE TABLE IF NOT EXISTS usuario ("
        " id INTEGER PRIMARY KEY,"
        " nombre TEXT NOT NULL,"
        " password_salt TEXT DEFAULT '',"
        " password_hash TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS equipo ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " tipo INTEGER NOT NULL,"
        " tipo_futbol INTEGER NOT NULL,"
        " num_jugadores INTEGER NOT NULL,"
        " partido_id INTEGER DEFAULT -1,"
        " activa INTEGER DEFAULT 1,"
        " imagen_ruta TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS jugador ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " equipo_id INTEGER NOT NULL,"
        " nombre TEXT NOT NULL,"
        " numero INTEGER NOT NULL,"
        " posicion INTEGER NOT NULL,"
        " es_capitan INTEGER NOT NULL,"
        " fecha_nacimiento TEXT DEFAULT '',"
        " FOREIGN KEY(equipo_id) REFERENCES equipo(id));",

        "CREATE TABLE IF NOT EXISTS torneo ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " tiene_equipo_fijo INTEGER NOT NULL,"
        " equipo_fijo_id INTEGER DEFAULT -1,"
        " cantidad_equipos INTEGER NOT NULL,"
        " tipo_torneo INTEGER NOT NULL,"
        " formato_torneo INTEGER NOT NULL,"
        " fase_actual TEXT DEFAULT 'Fase de Grupos');",

        "CREATE TABLE IF NOT EXISTS equipo_torneo ("
        " torneo_id INTEGER NOT NULL,"
        " equipo_id INTEGER NOT NULL,"
        " FOREIGN KEY(torneo_id) REFERENCES torneo(id),"
        " FOREIGN KEY(equipo_id) REFERENCES equipo(id),"
        " PRIMARY KEY(torneo_id, equipo_id));",

        "CREATE TABLE IF NOT EXISTS equipo_torneo_nombre ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " torneo_id INTEGER NOT NULL,"
        " nombre TEXT NOT NULL,"
        " FOREIGN KEY(torneo_id) REFERENCES torneo(id));",

        "CREATE TABLE IF NOT EXISTS partido_torneo ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " torneo_id INTEGER NOT NULL,"
        " equipo1_id INTEGER NOT NULL,"
        " equipo2_id INTEGER NOT NULL,"
        " fecha TEXT,"
        " goles_equipo1 INTEGER DEFAULT 0,"
        " goles_equipo2 INTEGER DEFAULT 0,"
        " estado TEXT,"
        " fase TEXT DEFAULT 'Fase de Grupos',"
        " FOREIGN KEY(torneo_id) REFERENCES torneo(id),"
        " FOREIGN KEY(equipo1_id) REFERENCES equipo(id),"
        " FOREIGN KEY(equipo2_id) REFERENCES equipo(id));",

        "CREATE TABLE IF NOT EXISTS equipo_torneo_estadisticas ("
        " torneo_id INTEGER NOT NULL,"
        " equipo_id INTEGER NOT NULL,"
        " partidos_jugados INTEGER DEFAULT 0,"
        " partidos_ganados INTEGER DEFAULT 0,"
        " partidos_empatados INTEGER DEFAULT 0,"
        " partidos_perdidos INTEGER DEFAULT 0,"
        " goles_favor INTEGER DEFAULT 0,"
        " goles_contra INTEGER DEFAULT 0,"
        " puntos INTEGER DEFAULT 0,"
        " estado TEXT DEFAULT 'Activo',"
        " PRIMARY KEY(torneo_id, equipo_id),"
        " FOREIGN KEY(torneo_id) REFERENCES torneo(id),"
        " FOREIGN KEY(equipo_id) REFERENCES equipo(id));",

        "CREATE TABLE IF NOT EXISTS jugador_estadisticas ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " jugador_id INTEGER NOT NULL,"
        " torneo_id INTEGER NOT NULL,"
        " equipo_id INTEGER NOT NULL,"
        " goles INTEGER DEFAULT 0,"
        " asistencias INTEGER DEFAULT 0,"
        " tarjetas_amarillas INTEGER DEFAULT 0,"
        " tarjetas_rojas INTEGER DEFAULT 0,"
        " minutos_jugados INTEGER DEFAULT 0,"
        " FOREIGN KEY(jugador_id) REFERENCES jugador(id),"
        " FOREIGN KEY(torneo_id) REFERENCES torneo(id),"
        " FOREIGN KEY(equipo_id) REFERENCES equipo(id));",

        "CREATE TABLE IF NOT EXISTS equipo_historial ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " equipo_id INTEGER NOT NULL,"
        " torneo_id INTEGER NOT NULL,"
        " posicion_final INTEGER,"
        " partidos_jugados INTEGER DEFAULT 0,"
        " partidos_ganados INTEGER DEFAULT 0,"
        " partidos_empatados INTEGER DEFAULT 0,"
        " partidos_perdidos INTEGER DEFAULT 0,"
        " goles_favor INTEGER DEFAULT 0,"
        " goles_contra INTEGER DEFAULT 0,"
        " mejor_goleador TEXT,"
        " goles_mejor_goleador INTEGER DEFAULT 0,"
        " fecha_inicio TEXT,"
        " fecha_fin TEXT,"
        " FOREIGN KEY(equipo_id) REFERENCES equipo(id),"
        " FOREIGN KEY(torneo_id) REFERENCES torneo(id));",

        "CREATE TABLE IF NOT EXISTS torneo_fases ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " torneo_id INTEGER NOT NULL,"
        " nombre_fase TEXT NOT NULL,"
        " descripcion TEXT,"
        " orden INTEGER NOT NULL,"
        " FOREIGN KEY(torneo_id) REFERENCES torneo(id));",

        "CREATE TABLE IF NOT EXISTS equipo_fase ("
        " torneo_id INTEGER NOT NULL,"
        " equipo_id INTEGER NOT NULL,"
        " fase_id INTEGER NOT NULL,"
        " grupo TEXT,"
        " posicion_en_grupo INTEGER DEFAULT 0,"
        " clasificado INTEGER DEFAULT 0,"
        " eliminado INTEGER DEFAULT 0,"
        " PRIMARY KEY(torneo_id, equipo_id, fase_id),"
        " FOREIGN KEY(torneo_id) REFERENCES torneo(id),"
        " FOREIGN KEY(equipo_id) REFERENCES equipo(id),"
        " FOREIGN KEY(fase_id) REFERENCES torneo_fases(id));",

        "CREATE TABLE IF NOT EXISTS settings ("
        " id INTEGER PRIMARY KEY,"
        " theme INTEGER DEFAULT 0,"
        " language INTEGER DEFAULT 0,"
        " mode INTEGER DEFAULT 0,"
        " text_size INTEGER DEFAULT 1,"
        " image_viewer TEXT DEFAULT '',"
        " botin_predeterminado INTEGER DEFAULT 0,"
        " colores INTEGER DEFAULT 1);",

        "CREATE TABLE IF NOT EXISTS custom_menus ("
        " menu_name TEXT PRIMARY KEY,"
        " enabled INTEGER NOT NULL DEFAULT 0);",

        "CREATE TABLE IF NOT EXISTS financiamiento ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " fecha TEXT NOT NULL,"
        " tipo INTEGER NOT NULL,"
        " categoria INTEGER NOT NULL,"
        " descripcion TEXT NOT NULL,"
        " monto REAL NOT NULL,"
        " item_especifico TEXT);",

        "CREATE TABLE IF NOT EXISTS presupuesto_mensual ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " mes_anio TEXT NOT NULL UNIQUE,"
        " presupuesto_total INTEGER NOT NULL,"
        " limite_gasto INTEGER NOT NULL,"
        " alertas_habilitadas INTEGER DEFAULT 1,"
        " fecha_creacion TEXT NOT NULL,"
        " fecha_modificacion TEXT NOT NULL);",

        "CREATE TABLE IF NOT EXISTS comparacion_historial ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " tipo_comparacion INTEGER NOT NULL,"
        " entidad_a_id INTEGER NOT NULL,"
        " entidad_b_id INTEGER NOT NULL,"
        " score_a REAL,"
        " score_b REAL,"
        " ganador INTEGER,"
        " fecha TEXT NOT NULL);",

        "CREATE TABLE IF NOT EXISTS temporada ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " anio INTEGER NOT NULL,"
        " fecha_inicio TEXT NOT NULL,"
        " fecha_fin TEXT NOT NULL,"
        " estado TEXT DEFAULT 'Planificada',"
        " descripcion TEXT);",

        "CREATE TABLE IF NOT EXISTS temporada_fase ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " temporada_id INTEGER NOT NULL,"
        " nombre TEXT NOT NULL,"
        " tipo_fase TEXT NOT NULL,"
        " fecha_inicio TEXT NOT NULL,"
        " fecha_fin TEXT NOT NULL,"
        " descripcion TEXT,"
        " FOREIGN KEY(temporada_id) REFERENCES temporada(id));",

        "CREATE TABLE IF NOT EXISTS torneo_temporada ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " torneo_id INTEGER NOT NULL,"
        " temporada_id INTEGER NOT NULL,"
        " fase_id INTEGER,"
        " orden_en_temporada INTEGER,"
        " FOREIGN KEY(torneo_id) REFERENCES torneo(id),"
        " FOREIGN KEY(temporada_id) REFERENCES temporada(id),"
        " FOREIGN KEY(fase_id) REFERENCES temporada_fase(id));",

        "CREATE TABLE IF NOT EXISTS equipo_temporada_fatiga ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " equipo_id INTEGER NOT NULL,"
        " temporada_id INTEGER NOT NULL,"
        " fecha TEXT NOT NULL,"
        " fatiga_acumulada REAL DEFAULT 0,"
        " partidos_jugados INTEGER DEFAULT 0,"
        " rendimiento_promedio REAL DEFAULT 0,"
        " FOREIGN KEY(equipo_id) REFERENCES equipo(id),"
        " FOREIGN KEY(temporada_id) REFERENCES temporada(id));",

        "CREATE TABLE IF NOT EXISTS jugador_temporada_fatiga ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " jugador_id INTEGER NOT NULL,"
        " temporada_id INTEGER NOT NULL,"
        " fecha TEXT NOT NULL,"
        " fatiga_acumulada REAL DEFAULT 0,"
        " minutos_jugados_total INTEGER DEFAULT 0,"
        " rendimiento_promedio REAL DEFAULT 0,"
        " lesiones_acumuladas INTEGER DEFAULT 0,"
        " FOREIGN KEY(jugador_id) REFERENCES jugador(id),"
        " FOREIGN KEY(temporada_id) REFERENCES temporada(id));",

        "CREATE TABLE IF NOT EXISTS equipo_temporada_evolucion ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " equipo_id INTEGER NOT NULL,"
        " temporada_id INTEGER NOT NULL,"
        " fecha_medicion TEXT NOT NULL,"
        " puntuacion_rendimiento REAL,"
        " tendencia TEXT,"
        " partidos_ganados INTEGER DEFAULT 0,"
        " partidos_totales INTEGER DEFAULT 0,"
        " FOREIGN KEY(equipo_id) REFERENCES equipo(id),"
        " FOREIGN KEY(temporada_id) REFERENCES temporada(id));",

        "CREATE TABLE IF NOT EXISTS temporada_resumen ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " temporada_id INTEGER NOT NULL UNIQUE,"
        " total_partidos INTEGER DEFAULT 0,"
        " total_goles INTEGER DEFAULT 0,"
        " promedio_goles_partido REAL DEFAULT 0,"
        " equipo_campeon_id INTEGER,"
        " mejor_goleador_jugador_id INTEGER,"
        " mejor_goleador_goles INTEGER DEFAULT 0,"
        " total_lesiones INTEGER DEFAULT 0,"
        " fecha_generacion TEXT NOT NULL,"
        " FOREIGN KEY(temporada_id) REFERENCES temporada(id),"
        " FOREIGN KEY(equipo_campeon_id) REFERENCES equipo(id),"
        " FOREIGN KEY(mejor_goleador_jugador_id) REFERENCES jugador(id));",

        "CREATE TABLE IF NOT EXISTS mensual_resumen ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " temporada_id INTEGER NOT NULL,"
        " mes_anio TEXT NOT NULL,"
        " total_partidos INTEGER DEFAULT 0,"
        " total_goles INTEGER DEFAULT 0,"
        " promedio_goles_partido REAL DEFAULT 0,"
        " partidos_ganados INTEGER DEFAULT 0,"
        " partidos_empatados INTEGER DEFAULT 0,"
        " partidos_perdidos INTEGER DEFAULT 0,"
        " total_lesiones INTEGER DEFAULT 0,"
        " total_gastos REAL DEFAULT 0,"
        " total_ingresos REAL DEFAULT 0,"
        " mejor_equipo_mes INTEGER,"
        " peor_equipo_mes INTEGER,"
        " fecha_generacion TEXT NOT NULL,"
        " FOREIGN KEY(temporada_id) REFERENCES temporada(id),"
        " FOREIGN KEY(mejor_equipo_mes) REFERENCES equipo(id),"
        " FOREIGN KEY(peor_equipo_mes) REFERENCES equipo(id));",

        "CREATE TABLE IF NOT EXISTS bienestar_objetivo ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " fecha_inicio TEXT NOT NULL,"
        " fecha_fin TEXT NOT NULL,"
        " estado TEXT NOT NULL DEFAULT 'Activo',"
        " notas TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS bienestar_plan_entrenamiento ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " objetivo_id INTEGER NOT NULL,"
        " frecuencia_semanal INTEGER NOT NULL,"
        " rutina_semanal TEXT NOT NULL,"
        " notas TEXT DEFAULT '',"
        " FOREIGN KEY(objetivo_id) REFERENCES bienestar_objetivo(id));",

        "CREATE TABLE IF NOT EXISTS bienestar_entrenamiento ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " fecha TEXT NOT NULL,"
        " tipo TEXT NOT NULL,"
        " duracion_min INTEGER NOT NULL,"
        " intensidad INTEGER NOT NULL,"
        " omitido INTEGER DEFAULT 0,"
        " notas TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS bienestar_ejercicio ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " grupo_muscular TEXT NOT NULL);",

        "CREATE TABLE IF NOT EXISTS bienestar_entrenamiento_ejercicio ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " entrenamiento_id INTEGER NOT NULL,"
        " ejercicio_id INTEGER NOT NULL,"
        " series INTEGER DEFAULT 0,"
        " repeticiones INTEGER DEFAULT 0,"
        " tiempo_min INTEGER DEFAULT 0,"
        " FOREIGN KEY(entrenamiento_id) REFERENCES bienestar_entrenamiento(id),"
        " FOREIGN KEY(ejercicio_id) REFERENCES bienestar_ejercicio(id));",

        "CREATE TABLE IF NOT EXISTS bienestar_habito ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " fecha TEXT NOT NULL,"
        " dormi_bien INTEGER DEFAULT 0,"
        " hidratacion INTEGER DEFAULT 0,"
        " alcohol INTEGER DEFAULT 0,"
        " estado_animico TEXT DEFAULT '',"
        " nervios INTEGER DEFAULT 0,"
        " confianza INTEGER DEFAULT 0,"
        " motivacion INTEGER DEFAULT 0,"
        " notas TEXT DEFAULT '',"
        " tipo_diario TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS bienestar_comida ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " fecha TEXT NOT NULL,"
        " tipo TEXT NOT NULL,"
        " calidad TEXT NOT NULL,"
        " descripcion TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS bienestar_dia_nutricional ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " fecha TEXT NOT NULL UNIQUE,"
        " hidratacion TEXT NOT NULL,"
        " alcohol INTEGER DEFAULT 0,"
        " peso_corporal REAL DEFAULT NULL,"
        " notas TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS bienestar_sesion_mental ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " fecha TEXT NOT NULL,"
        " tipo TEXT NOT NULL,"
        " momento TEXT NOT NULL DEFAULT 'N/A',"
        " partido_id INTEGER DEFAULT NULL,"
        " confianza INTEGER DEFAULT 0,"
        " estres INTEGER DEFAULT 0,"
        " motivacion INTEGER DEFAULT 0,"
        " miedos TEXT DEFAULT '',"
        " presion INTEGER DEFAULT 0,"
        " concentracion INTEGER DEFAULT 0,"
        " pensamientos_clave TEXT DEFAULT '',"
        " texto_libre TEXT DEFAULT '',"
        " FOREIGN KEY(partido_id) REFERENCES partido(id));",

        "CREATE TABLE IF NOT EXISTS bienestar_salud ("
        " id INTEGER PRIMARY KEY CHECK (id = 1),"
        " altura_cm REAL DEFAULT NULL,"
        " peso_kg REAL DEFAULT NULL,"
        " tipo_sangre TEXT DEFAULT '',"
        " ultima_revision TEXT DEFAULT '',"
        " medidas TEXT DEFAULT '',"
        " notas TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS bienestar_control_medico ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " fecha TEXT NOT NULL,"
        " tipo TEXT NOT NULL,"
        " profesional TEXT DEFAULT '',"
        " resultado TEXT DEFAULT '',"
        " notas TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS bienestar_estudio_archivo ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " control_id INTEGER NOT NULL,"
        " nombre_original TEXT NOT NULL,"
        " ruta_archivo TEXT NOT NULL,"
        " tipo_archivo TEXT DEFAULT '',"
        " fecha_subida TEXT NOT NULL,"
        " FOREIGN KEY(control_id) REFERENCES bienestar_control_medico(id));",

        "CREATE TABLE IF NOT EXISTS bienestar_recomendacion ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " fecha TEXT NOT NULL,"
        " score_preparacion INTEGER DEFAULT 0,"
        " riesgo_lesion INTEGER DEFAULT 0,"
        " resumen TEXT DEFAULT '',"
        " rutina TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS bienestar_menu_imagen ("
        " menu_key TEXT PRIMARY KEY,"
        " imagen_ruta TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS carrera_identidad ("
        " id INTEGER PRIMARY KEY CHECK (id = 1),"
        " nombre TEXT DEFAULT '',"
        " edad INTEGER DEFAULT 0,"
        " pie_habil TEXT DEFAULT '',"
        " posiciones TEXT DEFAULT '',"
        " altura_cm REAL DEFAULT NULL,"
        " peso_kg REAL DEFAULT NULL,"
        " estilo TEXT DEFAULT '',"
        " dorsal_favorito INTEGER DEFAULT 0,"
        " objetivos TEXT DEFAULT '',"
        " historia TEXT DEFAULT '',"
        " updated_at TEXT DEFAULT '');",

        "CREATE TABLE IF NOT EXISTS carrera_partido_hito ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " partido_id INTEGER NOT NULL UNIQUE,"
        " tipo_hito TEXT NOT NULL,"
        " nota TEXT DEFAULT '',"
        " created_at TEXT DEFAULT CURRENT_TIMESTAMP,"
        " FOREIGN KEY(partido_id) REFERENCES partido(id));",

        "CREATE TABLE IF NOT EXISTS carrera_resumen_narrativo ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " fecha TEXT NOT NULL,"
        " periodo_inicio TEXT DEFAULT '',"
        " periodo_fin TEXT DEFAULT '',"
        " perfil_dinamico TEXT DEFAULT '',"
        " resumen TEXT NOT NULL);",

        "CREATE TABLE IF NOT EXISTS entrenamiento_plan ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " descripcion TEXT NOT NULL,"
        " duracion_semanas INTEGER DEFAULT 4,"
        " sesiones_por_semana INTEGER DEFAULT 3);",

        "CREATE TABLE IF NOT EXISTS progresion_jugador ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " jugador_id INTEGER NOT NULL,"
        " plan_id INTEGER,"
        " semana INTEGER NOT NULL,"
        " ataque INTEGER DEFAULT 0,"
        " defensa INTEGER DEFAULT 0,"
        " resistencia INTEGER DEFAULT 0,"
        " velocidad INTEGER DEFAULT 0,"
        " tecnica INTEGER DEFAULT 0,"
        " FOREIGN KEY(jugador_id) REFERENCES jugador(id),"
        " FOREIGN KEY(plan_id) REFERENCES entrenamiento_plan(id));",

        "CREATE TABLE IF NOT EXISTS reporte_config ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " descripcion TEXT NOT NULL,"
        " periodicidad TEXT NOT NULL DEFAULT 'semanal',"
        " habilitado INTEGER DEFAULT 1);",

        "CREATE TABLE IF NOT EXISTS reporte_generado ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " archivo TEXT NOT NULL,"
        " fecha_generacion TEXT DEFAULT (datetime('now','localtime')));",

        "CREATE TABLE IF NOT EXISTS notificacion ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " tipo TEXT NOT NULL,"
        " mensaje TEXT NOT NULL,"
        " leida INTEGER DEFAULT 0,"
        " fecha TEXT DEFAULT (datetime('now','localtime')));",

        "CREATE TABLE IF NOT EXISTS backup_config ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " intervalo_horas INTEGER NOT NULL DEFAULT 24,"
        " proximo_backup TEXT,"
        " activo INTEGER DEFAULT 0);",

        "CREATE TABLE IF NOT EXISTS equipamiento_historial ("
        " id INTEGER PRIMARY KEY,"
        " tipo INTEGER NOT NULL DEFAULT 1,"
        " marca TEXT DEFAULT '',"
        " modelo TEXT DEFAULT '',"
        " fecha_compra TEXT DEFAULT '',"
        " precio REAL DEFAULT 0,"
        " partidos_usados INTEGER DEFAULT 0,"
        " estado_fisico INTEGER DEFAULT 1,"
        " rating INTEGER DEFAULT 5,"
        " notas TEXT DEFAULT '',"
        " activo INTEGER DEFAULT 1);",

        "CREATE TABLE IF NOT EXISTS media ("
        " id INTEGER PRIMARY KEY,"
        " partido_id INTEGER DEFAULT 0,"
        " tipo INTEGER DEFAULT 1,"
        " titulo TEXT,"
        " url TEXT,"
        " descripcion TEXT,"
        " fecha TEXT DEFAULT (datetime('now','localtime')));",

        "CREATE INDEX IF NOT EXISTS idx_equipamiento_tipo ON equipamiento_historial(tipo);",
        "CREATE INDEX IF NOT EXISTS idx_equipamiento_activo ON equipamiento_historial(activo);",
        "CREATE INDEX IF NOT EXISTS idx_media_tipo ON media(tipo);",
        "CREATE INDEX IF NOT EXISTS idx_media_partido ON media(partido_id);",

        "CREATE TABLE IF NOT EXISTS amigo ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nombre TEXT NOT NULL,"
        " posicion TEXT DEFAULT '',"
        " goles_total INTEGER DEFAULT 0,"
        " asistencias_total INTEGER DEFAULT 0,"
        " partidos_total INTEGER DEFAULT 0,"
        " mejor_rendimiento REAL DEFAULT 0,"
        " notas TEXT DEFAULT '');",

        /* Mayor id de partido que llego a existir. Los IDs de partido son
         * estables y no se reutilizan: el trigger guarda el id de cada partido
         * borrado, asi partido_siguiente_id() no vuelve a entregarlo aunque
         * fuera el ultimo. La fila se siembra con el MAX(id) actual. */
        "CREATE TABLE IF NOT EXISTS partido_id_secuencia ("
        " id INTEGER PRIMARY KEY CHECK (id = 1),"
        " ultimo INTEGER NOT NULL DEFAULT 0);",
        "INSERT OR IGNORE INTO partido_id_secuencia (id, ultimo)"
        " SELECT 1, COALESCE(MAX(id), 0) FROM partido;",
        "CREATE TRIGGER IF NOT EXISTS trg_partido_id_secuencia_delete "
        "AFTER DELETE ON partido BEGIN "
        " UPDATE partido_id_secuencia SET ultimo = MAX(ultimo, old.id) WHERE id = 1;"
        " END;",

        NULL
    };

    int failed_index = -1;
    if (!execute_sql_statements(schema_statements, &failed_index))
    {
        ui_error("Error creando tablas\n");
        snprintf(log_buf_, sizeof(log_buf_), "Error creando esquema (stmt %d): %s", failed_index,
                 sqlite3_errmsg(db));
        app_log_write("ERROR", "DB", log_buf_);
        return 0;
    }

    app_log_write("INFO", "DB", "Esquema validado/creado");
    return 1;
}

static void add_camiseta_columns(void)
{
    const char *alter_statements[] =
    {
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_SORTEADA ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_IMAGEN_RUTA ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_ACTIVA ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_COLOR_PRINCIPAL ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_COLOR_SECUNDARIO ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_MARCA ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_MODELO ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_TEMPORADA ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_ESTADO_FISICO ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_FECHA_COMPRA ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_COSTO_CENTAVOS ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_OBSERVACIONES ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_PROVEEDOR ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_FUE_REGALO ";",
        "ALTER TABLE camiseta ADD COLUMN " COL_CAMISETA_REGALO_DE ";",
        NULL
    };
    ejecutar_alter_table_group(alter_statements, "camiseta");
}

static void add_cancha_columns(void)
{
    const char *alter_statements[] =
    {
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_IMAGEN_RUTA ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_ACTIVA ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TELEFONO ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_DIRECCION ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_LOCALIDAD ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TIPO_CANCHA_CODIGO ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_SUPERFICIE_CODIGO ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TECHADA_ESTADO_CODIGO ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TIENE_ILUMINACION ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_HORARIO_APERTURA_MIN ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_HORARIO_CIERRE_MIN ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_PRECIO_HORA_DIA_CENTAVOS ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_PRECIO_HORA_NOCHE_CENTAVOS ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TIENE_VESTUARIOS ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TIENE_DUCHAS ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TIENE_BUFFET ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TIENE_ESTACIONAMIENTO ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_CANTIDAD_CANCHAS ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_ESTADO ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_DESCRIPCION ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_DIRECCION_CALLE ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_DIRECCION_ZONA ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TIPO_CANCHA ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_PRECIO_HORA ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_SUPERFICIE ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TECHADA_ESTADO ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_HORARIO ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_CONTACTO_ALT ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TIENE_GRABACION ";",
        "ALTER TABLE equipo ADD COLUMN imagen_ruta TEXT DEFAULT '';",
        "ALTER TABLE equipo ADD COLUMN activa INTEGER DEFAULT 1;",
        NULL
    };
    ejecutar_alter_table_group(alter_statements, "cancha");
}

static void add_partido_columns(void)
{
    const char *alter_statements[] =
    {
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_RESULTADO ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_RENDIMIENTO_GENERAL ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_CANSANCIO ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_ESTADO_ANIMO ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_COMENTARIO_PERSONAL ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_CLIMA ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_DIA ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_PRECIO ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_TIPO_PARTIDO ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_RIVAL_NOMBRE ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_TIPO_RIVAL ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_POSICION_JUGADA ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_MINUTOS_JUGADOS ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_INTENSIDAD ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_ESFUERZO_PERCIBIDO ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_CONDICION_CANCHA ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_ARBITRAJE ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_EVENTOS_CLAVE ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_RATING_TECNICO ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_RATING_FISICO ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_RATING_MENTAL ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_ESTADO_CANCHA ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_GOLES_EQUIPO ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_GOLES_RIVAL ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_FORMATO ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_TARJETA ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_GOLES_EN_CONTRA ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_DOLOR_FISICO ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_TEMPERATURA_C ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_ARBITRAJE_SCORE ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_LO_MEJOR ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_QUE_MEJORAR ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_TAGS ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_GOLES_DETALLE ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_ASISTENCIAS_DETALLE ";",
        /* Sin estas dos no se puede crear el indice de lesion y la base de una
         * version 2.x no abre. */
        "ALTER TABLE lesion ADD COLUMN camiseta_id INTEGER;",
        "ALTER TABLE lesion ADD COLUMN estado TEXT DEFAULT 'Activa';",
        "ALTER TABLE lesion ADD COLUMN partido_id INTEGER DEFAULT NULL;",
        "ALTER TABLE settings ADD COLUMN image_viewer TEXT DEFAULT '';",
        "ALTER TABLE usuario ADD COLUMN password_salt TEXT DEFAULT '';",
        "ALTER TABLE usuario ADD COLUMN password_hash TEXT DEFAULT '';",
        "ALTER TABLE partido ADD COLUMN mes_anio TEXT DEFAULT '';",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_ATAJASTE_TODO ";",
        NULL
    };
    ejecutar_alter_table_group(alter_statements, "partido");
}

/* Definida mas abajo; se declara aqui para el camino de migracion legacy */
static void add_botin_sorteada_column(void);

static void add_missing_columns_legacy(void)
{
    add_camiseta_columns();
    add_cancha_columns();
    add_partido_columns();
    add_botin_sorteada_column();
}

static void add_cancha_clima_real_columns(void)
{
    const char *alter_statements[] =
    {
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_LATITUD ";",
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_LONGITUD ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_PRECIP_MM ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_WIND_KMH ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_WEATHER_CODE ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_CLIMA_JSON ";",
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_APPARENT_TEMP ";",
        NULL
    };
    ejecutar_alter_table_group(alter_statements, "cancha_clima_real");
}

static void add_botin_columns(void)
{
    const char *alter_statements[] =
    {
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_BOTIN_ID ";",
        "ALTER TABLE settings ADD COLUMN botin_predeterminado INTEGER DEFAULT 0;", NULL
    };
    ejecutar_alter_table_group(alter_statements, "botin");
}

static void add_cancha_marcador_column(void)
{
    const char *alter_statements[] =
    {
        "ALTER TABLE cancha ADD COLUMN " COL_CANCHA_TIENE_MARCADOR ";", NULL
    };
    ejecutar_alter_table_group(alter_statements, "cancha_marcador");
}

static void add_partido_diferencia_gol_column(void)
{
    const char *alter_statements[] =
    {
        "ALTER TABLE partido ADD COLUMN " COL_PARTIDO_DIFERENCIA_GOL ";", NULL
    };
    ejecutar_alter_table_group(alter_statements, "partido_diferencia");
}

static void add_botin_sorteada_column(void)
{
    const char *alter_statements[] =
    {
        "ALTER TABLE botin ADD COLUMN " COL_BOTIN_SORTEADA ";", NULL
    };
    ejecutar_alter_table_group(alter_statements, "botin_sorteada");
}

static void drop_settings_music_columns(void)
{
    const char *drop_statements[] =
    {
        "ALTER TABLE settings DROP COLUMN music_autoplay;",
        "ALTER TABLE settings DROP COLUMN music_volume;",
        "ALTER TABLE settings DROP COLUMN music_repeat_mode;",
        "ALTER TABLE settings DROP COLUMN music_eq_enabled;",
        "ALTER TABLE settings DROP COLUMN music_eq_bass_db;",
        "ALTER TABLE settings DROP COLUMN music_eq_mid_db;",
        "ALTER TABLE settings DROP COLUMN music_eq_treble_db;",
        "ALTER TABLE settings DROP COLUMN music_volume_step;",
        NULL
    };
    const char *no_col_msg = "no such column";
    const char *no_table_msg = "no such table";
    for (int i = 0; drop_statements[i] != NULL; i++)
    {
        char *errmsg = NULL;
        int flag = sqlite3_exec(db, drop_statements[i], NULL, NULL, &errmsg);
        int error_esperado = (errmsg != NULL) && ((strstr(errmsg, no_col_msg) != NULL) ||
                             (strstr(errmsg, no_table_msg) != NULL));
        if (flag != SQLITE_OK && errmsg != NULL && !error_esperado)
        {
            snprintf(log_buf_, sizeof(log_buf_), "Migracion drop_music con error: %.320s | %.520s",
                     drop_statements[i], errmsg);
            app_log_write("WARN", "DB", log_buf_);
        }
        sqlite3_free(errmsg);
    }
}

static void drop_removed_module_tables(void)
{
    const char *drop_statements[] =
    {
        "DROP TABLE IF EXISTS tactica_diagrama;",
        "DROP TABLE IF EXISTS reclutamiento;",
        "DROP TABLE IF EXISTS meta;",
        NULL
    };
    for (int i = 0; drop_statements[i] != NULL; i++)
    {
        char *errmsg = NULL;
        int flag = sqlite3_exec(db, drop_statements[i], NULL, NULL, &errmsg);
        if (flag != SQLITE_OK && errmsg != NULL)
        {
            snprintf(log_buf_, sizeof(log_buf_), "Migracion drop_removed con error: %.320s | %.520s",
                     drop_statements[i], errmsg);
            app_log_write("WARN", "DB", log_buf_);
        }
        sqlite3_free(errmsg);
    }
}

/* Corre siempre, sin mirar user_version: los pasos por version se saltean las bases
 * que ya existian y quedarian sin la columna. */
static void add_jugador_columns(void)
{
    const char *alter_statements[] =
    {
        "ALTER TABLE jugador ADD COLUMN fecha_nacimiento TEXT DEFAULT '';",
        NULL
    };
    ejecutar_alter_table_group(alter_statements, "jugador");
}

static void add_missing_columns(void)
{
    int current_version = 0;
    if (!get_user_version(&current_version))
    {
        add_missing_columns_legacy();
        return;
    }

    if (current_version >= DB_VERSION_CURRENT)
    {
        add_camiseta_columns();
        add_cancha_columns();
        add_partido_columns();
        add_botin_columns();
        add_botin_sorteada_column();
        return;
    }

    if (current_version < DB_VERSION_CAMISETA_COLS)
    {
        add_camiseta_columns();
    }
    if (current_version < DB_VERSION_CANCHA_COLS)
    {
        add_cancha_columns();
    }
    if (current_version < DB_VERSION_PARTIDO_COLS)
    {
        add_partido_columns();
    }
    if (current_version < DB_VERSION_CANCHA_GRABACION)
    {
        add_cancha_columns();
    }
    if (current_version < DB_VERSION_PARTIDO_ATAJASTE)
    {
        add_partido_columns();
    }
    if (current_version < DB_VERSION_CANCHA_CLIMA_REAL)
    {
        add_cancha_clima_real_columns();
    }
    if (current_version < DB_VERSION_BOTIN)
    {
        add_botin_columns();
    }
    if (current_version < DB_VERSION_CANCHA_MARCADOR)
    {
        add_cancha_marcador_column();
    }
    if (current_version < DB_VERSION_PARTIDO_DIFERENCIA)
    {
        add_partido_diferencia_gol_column();
    }
    if (current_version < DB_VERSION_BOTIN_SORTEADA)
    {
        add_botin_sorteada_column();
    }
    if (current_version < DB_VERSION_DROP_MUSIC_COLS)
    {
        drop_settings_music_columns();
    }
    if (current_version < DB_VERSION_DROP_REMOVED_MODULES)
    {
        drop_removed_module_tables();
    }
}

static int drop_legacy_mes_anio_triggers(void)
{
    const char *drop_statements[] = {"DROP TRIGGER IF EXISTS trg_partido_mes_anio_insert;",
                                     "DROP TRIGGER IF EXISTS trg_partido_mes_anio_update;", NULL
                                    };
    int failed = -1;
    if (!execute_sql_statements(drop_statements, &failed))
    {
        snprintf(log_buf_, sizeof(log_buf_), "Fallo eliminando trigger obsoleto: %s",
                 sqlite3_errmsg(db));
        app_log_write("WARN", "DB", log_buf_);
        return 0;
    }
    return 1;
}

static int run_index_migration(const char *const *statements, int version, const char *label)
{
    int failed = -1;
    if (!execute_sql_statements(statements, &failed))
    {
        snprintf(log_buf_, sizeof(log_buf_), "Fallo indice %s '%s': %s", label, statements[failed],
                 sqlite3_errmsg(db));
        app_log_write("ERROR", "DB", log_buf_);
        return 0;
    }
    if (!set_user_version(version))
    {
        snprintf(log_buf_, sizeof(log_buf_),
                 "No se pudo actualizar user_version tras indices %s: %s", label,
                 sqlite3_errmsg(db));
        app_log_write("WARN", "DB", log_buf_);
        return 0;
    }
    return 1;
}

static int create_performance_indexes(void)
{
    int current_version = 0;
    if (!get_user_version(&current_version))
    {
        current_version = 0;
    }

    /* idx_partido_camiseta(camiseta_id) queda cubierto por
     * idx_partido_camiseta_fecha(camiseta_id, fecha_hora): solo agregaba costo
     * a cada escritura de partido. DROP IF EXISTS es idempotente y no depende
     * de user_version. */
    if (sqlite3_exec(db, "DROP INDEX IF EXISTS idx_partido_camiseta;", NULL, NULL, NULL) !=
            SQLITE_OK)
    {
        snprintf(log_buf_, sizeof(log_buf_), "Fallo DROP INDEX idx_partido_camiseta: %s",
                 sqlite3_errmsg(db));
        app_log_write("WARN", "DB", log_buf_);
    }

    /* Sin version propia: IF NOT EXISTS es solo una busqueda en el esquema y
     * evita subir user_version (las versiones anteriores lo leen). */
    if (sqlite3_exec(db, "CREATE INDEX IF NOT EXISTS idx_partido_botin ON partido(botin_id);",
                     NULL, NULL, NULL) != SQLITE_OK)
    {
        snprintf(log_buf_, sizeof(log_buf_), "Fallo indice idx_partido_botin: %s",
                 sqlite3_errmsg(db));
        app_log_write("WARN", "DB", log_buf_);
    }

    if (current_version >= DB_VERSION_INDEXES)
    {
        if (current_version < DB_VERSION_ADDITIONAL_INDEXES)
        {
            const char *extra_indexes[] =
            {
                "CREATE INDEX IF NOT EXISTS idx_camiseta_nombre ON camiseta(nombre);",
                "CREATE INDEX IF NOT EXISTS idx_cancha_nombre ON cancha(nombre);",
                "CREATE INDEX IF NOT EXISTS idx_equipo_nombre ON equipo(nombre);",
                "CREATE INDEX IF NOT EXISTS idx_temporada_nombre ON "
                "temporada(nombre);",
                "CREATE INDEX IF NOT EXISTS idx_notificacion_leida ON "
                "notificacion(leida, fecha);",
                NULL
            };
            run_index_migration(extra_indexes, DB_VERSION_ADDITIONAL_INDEXES, "extra");
        }

        if (current_version < DB_VERSION_PERFORMANCE_INDEXES)
        {
            const char *perf_indexes[] =
            {
                "CREATE INDEX IF NOT EXISTS idx_camiseta_activa ON camiseta(activa);",
                "CREATE INDEX IF NOT EXISTS idx_cancha_activa ON cancha(activa);",
                "CREATE INDEX IF NOT EXISTS idx_temporada_estado_anio ON "
                "temporada(estado, anio);",
                "CREATE INDEX IF NOT EXISTS idx_mensual_resumen_temporada_mes ON "
                "mensual_resumen(temporada_id, mes_anio);",
                "CREATE INDEX IF NOT EXISTS idx_inventario_item_tipo ON "
                "inventario_item(tipo);",
                NULL
            };
            run_index_migration(perf_indexes, DB_VERSION_PERFORMANCE_INDEXES, "rendimiento");
        }

        if (current_version < DB_VERSION_PARTIDO_ATAJASTE)
        {
            static const char *empty_statements[] = {NULL};
            run_index_migration(empty_statements, DB_VERSION_PARTIDO_ATAJASTE, "atajaste");
        }

        if (current_version < DB_VERSION_PARTIDO_ATAJASTE_FIX)
        {
            const char *fix_atajaste[] =
            {
                "UPDATE partido SET atajaste_todo_el_partido = 0 WHERE id != 19;", NULL
            };
            run_index_migration(fix_atajaste, DB_VERSION_PARTIDO_ATAJASTE_FIX, "atajaste_fix");
        }

        if (sqlite3_exec(db, "PRAGMA optimize;", NULL, NULL, NULL) != SQLITE_OK)
        {
            snprintf(log_buf_, sizeof(log_buf_), "Fallo PRAGMA optimize: %s", sqlite3_errmsg(db));
            app_log_write("ERROR", "DB", log_buf_);
            return 0;
        }
        return 1;
    }

    drop_legacy_mes_anio_triggers();

    const char *index_statements[] =
    {
        "CREATE INDEX IF NOT EXISTS idx_partido_fecha_hora ON "
        "partido(fecha_hora);",
        "CREATE INDEX IF NOT EXISTS idx_partido_cancha_fecha ON "
        "partido(cancha_id, fecha_hora);",
        "CREATE INDEX IF NOT EXISTS idx_partido_camiseta_fecha ON "
        "partido(camiseta_id, fecha_hora);",
        "CREATE INDEX IF NOT EXISTS idx_lesion_camiseta_fecha ON "
        "lesion(camiseta_id, fecha);",
        "CREATE INDEX IF NOT EXISTS idx_lesion_partido_id ON lesion(partido_id);",
        "CREATE INDEX IF NOT EXISTS idx_jugador_equipo_numero ON "
        "jugador(equipo_id, numero);",
        "CREATE INDEX IF NOT EXISTS idx_equipo_torneo_equipo_id ON "
        "equipo_torneo(equipo_id);",
        "CREATE INDEX IF NOT EXISTS idx_partido_torneo_torneo_fase ON "
        "partido_torneo(torneo_id, fase);",
        "CREATE INDEX IF NOT EXISTS idx_jugador_estadisticas_jugador_torneo ON "
        "jugador_estadisticas(jugador_id, torneo_id);",
        "CREATE INDEX IF NOT EXISTS idx_torneo_temporada_temporada_orden ON "
        "torneo_temporada(temporada_id, orden_en_temporada);",
        "CREATE INDEX IF NOT EXISTS idx_carrera_hito_partido ON "
        "carrera_partido_hito(partido_id);",
        "CREATE INDEX IF NOT EXISTS idx_carrera_hito_tipo ON "
        "carrera_partido_hito(tipo_hito);",
        "CREATE INDEX IF NOT EXISTS idx_carrera_resumen_fecha ON "
        "carrera_resumen_narrativo(fecha);",
        "CREATE INDEX IF NOT EXISTS idx_partido_resultado ON partido(resultado);",
        "CREATE INDEX IF NOT EXISTS idx_partido_clima ON partido(clima);",
        "CREATE INDEX IF NOT EXISTS idx_partido_mes_anio ON partido(mes_anio);",
        "CREATE INDEX IF NOT EXISTS idx_equipo_partido_id ON equipo(partido_id);",
        "CREATE INDEX IF NOT EXISTS idx_coleccion_inventario_coleccion ON "
        "coleccion_inventario(coleccion_id);",
        "CREATE INDEX IF NOT EXISTS idx_financiamiento_fecha ON "
        "financiamiento(fecha);",
        "CREATE INDEX IF NOT EXISTS idx_financiamiento_tipo_fecha ON "
        "financiamiento(tipo, fecha);",
        "CREATE INDEX IF NOT EXISTS idx_financiamiento_substr_fecha ON "
        "financiamiento(substr(fecha, 1, 7));",
        "CREATE INDEX IF NOT EXISTS idx_bienestar_sesion_fecha ON "
        "bienestar_sesion_mental(fecha);",
        "CREATE INDEX IF NOT EXISTS idx_bienestar_entrenamiento_fecha ON "
        "bienestar_entrenamiento(fecha);",
        "CREATE INDEX IF NOT EXISTS idx_bienestar_comida_fecha_calidad ON "
        "bienestar_comida(fecha, calidad);",
        "CREATE INDEX IF NOT EXISTS idx_camiseta_nombre ON camiseta(nombre);",
        "CREATE INDEX IF NOT EXISTS idx_cancha_nombre ON cancha(nombre);",
        "CREATE INDEX IF NOT EXISTS idx_equipo_nombre ON equipo(nombre);",
        "CREATE INDEX IF NOT EXISTS idx_temporada_nombre ON temporada(nombre);",
        "CREATE INDEX IF NOT EXISTS idx_notificacion_leida ON "
        "notificacion(leida, fecha);",
        "CREATE INDEX IF NOT EXISTS idx_camiseta_activa ON camiseta(activa);",
        "CREATE INDEX IF NOT EXISTS idx_cancha_activa ON cancha(activa);",
        "CREATE INDEX IF NOT EXISTS idx_temporada_estado_anio ON "
        "temporada(estado, anio);",
        "CREATE INDEX IF NOT EXISTS idx_mensual_resumen_temporada_mes ON "
        "mensual_resumen(temporada_id, mes_anio);",
        "CREATE INDEX IF NOT EXISTS idx_inventario_item_tipo ON "
        "inventario_item(tipo);",
        NULL
    };

    if (!run_index_migration(index_statements, DB_VERSION_CURRENT, "inicial"))
    {
        return 0;
    }

    if (sqlite3_exec(db, "PRAGMA optimize;", NULL, NULL, NULL) != SQLITE_OK)
    {
        snprintf(log_buf_, sizeof(log_buf_), "Fallo PRAGMA optimize: %s", sqlite3_errmsg(db));
        app_log_write("ERROR", "DB", log_buf_);
        return 0;
    }

    app_log_write("INFO", "DB", "Indices de rendimiento validados/creados");
    return 1;
}

/* Una lesion puede no tener camiseta. Se guardaba un 0, que no es ninguna: con las
 * relaciones activadas tiene que ser NULL. SQLite documenta este camino para sacar un
 * NOT NULL sin copiar la tabla (lang_altertable.html, seccion 7). */
static int permitir_lesion_sin_camiseta(void)
{
    int version = 0;
    int ok = 0;
    sqlite3_stmt *stmt = NULL;
    char sql[80];

    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK)
    {
        return 0;
    }
    if (sqlite3_prepare_v2(db, "PRAGMA schema_version;", -1, &stmt, NULL) == SQLITE_OK &&
            sqlite3_step(stmt) == SQLITE_ROW)
    {
        version = sqlite3_column_int(stmt, 0);
        ok = 1;
    }
    sqlite3_finalize(stmt);
    snprintf(sql, sizeof(sql), "PRAGMA schema_version = %d;", version + 1);
    ok = ok && sqlite3_exec(db, "PRAGMA writable_schema = ON;", NULL, NULL, NULL) == SQLITE_OK &&
         sqlite3_exec(db,
                      "UPDATE sqlite_master SET sql = replace(sql, 'camiseta_id INTEGER NOT NULL', "
                      "'camiseta_id INTEGER') WHERE type = 'table' AND name = 'lesion';",
                      NULL, NULL, NULL) == SQLITE_OK &&
         sqlite3_exec(db, sql, NULL, NULL, NULL) == SQLITE_OK;
    if (!ok || sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK)
    {
        ok = 0;
        sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
    }
    sqlite3_exec(db, "PRAGMA writable_schema = RESET;", NULL, NULL, NULL);
    return ok;
}

/* Deja en NULL lo que apunta a algo que no existe, en las columnas que lo permiten.
 * No borra filas: las que no pueden quedar en NULL se conservan y se anotan. */
static int soltar_referencias_rotas(void)
{
    sqlite3_stmt *stmt = NULL;
    int ok = sqlite3_prepare_v2(
                 db,
                 "SELECT m.name, f.\"from\", f.\"table\", f.\"to\" FROM sqlite_master m, "
                 "pragma_foreign_key_list(m.name) f, pragma_table_info(m.name) c "
                 "WHERE m.type = 'table' AND c.name = f.\"from\" AND c.\"notnull\" = 0 AND c.pk = 0;",
                 -1, &stmt, NULL) == SQLITE_OK;
    while (ok && sqlite3_step(stmt) == SQLITE_ROW)
    {
        const unsigned char *tabla = sqlite3_column_text(stmt, 0);
        const unsigned char *columna = sqlite3_column_text(stmt, 1);
        char *sql = sqlite3_mprintf(
                        "UPDATE \"%w\" SET \"%w\" = NULL WHERE \"%w\" IS NOT NULL AND "
                        "\"%w\" NOT IN (SELECT \"%w\" FROM \"%w\");",
                        tabla, columna, columna, columna, sqlite3_column_text(stmt, 3),
                        sqlite3_column_text(stmt, 2));
        ok = sql && sqlite3_exec(db, sql, NULL, NULL, NULL) == SQLITE_OK;
        sqlite3_free(sql);
    }
    sqlite3_finalize(stmt);

    if (ok && sqlite3_prepare_v2(db, "SELECT COUNT(*) FROM pragma_foreign_key_check;", -1, &stmt,
                                 NULL) == SQLITE_OK)
    {
        if (sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_int(stmt, 0) > 0)
        {
            snprintf(log_buf_, sizeof(log_buf_), "%d registros apuntan a datos que ya no existen",
                     sqlite3_column_int(stmt, 0));
            app_log_write("WARN", "DB", log_buf_);
        }
        sqlite3_finalize(stmt);
    }
    return ok;
}

static int db_tiene_datos_usuario(sqlite3 *conn);

/* Copia aparte de la de cada inicio, que se reemplaza al dia siguiente. */
static int copiar_antes_de_migrar(void)
{
    const char *dir = get_backups_dir();
    char nombre[260] = {0};
    char archivo[300];
    char ruta[1024];
    if (!db_tiene_datos_usuario(db))
    {
        return 1;
    }
    if (!dir || !app_get_file_name_from_path(DB_PATH, nombre, sizeof(nombre)))
    {
        return 0;
    }
    snprintf(archivo, sizeof(archivo), "antes_v%d_%s", DB_VERSION_RELACIONES, nombre);
    app_build_path(ruta, sizeof(ruta), dir, archivo);
    return db_backup_a_archivo(ruta) == SQLITE_OK;
}

static int activar_relaciones(int activar)
{
    return sqlite3_exec(db, activar ? "PRAGMA foreign_keys = ON;" : "PRAGMA foreign_keys = OFF;",
                        NULL, NULL, NULL) == SQLITE_OK;
}

/* Esquema, migraciones, backfills e indices sobre la conexion abierta `db`.
 * Lo usan db_init y la restauracion (una base restaurada puede tener un
 * esquema mas viejo). Cada paso es idempotente. */
static int aplicar_esquema_y_migraciones(void)
{
    int version = 0;
    get_user_version(&version);
    activar_relaciones(0);
    /* Sin copia se sigue igual: la actualizacion no borra nada y no abrir seria peor. */
    if (version < DB_VERSION_RELACIONES && !copiar_antes_de_migrar())
    {
        app_log_write("WARN", "DB", "No se pudo copiar la base antes de actualizarla");
    }

    if (!create_database_schema())
    {
        app_log_write("ERROR", "APP", "Fallo create_database_schema");
        return 0;
    }

    add_missing_columns();
    add_jugador_columns();
    app_log_write("INFO", "DB", "Migraciones de columnas aplicadas");

    backfill_mes_anio_once();

    if (!create_performance_indexes())
    {
        app_log_write("ERROR", "APP", "Fallo create_performance_indexes");
        return 0;
    }

    if (version < DB_VERSION_RELACIONES &&
            (!permitir_lesion_sin_camiseta() || !soltar_referencias_rotas()))
    {
        snprintf(log_buf_, sizeof(log_buf_), "Fallo al preparar las relaciones: %s",
                 sqlite3_errmsg(db));
        app_log_write("ERROR", "DB", log_buf_);
        return 0;
    }

    marcar_version_actual();
    return activar_relaciones(1);
}

static int esquema_al_dia(void)
{
    int version = 0;
    return get_user_version(&version) && version == DB_VERSION_CURRENT;
}

static void backup_al_iniciar(void);

int db_init(void)
{
    if (!setup_database_paths())
    {
        ui_error("Error configurando rutas de base de datos\n");
        return 0;
    }

    app_log_init();
    app_log_write("INFO", "APP", "Inicio de inicializacion de base de datos");

    if (!create_database_connection())
    {
        app_log_write("ERROR", "APP", "Fallo create_database_connection");
        return 0;
    }

    if (!apply_database_tuning())
    {
        app_log_write("ERROR", "APP", "Fallo apply_database_tuning");
        return 0;
    }

    if (esquema_al_dia() ? !activar_relaciones(1) : !aplicar_esquema_y_migraciones())
    {
        return 0;
    }

    // Crear directorios de importacion y exportacion al iniciar
    get_import_dir();
    get_export_dir();
    get_images_dir();

    backup_al_iniciar();

    app_log_write("INFO", "APP", "Inicializacion de base de datos completada");

    return 1;
}

void db_close(void)
{
    if (db)
    {
        app_log_write("INFO", "DB", "Cerrando conexion SQLite");
        /* Si se cierra en medio de una pantalla puede quedar una consulta: con
         * ella abierta sqlite3_close no cierra nada y el archivo queda tomado. */
        for (sqlite3_stmt *stmt; (stmt = sqlite3_next_stmt(db, NULL)) != NULL;)
        {
            sqlite3_finalize(stmt);
        }
        sqlite3_exec(db, "PRAGMA optimize;", NULL, NULL, NULL);
        sqlite3_close(db);
        db = NULL;
        app_log_write("INFO", "DB", "Conexion SQLite cerrada");
        app_log_close();
    }
}

char *get_user_name(void)
{
    const char *sql = "SELECT nombre FROM usuario LIMIT 1;";
    char nombre_tmp[256] = {0};
    char *nombre = NULL;

    if (db_query_single_text(sql, nombre_tmp, sizeof(nombre_tmp)))
    {
        nombre = strdup(nombre_tmp);
    }

    return nombre;
}

int set_user_name(const char *nombre)
{
    const char *sql_update = "UPDATE usuario SET nombre = ? WHERE id = 1;";
    const char *sql_insert = "INSERT INTO usuario (id, nombre, password_salt, "
                             "password_hash) VALUES (1, ?, '', '');";
    int updated_rows = 0;
    const char *update_params[] = {nombre};
    const char *insert_params[] = {nombre};

    if (ejecutar_stmt_texto(sql_update, update_params, 1, &updated_rows) && updated_rows > 0)
    {
        return 1;
    }

    return ejecutar_stmt_texto(sql_insert, insert_params, 1, NULL);
}

const char *get_data_dir(void)
{
    return DB_DIR;
}

static const char *obtener_directorio_publico(const char *dir_preferido_local,
        const char *dir_legado_local,
        const char *subdir_documentos, char *out_dir,
        size_t out_size, const char *nombre_subdir)
{
    if (!configurar_directorio_usuario(dir_preferido_local, dir_legado_local, subdir_documentos,
                                       out_dir, out_size, nombre_subdir))
    {
        return NULL;
    }
    return out_dir;
}

typedef struct
{
    const char *preferred_local;
    const char *legacy_local;
    const char *preferred_linux;
    const char *legacy_linux;
    const char *subdir_documentos;
    const char *nombre_subdir;
    char *out_dir;
    size_t out_size;
} DirCfg;

static const char *resolver_directorio_config(const DirCfg *cfg)
{
    if (!cfg)
    {
        return NULL;
    }

    const char *dir_preferido_local = cfg->preferred_local;
    const char *dir_legado_local = cfg->legacy_local;

#ifndef _WIN32
    if (cfg->preferred_linux)
    {
        dir_preferido_local = cfg->preferred_linux;
    }
    if (cfg->legacy_linux)
    {
        dir_legado_local = cfg->legacy_linux;
    }
#endif

    return obtener_directorio_publico(dir_preferido_local, dir_legado_local, cfg->subdir_documentos,
                                      cfg->out_dir, cfg->out_size, cfg->nombre_subdir);
}

static const DirCfg DIR_CFG_EXPORT = {NULL,
                                      NULL,
                                      "./Exportaciones",
                                      NULL,
                                      "Exportaciones",
                                      "Exportaciones",
                                      EXPORT_DIR,
                                      sizeof(EXPORT_DIR)
                                     };

static const DirCfg DIR_CFG_IMPORT = {NULL,
                                      NULL,
                                      "./Importaciones",
                                      "./importaciones",
                                      "Importaciones",
                                      "Importaciones",
                                      IMPORT_DIR,
                                      sizeof(IMPORT_DIR)
                                     };

/* En Windows va a Documentos\MiFutbolC\Imagenes: la carpeta del programa la
 * puede borrar un desinstalador. Las viejas en ./Imagenes se siguen leyendo
 * (ver db_resolve_image_absolute_path). */
static const DirCfg DIR_CFG_IMAGES = {NULL,       NULL,       "./Imagenes", NULL,
                                      "Imagenes", "Imagenes", IMAGES_DIR,   sizeof(IMAGES_DIR)
                                     };

#ifdef UNIT_TEST
static const char *g_test_export_dir = NULL;

void db_test_fijar_export_dir(const char *dir)
{
    g_test_export_dir = dir;
}
#endif

const char *get_export_dir(void)
{
#ifdef UNIT_TEST
    if (g_test_export_dir)
    {
        return g_test_export_dir;
    }
#endif
    return resolver_directorio_config(&DIR_CFG_EXPORT);
}

const char *get_import_dir(void)
{
    return resolver_directorio_config(&DIR_CFG_IMPORT);
}

const char *get_images_dir(void)
{
    return resolver_directorio_config(&DIR_CFG_IMAGES);
}

static const DirCfg DIR_CFG_BACKUPS = {NULL,      NULL,      "./Backups", NULL,
                                       "Backups", "Backups", BACKUPS_DIR, sizeof(BACKUPS_DIR)
                                      };

const char *get_backups_dir(void)
{
    return resolver_directorio_config(&DIR_CFG_BACKUPS);
}

/* Hay datos del usuario si alguna tabla principal tiene filas. Evita que una
 * base recien creada (app reinstalada) pise el backup bueno con uno vacio. */
static int db_tiene_datos_usuario(sqlite3 *conn)
{
    static const char *const tablas[] = {"partido", "camiseta", "botin", "cancha", "lesion",
                                         "equipo", "torneo", "financiamiento", "temporada",
                                         "bienestar_entrenamiento", "media", NULL
                                        };
    for (int i = 0; tablas[i] != NULL; i++)
    {
        char sql[128];
        snprintf(sql, sizeof(sql), "SELECT 1 FROM %s LIMIT 1;", tablas[i]);
        sqlite3_stmt *stmt = NULL;
        int hay = 0;
        if (sqlite3_prepare_v2(conn, sql, -1, &stmt, NULL) == SQLITE_OK)
        {
            hay = sqlite3_step(stmt) == SQLITE_ROW;
        }
        sqlite3_finalize(stmt);
        if (hay)
        {
            return 1;
        }
    }
    return 0;
}

static int mismo_dia(time_t a, time_t b)
{
    struct tm ta;
    struct tm tb;
    if (localtime_s(&ta, &a) != 0 || localtime_s(&tb, &b) != 0)
    {
        return 1; /* ante la duda no rota */
    }
    return ta.tm_year == tb.tm_year && ta.tm_yday == tb.tm_yday;
}

enum
{
    BACKUP_HISTORIAL_MAX = 7
};

/* Si la copia de inicio es de otro dia, la pasa a Historial\<base>.1.db y corre
 * las anteriores (.1 -> .2 ... hasta .7, que se descarta). Asi quedan los
 * ultimos 7 dias distintos en que se abrio la app, aunque haya dias sin abrirla. */
static void rotar_historial_backup(const char *dir, const char *nombre, const char *ultimo)
{
    struct stat st;
    if (stat(ultimo, &st) != 0 || mismo_dia(st.st_mtime, time(NULL)))
    {
        return;
    }

    char hist_dir[1024];
    app_build_path(hist_dir, sizeof(hist_dir), dir, "Historial");
    if (!asegurar_directorio(hist_dir, "Historial"))
    {
        return;
    }

    char base[260] = {0};
    strncpy_s(base, sizeof(base), nombre, _TRUNCATE);
    char *ext = strrchr(base, '.');
    if (ext)
    {
        *ext = '\0';
    }

    char origen[1100];
    char destino[1100];
    for (int i = BACKUP_HISTORIAL_MAX; i >= 1; i--)
    {
        char archivo[300];
        snprintf(archivo, sizeof(archivo), "%s.%d.db", base, i);
        app_build_path(destino, sizeof(destino), hist_dir, archivo);
        remove(destino); /* rename no pisa un destino existente en Windows */
        if (i == 1)
        {
            strncpy_s(origen, sizeof(origen), ultimo, _TRUNCATE);
        }
        else
        {
            snprintf(archivo, sizeof(archivo), "%s.%d.db", base, i - 1);
            app_build_path(origen, sizeof(origen), hist_dir, archivo);
        }
        rename(origen, destino);
    }
    app_log_write("INFO", "BACKUP", "Historial de backups rotado");
}

/* Copia la base completa a Documentos\MiFutbolC\Backups\<nombre de la base>,
 * sobrescribiendo la anterior, por si el usuario desinstala la app y pierde
 * AppData. No interrumpe el inicio si falla. */
static void backup_al_iniciar(void)
{
    if (!db_tiene_datos_usuario(db))
    {
        app_log_write("INFO", "BACKUP", "Backup de inicio omitido: la base no tiene datos");
        return;
    }

    const char *dir = get_backups_dir();
    char nombre[260] = {0};
    if (!dir || !app_get_file_name_from_path(DB_PATH, nombre, sizeof(nombre)))
    {
        app_log_write("ERROR", "BACKUP", "Backup de inicio: no se pudo resolver la ruta");
        return;
    }

    char dest[1024];
    app_build_path(dest, sizeof(dest), dir, nombre);
    rotar_historial_backup(dir, nombre, dest);

    int rc = db_backup_a_archivo(dest);
    if (rc == SQLITE_OK)
    {
        snprintf(log_buf_, sizeof(log_buf_), "Backup de inicio guardado en %.990s", dest);
        app_log_write("INFO", "BACKUP", log_buf_);
    }
    else
    {
        snprintf(log_buf_, sizeof(log_buf_), "Backup de inicio fallo rc=%d (%.200s): %.700s", rc,
                 sqlite3_errstr(rc), dest);
        app_log_write("ERROR", "BACKUP", log_buf_);
    }
}

int db_backup_inicio_para_restaurar(char *ruta, size_t tam, int *partidos)
{
    if (!db || !ruta || tam == 0 || db_tiene_datos_usuario(db))
    {
        return 0;
    }

    const char *dir = get_backups_dir();
    char nombre[260] = {0};
    if (!dir || !app_get_file_name_from_path(DB_PATH, nombre, sizeof(nombre)))
    {
        return 0;
    }
    app_build_path(ruta, tam, dir, nombre);

    sqlite3 *copia = NULL;
    int ok = sqlite3_open_v2(ruta, &copia, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK &&
             db_tiene_datos_usuario(copia);
    if (ok && partidos)
    {
        sqlite3_stmt *stmt = NULL;
        *partidos = 0;
        if (sqlite3_prepare_v2(copia, "SELECT COUNT(*) FROM partido;", -1, &stmt, NULL) ==
                SQLITE_OK &&
                sqlite3_step(stmt) == SQLITE_ROW)
        {
            *partidos = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    sqlite3_close(copia);
    return ok;
}

int db_get_image_path_by_id(const char *table_name, int id, char *ruta, size_t size)
{
    if (!table_name || table_name[0] == '\0' || !ruta || size == 0 || id <= 0)
    {
        return 0;
    }

    for (size_t i = 0; table_name[i] != '\0'; i++)
    {
        unsigned char signo = (unsigned char)table_name[i];
        if (!(isalnum(signo) || signo == '_'))
        {
            return 0;
        }
    }

    char sql[256] = {0};
    snprintf(sql, sizeof(sql), "SELECT imagen_ruta FROM %s WHERE id=?", table_name);

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, id);

    int flag = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const unsigned char *valor = sqlite3_column_text(stmt, 0);
        if (valor && valor[0] != '\0' && strncpy_s(ruta, size, (const char *)valor, _TRUNCATE) == 0)
        {
            flag = 1;
        }
    }

    sqlite3_finalize(stmt);
    return flag;
}

int db_resolve_image_absolute_path(const char *ruta_db, char *ruta_absoluta, size_t size)
{
    if (!ruta_db || ruta_db[0] == '\0' || !ruta_absoluta || size == 0)
    {
        return 0;
    }

    char nombre_archivo[260] = {0};
    if (!app_get_file_name_from_path(ruta_db, nombre_archivo, sizeof(nombre_archivo)))
    {
        return 0;
    }

    const char *images_dir = get_images_dir();
    if (!images_dir)
    {
        return 0;
    }

    app_build_path(ruta_absoluta, size, images_dir, nombre_archivo);

    FILE *file = app_fopen(ruta_absoluta, "rb");
    if (!file)
    {
        /* Imagenes guardadas antes de pasar a Documentos (solo lectura). */
        app_build_path(ruta_absoluta, size, "." DB_PATH_SEP "Imagenes", nombre_archivo);
        file = app_fopen(ruta_absoluta, "rb");
    }
    if (!file)
    {
        return 0;
    }
    fclose(file);

    return 1;
}

enum
{
    BACKUP_API_MAX_REINTENTOS = 50,
    BACKUP_API_ESPERA_MS = 100
};

/* Copia la base 'main' de origen sobre la 'main' de destino con la API de
 * backup de SQLite. La conexion origen lee su WAL, asi que la copia incluye
 * las escrituras recientes, y el destino se escribe en una transaccion: si
 * algo falla, queda como estaba. Devuelve un codigo SQLite. */
static int copiar_bd_con_backup_api(sqlite3 *destino, sqlite3 *origen)
{
    sqlite3_backup *backup = sqlite3_backup_init(destino, "main", origen, "main");
    if (!backup)
    {
        int rc = sqlite3_errcode(destino);
        return (rc != SQLITE_OK) ? rc : SQLITE_ERROR;
    }

    int step_rc = sqlite3_backup_step(backup, -1);
    int reintentos = 0;
    while ((step_rc == SQLITE_BUSY || step_rc == SQLITE_LOCKED) &&
            reintentos < BACKUP_API_MAX_REINTENTOS)
    {
        reintentos++;
        sqlite3_sleep(BACKUP_API_ESPERA_MS);
        step_rc = sqlite3_backup_step(backup, -1);
    }

    int finish_rc = sqlite3_backup_finish(backup);
    return (step_rc == SQLITE_DONE) ? finish_rc : step_rc;
}

/* SQLITE_OK si existe y SQLITE_ERROR si no: la base de usuarios, o una sin
 * sincronizacion, no la tiene. */
static int buscar_tabla_sync(sqlite3 *conn)
{
    return sqlite3_table_column_metadata(conn, "main", "sync_config", "clave", NULL, NULL, NULL,
                                         NULL, NULL);
}

/* El token de sincronizacion abre la cuenta: no viaja en backups ni en la base
 * exportada. DELETE FROM sin WHERE, con secure_delete, pone en cero la pagina
 * entera: tambien borra lo que quedo de tokens anteriores. */
static int quitar_sesion_sync(sqlite3 *origen, sqlite3 *copia)
{
    int rc = buscar_tabla_sync(origen);
    if (rc != SQLITE_OK)
    {
        return rc == SQLITE_ERROR ? SQLITE_OK : rc;
    }
    sqlite3_stmt *stmt = NULL;
    rc = sqlite3_prepare_v2(origen, "SELECT 1 FROM sync_config WHERE clave = 'token'", -1, &stmt, NULL);
    if (rc != SQLITE_OK)
    {
        return rc;
    }
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_ROW)
    {
        return rc == SQLITE_DONE ? SQLITE_OK : rc;
    }
    return sqlite3_exec(copia,
                        "PRAGMA secure_delete = ON;"
                        "PRAGMA temp_store = MEMORY;"
                        "BEGIN;"
                        "CREATE TEMP TABLE resto AS SELECT * FROM main.sync_config WHERE clave <> 'token';"
                        "DELETE FROM main.sync_config;"
                        "INSERT INTO main.sync_config SELECT * FROM temp.resto;"
                        "COMMIT;",
                        NULL, NULL, NULL);
}

static int copiar_a_ruta(sqlite3 *origen, const char *path)
{
    sqlite3 *dest_db = NULL;
    int rc = sqlite3_open(path, &dest_db);
    if (rc == SQLITE_OK)
    {
        rc = copiar_bd_con_backup_api(dest_db, origen);
    }
    if (rc == SQLITE_OK)
    {
        rc = quitar_sesion_sync(origen, dest_db);
    }
    sqlite3_close(dest_db);
    return rc;
}

/* Rutas en UTF-8, igual que las interpreta sqlite3_open. */
static int renombrar_reemplazando(const char *origen, const char *destino)
{
#ifdef _WIN32
    wchar_t origen_w[1200];
    wchar_t destino_w[1200];
    if (!MultiByteToWideChar(CP_UTF8, 0, origen, -1, origen_w, 1200) ||
            !MultiByteToWideChar(CP_UTF8, 0, destino, -1, destino_w, 1200))
    {
        return 0;
    }
    return MoveFileExW(origen_w, destino_w, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(origen, destino) == 0;
#endif
}

static void borrar_con_sufijo(sqlite3_vfs *vfs, const char *path, const char *sufijo)
{
    char aux[1200];
    int n = snprintf(aux, sizeof(aux), "%s%s", path, sufijo);
    if (n > 0 && (size_t)n < sizeof(aux))
    {
        vfs->xDelete(vfs, aux, 0);
    }
}

/* Un journal o WAL viejo se aplicaria sobre la base nueva del mismo nombre. */
static void borrar_auxiliares(sqlite3_vfs *vfs, const char *path)
{
    borrar_con_sufijo(vfs, path, "-journal");
    borrar_con_sufijo(vfs, path, "-wal");
    borrar_con_sufijo(vfs, path, "-shm");
}

/* Escribe un temporal y lo renombra: es mas rapido que pisar la copia anterior
 * y, si se corta a mitad de camino, esa copia queda intacta. */
int db_backup_de(sqlite3 *origen, const char *dest_path)
{
    char tmp[1100];
    sqlite3_vfs *vfs = sqlite3_vfs_find(NULL);
    if (!origen || !vfs || !dest_path || dest_path[0] == '\0')
    {
        return SQLITE_MISUSE;
    }
    int n = snprintf(tmp, sizeof(tmp), "%s.tmp", dest_path);
    if ((size_t)n >= sizeof(tmp))
    {
        return SQLITE_CANTOPEN;
    }

    borrar_con_sufijo(vfs, tmp, "");
    borrar_auxiliares(vfs, tmp);
    int rc = copiar_a_ruta(origen, tmp);
    if (rc == SQLITE_OK)
    {
        borrar_auxiliares(vfs, dest_path);
        if (renombrar_reemplazando(tmp, dest_path))
        {
            return SQLITE_OK;
        }
        /* Otro programa (OneDrive, antivirus) tiene abierta la copia anterior.
         * shortcut: este camino pisa la copia anterior; reintentar el renombrado
         * si aparece seguido en la practica. */
        rc = copiar_a_ruta(origen, dest_path);
    }
    borrar_con_sufijo(vfs, tmp, "");
    borrar_auxiliares(vfs, tmp);
    return rc;
}

int db_backup_a_archivo(const char *dest_path)
{
    if (db)
    {
        return db_backup_de(db, dest_path);
    }
    sqlite3 *origen = NULL;
    int rc = sqlite3_open_v2(DB_PATH, &origen, SQLITE_OPEN_READWRITE, NULL);
    if (rc == SQLITE_OK)
    {
        rc = db_backup_de(origen, dest_path);
    }
    sqlite3_close(origen);
    return rc;
}

/* PRAGMA quick_check sobre `conn`. Devuelve 1 si el resultado es "ok" y deja
 * en `detalle` el primer resultado o el error. */
static int verificar_integridad_conexion(sqlite3 *conn, char *detalle, size_t detalle_size)
{
    sqlite3_stmt *stmt = NULL;
    int ok = 0;

    if (sqlite3_prepare_v2(conn, "PRAGMA quick_check;", -1, &stmt, NULL) != SQLITE_OK)
    {
        snprintf(detalle, detalle_size, "%s", sqlite3_errmsg(conn));
        return 0;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *resultado = (const char *)sqlite3_column_text(stmt, 0);
        ok = resultado && strcmp(resultado, "ok") == 0;
        snprintf(detalle, detalle_size, "%s", resultado ? resultado : "(sin resultado)");
    }
    else
    {
        snprintf(detalle, detalle_size, "%s", sqlite3_errmsg(conn));
    }

    sqlite3_finalize(stmt);
    return ok;
}

/* Una base vacia (archivo de 0 bytes) pasa quick_check: se exige la tabla
 * principal para no reemplazar los datos por una base sin nada. */
static int conexion_tiene_tabla_partido(sqlite3 *conn)
{
    sqlite3_stmt *stmt = NULL;
    int existe = 0;
    if (sqlite3_prepare_v2(conn,
                           "SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = 'partido';",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    existe = sqlite3_step(stmt) == SQLITE_ROW;
    sqlite3_finalize(stmt);
    return existe;
}

/* Abre el origen y lo valida antes de tocar la base actual. NULL si no sirve. */
static sqlite3 *abrir_origen_valido(const char *source_path, char *detalle, size_t detalle_size,
                                    DbRestaurarResultado *motivo)
{
    *motivo = DB_RESTAURAR_ORIGEN_NO_ABRE;
    if (!source_path || source_path[0] == '\0')
    {
        snprintf(detalle, detalle_size, "Ruta de origen vacia");
        return NULL;
    }

    /* El origen se abre solo lectura: no se modifica ni se crea si no existe. */
    sqlite3 *origen = NULL;
    if (sqlite3_open_v2(source_path, &origen, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK)
    {
        snprintf(detalle, detalle_size, "%s", origen ? sqlite3_errmsg(origen) : "sin memoria");
        sqlite3_close(origen);
        return NULL;
    }

    *motivo = DB_RESTAURAR_ORIGEN_INVALIDO;
    if (!verificar_integridad_conexion(origen, detalle, detalle_size))
    {
        sqlite3_close(origen);
        return NULL;
    }
    if (!conexion_tiene_tabla_partido(origen))
    {
        snprintf(detalle, detalle_size, "El origen no tiene la tabla partido");
        sqlite3_close(origen);
        return NULL;
    }
    return origen;
}

/* El archivo puede traer la sesion de otra persona. La abierta sigue solo si es de
 * la misma cuenta y de los mismos servidores: el token se envia a esas direcciones. */
static int dejar_solo_la_sesion_propia(int hay_sesion)
{
    int rc = buscar_tabla_sync(db);
    if (rc == SQLITE_OK)
    {
        rc = sqlite3_exec(db, "DELETE FROM main.sync_config WHERE clave = 'token'", NULL, NULL, NULL);
        if (rc == SQLITE_OK && hay_sesion)
        {
            rc = sqlite3_exec(db, "INSERT INTO main.sync_config SELECT * FROM temp.sesion"
                              " WHERE clave = 'token'"
                              " AND EXISTS (SELECT 1 FROM temp.sesion s JOIN main.sync_config c"
                              " ON c.clave = s.clave AND c.valor = s.valor WHERE s.clave = 'user_id')"
                              " AND NOT EXISTS (SELECT clave, valor FROM main.sync_config"
                              " WHERE clave IN ('url_local', 'url_remota') AND valor <> ''"
                              " EXCEPT SELECT clave, valor FROM temp.sesion)",
                              NULL, NULL, NULL);
        }
    }
    else if (rc == SQLITE_ERROR)
    {
        rc = SQLITE_OK;
    }
    sqlite3_exec(db, "DROP TABLE IF EXISTS temp.sesion", NULL, NULL, NULL);
    return rc == SQLITE_OK;
}

DbRestaurarResultado db_restaurar_desde_archivo(const char *source_path, char *detalle,
        size_t detalle_size)
{
    char detalle_local[256] = {0};
    if (!detalle || detalle_size == 0)
    {
        detalle = detalle_local;
        detalle_size = sizeof(detalle_local);
    }
    detalle[0] = '\0';

    if (!db)
    {
        snprintf(detalle, detalle_size, "No hay conexion abierta");
        return DB_RESTAURAR_SIN_CONEXION;
    }
    DbRestaurarResultado motivo;
    sqlite3 *origen = abrir_origen_valido(source_path, detalle, detalle_size, &motivo);
    if (!origen)
    {
        return motivo;
    }

    int hay_sesion = buscar_tabla_sync(db) == SQLITE_OK &&
                     sqlite3_exec(db, "DROP TABLE IF EXISTS temp.sesion;"
                                  "CREATE TEMP TABLE sesion AS SELECT * FROM main.sync_config"
                                  " WHERE clave IN ('token', 'user_id', 'url_local', 'url_remota')"
                                  " AND valor <> '';", NULL, NULL, NULL) == SQLITE_OK;

    int rc = copiar_bd_con_backup_api(db, origen);
    if (rc == SQLITE_READONLY)
    {
        /* En WAL, SQLite no puede cambiar el tamano de pagina del destino: si
         * el origen usa otro, se pasa a journal DELETE para la copia y despues
         * se vuelve a WAL. */
        sqlite3_exec(db, "PRAGMA journal_mode = DELETE;", NULL, NULL, NULL);
        rc = copiar_bd_con_backup_api(db, origen);
        sqlite3_exec(db, "PRAGMA journal_mode = WAL;", NULL, NULL, NULL);
    }
    sqlite3_close(origen);

    if (rc != SQLITE_OK)
    {
        snprintf(detalle, detalle_size, "SQLite backup rc=%d (%s)", rc, sqlite3_errstr(rc));
        return DB_RESTAURAR_FALLO_COPIA;
    }

    if (!verificar_integridad_conexion(db, detalle, detalle_size))
    {
        return DB_RESTAURAR_FALLO_COPIA;
    }

    if (!dejar_solo_la_sesion_propia(hay_sesion))
    {
        return DB_RESTAURAR_FALLO_MIGRACION;
    }

    /* Una base restaurada puede venir con un esquema mas viejo. */
    if (!aplicar_esquema_y_migraciones())
    {
        snprintf(detalle, detalle_size, "Fallo al aplicar migraciones sobre la base restaurada");
        return DB_RESTAURAR_FALLO_MIGRACION;
    }

    return DB_RESTAURAR_OK;
}

void exportar_base_datos(void)
{
    app_log_write("INFO", "EXPORT", "Inicio de exportacion de base de datos");

    const char *dest_path = get_export_path("mifutbol.db");
    if (!dest_path)
    {
        LOG_ERROR_MSG("EXPORT",
                      "Error: No se pudo obtener la ruta de destino para exportar "
                      "la base de datos.",
                      "No se pudo obtener ruta de destino para exportacion");
        pause_console();
        return;
    }

    int final_rc = db_backup_a_archivo(dest_path);
    if (final_rc != SQLITE_OK)
    {
        ui_error("Error exportando base de datos (SQLite backup): %s\n", sqlite3_errstr(final_rc));
        snprintf(log_buf_, sizeof(log_buf_), "Error SQLite backup final_rc=%d (%s)", final_rc,
                 sqlite3_errstr(final_rc));
        app_log_write("ERROR", "EXPORT", log_buf_);
        pause_console();
        return;
    }

    printf("Base de datos exportada a:\n%s\n", dest_path);
    snprintf(log_buf_, sizeof(log_buf_), "Exportacion finalizada (SQLite backup): %.982s",
             dest_path);
    app_log_write("INFO", "EXPORT", log_buf_);
    pause_console();
}

/* Resuelve y crea la carpeta Backups dentro del directorio de exportacion. */
static int preparar_directorio_backup(char *backup_dir, size_t tam)
{
    const char *export_dir = get_export_dir();
    if (!export_dir)
    {
        LOG_ERROR_MSG("BACKUP", get_text("backup_failed"),
                      "No se pudo resolver directorio de exportacion");
        return 0;
    }

    strcpy_s(backup_dir, tam, export_dir);
    strcat_s(backup_dir, tam, DB_PATH_SEP "Backups");

    if (!asegurar_directorio(backup_dir, "Backups"))
    {
        LOG_ERROR_CONSOLE_MSG_LOG_FMT("BACKUP", get_text("backup_failed"),
                                      "No se pudo crear/acceder a directorio de backups: %.972s",
                                      backup_dir);
        return 0;
    }
    return 1;
}

/* Arma "<dir>/mifutbol_backup_[<motivo>_]<timestamp>.db" en @p dest_path. */
static int construir_ruta_backup(char *dest_path, size_t tam, const char *backup_dir,
                                 const char *motivo)
{
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));

    const char *prefix = "mifutbol_backup_";
    const char *ext = ".db";
    char motivo_safe[64] = {0};

    if (motivo && motivo[0] != '\0')
    {
        strncpy_s(motivo_safe, sizeof(motivo_safe), motivo, sizeof(motivo_safe) - 1);
        sanitize_filename_token(motivo_safe);
    }

    size_t used = 0;
    dest_path[0] = '\0';

    if (!append_str(dest_path, &used, tam, backup_dir) ||
            !append_str(dest_path, &used, tam, DB_PATH_SEP) ||
            !append_str(dest_path, &used, tam, prefix))
    {
        LOG_ERROR_MSG("BACKUP", get_text("backup_failed"),
                      "No se pudo construir ruta base de backup");
        return 0;
    }

    if (motivo_safe[0] != '\0' && (!append_str(dest_path, &used, tam, motivo_safe) ||
                                   !append_str(dest_path, &used, tam, "_")))
    {
        LOG_ERROR_MSG("BACKUP", get_text("backup_failed"),
                      "No se pudo agregar motivo a ruta de backup");
        return 0;
    }

    if (!append_str(dest_path, &used, tam, timestamp) ||
            !append_str(dest_path, &used, tam, ext))
    {
        LOG_ERROR_MSG("BACKUP", get_text("backup_failed"),
                      "No se pudo completar nombre de archivo backup");
        return 0;
    }
    return 1;
}

static int copiar_base_a_backup(const char *dest_path)
{
    int rc = db_backup_a_archivo(dest_path);
    if (rc != SQLITE_OK)
    {
        snprintf(log_buf_, sizeof(log_buf_), "Error SQLite backup automatico rc=%d (%s)", rc,
                 sqlite3_errstr(rc));
        app_log_write("ERROR", "BACKUP", log_buf_);
        return 0;
    }
    return 1;
}

int backup_base_datos_automatico(const char *motivo)
{
    snprintf(log_buf_, sizeof(log_buf_), "Inicio de backup automatico. Motivo: %s",
             (motivo && motivo[0] != '\0') ? motivo : "sin_motivo");
    app_log_write("INFO", "BACKUP", log_buf_);

    const char *source_path = DB_PATH;
    char backup_dir[1024];
    char dest_path[1024];

    if (!preparar_directorio_backup(backup_dir, sizeof(backup_dir)) ||
            !construir_ruta_backup(dest_path, sizeof(dest_path), backup_dir, motivo))
    {
        return 0;
    }

    if (!copiar_base_a_backup(dest_path))
    {
        LOG_ERROR_CONSOLE_MSG_LOG_FMT("BACKUP", get_text("backup_failed"),
                                      "Fallo copia de backup desde %.470s hacia %.470s",
                                      source_path, dest_path);
        return 0;
    }

    printf("%s\n%s\n", get_text("backup_created"), dest_path);
    snprintf(log_buf_, sizeof(log_buf_), "Backup automatico completado: %.992s", dest_path);
    app_log_write("INFO", "BACKUP", log_buf_);
    return 1;
}

void importar_base_datos(void)
{
    app_log_write("INFO", "IMPORT", "Inicio de importacion de base de datos");

    const char *import_dir = get_import_dir();
    if (!import_dir)
    {
        LOG_ERROR_MSG("IMPORT", "Error obteniendo directorio de importaciones",
                      "No se pudo obtener directorio de importaciones");
        return;
    }

    char source_path[1024];
    strcpy_s(source_path, sizeof(source_path), import_dir);
    strcat_s(source_path, sizeof(source_path), DB_PATH_SEP "mifutbol.db");

    const char *dest_path = DB_PATH;

    if (db)
    {
        /* Con la conexion abierta no se pisa el archivo (al cerrar, SQLite
         * volcaria el WAL viejo encima): se restaura con la API de backup
         * sobre la conexion, que valida el origen antes de tocar nada. */
        FILE *probe = app_fopen(source_path, "rb");
        if (!probe)
        {
            LOG_ERROR_CONSOLE_LOG_FMT("IMPORT",
                                      "Error: No se encontro el archivo a importar en:\n%s",
                                      "No se encontro archivo de importacion: %.983s", source_path);
            return;
        }
        fclose(probe);

        char detalle[256];
        DbRestaurarResultado res =
            db_restaurar_desde_archivo(source_path, detalle, sizeof(detalle));
        if (res != DB_RESTAURAR_OK && res != DB_RESTAURAR_FALLO_MIGRACION)
        {
            ui_error("Error: No se pudo importar la base de datos (%s).\n", detalle);
            printf("La base de datos actual no fue modificada.\n");
            snprintf(log_buf_, sizeof(log_buf_), "Importacion rechazada (%d): %.900s", (int)res,
                     detalle);
            app_log_write("ERROR", "IMPORT", log_buf_);
            return;
        }
        if (res == DB_RESTAURAR_FALLO_MIGRACION)
        {
            snprintf(log_buf_, sizeof(log_buf_), "Importacion con migraciones pendientes: %.900s",
                     detalle);
            app_log_write("WARN", "IMPORT", log_buf_);
        }
    }
    else
    {
        // Sin conexion abierta se puede copiar el archivo directamente.
        CopyResult result = copiar_archivo(source_path, dest_path);
        if (result != COPY_OK)
        {
            if (result == COPY_SRC_ERROR)
            {
                LOG_ERROR_CONSOLE_LOG_FMT(
                    "IMPORT", "Error: No se encontro el archivo a importar en:\n%s",
                    "No se encontro archivo de importacion: %.983s", source_path);
            }
            else
            {
                LOG_ERROR_CONSOLE_LOG_FMT(
                    "IMPORT", "Error: No se pudo abrir la base de datos destino:\n%s",
                    "No se pudo abrir DB destino para importar: %.977s", dest_path);
            }
            return;
        }
    }

    ui_exito("Base de datos importada correctamente.\n");
    printf("Origen: %s\n", source_path);
    printf("Destino: %s\n", dest_path);
    printf("Reinicia la aplicacion para usar la nueva base.\n");

    snprintf(log_buf_, sizeof(log_buf_), "Importacion completada. Origen: %.470s | Destino: %.470s",
             source_path, dest_path);
    app_log_write("INFO", "IMPORT", log_buf_);

    pause_console();
}
