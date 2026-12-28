/* Usuarios locales: registro, inicio de sesion, contrasenas y menu de usuario. */
#include "usuarios.h"
#include "db.h"
#include "menu.h"
#include "pbkdf2_sha256.h"
#include "random_utils.h"
#include "undo.h"
#include "compat_port.h"
#include "utils.h"
#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(path) _mkdir(path)
#else
#include <sys/stat.h>
#define MKDIR(path) mkdir(path, 0700)
#endif

static uint64_t auth_fnv1a64_update(uint64_t hash, const unsigned char *data, size_t len)
{
    const uint64_t prime = 1099511628211ULL;
    for (size_t i = 0; i < len; i++)
    {
        hash ^= (uint64_t)data[i];
        hash *= prime;
    }
    return hash;
}

static uint64_t auth_fnv1a64_string(const char *text)
{
    const uint64_t offset_basis = 14695981039346656037ULL;
    if (!text)
    {
        return offset_basis;
    }
    return auth_fnv1a64_update(offset_basis, (const unsigned char *)text, strlen_s(text, SIZE_MAX));
}

int auth_generate_salt_hex(char *salt_out, size_t out_size)
{
    static const char hex[] = "0123456789abcdef";
    unsigned char salt[16];

    if (!salt_out || out_size < 33)
    {
        if (salt_out && out_size > 0)
        {
            salt_out[0] = '\0';
        }
        return 0;
    }

    /* Una sal de reloj y hora es predecible y se repite: mejor no guardar. */
    if (secure_random_bytes(salt, sizeof(salt)) != 0)
    {
        salt_out[0] = '\0';
        return 0;
    }

    for (int i = 0; i < 16; i++)
    {
        salt_out[(size_t)i * 2] = hex[(salt[i] >> 4) & 0x0F];
        salt_out[(size_t)i * 2 + 1] = hex[salt[i] & 0x0F];
    }
    salt_out[32] = '\0';
    return 1;
}

/* OWASP (2023) pide 600.000 iteraciones para PBKDF2-HMAC-SHA256. Va guardado en
 * cada hash, asi que se puede subir sin romper los hashes existentes. */
static constexpr unsigned long AUTH_PBKDF2_ITERACIONES = 600000;
static constexpr unsigned long AUTH_PBKDF2_ITERACIONES_MAX = 10000000;
#define AUTH_PREFIJO_PBKDF2 "pbkdf2-sha256$"

/* El hash mas largo ("pbkdf2-sha256$" + 8 digitos + "$" + 64 hex + NUL) tiene
 * que entrar en AUTH_HASH_SIZE: si no, recien al guardar quedaria vacio y la
 * contrasena no se podria verificar. */
static_assert(AUTH_PBKDF2_ITERACIONES <= AUTH_PBKDF2_ITERACIONES_MAX);
static_assert(AUTH_PBKDF2_ITERACIONES_MAX < 100000000UL);
static_assert(sizeof(AUTH_PREFIJO_PBKDF2) - 1 + 8 + 1 + 2 * SHA256_DIGEST_LEN + 1 <=
              AUTH_HASH_SIZE);

/* Hash de las versiones anteriores (dos pasadas de FNV-1a): solo para verificar
 * contrasenas guardadas antes de PBKDF2 y migrarlas. */
static void auth_legacy_fnv_hash(const char *plain_password, const char *salt_hex,
                                 char *hash_out, size_t out_size)
{
    char round_input[512];
    uint64_t h1;
    uint64_t h2;

    snprintf(round_input, sizeof(round_input), "%s:%s", salt_hex, plain_password);
    h1 = auth_fnv1a64_string(round_input);
    snprintf(round_input, sizeof(round_input), "%s:%016" PRIx64 ":%s", plain_password, h1,
             salt_hex);
    h2 = auth_fnv1a64_string(round_input);
    secure_zero(round_input, sizeof(round_input));
    snprintf(hash_out, out_size, "%016" PRIx64, h2);
}

/* Escribe "pbkdf2-sha256$<iteraciones>$<64 hex>". Devuelve 0 si no entra. */
static int auth_pbkdf2_hash(const char *plain_password, const char *salt_hex,
                            unsigned long iteraciones, char *hash_out, size_t out_size)
{
    unsigned char derivada[SHA256_DIGEST_LEN];
    int ok = pbkdf2_hmac_sha256((const unsigned char *)plain_password, strlen(plain_password),
                                (const unsigned char *)salt_hex, strlen(salt_hex), iteraciones,
                                derivada, sizeof(derivada));
    int escrito = ok ? snprintf(hash_out, out_size, AUTH_PREFIJO_PBKDF2 "%lu$", iteraciones) : -1;

    if (escrito < 0 || (size_t)escrito + sizeof(derivada) * 2 >= out_size)
    {
        secure_zero(derivada, sizeof(derivada));
        hash_out[0] = '\0';
        return 0;
    }
    for (size_t i = 0; i < sizeof(derivada); i++)
    {
        snprintf(hash_out + escrito + i * 2, 3, "%02x", derivada[i]);
    }
    secure_zero(derivada, sizeof(derivada));
    return 1;
}

/* Compara sin cortar en el primer byte distinto, para no filtrar por tiempo
 * cuantos caracteres del hash coinciden. */
static int auth_iguales_tiempo_constante(const char *a, const char *b)
{
    size_t largo_a = strlen(a);
    size_t largo_b = strlen(b);
    size_t comun = largo_a < largo_b ? largo_a : largo_b;
    unsigned char diferencia = (unsigned char)(largo_a != largo_b);

    for (size_t i = 0; i < comun; i++)
    {
        diferencia |= (unsigned char)(a[i] ^ b[i]);
    }
    return diferencia == 0;
}

