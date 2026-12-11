/*
 * Hash de contrasenas: SHA-256 y PBKDF2-HMAC-SHA256 contra vectores conocidos
 * (calculados con hashlib de Python), formato guardado, compatibilidad con el
 * hash viejo (FNV-1a) y su migracion al verificar.
 */
#include "test_db_fixture.h"
#include "pbkdf2_sha256.h"
#include "random_utils.h"
#include "utils.h"
#include <string.h>

#define PERFIL_TEST "test_password"
#define SAL "00112233445566778899aabbccddeeff"
#define CLAVE "Clave123"
/* Lo que guardaba la version anterior para SAL y CLAVE. */
#define HASH_VIEJO "5ba679873c1b95b4"
#define HASH_NUEVO                                                                                 \
    "pbkdf2-sha256$600000$86a7cf024ef0fe1f078ec6aa32eb2023962df97e8d6f6bf387e3bd24a3614687"

void setUp(void)
{
    abrir_base_limpia();
}

void tearDown(void)
{
    cerrar_y_borrar_base();
}

static void a_hex(const unsigned char *bytes, size_t n, char *salida)
{
    for (size_t i = 0; i < n; i++)
    {
        snprintf(salida + i * 2, 3, "%02x", bytes[i]);
    }
}

static void assert_sha256(const char *texto, const char *esperado)
{
    unsigned char digest[SHA256_DIGEST_LEN];
    char hex[SHA256_DIGEST_LEN * 2 + 1];
    sha256((const unsigned char *)texto, strlen(texto), digest);
    a_hex(digest, sizeof(digest), hex);
    TEST_ASSERT_EQUAL_STRING(esperado, hex);
}

static void assert_pbkdf2(const char *clave, const char *sal, unsigned long iteraciones,
                          size_t largo, const char *esperado)
{
    unsigned char derivada[64];
    char hex[129];
    TEST_ASSERT_TRUE(pbkdf2_hmac_sha256((const unsigned char *)clave, strlen(clave),
                                        (const unsigned char *)sal, strlen(sal), iteraciones,
                                        derivada, largo));
    a_hex(derivada, largo, hex);
    TEST_ASSERT_EQUAL_STRING(esperado, hex);
}

