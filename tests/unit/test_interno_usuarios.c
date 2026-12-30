/* usuarios.c por dentro: rutas sin lugar, contrasenas, registro viejo y avisos de error. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_archivos.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "menu.h"
#include "pbkdf2_sha256.h"
#include "random_utils.h"
#include "undo.h"
#include "usuarios.h"
#include "utils.h"
#include <direct.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *g_env;          /* valor de LOCALAPPDATA cuando se reemplaza */
static int g_env_quedan;           /* lecturas de LOCALAPPDATA que todavia funcionan */
static int g_pass_quedan;          /* contrasenas que se leen antes de fallar */
static const char *g_activo;       /* usuario activo reemplazado */
static unsigned long g_iteraciones; /* las ultimas pedidas a PBKDF2 */

static int falso_env(const char *nombre, char *buf, size_t tam)
{
    if (FALLA(env))
    {
        g_env_quedan--;
        if (g_env_quedan < 0)
        {
            return 0;
        }
    }
    if (g_env)
    {
        snprintf(buf, tam, "%s", g_env);
        return 1;
    }
    return utils_get_env_var_copy(nombre, buf, tam);
}

static const char *falso_get_backups_dir(void)
{
    return FALLA(get_backups_dir) ? NULL : get_backups_dir();
}

static int falso_db_backup_de(sqlite3 *origen, const char *destino)
{
    return FALLA(db_backup_de) ? SQLITE_IOERR : db_backup_de(origen, destino);
}

static char g_anotado[200];

static void falso_log(const char *componente, const char *mensaje)
{
    snprintf(g_anotado, sizeof(g_anotado), "%s: %s", componente, mensaje);
}

static sqlite3_backup *falso_backup_init(sqlite3 *a, const char *an, sqlite3 *de, const char *den)
{
    return FALLA(backup_init) ? NULL : sqlite3_backup_init(a, an, de, den);
}

static int falso_backup_finish(sqlite3_backup *paso)
{
    int rc = sqlite3_backup_finish(paso);
    return FALLA(backup_finish) ? SQLITE_IOERR : rc;
}

static errno_t falso_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    if (FALLA(fopen_s))
    {
        *f = NULL;
        return 0;
    }
    return fopen_s(f, ruta, modo);
}

static int falso_sqlite3_open(const char *ruta, sqlite3 **base)
{
    if (FALLA(open_sin_conexion))
    {
        *base = NULL;
        return SQLITE_NOMEM;
    }
    if (FALLA(open_con_conexion))
    {
        sqlite3_open(":memory:", base);
        return SQLITE_CANTOPEN;
    }
    return sqlite3_open(ruta, base);
}

static int falso_pbkdf2(const unsigned char *pass, size_t pass_len, const unsigned char *sal,
                        size_t sal_len, unsigned long iteraciones, unsigned char *out,
                        size_t out_len)
{
    g_iteraciones = iteraciones;
    return FALLA(pbkdf2) ? 0
           : pbkdf2_hmac_sha256(pass, pass_len, sal, sal_len, iteraciones, out, out_len);
}

static int falso_leer_contrasena(const char *prompt, char *buf, int tam)
{
    if (FALLA(leer_contrasena))
    {
        g_pass_quedan--;
        if (g_pass_quedan < 0)
        {
            return 0;
        }
    }
    return leer_contrasena_no_vacia(prompt, buf, tam);
}

static const char *falso_db_get_active_user(void)
{
    return FALLA(activo) ? g_activo : db_get_active_user();
}

#define utils_get_env_var_copy falso_env
#define get_backups_dir falso_get_backups_dir
#define app_log_event falso_log
#define db_backup_de falso_db_backup_de
#define sqlite3_backup_init falso_backup_init
#define sqlite3_backup_finish falso_backup_finish
#define fopen_s falso_fopen_s
#define sqlite3_open falso_sqlite3_open
#define pbkdf2_hmac_sha256 falso_pbkdf2
#define leer_contrasena_no_vacia falso_leer_contrasena
#define db_get_active_user falso_db_get_active_user
#include "../../usuarios.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef utils_get_env_var_copy
#undef get_backups_dir
#undef app_log_event
#undef db_backup_de
#undef sqlite3_backup_finish
#undef fopen_s
#undef sqlite3_open
#undef pbkdf2_hmac_sha256
#undef leer_contrasena_no_vacia
#undef db_get_active_user

#define SAL "00112233445566778899aabbccddeeff"
#define ESQUEMA "CREATE TABLE local_users(id INTEGER PRIMARY KEY AUTOINCREMENT, " \
    "username TEXT UNIQUE, password_salt TEXT, password_hash TEXT);"

static sqlite3 *g_db;
static int g_res;
static char g_perfil[64];
static char g_nombre[64];

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

/* Ningun test toca un users.db que no sea el del sandbox. */
static const char *ruta_usuarios(void)
{
    static char ruta[1200];
    auth_get_db_path(ruta, sizeof(ruta));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(ruta, "sandbox"), ruta);
    return ruta;
}

static void en_sandbox(void)
{
    char actual[1024];
    TEST_ASSERT_NOT_NULL(getcwd(actual, sizeof(actual)));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(actual, "sandbox"), actual);
}

static void sql(sqlite3 *base, const char *orden)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(SQLITE_OK, sqlite3_exec(base, orden, NULL, NULL, NULL), orden);
}

static long long entero(sqlite3 *base, const char *consulta)
{
    sqlite3_stmt *stmt = NULL;
    long long v = -1;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(base, consulta, -1, &stmt, NULL));
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        v = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return v;
}

static long long en_disco(const char *consulta)
{
    sqlite3 *base = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(ruta_usuarios(), &base));
    long long v = entero(base, consulta);
    sqlite3_close(base);
    return v;
}

static sqlite3 *memoria(const char *ordenes)
{
    sqlite3 *base = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(":memory:", &base));
    sql(base, ordenes);
    return base;
}

