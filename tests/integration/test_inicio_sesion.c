/* Pantalla de entrada: primer usuario, contrasena, varios usuarios e
 * importacion del usuario de las versiones sin inicio de sesion. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "random_utils.h"
#include "sqlite3.h"
#include "usuarios.h"
#include "utils.h"

#include <stdio.h>
#include <string.h>

#define PERFIL "inicio_sesion"

static int g_entro;

static void entrar(void)
{
    g_entro = iniciar_sesion_multiusuario_local();
}

static const char *ruta_datos(const char *archivo)
{
    static char ruta[1200];
#ifdef _WIN32
    char base[900];
    utils_get_env_var_copy("LOCALAPPDATA", base, sizeof(base));
    snprintf(ruta, sizeof(ruta), "%s\\MiFutbolC\\data\\%s", base, archivo);
#else
    snprintf(ruta, sizeof(ruta), "./data/%s", archivo);
#endif
    return ruta;
}

static const char *ruta_copia(void)
{
    static char ruta[1200];
    app_build_path(ruta, sizeof(ruta), get_backups_dir(), "users.db");
    return ruta;
}

static void sql_en(const char *archivo, const char *sql)
{
    sqlite3 *otra = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(ruta_datos(archivo), &otra));
    TEST_ASSERT_EQUAL_INT_MESSAGE(SQLITE_OK, sqlite3_exec(otra, sql, NULL, NULL, NULL),
                                  sqlite3_errmsg(otra));
    sqlite3_close(otra);
}

static const char *texto_de_usuarios(const char *sql)
{
    static char valor[256];
    sqlite3 *otra = NULL;
    sqlite3_stmt *stmt = NULL;
    valor[0] = '\0';
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(ruta_datos("users.db"), &otra));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(otra, sql, -1, &stmt, NULL));
    if (sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_text(stmt, 0))
    {
        snprintf(valor, sizeof(valor), "%s", (const char *)sqlite3_column_text(stmt, 0));
    }
    sqlite3_finalize(stmt);
    sqlite3_close(otra);
    return valor;
}

void setUp(void)
{
#ifdef _WIN32
    /* Lo que sigue borra usuarios: nunca fuera de la carpeta de pruebas. */
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(ruta_datos("users.db"), mock_sandbox()), ruta_datos("users.db"));
#endif
    TEST_ASSERT_TRUE(entorno_base_limpia());
    /* No se borra el archivo: un intento denegado sale con exit() y lo deja abierto. */
    sql_en("users.db", "DROP TABLE IF EXISTS local_users");
    remove(ruta_datos("mifutbol.db"));
    remove(ruta_copia());
    g_entro = -1;
}

void tearDown(void)
{
    TEST_ASSERT_TRUE(db_set_active_user(PERFIL));
}

static void test_primer_usuario_sin_contrasena(void)
{
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(entrar, "Ana\nn\n1\n"));
    TEST_ASSERT_EQUAL_INT(1, g_entro);
    TEST_ASSERT_EQUAL_STRING("Ana", db_get_active_user());
    TEST_ASSERT_EQUAL_STRING("", texto_de_usuarios("SELECT password_hash FROM local_users"));
}

static void test_usuario_invalido_o_claves_distintas_no_crean_nada(void)
{
    /* Corto, con simbolos, clave debil, claves distintas; despues, uno valido. */
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(entrar,
                          "ab\nana maria!\nAna\ns\ndebil\nAna\ns\nClave123\nClave124\nLuis\nn\n1\n"));
    TEST_ASSERT_EQUAL_STRING("Luis", db_get_active_user());
    TEST_ASSERT_EQUAL_STRING("1", texto_de_usuarios("SELECT COUNT(*) FROM local_users"));
}

static void test_contrasena_correcta_despues_de_un_error(void)
{
    mono_guion(entrar, "Ana\ns\nClave123\nClave123\n1\n");
    TEST_ASSERT_EQUAL_INT(1, g_entro);
    TEST_ASSERT_NOT_NULL(strstr(texto_de_usuarios("SELECT password_hash FROM local_users"),
                                "pbkdf2-sha256$600000$"));
    TEST_ASSERT_TRUE(db_set_active_user("nadie"));
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(entrar, "Mala1234\nClave123\n"));
    TEST_ASSERT_EQUAL_INT(1, g_entro);
    TEST_ASSERT_EQUAL_STRING("Ana", db_get_active_user());
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Intentos restantes: 2"));
}