static void test_sha256_vectores(void)
{
    assert_sha256("", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    assert_sha256("abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    /* 56 bytes: el relleno ocupa un bloque extra. */
    assert_sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
                  "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}

static void test_pbkdf2_vectores(void)
{
    assert_pbkdf2("passwd", "salt", 1, 64,
                  "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc"
                  "49ca9cccf179b645991664b39d77ef317c71b845b1e30bd509112041d3a19783");
    assert_pbkdf2("password", "salt", 4096, 32,
                  "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a");
    assert_pbkdf2("Password", "NaCl", 80000, 64,
                  "4ddcd8f60b98be21830cee5ef22701f9641a4418d04c0414aeff08876b34ab56"
                  "a1d425a1225833549adb841b51c9b3176a272bdebba1d078478f62b397f33c8d");
}

/* Largos 55/56/63/64: los bordes del relleno de SHA-256. */
static void test_sha256_bordes_de_relleno(void)
{
    static const char *esperados[] = {
        "e7313d333c272e639f790978283f9eb392e843d0f29b7016828bb1daa4aac70b",
        "4324d65f3c103567f5589c710bc08f8523f929a9272e3af36fc968e52abc6c27",
        "81c80242132f230c3bd41b3e63bbcff16107339549214a99614ff26664625055",
        "39e3d7b6b5d075d37d053ad89b24b41bef4f3c29760c84447cab3f3be1882241"};
    static const size_t largos[] = {55, 56, 63, 64};
    unsigned char datos[64];
    unsigned char digest[SHA256_DIGEST_LEN];
    char hex[SHA256_DIGEST_LEN * 2 + 1];

    for (size_t i = 0; i < sizeof(datos); i++)
    {
        datos[i] = (unsigned char)((i * 7 + 3) % 256);
    }
    for (size_t k = 0; k < 4; k++)
    {
        sha256(datos, largos[k], digest);
        a_hex(digest, sizeof(digest), hex);
        TEST_ASSERT_EQUAL_STRING(esperados[k], hex);
    }
}

/* Las mismas 600.000 iteraciones que usa la app. */
static void test_pbkdf2_iteraciones_reales(void)
{
    assert_pbkdf2("hunter2", "d1d2d3d4d5d6d7d8d9d0d1d2d3d4d5d6", 600000, 32,
                  "395c99018801326d6cda1a848c14db6e8697499bd026a32e4e61ddceca583257");
}

static void test_pbkdf2_rechaza_parametros_invalidos(void)
{
    unsigned char derivada[32];
    TEST_ASSERT_FALSE(pbkdf2_hmac_sha256((const unsigned char *)"x", 1,
                                         (const unsigned char *)"s", 1, 0, derivada, 32));
    TEST_ASSERT_FALSE(pbkdf2_hmac_sha256((const unsigned char *)"x", 1,
                                         (const unsigned char *)"s", 1, 1, NULL, 32));
}

static void test_hash_nuevo_formato(void)
{
    char hash[AUTH_HASH_SIZE];
    auth_build_password_hash(CLAVE, SAL, hash, sizeof(hash));
    TEST_ASSERT_EQUAL_STRING(HASH_NUEVO, hash);
}

static void test_hash_nuevo_no_entra_en_buffer_chico(void)
{
    char hash[17] = "x";
    auth_build_password_hash(CLAVE, SAL, hash, sizeof(hash));
    TEST_ASSERT_EQUAL_STRING("", hash);
}

static void test_coincide_hash_nuevo(void)
{
    int rehash = -1;
    TEST_ASSERT_TRUE(auth_password_matches(CLAVE, SAL, HASH_NUEVO, &rehash));
    TEST_ASSERT_EQUAL_INT(0, rehash);
    TEST_ASSERT_FALSE(auth_password_matches("Clave124", SAL, HASH_NUEVO, &rehash));
}

static void test_coincide_hash_viejo_y_pide_regenerarlo(void)
{
    int rehash = 0;
    TEST_ASSERT_TRUE(auth_password_matches(CLAVE, SAL, HASH_VIEJO, &rehash));
    TEST_ASSERT_EQUAL_INT(1, rehash);
    rehash = 0;
    TEST_ASSERT_FALSE(auth_password_matches("Clave124", SAL, HASH_VIEJO, &rehash));
    TEST_ASSERT_EQUAL_INT(0, rehash);
}

static void test_hash_guardado_invalido_no_coincide(void)
{
    int rehash = 0;
    TEST_ASSERT_FALSE(auth_password_matches(CLAVE, SAL, "", &rehash));
    TEST_ASSERT_FALSE(auth_password_matches(CLAVE, SAL, "pbkdf2-sha256$0$00", &rehash));
    TEST_ASSERT_FALSE(auth_password_matches(CLAVE, SAL, "pbkdf2-sha256$abc$00", &rehash));
    /* Por encima del tope: se rechaza sin calcular (no cuelga el login). */
    TEST_ASSERT_FALSE(auth_password_matches(CLAVE, SAL, "pbkdf2-sha256$10000001$00", &rehash));
    TEST_ASSERT_FALSE(auth_password_matches(CLAVE, SAL, "pbkdf2-sha256$600000$zz", &rehash));
    TEST_ASSERT_FALSE(auth_password_matches(CLAVE, SAL, NULL, &rehash));
}

static void test_set_user_password_guarda_formato_nuevo(void)
{
    TEST_ASSERT_TRUE(set_user_password(CLAVE));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT password_hash LIKE 'pbkdf2-sha256$600000$%' "
                                           "AND length(password_hash) = 85 FROM usuario "
                                           "WHERE id = 1;"));
    TEST_ASSERT_TRUE(verify_user_password(CLAVE));
    TEST_ASSERT_FALSE(verify_user_password("Clave124"));
}

static void test_verificar_migra_el_hash_viejo(void)
{
    exec_ok("INSERT OR REPLACE INTO usuario(id, nombre, password_salt, password_hash) "
            "VALUES(1, 'Test', '" SAL "', '" HASH_VIEJO "');");

    TEST_ASSERT_FALSE(verify_user_password("Clave124"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT password_hash = '" HASH_VIEJO "' FROM usuario "
                                           "WHERE id = 1;"));

    TEST_ASSERT_TRUE(verify_user_password(CLAVE));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT password_hash LIKE 'pbkdf2-sha256$%' "
                                           "AND password_salt <> '" SAL "' FROM usuario "
                                           "WHERE id = 1;"));
    TEST_ASSERT_TRUE(verify_user_password(CLAVE));
    TEST_ASSERT_FALSE(verify_user_password("Clave124"));
}