void auth_build_password_hash(const char *plain_password, const char *salt_hex, char *hash_out,
                              size_t out_size)
{
    if (!hash_out || out_size == 0)
    {
        return;
    }
    hash_out[0] = '\0';
    if (plain_password && salt_hex)
    {
        auth_pbkdf2_hash(plain_password, salt_hex, AUTH_PBKDF2_ITERACIONES, hash_out, out_size);
    }
}

int auth_password_matches(const char *plain_password, const char *salt_hex,
                          const char *stored_hash, int *rehash)
{
    char calculado[AUTH_HASH_SIZE];
    size_t largo_prefijo = strlen(AUTH_PREFIJO_PBKDF2);
    int ok = 0;
    int viejo = 1;

    if (rehash)
    {
        *rehash = 0;
    }
    if (!plain_password || !salt_hex || !stored_hash || stored_hash[0] == '\0')
    {
        return 0;
    }

    if (strncmp(stored_hash, AUTH_PREFIJO_PBKDF2, largo_prefijo) == 0)
    {
        const char *numero = stored_hash + largo_prefijo;
        char *fin = NULL;
        errno = 0;
        unsigned long iteraciones = isdigit((unsigned char)numero[0])
                                    ? strtoul(numero, &fin, 10)
                                    : 0;
        /* El tope evita que una base modificada a mano cuelgue el login. */
        if (iteraciones == 0 || errno == ERANGE || *fin != '$' ||
                iteraciones > AUTH_PBKDF2_ITERACIONES_MAX)
        {
            return 0;
        }
        ok = auth_pbkdf2_hash(plain_password, salt_hex, iteraciones, calculado,
                              sizeof(calculado)) &&
             auth_iguales_tiempo_constante(calculado, stored_hash);
        viejo = iteraciones < AUTH_PBKDF2_ITERACIONES;
    }
    else
    {
        auth_legacy_fnv_hash(plain_password, salt_hex, calculado, sizeof(calculado));
        ok = auth_iguales_tiempo_constante(calculado, stored_hash);
    }

    secure_zero(calculado, sizeof(calculado));
    if (ok && rehash)
    {
        *rehash = viejo;
    }
    return ok;
}

static int auth_username_exists(sqlite3 *auth_db, const char *username);
static int auth_upsert_user(sqlite3 *auth_db, const char *username, const char *plain_password);

static int app_build_local_appdata_path([[maybe_unused]] char *dest,
                                        [[maybe_unused]] size_t size,
                                        [[maybe_unused]] const char *suffix)
{
#ifdef _WIN32
    char local_app_data[1024] = {0};
    if (!dest || size == 0 || !suffix)
    {
        return 0;
    }

    if (!utils_get_env_var_copy("LOCALAPPDATA", local_app_data, sizeof(local_app_data)))
    {
        return 0;
    }

    if (strcpy_s(dest, size, local_app_data) != 0)
    {
        return 0;
    }
    if (strcat_s(dest, size, "\\MiFutbolC") != 0)
    {
        return 0;
    }

    if (suffix[0] != '\0')
    {
        if (strcat_s(dest, size, "\\") != 0)
        {
            return 0;
        }
        if (strcat_s(dest, size, suffix) != 0)
        {
            return 0;
        }
    }
    return 1;
#else
    return 0;
#endif
}

static void auth_get_db_path(char *path, size_t size)
{
#ifdef _WIN32
    char local_app_data[1024] = {0};
    if (utils_get_env_var_copy("LOCALAPPDATA", local_app_data, sizeof(local_app_data)) &&
            strcpy_s(path, size, local_app_data) == 0 &&
            strcat_s(path, size, "\\MiFutbolC\\data\\users.db") == 0)
    {
        return;
    }
#endif
    strcpy_s(path, size, "./data/users.db");
}

static void build_user_file_path(char *dest, size_t size, const char *base_dir,
                                 const char *username, const char *ext)
{
    char filename[128];
    snprintf(filename, sizeof(filename), "mifutbol_%s%s", username, ext);
    app_build_path(dest, size, base_dir, filename);
}

static void auth_get_user_data_paths(const char *username, char *db_path, size_t db_size,
                                     char *log_path, size_t log_size)
{
    const char *safe_username = username ? username : "";
    char data_dir[1024] = {0};
    int found = 0;

#ifdef _WIN32
    found = app_build_local_appdata_path(data_dir, sizeof(data_dir), "data");
#endif
    if (!found)
    {
        strcpy_s(data_dir, sizeof(data_dir), "./data");
        found = 1;
    }

    if (found)
    {
        build_user_file_path(db_path, db_size, data_dir, safe_username, ".db");
        build_user_file_path(log_path, log_size, data_dir, safe_username, ".log");
        return;
    }

    db_path[0] = '\0';
    log_path[0] = '\0';
}

static int auth_ensure_parent_dirs(void)
{
#ifdef _WIN32
    char base_dir[1024];
    char data_dir[1024];

    if (app_build_local_appdata_path(base_dir, sizeof(base_dir), "") &&
            app_build_local_appdata_path(data_dir, sizeof(data_dir), "data"))
    {
        MKDIR(base_dir);
        MKDIR(data_dir);
        return 1;
    }
#endif
    MKDIR("./data");
    return 1;
}

static int auth_username_valido(const char *username)
{
    size_t len;

    if (!username)
    {
        return 0;
    }

    len = safe_strnlen(username, 128);
    if (len < 3 || len > 32)
    {
        return 0;
    }

    for (size_t i = 0; i < len; i++)
    {
        unsigned char c = (unsigned char)username[i];
        if (!(isalnum(c) || c == '_' || c == '-'))
        {
            return 0;
        }
    }

    return 1;
}