/* Un usuario con hash viejo (rapido de verificar) y contrasena "Clave1". */
static void agregar_con_clave(sqlite3 *base, const char *nombre)
{
    char hash[32];
    char orden[256];
    auth_legacy_fnv_hash("Clave1", SAL, hash, sizeof(hash));
    snprintf(orden, sizeof(orden), "INSERT INTO local_users(username, password_salt, password_hash)"
             " VALUES('%s', '" SAL "', '%s')", nombre, hash);
    sql(base, orden);
}

static void ignorar_parametro(const wchar_t *a, const wchar_t *b, const wchar_t *c,
                              unsigned int d, uintptr_t e)
{
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    (void)e;
}

void setUp(void)
{
    g_falla = NULL;
    g_env = NULL;
    g_env_quedan = 0;
    g_pass_quedan = 0;
    random_test_fallar = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    remove(ruta_usuarios());
    char respaldo[1200];
    auth_ruta_respaldo(respaldo, sizeof(respaldo));
    TEST_ASSERT_NOT_NULL(strstr(respaldo, "sandbox"));
    remove(respaldo);
    entorno_fijar_descriptores();
    g_db = memoria(ESQUEMA);
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    g_env = NULL;
    random_test_fallar = 0;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_memoria_fallar(0, 0);
    mock_archivos_fallar(0, 0);
    mock_sistema.bloquear = 0;
    sqlite3_close(g_db);
    g_db = NULL;
    TEST_ASSERT_TRUE(db_set_active_user(g_perfil));
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* --------------------------------------------------------------- sal y hash */

static void test_la_sal_necesita_33_lugares(void)
{
    char sal[40] = "antes";
    TEST_ASSERT_EQUAL_INT(0, auth_generate_salt_hex(NULL, 40));
    TEST_ASSERT_EQUAL_INT(0, auth_generate_salt_hex(sal, 0));
    TEST_ASSERT_EQUAL_STRING("antes", sal);
    TEST_ASSERT_EQUAL_INT(0, auth_generate_salt_hex(sal, 32));
    TEST_ASSERT_EQUAL_STRING("", sal);
    TEST_ASSERT_EQUAL_INT(1, auth_generate_salt_hex(sal, 33));
    TEST_ASSERT_EQUAL_size_t(32, strlen(sal));
    TEST_ASSERT_EQUAL_size_t(32, strspn(sal, "0123456789abcdef"));
    random_test_fallar = 1;
    TEST_ASSERT_EQUAL_INT(0, auth_generate_salt_hex(sal, sizeof(sal)));
    TEST_ASSERT_EQUAL_STRING("", sal);
}

static void test_fnv_sin_texto_es_la_base(void)
{
    TEST_ASSERT_TRUE(auth_fnv1a64_string(NULL) == 14695981039346656037ULL);
    TEST_ASSERT_TRUE(auth_fnv1a64_string("") == 14695981039346656037ULL);
    TEST_ASSERT_TRUE(auth_fnv1a64_string("a") == 0xaf63dc4c8601ec8cULL);
}

static void test_el_hash_entra_justo_o_queda_vacio(void)
{
    char hash[AUTH_HASH_SIZE];
    /* "pbkdf2-sha256$1$" son 16 y los hex 64: con el NUL, 81. */
    TEST_ASSERT_EQUAL_INT(1, auth_pbkdf2_hash("Clave1", SAL, 1, hash, 81));
    TEST_ASSERT_EQUAL_size_t(80, strlen(hash));
    TEST_ASSERT_EQUAL_STRING_LEN("pbkdf2-sha256$1$", hash, 16);
    TEST_ASSERT_EQUAL_INT(0, auth_pbkdf2_hash("Clave1", SAL, 1, hash, 80));
    TEST_ASSERT_EQUAL_STRING("", hash);
    snprintf(hash, sizeof(hash), "antes");
    TEST_ASSERT_EQUAL_INT(0, auth_pbkdf2_hash("Clave1", SAL, 0, hash, sizeof(hash)));
    TEST_ASSERT_EQUAL_STRING("", hash);
}

static void test_construir_el_hash_sin_datos(void)
{
    char hash[AUTH_HASH_SIZE] = "antes";
    auth_build_password_hash("Clave1", SAL, NULL, sizeof(hash));
    auth_build_password_hash("Clave1", SAL, hash, 0);
    TEST_ASSERT_EQUAL_STRING("antes", hash);
    auth_build_password_hash(NULL, SAL, hash, sizeof(hash));
    TEST_ASSERT_EQUAL_STRING("", hash);
    snprintf(hash, sizeof(hash), "antes");
    auth_build_password_hash("Clave1", NULL, hash, sizeof(hash));
    TEST_ASSERT_EQUAL_STRING("", hash);
}

static int coincide(const char *guardado, int *rehash)
{
    return auth_password_matches("Clave1", SAL, guardado, rehash);
}

static void test_hashes_mal_formados_no_coinciden(void)
{
    static const char *const malos[] = {"pbkdf2-sha256$0$ab", "pbkdf2-sha256$-1$ab",
        "pbkdf2-sha256$$ab", "pbkdf2-sha256$99999999999999999999$ab", "pbkdf2-sha256$5",
        "pbkdf2-sha256$5x$ab", "pbkdf2-sha256$10000001$ab", ""
    };
    for (size_t i = 0; i < sizeof(malos) / sizeof(malos[0]); i++)
    {
        int rehash = 7;
        g_iteraciones = 0;
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, coincide(malos[i], &rehash), malos[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, rehash, malos[i]);
        TEST_ASSERT_TRUE_MESSAGE(g_iteraciones == 0, malos[i]);
    }
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches(NULL, SAL, "x", NULL));
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches("Clave1", NULL, "x", NULL));
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches("Clave1", SAL, NULL, NULL));
    /* El tope justo si se calcula. */
    g_falla = "pbkdf2";
    TEST_ASSERT_EQUAL_INT(0, coincide("pbkdf2-sha256$10000000$ab", NULL));
    TEST_ASSERT_TRUE(g_iteraciones == 10000000UL);
}