/* Un nombre que no sirve como perfil no inicia sesion: antes se entraba igual
 * con el perfil anterior (al arrancar, la base compartida mifutbol.db). */
static void test_login_con_perfil_invalido_no_entra(void)
{
    char largo[200];
    memset(largo, 'a', sizeof(largo) - 1);
    largo[sizeof(largo) - 1] = '\0';
    char antes[128];
    snprintf(antes, sizeof(antes), "%s", db_get_active_user());

    TEST_ASSERT_EQUAL_INT(0, auth_test_activar_usuario(largo));
    TEST_ASSERT_EQUAL_INT(0, auth_test_activar_usuario(""));
    TEST_ASSERT_EQUAL_STRING(antes, db_get_active_user());

    /* Un nombre valido sigue entrando. */
    TEST_ASSERT_EQUAL_INT(1, auth_test_activar_usuario(PERFIL_TEST));
    TEST_ASSERT_EQUAL_STRING(PERFIL_TEST, db_get_active_user());
}

/* Sin generador aleatorio no se guarda una contrasena: la sal de respaldo
 * (reloj y hora) era predecible y se repetia entre usuarios del mismo segundo. */
static void test_sin_aleatoriedad_no_guarda_password(void)
{
    char sal[33] = "x";
    random_test_fallar = 1;
    int ok_sal = auth_generate_salt_hex(sal, sizeof(sal));
    int ok_guardar = set_user_password(CLAVE);
    random_test_fallar = 0;

    TEST_ASSERT_EQUAL_INT(0, ok_sal);
    TEST_ASSERT_EQUAL_STRING("", sal);
    TEST_ASSERT_EQUAL_INT(0, ok_guardar);
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM usuario"
                                           " WHERE COALESCE(password_hash, '') <> '';"));

    /* Con generador, la sal sigue siendo de 32 hex y la contrasena se guarda. */
    TEST_ASSERT_EQUAL_INT(1, auth_generate_salt_hex(sal, sizeof(sal)));
    TEST_ASSERT_EQUAL_size_t(32, strlen(sal));
    TEST_ASSERT_TRUE(set_user_password(CLAVE));
}

int main(void)
{
    if (!fixture_iniciar(PERFIL_TEST, NULL, 0, NULL))
    {
        return 1;
    }

    UNITY_BEGIN();

    RUN_TEST(test_sha256_vectores);
    RUN_TEST(test_pbkdf2_vectores);
    RUN_TEST(test_sha256_bordes_de_relleno);
    RUN_TEST(test_pbkdf2_iteraciones_reales);
    RUN_TEST(test_pbkdf2_rechaza_parametros_invalidos);
    RUN_TEST(test_hash_nuevo_formato);
    RUN_TEST(test_hash_nuevo_no_entra_en_buffer_chico);
    RUN_TEST(test_coincide_hash_nuevo);
    RUN_TEST(test_coincide_hash_viejo_y_pide_regenerarlo);
    RUN_TEST(test_hash_guardado_invalido_no_coincide);
    RUN_TEST(test_set_user_password_guarda_formato_nuevo);
    RUN_TEST(test_verificar_migra_el_hash_viejo);
    RUN_TEST(test_login_con_perfil_invalido_no_entra);
    RUN_TEST(test_sin_aleatoriedad_no_guarda_password);

    return fixture_terminar();
}