static int auth_open(sqlite3 **out_db)
{
    char path[1024];
    const char *schema = "CREATE TABLE IF NOT EXISTS local_users ("
                         " id INTEGER PRIMARY KEY AUTOINCREMENT,"
                         " username TEXT NOT NULL UNIQUE,"
                         " password_salt TEXT DEFAULT '',"
                         " password_hash TEXT DEFAULT '',"
                         " created_at TEXT DEFAULT CURRENT_TIMESTAMP);";

    if (!out_db)
    {
        return 0;
    }

    auth_ensure_parent_dirs();
    auth_get_db_path(path, sizeof(path));

    if (sqlite3_open(path, out_db) != SQLITE_OK)
    {
        return 0;
    }

    if (sqlite3_exec(*out_db, schema, NULL, NULL, NULL) != SQLITE_OK)
    {
        sqlite3_close(*out_db);
        *out_db = NULL;
        return 0;
    }

    return 1;
}

static int auth_user_count(sqlite3 *auth_db)
{
    sqlite3_stmt *stmt = NULL;
    int count = 0;

    if (!auth_db)
    {
        return 0;
    }

    if (sqlite3_prepare_v2(auth_db, "SELECT COUNT(*) FROM local_users;", -1, &stmt, NULL) ==
            SQLITE_OK)
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            count = sqlite3_column_int(stmt, 0);
        }
        db_stmt_release(stmt);
    }
    return count;
}

/* Copia del registro de usuarios junto a las de los partidos. Si se pierde, los
 * archivos de cada perfil siguen ahi pero nadie puede entrar. */
static void auth_ruta_respaldo(char *ruta, size_t tam)
{
    const char *dir = get_backups_dir();
    ruta[0] = '\0';
    if (dir)
    {
        app_build_path(ruta, tam, dir, "users.db");
    }
}

static void auth_respaldar(sqlite3 *auth_db)
{
    char ruta[1024];
    auth_ruta_respaldo(ruta, sizeof(ruta));
    if (db_backup_de(auth_db, ruta) != SQLITE_OK)
    {
        app_log_event("BACKUP", "No se pudo copiar el registro de usuarios");
    }
}

static void auth_ofrecer_respaldo(sqlite3 *auth_db)
{
    char ruta[1024];
    sqlite3 *copia = NULL;
    auth_ruta_respaldo(ruta, sizeof(ruta));
    int total = sqlite3_open_v2(ruta, &copia, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK
                ? auth_user_count(copia) : 0;
    if (total > 0)
    {
        ui_printf("\nNo hay usuarios locales, pero hay una copia con %d usuario(s).\n", total);
        if (confirmar("Recuperarlos"))
        {
            sqlite3_backup *paso = sqlite3_backup_init(auth_db, "main", copia, "main");
            if (paso)
            {
                sqlite3_backup_step(paso, -1);
            }
            if (paso && sqlite3_backup_finish(paso) == SQLITE_OK)
            {
                ui_exito("Usuarios recuperados.\n");
            }
            else
            {
                ui_error("No se pudieron recuperar: %s\n", sqlite3_errmsg(auth_db));
            }
        }
    }
    sqlite3_close(copia);
}

static int auth_file_exists(const char *path)
{
    FILE *f = NULL;
#ifdef _WIN32
    if (fopen_s(&f, path, "rb") != 0 || !f)
    {
        return 0;
    }
#else
    f = fopen(path, "rb");
    if (!f)
    {
        return 0;
    }
#endif
    fclose(f);
    return 1;
}

static void auth_normalizar_username_legado(const char *input, char *output, size_t out_size)
{
    size_t j = 0;

    if (!output || out_size == 0)
    {
        return;
    }

    output[0] = '\0';
    if (!input)
    {
        return;
    }

    const char *p = input;
    while (*p != '\0' && j + 1 < out_size)
    {
        unsigned char c = (unsigned char)*p;
        if (isalnum(c) || c == '_' || c == '-')
        {
            output[j++] = (char)c;
        }
        else
        {
            output[j++] = '_';
        }
        p++;
    }
    output[j] = '\0';

    if (j < 3)
    {
        strncpy_s(output, out_size, "usuario", out_size - 1);
    }
    if (j > 32)
    {
        output[32] = '\0';
    }
}

static int auth_legacy_open_if_exists(const char *legacy_db_path, sqlite3 **legacy_db)
{
    if (!legacy_db || !legacy_db_path || !auth_file_exists(legacy_db_path))
    {
        return 0;
    }

    if (sqlite3_open(legacy_db_path, legacy_db) != SQLITE_OK)
    {
        if (*legacy_db)
        {
            sqlite3_close(*legacy_db);
            *legacy_db = NULL;
        }
        return 0;
    }

    return 1;
}

static int auth_legacy_load_user_with_password(sqlite3 *legacy_db, char *username_raw,
        size_t username_size, char *salt, size_t salt_size,
        char *hash, size_t hash_size)
{
    sqlite3_stmt *stmt = NULL;
    int found = 0;

    if (sqlite3_prepare_v2(legacy_db,
                           "SELECT nombre, password_salt, password_hash FROM "
                           "usuario WHERE id = 1 LIMIT 1;",
                           -1, &stmt, NULL) == SQLITE_OK)
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            const char *nombre = (const char *)sqlite3_column_text(stmt, 0);
            const char *salt_db = (const char *)sqlite3_column_text(stmt, 1);
            const char *hash_db = (const char *)sqlite3_column_text(stmt, 2);
            strncpy_s(username_raw, username_size, nombre ? nombre : "", username_size - 1);
            strncpy_s(salt, salt_size, salt_db ? salt_db : "", salt_size - 1);
            strncpy_s(hash, hash_size, hash_db ? hash_db : "", hash_size - 1);
            found = 1;
        }
        db_stmt_release(stmt);
    }

    return found;
}