static void test_pedir_rehash_solo_si_coincide_y_es_viejo(void)
{
    char hash[AUTH_HASH_SIZE];
    char viejo[32];
    int rehash = 7;

    auth_pbkdf2_hash("Clave1", SAL, 2, hash, sizeof(hash));
    TEST_ASSERT_EQUAL_INT(1, coincide(hash, &rehash));
    TEST_ASSERT_EQUAL_INT(1, rehash);
    TEST_ASSERT_EQUAL_INT(1, coincide(hash, NULL));
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches("Clave2", SAL, hash, &rehash));
    TEST_ASSERT_EQUAL_INT(0, rehash);

    auth_build_password_hash("Clave1", SAL, hash, sizeof(hash));
    TEST_ASSERT_EQUAL_INT(1, coincide(hash, &rehash));
    TEST_ASSERT_EQUAL_INT(0, rehash);

    auth_legacy_fnv_hash("Clave1", SAL, viejo, sizeof(viejo));
    TEST_ASSERT_EQUAL_INT(1, coincide(viejo, NULL));
    TEST_ASSERT_EQUAL_INT(1, coincide(viejo, &rehash));
    TEST_ASSERT_EQUAL_INT(1, rehash);
    viejo[0] = viejo[0] == '0' ? '1' : '0';
    TEST_ASSERT_EQUAL_INT(0, coincide(viejo, &rehash));
    TEST_ASSERT_EQUAL_INT(0, rehash);
}

static void test_reglas_de_contrasena(void)
{
    TEST_ASSERT_EQUAL_INT(0, password_es_alfanumerica_con_reglas(NULL));
    TEST_ASSERT_EQUAL_INT(1, password_es_alfanumerica_con_reglas("Aa1!?"));
    TEST_ASSERT_EQUAL_INT(0, password_es_alfanumerica_con_reglas("Aa1 "));
    TEST_ASSERT_EQUAL_INT(0, password_es_alfanumerica_con_reglas("aa11!"));
    TEST_ASSERT_EQUAL_INT(0, password_es_alfanumerica_con_reglas("AA11"));
    TEST_ASSERT_EQUAL_INT(0, password_es_alfanumerica_con_reglas("AaBb"));
}

static void test_fortaleza_segun_largo_y_clases(void)
{
    TEST_ASSERT_EQUAL_STRING("BAJA", fortaleza_password("abcd"));
    TEST_ASSERT_EQUAL_STRING("BAJA", fortaleza_password("abcdefgh"));
    TEST_ASSERT_EQUAL_STRING("MEDIA", fortaleza_password("aB1"));
    TEST_ASSERT_EQUAL_STRING("MEDIA", fortaleza_password("abcdefgh!!!1"));
    TEST_ASSERT_EQUAL_STRING("MEDIA", fortaleza_password("abcdefB1"));
    TEST_ASSERT_EQUAL_STRING("MEDIA", fortaleza_password("abcdefgB1!!"));
    TEST_ASSERT_EQUAL_STRING("ALTA", fortaleza_password("abcdefghiB1!"));
}

/* -------------------------------------------------------------------- rutas */

static void test_armar_la_ruta_del_perfil_sin_lugar(void)
{
    char ruta[64] = "antes";
    TEST_ASSERT_EQUAL_INT(0, app_build_local_appdata_path(NULL, sizeof(ruta), ""));
    TEST_ASSERT_EQUAL_INT(0, app_build_local_appdata_path(ruta, 0, ""));
    TEST_ASSERT_EQUAL_INT(0, app_build_local_appdata_path(ruta, sizeof(ruta), NULL));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
    g_falla = "env";
    TEST_ASSERT_EQUAL_INT(0, app_build_local_appdata_path(ruta, sizeof(ruta), ""));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
    g_falla = NULL;

    g_env = "C:\\x"; /* 4; con "\MiFutbolC" 14; con "\data" 19 */
    _invalid_parameter_handler antes = _set_invalid_parameter_handler(ignorar_parametro);
    TEST_ASSERT_EQUAL_INT(0, app_build_local_appdata_path(ruta, 4, ""));
    TEST_ASSERT_EQUAL_INT(0, app_build_local_appdata_path(ruta, 14, ""));
    TEST_ASSERT_EQUAL_INT(1, app_build_local_appdata_path(ruta, 15, ""));
    TEST_ASSERT_EQUAL_STRING("C:\\x\\MiFutbolC", ruta);
    TEST_ASSERT_EQUAL_INT(0, app_build_local_appdata_path(ruta, 15, "data"));
    TEST_ASSERT_EQUAL_INT(0, app_build_local_appdata_path(ruta, 19, "data"));
    TEST_ASSERT_EQUAL_INT(1, app_build_local_appdata_path(ruta, 20, "data"));
    TEST_ASSERT_EQUAL_STRING("C:\\x\\MiFutbolC\\data", ruta);
    /* Ni para LOCALAPPDATA ni para lo que le sigue: no queda una ruta cortada. */
    auth_get_db_path(ruta, 4);
    TEST_ASSERT_EQUAL_STRING("", ruta);
    auth_get_db_path(ruta, 8);
    TEST_ASSERT_EQUAL_STRING("", ruta);
    _set_invalid_parameter_handler(antes);
    auth_get_db_path(ruta, sizeof(ruta));
    TEST_ASSERT_EQUAL_STRING("C:\\x\\MiFutbolC\\data\\users.db", ruta);
}