static void test_sin_la_contrasena_no_se_entra(void)
{
    mono_guion(entrar, "Ana\ns\nClave123\nClave123\n1\n");
    TEST_ASSERT_TRUE(db_set_active_user("nadie"));
    g_entro = -1;
    /* Tres errores y la entrada cerrada: la app termina sin activar el perfil. */
    MonoFin fin = mono_guion(entrar, "Mala1234\nMala1234\nMala1234\n");
    TEST_ASSERT_NOT_EQUAL(MONO_ATASCADO, fin);
    TEST_ASSERT_NOT_EQUAL(1, g_entro);
    TEST_ASSERT_EQUAL_STRING("nadie", db_get_active_user());
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Acceso denegado"));
}

static void test_cambiar_y_quitar_la_contrasena(void)
{
    char antes[256];
    mono_guion(entrar, "Ana\nn\n1\n");
    mono_guion(menu_usuario, "4\nClave1234\nOtra1234\n\n0\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "no coinciden"));
    TEST_ASSERT_EQUAL_STRING("", texto_de_usuarios("SELECT password_hash FROM local_users"));
    mono_guion(menu_usuario, "4\nClave1234\nClave1234\n\n0\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "actualizada correctamente"));
    snprintf(antes, sizeof(antes), "%s", texto_de_usuarios("SELECT password_hash FROM local_users"));

    /* Sin la actual no se cambia ni se quita. */
    mono_guion(menu_usuario, "4\nEquivocada1\n\n0\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Contrasena actual incorrecta"));
    mono_guion(menu_usuario, "5\nEquivocada1\n\n0\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Contrasena incorrecta"));
    mono_guion(menu_usuario, "4\nClave1234\nsinnumeros\n\n0\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "mayuscula"));
    TEST_ASSERT_EQUAL_STRING(antes, texto_de_usuarios("SELECT password_hash FROM local_users"));

    mono_guion(menu_usuario, "4\nClave1234\nNueva5678\nNueva5678\n\n0\n");
    TEST_ASSERT_TRUE(db_set_active_user("nadie"));
    mono_guion(entrar, "Clave1234\nNueva5678\n");
    TEST_ASSERT_EQUAL_INT(1, g_entro);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Intentos restantes: 2"));

    mono_guion(menu_usuario, "5\nNueva5678\n\n0\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "eliminada correctamente"));
    TEST_ASSERT_EQUAL_STRING("", texto_de_usuarios("SELECT password_hash FROM local_users"));
}

/* La contrasena guardada por una version vieja sirve y se guarda con el formato actual. */
static void test_contrasena_con_el_formato_viejo(void)
{
    mono_guion(entrar, "Ana\ns\nClave123\nClave123\n1\n");
    sql_en("users.db", "UPDATE local_users SET password_salt = '00112233445566778899aabbccddeeff', "
                       "password_hash = '5ba679873c1b95b4'");
    mono_guion(entrar, "Mala1234\nClave123\n");
    TEST_ASSERT_EQUAL_INT(1, g_entro);
    TEST_ASSERT_EQUAL_STRING("1", texto_de_usuarios("SELECT password_hash LIKE 'pbkdf2-sha256$600000$%' "
                             "AND password_salt <> '00112233445566778899aabbccddeeff' FROM local_users"));
    g_entro = -1;
    mono_guion(entrar, "Clave123\n");
    TEST_ASSERT_EQUAL_INT(1, g_entro);
}

/* Sin numeros al azar la sal seria predecible: no se crea la cuenta. */
static void test_sin_aleatoriedad_no_se_guarda_la_contrasena(void)
{
    random_test_fallar = 1;
    mono_guion(entrar, "Ana\ns\nClave123\nClave123\n1\n");
    random_test_fallar = 0;
    TEST_ASSERT_EQUAL_STRING("0", texto_de_usuarios("SELECT COUNT(*) FROM local_users WHERE password_hash <> ''"));
}

static void test_elegir_entre_varios_usuarios(void)
{
    mono_guion(entrar, "Ana\nn\n1\n");
    sql_en("users.db", "INSERT INTO local_users(username) VALUES('Luis')");
    /* Opcion inexistente, alta repetida, alta valida, volver, y entra Luis. */
    TEST_ASSERT_EQUAL_INT(MONO_OK,
                          mono_guion(entrar, "9\n2\nAna\n2\nMara\nn\n1\n0\n1\n2\n"));
    TEST_ASSERT_EQUAL_INT(1, g_entro);
    TEST_ASSERT_EQUAL_STRING("Luis", db_get_active_user());
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Ese usuario ya existe."));
    TEST_ASSERT_EQUAL_STRING("3", texto_de_usuarios("SELECT COUNT(*) FROM local_users"));
    mono_guion(entrar, "0\n");
    TEST_ASSERT_EQUAL_INT(0, g_entro);
}

static void test_importa_el_usuario_antiguo_con_su_contrasena(void)
{
    char hash[128];
    char sql[400];
    auth_build_password_hash("Clave123", "0123456789abcdef0123456789abcdef", hash, sizeof(hash));
    snprintf(sql, sizeof(sql), "CREATE TABLE usuario(id INTEGER PRIMARY KEY, nombre TEXT, "
             "password_salt TEXT, password_hash TEXT); INSERT INTO usuario VALUES(1, 'Juan Perez', "
             "'0123456789abcdef0123456789abcdef', '%s')", hash);
    sql_en("mifutbol.db", sql);
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(entrar, "Clave123\n"));
    TEST_ASSERT_EQUAL_INT(1, g_entro);
    TEST_ASSERT_EQUAL_STRING("Juan_Perez", db_get_active_user());
}

static void test_importa_el_usuario_antiguo_sin_contrasena(void)
{
    sql_en("mifutbol.db", "CREATE TABLE usuario(id INTEGER PRIMARY KEY, nombre TEXT); "
                          "INSERT INTO usuario VALUES(7, 'Yo')");
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(entrar, ""));
    TEST_ASSERT_EQUAL_INT(1, g_entro);
    TEST_ASSERT_EQUAL_STRING("usuario", db_get_active_user()); /* menos de 3 letras */
}