static int auth_legacy_load_fallback_user(sqlite3 *legacy_db, char *username_raw,
        size_t username_size)
{
    sqlite3_stmt *stmt = NULL;
    int found = 0;

    if (sqlite3_prepare_v2(legacy_db, "SELECT nombre FROM usuario LIMIT 1;", -1, &stmt, NULL) ==
            SQLITE_OK)
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            const char *nombre = (const char *)sqlite3_column_text(stmt, 0);
            strncpy_s(username_raw, username_size, nombre ? nombre : "", username_size - 1);
            found = 1;
        }
        db_stmt_release(stmt);
    }

    return found;
}

static int auth_insert_legacy_user(sqlite3 *auth_db, const char *username_norm, const char *salt,
                                   const char *hash)
{
    int inserted = 0;

    if (salt[0] != '\0' && hash[0] != '\0')
    {
        sqlite3_stmt *ins = NULL;
        if (sqlite3_prepare_v2(auth_db,
                               "INSERT INTO local_users(username, password_salt, "
                               "password_hash) VALUES(?, ?, ?);",
                               -1, &ins, NULL) == SQLITE_OK)
        {
            sqlite3_bind_text(ins, 1, username_norm, -1, SQLITE_STATIC);
            sqlite3_bind_text(ins, 2, salt, -1, SQLITE_STATIC);
            sqlite3_bind_text(ins, 3, hash, -1, SQLITE_STATIC);
            inserted = (sqlite3_step(ins) == SQLITE_DONE);
            db_stmt_release(ins);
        }
    }
    else
    {
        inserted = auth_upsert_user(auth_db, username_norm, "");
    }

    return inserted;
}

static int auth_import_legacy_from_db(sqlite3 *auth_db, const char *legacy_db_path)
{
    sqlite3 *legacy_db = NULL;
    char username_raw[128] = "";
    char username_norm[64] = "";
    char salt[64] = "";
    char hash[AUTH_HASH_SIZE] = "";
    int inserted = 0;

    if (!auth_legacy_open_if_exists(legacy_db_path, &legacy_db))
    {
        return 0;
    }

    auth_legacy_load_user_with_password(legacy_db, username_raw, sizeof(username_raw), salt,
                                        sizeof(salt), hash, sizeof(hash));

    if (username_raw[0] == '\0')
    {
        auth_legacy_load_fallback_user(legacy_db, username_raw, sizeof(username_raw));
    }

    sqlite3_close(legacy_db);

    if (username_raw[0] == '\0')
    {
        return 0;
    }

    auth_normalizar_username_legado(username_raw, username_norm, sizeof(username_norm));
    if (!auth_username_valido(username_norm) || auth_username_exists(auth_db, username_norm))
    {
        return 0;
    }

    inserted = auth_insert_legacy_user(auth_db, username_norm, salt, hash);

    if (inserted)
    {
        ui_printf("Usuario legado detectado e importado: %s\n", username_norm);
    }

    return inserted;
}

static int auth_importar_usuario_legado_si_existe(sqlite3 *auth_db)
{
    char legacy1[1024];
    char legacy2[1024];
#ifdef _WIN32
    if (app_build_local_appdata_path(legacy1, sizeof(legacy1), "data\\mifutbol.db"))
    {
        /* ruta lista */
    }
    else
    {
        legacy1[0] = '\0';
    }
#else
    legacy1[0] = '\0';
#endif
    snprintf(legacy2, sizeof(legacy2), "./data/mifutbol.db");

    if (legacy1[0] != '\0' && auth_import_legacy_from_db(auth_db, legacy1))
    {
        return 1;
    }

    if (auth_import_legacy_from_db(auth_db, legacy2))
    {
        return 1;
    }

    return 0;
}

static void leer_nombre_no_vacio(const char *prompt, const char *prompt_vacio, char *nombre,
                                 int size)
{
    ui_printf("%s", prompt);

    app_leer_linea(nombre, size);
    nombre[strcspn(nombre, "\n")] = 0;

    while (safe_strnlen(nombre, (size_t)size) == 0)
    {
        ui_printf("%s", prompt_vacio);
        app_leer_linea(nombre, size);
        nombre[strcspn(nombre, "\n")] = 0;
    }
}

static int password_symbols_enabled(void)
{
    return 1;
}

static int es_simbolo_password_permitido(unsigned char c)
{
    const char *allowed = "!@#$%^&*()-_=+[]{};:,.?";
    for (int i = 0; allowed[i] != '\0'; i++)
    {
        if ((unsigned char)allowed[i] == c)
        {
            return 1;
        }
    }
    return 0;
}

static int password_es_alfanumerica_con_reglas(const char *password)
{
    int has_upper = 0;
    int has_lower = 0;
    int has_digit = 0;

    if (!password)
    {
        return 0;
    }

    for (int i = 0; password[i] != '\0'; i++)
    {
        unsigned char c = (unsigned char)password[i];
        if (!isalnum(c) && !(password_symbols_enabled() && es_simbolo_password_permitido(c)))
        {
            return 0;
        }
        if (isupper(c))
        {
            has_upper = 1;
        }
        else if (islower(c))
        {
            has_lower = 1;
        }
        else if (isdigit(c))
        {
            has_digit = 1;
        }
    }

    return has_upper && has_lower && has_digit;
}