static void test_sin_localappdata_se_usa_la_carpeta_local(void)
{
    char base[256];
    char registro[256];
    en_sandbox();
    g_falla = "env";
    auth_get_db_path(base, sizeof(base));
    TEST_ASSERT_EQUAL_STRING("./data/users.db", base);
    auth_get_user_data_paths("ana", base, sizeof(base), registro, sizeof(registro));
    TEST_ASSERT_EQUAL_STRING_LEN("./data", base, 6);
    TEST_ASSERT_NOT_NULL(strstr(base, "mifutbol_ana.db"));
    TEST_ASSERT_NOT_NULL(strstr(registro, "mifutbol_ana.log"));
    auth_get_user_data_paths(NULL, base, sizeof(base), registro, sizeof(registro));
    TEST_ASSERT_NOT_NULL(strstr(base, "mifutbol_.db"));

    rmdir("data");
    TEST_ASSERT_EQUAL_INT(1, auth_ensure_parent_dirs());
    TEST_ASSERT_EQUAL_INT(0, access("data", 0));
    /* La segunda lectura es la que falla: tampoco alcanza con la primera. */
    rmdir("data");
    g_env_quedan = 1;
    TEST_ASSERT_EQUAL_INT(1, auth_ensure_parent_dirs());
    TEST_ASSERT_EQUAL_INT(0, access("data", 0));
}

static void test_nombres_de_usuario_validos(void)
{
    TEST_ASSERT_EQUAL_INT(0, auth_username_valido(NULL));
    TEST_ASSERT_EQUAL_INT(0, auth_username_valido("ab"));
    TEST_ASSERT_EQUAL_INT(1, auth_username_valido("a_-"));
    TEST_ASSERT_EQUAL_INT(1, auth_username_valido("abcdefghijklmnopqrstuvwxyz123456"));
    TEST_ASSERT_EQUAL_INT(0, auth_username_valido("abcdefghijklmnopqrstuvwxyz1234567"));
    TEST_ASSERT_EQUAL_INT(0, auth_username_valido("ab."));
}

/* ----------------------------------------------------------------- registro */

static void test_punteros_nulos_no_abren_ni_cuentan(void)
{
    TEST_ASSERT_EQUAL_INT(0, auth_open(NULL));
    TEST_ASSERT_EQUAL_INT(0, auth_user_count(NULL));
}

static void test_sin_carpeta_de_copias(void)
{
    char ruta[64] = "antes";
    g_falla = "get_backups_dir";
    auth_ruta_respaldo(ruta, sizeof(ruta));
    TEST_ASSERT_EQUAL_STRING("", ruta);
}

static void test_una_copia_que_falla_se_anota(void)
{
    g_anotado[0] = '\0';
    auth_respaldar(g_db);
    TEST_ASSERT_EQUAL_STRING("", g_anotado);
    g_falla = "db_backup_de";
    auth_respaldar(g_db);
    TEST_ASSERT_EQUAL_STRING("BACKUP: No se pudo copiar el registro de usuarios", g_anotado);
}

static void ofrecer(void)
{
    auth_ofrecer_respaldo(g_db);
}

static void test_recuperar_la_copia_puede_fallar(void)
{
    agregar_con_clave(g_db, "ana");
    auth_respaldar(g_db);
    sql(g_db, "DELETE FROM local_users");
    g_falla = "backup_finish";
    mono_guion(ofrecer, "s\n");
    TEST_ASSERT_TRUE(contiene("hay una copia con 1 usuario(s)"));
    TEST_ASSERT_TRUE(contiene("No se pudieron recuperar: "));
    TEST_ASSERT_FALSE(contiene("Usuarios recuperados."));
    /* Si la copia ni siquiera empieza, avisa en vez de cerrarse. */
    g_falla = "backup_init";
    sql(g_db, "DELETE FROM local_users");
    mono_guion(ofrecer, "s\n");
    TEST_ASSERT_TRUE(contiene("No se pudieron recuperar: "));
    g_falla = NULL;
    mono_guion(ofrecer, "s\n");
    TEST_ASSERT_TRUE(contiene("Usuarios recuperados."));
    TEST_ASSERT_EQUAL_INT(1, entero(g_db, "SELECT COUNT(*) FROM local_users"));
}

static void test_un_archivo_que_no_abre_no_existe(void)
{
    char ruta[1200];
    app_build_path(ruta, sizeof(ruta), mock_sandbox(), "hay.db");
    entorno_escribir(ruta, "x", 1);
    TEST_ASSERT_EQUAL_INT(1, auth_file_exists(ruta));
    g_falla = "fopen_s";
    TEST_ASSERT_EQUAL_INT(0, auth_file_exists(ruta));
}

static void test_normalizar_un_nombre_viejo(void)
{
    char sal[64] = "antes";
    auth_normalizar_username_legado("ana", NULL, 5);
    auth_normalizar_username_legado("ana", sal, 0);
    TEST_ASSERT_EQUAL_STRING("antes", sal);
    auth_normalizar_username_legado(NULL, sal, sizeof(sal));
    TEST_ASSERT_EQUAL_STRING("", sal);
    auth_normalizar_username_legado("a_b-C 9.", sal, sizeof(sal));
    TEST_ASSERT_EQUAL_STRING("a_b-C_9_", sal);
    auth_normalizar_username_legado("ab", sal, sizeof(sal));
    TEST_ASSERT_EQUAL_STRING("usuario", sal);
    auth_normalizar_username_legado("abcdef", sal, 4);
    TEST_ASSERT_EQUAL_STRING("abc", sal);
    auth_normalizar_username_legado("abcdefghijklmnopqrstuvwxyz1234567", sal, sizeof(sal));
    TEST_ASSERT_EQUAL_STRING("abcdefghijklmnopqrstuvwxyz123456", sal);
}