/* users.db no tenia copia: si se perdia, no habia de donde recuperar las cuentas. */
static void test_las_cuentas_se_recuperan_de_su_copia(void)
{
    mono_guion(entrar, "Ana\ns\nClave123\nClave123\n1\n");
    sql_en("users.db", "INSERT INTO local_users(username) VALUES('Luis')");
    mono_guion(entrar, "1\n2\n");
    TEST_ASSERT_EQUAL_STRING("Luis", db_get_active_user());

    sql_en("users.db", "DROP TABLE local_users");
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(entrar, "s\n1\n1\nClave123\n"));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(mono_salida(), "copia con 2 usuario(s)"), mono_salida());
    TEST_ASSERT_EQUAL_INT(1, g_entro);
    TEST_ASSERT_EQUAL_STRING("Ana", db_get_active_user());
    TEST_ASSERT_EQUAL_STRING("2", texto_de_usuarios("SELECT COUNT(*) FROM local_users"));

    /* Si no se quiere, se empieza de cero. */
    sql_en("users.db", "DROP TABLE local_users");
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(entrar, "n\nMara\nn\n1\n"));
    TEST_ASSERT_EQUAL_STRING("Mara", db_get_active_user());
    TEST_ASSERT_EQUAL_STRING("1", texto_de_usuarios("SELECT COUNT(*) FROM local_users"));

    /* Una cuenta eliminada a pedido no vuelve desde la copia. */
    TEST_ASSERT_EQUAL_INT(MONO_SALIO, mono_guion(menu_usuario, "6\ns\n"));
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(entrar, "Nora\nn\n1\n"));
    TEST_ASSERT_NULL(strstr(mono_salida(), "copia con"));
    TEST_ASSERT_EQUAL_STRING("Nora", db_get_active_user());
}

static void test_una_copia_danada_no_impide_entrar(void)
{
    entorno_escribir(ruta_copia(), "esto no es una base", 19);
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(entrar, "Ana\nn\n1\n"));
    TEST_ASSERT_EQUAL_STRING("Ana", db_get_active_user());
    TEST_ASSERT_NULL(strstr(mono_salida(), "copia con"));
}

int main(void)
{
    if (!entorno_abrir(PERFIL))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_primer_usuario_sin_contrasena);
    RUN_TEST(test_usuario_invalido_o_claves_distintas_no_crean_nada);
    RUN_TEST(test_contrasena_correcta_despues_de_un_error);
    RUN_TEST(test_sin_la_contrasena_no_se_entra);
    RUN_TEST(test_cambiar_y_quitar_la_contrasena);
    RUN_TEST(test_contrasena_con_el_formato_viejo);
    RUN_TEST(test_sin_aleatoriedad_no_se_guarda_la_contrasena);
    RUN_TEST(test_elegir_entre_varios_usuarios);
    RUN_TEST(test_importa_el_usuario_antiguo_con_su_contrasena);
    RUN_TEST(test_importa_el_usuario_antiguo_sin_contrasena);
    RUN_TEST(test_las_cuentas_se_recuperan_de_su_copia);
    RUN_TEST(test_una_copia_danada_no_impide_entrar);
    entorno_cerrar();
    return UNITY_END();
}