static const char *fortaleza_password(const char *password)
{
    int has_upper = 0;
    int has_lower = 0;
    int has_digit = 0;
    int score = 0;
    size_t len = safe_strnlen(password, 256);

    for (size_t i = 0; i < len; i++)
    {
        unsigned char c = (unsigned char)password[i];
        if (isupper(c))
        {
            has_upper = 1;
        }
        else if (islower(c))
        {
            has_lower = 1;
        }
        else if (isdigit(c))
        {
            has_digit = 1;
        }
    }

    if (len >= 8)
    {
        score++;
    }
    if (len >= 12)
    {
        score++;
    }
    score += has_upper + has_lower + has_digit;

    if (score >= 5)
    {
        return "ALTA";
    }
    if (score >= 3)
    {
        return "MEDIA";
    }
    return "BAJA";
}

static int auth_username_exists(sqlite3 *auth_db, const char *username)
{
    sqlite3_stmt *stmt = NULL;
    int exists = 0;

    if (sqlite3_prepare_v2(auth_db, "SELECT 1 FROM local_users WHERE username = ? LIMIT 1;", -1,
                           &stmt, NULL) == SQLITE_OK)
    {
        sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
        exists = (sqlite3_step(stmt) == SQLITE_ROW);
        db_stmt_release(stmt);
    }
    return exists;
}

static int auth_upsert_user(sqlite3 *auth_db, const char *username, const char *plain_password)
{
    sqlite3_stmt *stmt = NULL;
    char salt[33] = "";
    char hash[AUTH_HASH_SIZE] = "";
    const char *sql = "INSERT INTO local_users(username, password_salt, "
                      "password_hash) VALUES(?, ?, ?);";

    if (plain_password && plain_password[0] != '\0')
    {
        if (!auth_generate_salt_hex(salt, sizeof(salt)))
        {
            return 0;
        }
        auth_build_password_hash(plain_password, salt, hash, sizeof(hash));
    }

    if (sqlite3_prepare_v2(auth_db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }

    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, salt, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, hash, -1, SQLITE_STATIC);

    if (sqlite3_step(stmt) != SQLITE_DONE)
    {
        db_stmt_release(stmt);
        return 0;
    }

    db_stmt_release(stmt);
    return 1;
}

static int auth_get_password_fields(sqlite3 *auth_db, const char *username, char *salt_out,
                                    size_t salt_size, char *hash_out, size_t hash_size)
{
    sqlite3_stmt *stmt = NULL;
    int ok = 0;

    if (sqlite3_prepare_v2(auth_db,
                           "SELECT password_salt, password_hash FROM local_users "
                           "WHERE username = ? LIMIT 1;",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }

    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *salt = (const char *)sqlite3_column_text(stmt, 0);
        const char *hash = (const char *)sqlite3_column_text(stmt, 1);
        if (salt_out && salt_size > 0)
        {
            strncpy_s(salt_out, salt_size, salt ? salt : "", salt_size - 1);
        }
        if (hash_out && hash_size > 0)
        {
            strncpy_s(hash_out, hash_size, hash ? hash : "", hash_size - 1);
        }
        ok = 1;
    }

    db_stmt_release(stmt);
    return ok;
}

/* Guarda sal y hash nuevos para @p username en local_users. */
static int auth_guardar_password(sqlite3 *auth_db, const char *username,
                                 const char *plain_password)
{
    sqlite3_stmt *stmt = NULL;
    char salt[33];
    char hash[AUTH_HASH_SIZE];
    int ok = 0;

    if (!auth_generate_salt_hex(salt, sizeof(salt)))
    {
        return 0;
    }
    auth_build_password_hash(plain_password, salt, hash, sizeof(hash));
    if (hash[0] == '\0')
    {
        return 0;
    }

    if (sqlite3_prepare_v2(auth_db,
                           "UPDATE local_users SET password_salt = ?, "
                           "password_hash = ? WHERE username = ?;",
                           -1, &stmt, NULL) == SQLITE_OK)
    {
        sqlite3_bind_text(stmt, 1, salt, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 2, hash, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 3, username, -1, SQLITE_STATIC);
        ok = sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(auth_db) > 0;
        db_stmt_release(stmt);
    }
    return ok;
}

static int auth_verify_user_password(sqlite3 *auth_db, const char *username,
                                     const char *plain_password)
{
    char salt[64];
    char hash[AUTH_HASH_SIZE];
    int rehash = 0;

    if (!auth_get_password_fields(auth_db, username, salt, sizeof(salt), hash, sizeof(hash)))
    {
        return 0;
    }

    if (hash[0] == '\0')
    {
        return 1;
    }

    int ok = auth_password_matches(plain_password, salt, hash, &rehash);
    if (ok && rehash)
    {
        /* Migra el hash viejo a PBKDF2. Si falla, el login vale igual y se
         * reintenta en el proximo. */
        auth_guardar_password(auth_db, username, plain_password);
    }
    return ok;
}

static int auth_user_requires_password(sqlite3 *auth_db, const char *username)
{
    char salt[64];
    char hash[AUTH_HASH_SIZE];
    if (!auth_get_password_fields(auth_db, username, salt, sizeof(salt), hash, sizeof(hash)))
    {
        return 0;
    }
    return hash[0] != '\0';
}