static void test_no_se_abre_una_base_vieja_que_no_esta_o_no_abre(void)
{
    char ruta[1200];
    sqlite3 *vieja = NULL;
    app_build_path(ruta, sizeof(ruta), mock_sandbox(), "vieja.db");
    entorno_escribir(ruta, "", 0);
    TEST_ASSERT_EQUAL_INT(0, auth_legacy_open_if_exists(ruta, NULL));
    TEST_ASSERT_EQUAL_INT(0, auth_legacy_open_if_exists(NULL, &vieja));
    TEST_ASSERT_NULL(vieja);
    g_falla = "open_con_conexion";
    TEST_ASSERT_EQUAL_INT(0, auth_legacy_open_if_exists(ruta, &vieja));
    TEST_ASSERT_NULL(vieja);
    g_falla = "open_sin_conexion";
    TEST_ASSERT_EQUAL_INT(0, auth_legacy_open_if_exists(ruta, &vieja));
    TEST_ASSERT_NULL(vieja);
}

static void test_campos_nulos_de_la_base_vieja(void)
{
    char nombre[32] = "antes";
    char sal[32] = "antes";
    char hash[32] = "antes";
    sqlite3 *vieja = memoria("CREATE TABLE usuario(id INTEGER, nombre TEXT, password_salt TEXT,"
                             " password_hash TEXT)");
    /* Tabla vacia: nada se toca. */
    TEST_ASSERT_EQUAL_INT(0, auth_legacy_load_user_with_password(vieja, nombre, sizeof(nombre),
                          sal, sizeof(sal), hash, sizeof(hash)));
    TEST_ASSERT_EQUAL_INT(0, auth_legacy_load_fallback_user(vieja, nombre, sizeof(nombre)));
    TEST_ASSERT_EQUAL_STRING("antes", nombre);
    sql(vieja, "INSERT INTO usuario VALUES(1, NULL, NULL, NULL)");
    TEST_ASSERT_EQUAL_INT(1, auth_legacy_load_user_with_password(vieja, nombre, sizeof(nombre),
                          sal, sizeof(sal), hash, sizeof(hash)));
    TEST_ASSERT_EQUAL_STRING("", nombre);
    TEST_ASSERT_EQUAL_STRING("", sal);
    TEST_ASSERT_EQUAL_STRING("", hash);
    snprintf(nombre, sizeof(nombre), "antes");
    TEST_ASSERT_EQUAL_INT(1, auth_legacy_load_fallback_user(vieja, nombre, sizeof(nombre)));
    TEST_ASSERT_EQUAL_STRING("", nombre);
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(0, auth_legacy_load_fallback_user(vieja, nombre, sizeof(nombre)));
    mock_base_fallar(0, 0);
    sqlite3_close(vieja);
}

static const char *base_vieja(const char *ruta, const char *filas)
{
    sqlite3 *vieja = NULL;
    TEST_ASSERT_NOT_NULL(strstr(mock_sandbox(), "sandbox"));
    remove(ruta);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(ruta, &vieja));
    sql(vieja, "CREATE TABLE usuario(id INTEGER, nombre TEXT, password_salt TEXT,"
        " password_hash TEXT)");
    sql(vieja, filas);
    sqlite3_close(vieja);
    return ruta;
}

static void importar(void)
{
    g_res = auth_importar_usuario_legado_si_existe(g_db);
}

static void test_importar_de_la_base_vieja(void)
{
    char ruta[1200];
    app_build_path(ruta, sizeof(ruta), mock_sandbox(), "vieja.db");

    base_vieja(ruta, "INSERT INTO usuario VALUES(1, '', 's', 'h')");
    TEST_ASSERT_EQUAL_INT(0, auth_import_legacy_from_db(g_db, ruta));
    TEST_ASSERT_EQUAL_INT(0, auth_user_count(g_db));

    base_vieja(ruta, "INSERT INTO usuario VALUES(1, 'Juan P', 'sal', 'hash')");
    mock_base_fallar_sql("INSERT INTO local_users");
    TEST_ASSERT_EQUAL_INT(0, auth_import_legacy_from_db(g_db, ruta));
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, auth_user_count(g_db));
    TEST_ASSERT_EQUAL_INT(1, auth_import_legacy_from_db(g_db, ruta));
    TEST_ASSERT_EQUAL_INT(1, entero(g_db, "SELECT COUNT(*) FROM local_users WHERE "
                                    "username='Juan_P' AND password_salt='sal' AND password_hash='hash'"));
    /* Ya importado: no se duplica ni se pisa. */
    TEST_ASSERT_EQUAL_INT(0, auth_import_legacy_from_db(g_db, ruta));
    TEST_ASSERT_EQUAL_INT(1, auth_user_count(g_db));

    /* Sin sal o sin hash entra sin contrasena. */
    base_vieja(ruta, "INSERT INTO usuario VALUES(1, 'Eva', 'sal', '')");
    TEST_ASSERT_EQUAL_INT(1, auth_import_legacy_from_db(g_db, ruta));
    TEST_ASSERT_EQUAL_INT(0, auth_user_requires_password(g_db, "Eva"));
    base_vieja(ruta, "INSERT INTO usuario VALUES(2, 'Leo', 'sal', 'hash')");
    TEST_ASSERT_EQUAL_INT(1, auth_import_legacy_from_db(g_db, ruta));
    TEST_ASSERT_EQUAL_INT(0, auth_user_requires_password(g_db, "Leo"));
}