static int auth_prompt_password_login(sqlite3 *auth_db, const char *username)
{
    char intento[128];
    int ok = 0;

    if (!auth_user_requires_password(auth_db, username))
    {
        return 1;
    }

    for (int i = 0; i < 3; i++)
    {
        if (!leer_contrasena_no_vacia("Contrasena: ", intento, (int)sizeof(intento)))
        {
            continue;
        }

        ok = auth_verify_user_password(auth_db, username, intento);
        if (ok)
        {
            break;
        }
        ui_printf("Contrasena incorrecta. Intentos restantes: %d\n", 2 - i);
    }

    secure_zero(intento, sizeof(intento));
    return ok;
}

static int auth_open_for_active_user(sqlite3 **auth_db, const char **username_out)
{
    const char *username = db_get_active_user();

    if (!username || username[0] == '\0')
    {
        ui_printf("No hay sesion activa.\n");
        pause_console();
        return 0;
    }

    if (!auth_open(auth_db))
    {
        ui_error("No se pudo abrir el registro de usuarios.\n");
        pause_console();
        return 0;
    }

    *username_out = username;
    return 1;
}

static int auth_confirm_current_password(sqlite3 *auth_db, const char *username, const char *prompt,
        const char *error_message)
{
    char actual[128];

    if (!auth_user_requires_password(auth_db, username))
    {
        return 1;
    }

    int ok = leer_contrasena_no_vacia(prompt, actual, (int)sizeof(actual)) &&
             auth_verify_user_password(auth_db, username, actual);
    secure_zero(actual, sizeof(actual));
    if (!ok)
    {
        ui_printf("%s\n", error_message);
        sqlite3_close(auth_db);
        pause_console();
        return 0;
    }

    return 1;
}

static int registrar_usuario_con_buffers(sqlite3 *auth_db, char *nueva, char *confirmar_pwd,
        int tam)
{
    char username[64];
    char respuesta[16];

    leer_nombre_no_vacio("Nuevo usuario (3-32, letras/numeros/_/-): ", "Usuario obligatorio: ",
                         username, (int)sizeof(username));

    if (!auth_username_valido(username))
    {
        ui_error("Usuario invalido. Usa 3-32 caracteres: letras, numeros, '_' o '-'.\n");
        return 0;
    }

    if (auth_username_exists(auth_db, username))
    {
        ui_printf("Ese usuario ya existe.\n");
        return 0;
    }

    ui_printf("Deseas poner contrasena para este usuario? (S/N): ");
    if (!fgets(respuesta, sizeof(respuesta), stdin))
    {
        return 0;
    }

    if (respuesta[0] == 's' || respuesta[0] == 'S')
    {
        if (!leer_contrasena_no_vacia("Ingresa contrasena: ", nueva, tam))
        {
            return 0;
        }
        if (!password_es_alfanumerica_con_reglas(nueva))
        {
            ui_printf("La contrasena debe incluir mayuscula, minuscula y numero.\n");
            return 0;
        }
        ui_printf("Fortaleza estimada: %s\n", fortaleza_password(nueva));
        if (!leer_contrasena_no_vacia("Confirma contrasena: ", confirmar_pwd, tam))
        {
            return 0;
        }
        if (strcmp(nueva, confirmar_pwd) != 0)
        {
            ui_printf("Las contrasenas no coinciden.\n");
            return 0;
        }
    }

    if (!auth_upsert_user(auth_db, username, nueva))
    {
        ui_error("No se pudo crear el usuario.\n");
        return 0;
    }

    ui_exito("Usuario '%s' creado correctamente.\n", username);
    return 1;
}

static int auth_registrar_usuario_interactivo(sqlite3 *auth_db)
{
    char nueva[128] = "";
    char confirmar_pwd[128] = "";

    int ok = registrar_usuario_con_buffers(auth_db, nueva, confirmar_pwd, (int)sizeof(nueva));
    secure_zero(nueva, sizeof(nueva));
    secure_zero(confirmar_pwd, sizeof(confirmar_pwd));
    return ok;
}

static int auth_seleccionar_usuario(sqlite3 *auth_db, char *username_out, size_t out_size)
{
    sqlite3_stmt *stmt = NULL;
    char users[64][64];
    int count = 0;

    if (!username_out || out_size == 0)
    {
        return 0;
    }

    if (sqlite3_prepare_v2(auth_db, "SELECT username FROM local_users ORDER BY username;", -1,
                           &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW && count < 64)
    {
        const char *u = (const char *)sqlite3_column_text(stmt, 0);
        strncpy_s(users[count], sizeof(users[count]), u ? u : "", sizeof(users[count]) - 1);
        count++;
    }
    db_stmt_release(stmt);

    if (count == 0)
    {
        return 0;
    }

    ui_printf("\nUsuarios locales:\n");
    for (int i = 0; i < count; i++)
    {
        ui_printf("%d. %s\n", i + 1, users[i]);
    }
    ui_printf("0. Volver\n");

    int op = input_int("> ");
    if (op <= 0 || op > count)
    {
        return 0;
    }

    strncpy_s(username_out, out_size, users[op - 1], out_size - 1);
    return 1;
}

static int auth_get_single_username(sqlite3 *auth_db, char *username_out, size_t out_size)
{
    sqlite3_stmt *stmt = NULL;
    int ok = 0;

    if (!username_out || out_size == 0)
    {
        return 0;
    }

    if (sqlite3_prepare_v2(auth_db, "SELECT username FROM local_users ORDER BY username LIMIT 1;",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *u = (const char *)sqlite3_column_text(stmt, 0);
        strncpy_s(username_out, out_size, u ? u : "", out_size - 1);
        ok = (username_out[0] != '\0');
    }

    db_stmt_release(stmt);
    return ok;
}

/* Si el nombre no sirve como perfil, no se entra: db_init abriria el perfil
 * anterior (al arrancar, la base compartida mifutbol.db). */
static int auth_activar_usuario_y_cerrar(sqlite3 *auth_db, const char *username)
{
    int ok = db_set_active_user(username);
    if (ok)
    {
        auth_respaldar(auth_db);
    }
    sqlite3_close(auth_db);
    if (!ok)
    {
        ui_error("No se pudo abrir el perfil de ese usuario.\n");
    }
    return ok;
}

static int auth_flujo_sin_usuarios(sqlite3 *auth_db, char *selected_user, size_t selected_user_size)
{
    if (auth_importar_usuario_legado_si_existe(auth_db))
    {
        return 0;
    }

    ui_printf("\nNo hay usuarios locales. Crea tu primer usuario para continuar.\n");
    ui_printf("Con un solo usuario es suficiente; agregar mas usuarios es opcional.\n");

    if (!auth_registrar_usuario_interactivo(auth_db))
    {
        return 0;
    }

    if (!auth_seleccionar_usuario(auth_db, selected_user, selected_user_size))
    {
        return 0;
    }

    return 1;
}

static int auth_flujo_un_usuario(sqlite3 *auth_db, char *selected_user, size_t selected_user_size)
{
    if (!auth_get_single_username(auth_db, selected_user, selected_user_size))
    {
        ui_error("No se pudo cargar el usuario local.\n");
        return 0;
    }

    if (!auth_prompt_password_login(auth_db, selected_user))
    {
        ui_printf("Acceso denegado.\n");
        return 0;
    }

    return 1;
}

static int auth_menu_multiusuario(sqlite3 *auth_db, char *selected_user, size_t selected_user_size)
{
    ui_printf("\n=== MULTIUSUARIO LOCAL ===\n");
    ui_printf("1. Iniciar sesion\n");
    ui_printf("2. Agregar usuario local (opcional)\n");
    ui_printf("0. Salir\n");

    int op = input_int("> ");
    if (op == 0)
    {
        return 0;
    }

    if (op == 2)
    {
        auth_registrar_usuario_interactivo(auth_db);
        return -1;
    }

    if (op != 1)
    {
        ui_error("Opcion invalida.\n");
        return -1;
    }

    if (!auth_seleccionar_usuario(auth_db, selected_user, selected_user_size))
    {
        return -1;
    }

    if (!auth_prompt_password_login(auth_db, selected_user))
    {
        ui_printf("Acceso denegado.\n");
        return -1;
    }

    return 1;
}

int iniciar_sesion_multiusuario_local(void)
{
    sqlite3 *auth_db = NULL;
    char selected_user[64];

    if (!auth_open(&auth_db))
    {
        ui_error("No se pudo abrir el registro local de usuarios.\n");
        return 0;
    }

    if (auth_user_count(auth_db) == 0)
    {
        auth_ofrecer_respaldo(auth_db);
    }

    while (1)
    {
        int total = auth_user_count(auth_db);
        if (total == 0)
        {
            if (auth_flujo_sin_usuarios(auth_db, selected_user, sizeof(selected_user)))
            {
                return auth_activar_usuario_y_cerrar(auth_db, selected_user);
            }
            continue;
        }

        if (total == 1)
        {
            if (auth_flujo_un_usuario(auth_db, selected_user, sizeof(selected_user)))
            {
                return auth_activar_usuario_y_cerrar(auth_db, selected_user);
            }
            continue;
        }

        int action = auth_menu_multiusuario(auth_db, selected_user, sizeof(selected_user));
        if (action == 0)
        {
            sqlite3_close(auth_db);
            return 0;
        }
        if (action < 0)
        {
            continue;
        }

        return auth_activar_usuario_y_cerrar(auth_db, selected_user);
    }
}

static void cambiar_password_con_buffers(char *nueva, char *confirmar_pwd, int tam)
{
    sqlite3 *auth_db = NULL;
    const char *username = NULL;

    if (!auth_open_for_active_user(&auth_db, &username) ||
            !auth_confirm_current_password(
                auth_db, username, "Ingresa tu contrasena actual: ", "Contrasena actual incorrecta."))
    {
        return;
    }

    if (!leer_contrasena_no_vacia("Ingresa tu nueva contrasena: ", nueva, tam))
    {
        sqlite3_close(auth_db);
        pause_console();
        return;
    }
    if (!password_es_alfanumerica_con_reglas(nueva))
    {
        ui_printf("La contrasena debe incluir mayuscula, minuscula y numero.\n");
        sqlite3_close(auth_db);
        pause_console();
        return;
    }
    ui_printf("Fortaleza estimada: %s\n", fortaleza_password(nueva));
    if (!leer_contrasena_no_vacia("Confirma tu nueva contrasena: ", confirmar_pwd, tam) ||
            strcmp(nueva, confirmar_pwd) != 0)
    {
        ui_printf("Las contrasenas no coinciden.\n");
        sqlite3_close(auth_db);
        pause_console();
        return;
    }

    if (auth_guardar_password(auth_db, username, nueva))
    {
        ui_exito("Contrasena actualizada correctamente.\n");
    }
    else
    {
        ui_error("No se pudo actualizar la contrasena.\n");
    }

    sqlite3_close(auth_db);
    pause_console();
}

static void configurar_o_cambiar_password_usuario(void)
{
    char nueva[128];
    char confirmar_pwd[128];

    cambiar_password_con_buffers(nueva, confirmar_pwd, (int)sizeof(nueva));
    secure_zero(nueva, sizeof(nueva));
    secure_zero(confirmar_pwd, sizeof(confirmar_pwd));
}

static void quitar_password_usuario(void)
{
    sqlite3 *auth_db = NULL;
    sqlite3_stmt *stmt = NULL;
    const char *username = NULL;

    if (!auth_open_for_active_user(&auth_db, &username) ||
            !auth_confirm_current_password(
                auth_db, username,
                "Para quitarla, ingresa tu contrasena actual: ", "Contrasena incorrecta."))
    {
        return;
    }

    if (sqlite3_prepare_v2(auth_db,
                           "UPDATE local_users SET password_salt = '', "
                           "password_hash = '' WHERE username = ?;",
                           -1, &stmt, NULL) == SQLITE_OK)
    {
        sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
        if (sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(auth_db) > 0)
        {
            ui_exito("Contrasena eliminada correctamente.\n");
        }
        else
        {
            ui_error("No se pudo eliminar la contrasena.\n");
        }
        db_stmt_release(stmt);
    }

    sqlite3_close(auth_db);
    pause_console();
}

/**
 * Permite al usuario verificar su identidad actual almacenada,
 * facilitando la gestion de su perfil.
 */
void mostrar_nombre_usuario(void)
{
    char *nombre = get_user_name();
    if (nombre)
    {
        ui_printf("Tu nombre actual es: %s\n", nombre);
        free(nombre);
    }
    else
    {
        ui_error("No se pudo obtener el nombre del usuario.\n");
    }
    pause_console();
}

/**
 * Habilita la actualizacion de la identidad del usuario para mantener la
 * informacion actualizada y personalizada.
 */
void editar_nombre_usuario(void)
{
    char nombre[100];
    leer_nombre_no_vacio("Ingresa tu nuevo nombre: ",
                         "El nombre no puede estar vacio. Ingresa tu nuevo nombre: ", nombre,
                         (int)sizeof(nombre));

    if (set_user_name(nombre))
    {
        ui_exito("Nombre actualizado exitosamente a: %s\n", nombre);
    }
    else
    {
        ui_error("Error al actualizar el nombre.\n");
    }
    pause_console();
}

static void agregar_usuario_local(void)
{
    sqlite3 *auth_db = NULL;
    if (!auth_open(&auth_db))
    {
        ui_error("No se pudo abrir el registro de usuarios.\n");
        pause_console();
        return;
    }

    auth_registrar_usuario_interactivo(auth_db);
    sqlite3_close(auth_db);
    pause_console();
}

static void eliminar_mi_cuenta_local(void)
{
    sqlite3 *auth_db = NULL;
    sqlite3_stmt *stmt = NULL;
    const char *username = NULL;
    char user_db_path[1024];
    char user_log_path[1024];

    if (!db_get_active_user() || db_get_active_user()[0] == '\0')
    {
        ui_printf("No hay sesion activa.\n");
        pause_console();
        return;
    }

    ui_aviso("ATENCION: Esta accion es IRREVERSIBLE y eliminara tu cuenta local.\n");
    if (!confirmar("Estas seguro de continuar"))
    {
        ui_aviso("Operacion cancelada.\n");
        pause_console();
        return;
    }

    if (!auth_open_for_active_user(&auth_db, &username) ||
            !auth_confirm_current_password(auth_db, username,
                                           "Confirma tu contrasena actual: ", "Contrasena incorrecta."))
    {
        return;
    }

    int borrada = 0;
    if (sqlite3_prepare_v2(auth_db, "DELETE FROM local_users WHERE username = ?;", -1, &stmt,
                           NULL) == SQLITE_OK)
    {
        sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
        borrada = sqlite3_step(stmt) == SQLITE_DONE;
        db_stmt_release(stmt);
    }
    if (!borrada)
    {
        ui_error("No se pudo eliminar la cuenta.\n");
        sqlite3_close(auth_db);
        pause_console();
        return;
    }
    ui_printf("Cuenta eliminada. Cerrando aplicacion...\n");
    auth_respaldar(auth_db); /* que la copia no la devuelva */
    sqlite3_close(auth_db);

    auth_get_user_data_paths(username, user_db_path, sizeof(user_db_path), user_log_path,
                             sizeof(user_log_path));
    db_close();
    remove(user_db_path);
    remove(user_log_path);
    char ruta_undo[sizeof(user_db_path) + sizeof(UNDO_SUFIJO)];
    snprintf(ruta_undo, sizeof(ruta_undo), "%s" UNDO_SUFIJO, user_db_path);
    remove(ruta_undo);
    exit(0);
}

/**
 * Proporciona una interfaz estructurada para gestionar opciones relacionadas
 * con el perfil del usuario.
 */
void menu_usuario(void)
{
    MenuItem items[] = {{1, "Mostrar Nombre", &mostrar_nombre_usuario},
        {2, "Editar Nombre Visible", &editar_nombre_usuario},
        {3, "Agregar Usuario Local", &agregar_usuario_local},
        {4, "Modificar Mi Contrasena", &configurar_o_cambiar_password_usuario},
        {5, "Quitar Mi Contrasena", &quitar_password_usuario},
        {6, "Eliminar Mi Cuenta (Irreversible)", &eliminar_mi_cuenta_local},
        {0, "Volver", NULL}
    };

    ejecutar_menu("USUARIO", items, 7);
}

#ifdef UNIT_TEST
int auth_test_activar_usuario(const char *username)
{
    sqlite3 *auth_db = NULL;
    if (sqlite3_open(":memory:", &auth_db) != SQLITE_OK)
    {
        sqlite3_close(auth_db);
        return -1;
    }
    return auth_activar_usuario_y_cerrar(auth_db, username);
}
#endif