static void test_donde_se_busca_la_base_vieja(void)
{
    char appdata[1200];
    en_sandbox();
    TEST_ASSERT_TRUE(app_build_local_appdata_path(appdata, sizeof(appdata), "data\\mifutbol.db"));
    TEST_ASSERT_NOT_NULL(strstr(appdata, "sandbox"));
    db_close();
    _mkdir("data");
    base_vieja(appdata, "INSERT INTO usuario VALUES(1, 'Nueva', '', '')");
    base_vieja("data/mifutbol.db", "INSERT INTO usuario VALUES(1, 'Local', '', '')");

    mono_guion(importar, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_TRUE(contiene("Usuario legado detectado e importado: Nueva"));

    /* Sin LOCALAPPDATA queda la carpeta local. */
    sql(g_db, "DELETE FROM local_users");
    g_falla = "env";
    mono_guion(importar, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_TRUE(contiene("importado: Local"));
    g_falla = NULL;

    remove(appdata);
    remove("data/mifutbol.db");
    mono_guion(importar, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
}

static void test_guardar_un_usuario(void)
{
    TEST_ASSERT_EQUAL_INT(1, auth_upsert_user(g_db, "sin", NULL));
    TEST_ASSERT_EQUAL_INT(1, auth_upsert_user(g_db, "vacio", ""));
    TEST_ASSERT_EQUAL_INT(2, entero(g_db, "SELECT COUNT(*) FROM local_users WHERE "
                                    "password_salt='' AND password_hash=''"));
    random_test_fallar = 1;
    TEST_ASSERT_EQUAL_INT(0, auth_upsert_user(g_db, "eva", "Clave1"));
    random_test_fallar = 0;
    TEST_ASSERT_EQUAL_INT(2, auth_user_count(g_db));
}

static void test_leer_sal_y_hash(void)
{
    char sal[8] = "antes";
    char hash[8] = "antes";
    sql(g_db, "INSERT INTO local_users(username) VALUES('nulo');"
        "INSERT INTO local_users(username, password_salt, password_hash) VALUES('ana', 'S', 'H')");
    TEST_ASSERT_EQUAL_INT(1, auth_get_password_fields(g_db, "ana", NULL, 8, NULL, 8));
    TEST_ASSERT_EQUAL_INT(1, auth_get_password_fields(g_db, "ana", sal, 0, hash, 0));
    TEST_ASSERT_EQUAL_STRING("antes", sal);
    TEST_ASSERT_EQUAL_STRING("antes", hash);
    TEST_ASSERT_EQUAL_INT(1, auth_get_password_fields(g_db, "ana", sal, 8, hash, 8));
    TEST_ASSERT_EQUAL_STRING("S", sal);
    TEST_ASSERT_EQUAL_STRING("H", hash);
    TEST_ASSERT_EQUAL_INT(1, auth_get_password_fields(g_db, "nulo", sal, 8, hash, 8));
    TEST_ASSERT_EQUAL_STRING("", sal);
    TEST_ASSERT_EQUAL_STRING("", hash);
    TEST_ASSERT_EQUAL_INT(0, auth_get_password_fields(g_db, "nadie", sal, 8, hash, 8));
}

static void test_cambiar_la_contrasena_guardada(void)
{
    agregar_con_clave(g_db, "ana");
    const char *intacto = "SELECT COUNT(*) FROM local_users WHERE password_salt='" SAL "'";
    random_test_fallar = 1;
    TEST_ASSERT_EQUAL_INT(0, auth_guardar_password(g_db, "ana", "Otra12"));
    random_test_fallar = 0;
    g_falla = "pbkdf2";
    TEST_ASSERT_EQUAL_INT(0, auth_guardar_password(g_db, "ana", "Otra12"));
    g_falla = NULL;
    TEST_ASSERT_EQUAL_INT(1, entero(g_db, intacto));
    TEST_ASSERT_EQUAL_INT(0, auth_guardar_password(g_db, "nadie", "Otra12"));
    mock_base_fallar_sql("UPDATE local_users");
    TEST_ASSERT_EQUAL_INT(0, auth_guardar_password(g_db, "ana", "Otra12"));
    mock_base_fallar_sql(NULL);
    mock_base_fallar(2, 0); /* prepara bien y no puede escribir */
    TEST_ASSERT_EQUAL_INT(0, auth_guardar_password(g_db, "ana", "Otra12"));
    mock_base_fallar(0, 0);
    TEST_ASSERT_EQUAL_INT(1, entero(g_db, intacto));
    TEST_ASSERT_EQUAL_INT(1, auth_guardar_password(g_db, "ana", "Otra12"));
    TEST_ASSERT_EQUAL_INT(0, entero(g_db, intacto));
    TEST_ASSERT_EQUAL_INT(1, auth_verify_user_password(g_db, "ana", "Otra12"));
}

static void test_verificar_la_contrasena_de_un_usuario(void)
{
    agregar_con_clave(g_db, "ana");
    sql(g_db, "INSERT INTO local_users(username, password_salt, password_hash) "
        "VALUES('libre', '', '')");
    TEST_ASSERT_EQUAL_INT(0, auth_verify_user_password(g_db, "nadie", "Clave1"));
    TEST_ASSERT_EQUAL_INT(1, auth_verify_user_password(g_db, "libre", "cualquiera"));
    TEST_ASSERT_EQUAL_INT(0, auth_verify_user_password(g_db, "ana", "Clave2"));
    TEST_ASSERT_EQUAL_INT(1, auth_verify_user_password(g_db, "ana", "Clave1"));
    /* Entrar migra el hash viejo. */
    TEST_ASSERT_EQUAL_INT(1, entero(g_db, "SELECT COUNT(*) FROM local_users WHERE username='ana'"
                                    " AND password_hash LIKE 'pbkdf2-sha256$600000$%'"));
}

static void entrar_con_clave(void)
{
    g_res = auth_prompt_password_login(g_db, "ana");
}

static void test_un_intento_sin_lectura_no_verifica(void)
{
    agregar_con_clave(g_db, "ana");
    g_falla = "leer_contrasena";
    mono_guion(entrar_con_clave, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_FALSE(contiene("Contrasena incorrecta"));
}

static void abrir_para_el_activo(void)
{
    sqlite3 *base = NULL;
    const char *nombre = NULL;
    g_res = auth_open_for_active_user(&base, &nombre);
    TEST_ASSERT_NULL(base);
    TEST_ASSERT_NULL(nombre);
}

static void test_sin_sesion_no_se_abre_el_registro(void)
{
    g_falla = "activo";
    g_activo = NULL;
    g_res = 7;
    mono_guion(abrir_para_el_activo, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No hay sesion activa."));
    g_activo = "";
    g_res = 7;
    mono_guion(abrir_para_el_activo, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No hay sesion activa."));
}

static void confirmar_actual(void)
{
    g_res = auth_confirm_current_password(g_db, "ana", "Actual: ", "No es.");
}

static void test_sin_leer_la_actual_no_se_confirma(void)
{
    agregar_con_clave(g_db, "ana");
    g_falla = "leer_contrasena";
    mono_guion(confirmar_actual, "\n");
    g_db = NULL; /* la funcion ya la cerro */
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No es."));
}

static void registrar(void)
{
    g_res = auth_registrar_usuario_interactivo(g_db);
}

static void test_registrar_sin_respuesta_no_crea(void)
{
    g_res = 7;
    mono_guion(registrar, "Ana\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_INT(0, auth_user_count(g_db));
}

static void test_registrar_con_contrasena(void)
{
    g_falla = "leer_contrasena";
    g_res = 7;
    mono_guion(registrar, "Ana\nS\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    g_pass_quedan = 1;
    g_res = 7;
    mono_guion(registrar, "Ana\ns\nClave1\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("Fortaleza estimada: MEDIA"));
    TEST_ASSERT_EQUAL_INT(0, auth_user_count(g_db));
    g_falla = NULL;
    mono_guion(registrar, "Ana\nS\nClave1\nClave1\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_INT(1, auth_verify_user_password(g_db, "Ana", "Clave1"));
}

static void elegir(void)
{
    g_res = auth_seleccionar_usuario(g_db, g_nombre, sizeof(g_nombre));
}

static void test_elegir_usuario_dentro_de_la_lista(void)
{
    TEST_ASSERT_EQUAL_INT(0, auth_seleccionar_usuario(g_db, NULL, sizeof(g_nombre)));
    TEST_ASSERT_EQUAL_INT(0, auth_seleccionar_usuario(g_db, g_nombre, 0));
    g_res = 7;
    mono_guion(elegir, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("", mono_salida());

    sql(g_db, "INSERT INTO local_users(username) VALUES('ana'), ('leo')");
    static const char *const fuera[] = {"0\n", "-1\n", "3\n"};
    for (int i = 0; i < 3; i++)
    {
        snprintf(g_nombre, sizeof(g_nombre), "antes");
        g_res = 7;
        mono_guion(elegir, fuera[i]);
        TEST_ASSERT_EQUAL_INT(0, g_res);
        TEST_ASSERT_EQUAL_STRING("antes", g_nombre);
    }
    mono_guion(elegir, "2\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("leo", g_nombre);
}

static void test_la_lista_para_en_64_y_admite_nombre_nulo(void)
{
    sql(g_db, "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i+1 FROM n WHERE i<64) "
        "INSERT INTO local_users(username) SELECT printf('u%02d', i) FROM n;"
        "INSERT INTO local_users(username) VALUES(NULL)");
    mono_guion(elegir, "65\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    /* El NULL ordena primero: entra como texto vacio y u64 queda fuera. */
    TEST_ASSERT_TRUE(contiene("1. \r\n2. u01"));
    TEST_ASSERT_TRUE(contiene("64. u63"));
    TEST_ASSERT_FALSE(contiene("65. "));
}

static void test_el_unico_usuario(void)
{
    char nombre[16] = "antes";
    TEST_ASSERT_EQUAL_INT(0, auth_get_single_username(g_db, NULL, sizeof(nombre)));
    TEST_ASSERT_EQUAL_INT(0, auth_get_single_username(g_db, nombre, 0));
    TEST_ASSERT_EQUAL_INT(0, auth_get_single_username(g_db, nombre, sizeof(nombre)));
    TEST_ASSERT_EQUAL_STRING("antes", nombre);
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(0, auth_get_single_username(g_db, nombre, sizeof(nombre)));
    TEST_ASSERT_EQUAL_STRING("antes", nombre);
    mock_base_fallar(0, 0);
    sql(g_db, "INSERT INTO local_users(username) VALUES(NULL)");
    TEST_ASSERT_EQUAL_INT(0, auth_get_single_username(g_db, nombre, sizeof(nombre)));
    TEST_ASSERT_EQUAL_STRING("", nombre);
}

static void un_usuario(void)
{
    g_res = auth_flujo_un_usuario(g_db, g_nombre, sizeof(g_nombre));
}

static void test_flujo_de_un_usuario_sin_cargarlo(void)
{
    g_res = 7;
    mono_guion(un_usuario, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No se pudo cargar el usuario local."));
}

static void varios(void)
{
    g_res = auth_menu_multiusuario(g_db, g_nombre, sizeof(g_nombre));
}

static void test_contrasena_mala_en_el_menu_de_varios(void)
{
    agregar_con_clave(g_db, "ana");
    agregar_con_clave(g_db, "leo");
    mono_guion(varios, "1\n1\nmala1\nmala2\nmala3\n");
    TEST_ASSERT_EQUAL_INT(-1, g_res);
    TEST_ASSERT_TRUE(contiene("Intentos restantes: 0"));
    TEST_ASSERT_TRUE(contiene("Acceso denegado."));
    mono_guion(varios, "1\n2\nClave1\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("leo", g_nombre);
}

/* ----------------------------------------------------------- menu de usuario */

/* Registro en disco del sandbox con @p nombre y su contrasena, y sesion activa. */
static void sesion_con_clave(const char *nombre)
{
    sqlite3 *base = NULL;
    ruta_usuarios();
    TEST_ASSERT_TRUE(auth_open(&base));
    agregar_con_clave(base, nombre);
    sqlite3_close(base);
    TEST_ASSERT_TRUE(db_set_active_user(nombre));
}

static void test_cambiar_contrasena_sin_leer_la_nueva_o_la_confirmacion(void)
{
    const char *intacto = "SELECT COUNT(*) FROM local_users WHERE password_salt='" SAL "'";
    sesion_con_clave("ana");
    g_falla = "leer_contrasena";
    g_pass_quedan = 1; /* solo la actual */
    mono_guion(configurar_o_cambiar_password_usuario, "Clave1\n\n");
    TEST_ASSERT_FALSE(contiene("Fortaleza"));
    TEST_ASSERT_FALSE(contiene("actualizada"));
    /* Entrar ya migro el hash; lo que no debe cambiar es la contrasena. */
    TEST_ASSERT_EQUAL_INT(0, en_disco(intacto));
    long long largo = en_disco("SELECT length(password_hash) FROM local_users");
    g_pass_quedan = 2; /* la actual y la nueva */
    mono_guion(configurar_o_cambiar_password_usuario, "Clave1\nOtra12\n\n");
    TEST_ASSERT_TRUE(contiene("Las contrasenas no coinciden."));
    TEST_ASSERT_FALSE(contiene("actualizada"));
    TEST_ASSERT_EQUAL_INT64(largo, en_disco("SELECT length(password_hash) FROM local_users"));
}

static void test_eliminar_la_cuenta_sin_sesion(void)
{
    sesion_con_clave("ana");
    g_falla = "activo";
    g_activo = NULL;
    mono_guion(eliminar_mi_cuenta_local, "\n");
    TEST_ASSERT_TRUE(contiene("No hay sesion activa."));
    TEST_ASSERT_FALSE(contiene("IRREVERSIBLE"));
    g_activo = "";
    mono_guion(eliminar_mi_cuenta_local, "\n");
    TEST_ASSERT_TRUE(contiene("No hay sesion activa."));
    TEST_ASSERT_EQUAL_INT(1, en_disco("SELECT COUNT(*) FROM local_users"));
}

static void test_eliminar_la_cuenta_sin_registro(void)
{
    sesion_con_clave("ana");
    g_falla = "open_con_conexion";
    mono_guion(eliminar_mi_cuenta_local, "s\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo abrir el registro de usuarios."));
    TEST_ASSERT_FALSE(contiene("Cuenta eliminada"));
    g_falla = NULL;
    TEST_ASSERT_EQUAL_INT(1, en_disco("SELECT COUNT(*) FROM local_users"));
}

static void test_eliminar_la_cuenta_con_la_contrasena_mala(void)
{
    sesion_con_clave("ana");
    mono_guion(eliminar_mi_cuenta_local, "s\nmala1\n\n");
    TEST_ASSERT_TRUE(contiene("Contrasena incorrecta."));
    TEST_ASSERT_FALSE(contiene("Cuenta eliminada"));
    TEST_ASSERT_EQUAL_INT(1, en_disco("SELECT COUNT(*) FROM local_users"));
}

static void test_activar_sin_base_temporal(void)
{
    g_falla = "open_con_conexion";
    TEST_ASSERT_EQUAL_INT(-1, auth_test_activar_usuario("otro"));
    TEST_ASSERT_EQUAL_STRING(g_perfil, db_get_active_user());
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_usuarios"))
    {
        return 1;
    }
    snprintf(g_perfil, sizeof(g_perfil), "%s", db_get_active_user());
    UNITY_BEGIN();
    RUN_TEST(test_la_sal_necesita_33_lugares);
    RUN_TEST(test_fnv_sin_texto_es_la_base);
    RUN_TEST(test_el_hash_entra_justo_o_queda_vacio);
    RUN_TEST(test_construir_el_hash_sin_datos);
    RUN_TEST(test_hashes_mal_formados_no_coinciden);
    RUN_TEST(test_pedir_rehash_solo_si_coincide_y_es_viejo);
    RUN_TEST(test_reglas_de_contrasena);
    RUN_TEST(test_fortaleza_segun_largo_y_clases);
    RUN_TEST(test_armar_la_ruta_del_perfil_sin_lugar);
    RUN_TEST(test_sin_localappdata_se_usa_la_carpeta_local);
    RUN_TEST(test_nombres_de_usuario_validos);
    RUN_TEST(test_punteros_nulos_no_abren_ni_cuentan);
    RUN_TEST(test_sin_carpeta_de_copias);
    RUN_TEST(test_una_copia_que_falla_se_anota);
    RUN_TEST(test_recuperar_la_copia_puede_fallar);
    RUN_TEST(test_un_archivo_que_no_abre_no_existe);
    RUN_TEST(test_normalizar_un_nombre_viejo);
    RUN_TEST(test_no_se_abre_una_base_vieja_que_no_esta_o_no_abre);
    RUN_TEST(test_campos_nulos_de_la_base_vieja);
    RUN_TEST(test_importar_de_la_base_vieja);
    RUN_TEST(test_donde_se_busca_la_base_vieja);
    RUN_TEST(test_guardar_un_usuario);
    RUN_TEST(test_leer_sal_y_hash);
    RUN_TEST(test_cambiar_la_contrasena_guardada);
    RUN_TEST(test_verificar_la_contrasena_de_un_usuario);
    RUN_TEST(test_un_intento_sin_lectura_no_verifica);
    RUN_TEST(test_sin_sesion_no_se_abre_el_registro);
    RUN_TEST(test_sin_leer_la_actual_no_se_confirma);
    RUN_TEST(test_registrar_sin_respuesta_no_crea);
    RUN_TEST(test_registrar_con_contrasena);
    RUN_TEST(test_elegir_usuario_dentro_de_la_lista);
    RUN_TEST(test_la_lista_para_en_64_y_admite_nombre_nulo);
    RUN_TEST(test_el_unico_usuario);
    RUN_TEST(test_flujo_de_un_usuario_sin_cargarlo);
    RUN_TEST(test_contrasena_mala_en_el_menu_de_varios);
    RUN_TEST(test_cambiar_contrasena_sin_leer_la_nueva_o_la_confirmacion);
    RUN_TEST(test_eliminar_la_cuenta_sin_sesion);
    RUN_TEST(test_eliminar_la_cuenta_sin_registro);
    RUN_TEST(test_eliminar_la_cuenta_con_la_contrasena_mala);
    RUN_TEST(test_activar_sin_base_temporal);
    entorno_cerrar();
    return UNITY_END();
}
