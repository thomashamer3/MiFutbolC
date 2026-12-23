/*
 * Tests de utils.c - usuarios locales, contrasenas y gestion de perfil.
 *
 * Cubre:
 *   - utils_clamp_int / utils_clamp_float (limites).
 *   - auth_generate_salt_hex (formato y buffer chico).
 *   - auth_build_password_hash (formato pbkdf2-sha256$<iter>$<hex>).
 *   - auth_password_matches: PBKDF2 con iteraciones bajas (dispara rehash),
 *     formato legado FNV-1a, iteraciones invalidas y entradas nulas/vacias.
 *   - confirmar con entrada interactiva (s, S, n, vacio, otra).
 *   - texto_a_int / texto_a_double y format_double_en_us / format_double_es.
 *   - Flujo de nombre de usuario: pedir, mostrar, editar via mono_guion.
 *   - Menu de usuario: mostrar nombre, editar nombre, salir sin cambios.
 *   - configurar_password_inicial_opcional (omitir) y
 *     autenticar_usuario_si_tiene_password sin password.
 *
 * SOSPECHA: mostrar_no_hay_registros: si @p entidad es cadena vacia, "len-1"
 * subdesborda (SIZE_MAX) y accede a entidad[-1]. No se prueba ese caso.
 */
#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "utils.h"
#include "db.h"
#include "pbkdf2_sha256.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ---------- helpers del test ---------- */

static int g_confirmar_resultado = -1;

static void envoltorio_confirmar_s(void)
{
    g_confirmar_resultado = confirmar("Continuar");
}

/* Replica FNV-1a 64bits usada por auth_legacy_fnv_hash para generar
 * hashes legados deterministicos sin acceso a las static. */
static uint64_t fnv1a64(const unsigned char *data, size_t len)
{
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; i++)
    {
        h ^= (uint64_t)data[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static void construir_hash_legado(const char *plain, const char *salt, char *out, size_t out_size)
{
    char buf[512];
    snprintf(buf, sizeof(buf), "%s:%s", salt, plain);
    uint64_t h1 = fnv1a64((const unsigned char *)buf, strlen(buf));
    snprintf(buf, sizeof(buf), "%s:%016llx:%s", plain, (unsigned long long)h1, salt);
    uint64_t h2 = fnv1a64((const unsigned char *)buf, strlen(buf));
    snprintf(out, out_size, "%016llx", (unsigned long long)h2);
}

/* Arma "pbkdf2-sha256$<iters>$<64 hex>" con iteraciones bajas (1) para que
 * auth_password_matches sea rapido en los tests. */
static void construir_hash_pbkdf2(const char *plain, const char *salt, unsigned long iters,
                                  char *out, size_t out_size)
{
    unsigned char derivada[SHA256_DIGEST_LEN];
    TEST_ASSERT_EQUAL_INT(1, pbkdf2_hmac_sha256((const unsigned char *)plain, strlen(plain),
                          (const unsigned char *)salt, strlen(salt), iters, derivada,
                          sizeof(derivada)));
    int n = snprintf(out, out_size, "pbkdf2-sha256$%lu$", iters);
    for (int i = 0; i < SHA256_DIGEST_LEN; i++)
    {
        snprintf(out + n + i * 2, 3, "%02x", derivada[i]);
    }
}

/* ---------- setUp / tearDown ---------- */

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

/* ---------- tests ---------- */

static void test_clamp_int_limites(void)
{
    TEST_ASSERT_EQUAL_INT(5, utils_clamp_int(5, 1, 10));
    TEST_ASSERT_EQUAL_INT(1, utils_clamp_int(0, 1, 10));
    TEST_ASSERT_EQUAL_INT(10, utils_clamp_int(99, 1, 10));
    TEST_ASSERT_EQUAL_INT(-50, utils_clamp_int(-100, -50, 50));
    TEST_ASSERT_EQUAL_INT(7, utils_clamp_int(7, 7, 7));
}

static void test_clamp_float_limites(void)
{
    TEST_ASSERT_TRUE(fabs(utils_clamp_float(5.5f, 0.0f, 10.0f) - 5.5f) < 1e-6);
    TEST_ASSERT_TRUE(fabs(utils_clamp_float(-1.0f, 0.0f, 10.0f) - 0.0f) < 1e-6);
    TEST_ASSERT_TRUE(fabs(utils_clamp_float(20.0f, 0.0f, 10.0f) - 10.0f) < 1e-6);
    TEST_ASSERT_TRUE(fabs(utils_clamp_float(7.0f, 7.0f, 7.0f) - 7.0f) < 1e-6);
}

static void test_auth_generate_salt_hex_valido(void)
{
    char salt[33];
    TEST_ASSERT_EQUAL_INT(1, auth_generate_salt_hex(salt, sizeof(salt)));
    TEST_ASSERT_EQUAL_INT(32, (int)strlen(salt));
    for (size_t i = 0; i < 32; i++)
    {
        char c = salt[i];
        int valido = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        TEST_ASSERT_TRUE_MESSAGE(valido, "sal con caracter fuera de a-f0-9");
    }
}

static void test_auth_generate_salt_hex_buffer_chico(void)
{
    char salt[32];
    salt[0] = 'X';
    TEST_ASSERT_EQUAL_INT(0, auth_generate_salt_hex(salt, sizeof(salt)));
    TEST_ASSERT_EQUAL_INT('\0', (int)salt[0]);
    TEST_ASSERT_EQUAL_INT(0, auth_generate_salt_hex(NULL, 40));
}

static void test_auth_build_password_hash_formato_pbkdf2(void)
{
    char hash[AUTH_HASH_SIZE];
    auth_build_password_hash("Pass1234", "0123456789abcdef0123456789abcdef", hash, sizeof(hash));
    /* "pbkdf2-sha256$" (14) + "600000$" (7) + 64 hex = 85 */
    TEST_ASSERT_EQUAL_INT(85, (int)strlen(hash));
    TEST_ASSERT_TRUE(strncmp(hash, "pbkdf2-sha256$600000$", 21) == 0);
}

static void test_auth_build_password_hash_sin_datos(void)
{
    char hash[AUTH_HASH_SIZE];
    memset(hash, 'Z', sizeof(hash));
    auth_build_password_hash(NULL, "salt", hash, sizeof(hash));
    TEST_ASSERT_EQUAL_INT('\0', (int)hash[0]);

    memset(hash, 'Z', sizeof(hash));
    auth_build_password_hash("abc", NULL, hash, sizeof(hash));
    TEST_ASSERT_EQUAL_INT('\0', (int)hash[0]);
}

static void test_auth_password_matches_pbkdf2_actual(void)
{
    /* Con 1 iteracion: coincide pero esta por debajo de las actuales -> rehash=1 */
    char hash[AUTH_HASH_SIZE];
    construir_hash_pbkdf2("Pass1234", "aabbcc", 1, hash, sizeof(hash));

    int rehash = -1;
    TEST_ASSERT_EQUAL_INT(1, auth_password_matches("Pass1234", "aabbcc", hash, &rehash));
    TEST_ASSERT_EQUAL_INT(1, rehash);

    rehash = -1;
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches("Pass9999", "aabbcc", hash, &rehash));
    TEST_ASSERT_EQUAL_INT(0, rehash);
}

static void test_auth_password_matches_legacy_fnv(void)
{
    char hash[AUTH_HASH_SIZE];
    construir_hash_legado("secreto", "salt123", hash, sizeof(hash));

    int rehash = -1;
    TEST_ASSERT_EQUAL_INT(1, auth_password_matches("secreto", "salt123", hash, &rehash));
    TEST_ASSERT_EQUAL_INT(1, rehash);

    rehash = -1;
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches("otra", "salt123", hash, &rehash));
    TEST_ASSERT_EQUAL_INT(0, rehash);
}

static void test_auth_password_matches_iteraciones_invalidas(void)
{
    char relleno[65];
    memset(relleno, '0', 64);
    relleno[64] = '\0';

    char hash[AUTH_HASH_SIZE];

    snprintf(hash, sizeof(hash), "pbkdf2-sha256$0$%s", relleno);
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches("x", "sal", hash, NULL));

    snprintf(hash, sizeof(hash), "pbkdf2-sha256$99999999$%s", relleno);
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches("x", "sal", hash, NULL));

    snprintf(hash, sizeof(hash), "pbkdf2-sha256$abc$%s", relleno);
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches("x", "sal", hash, NULL));
}

static void test_auth_password_matches_entradas_invalidas(void)
{
    int rehash = 7;
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches(NULL, "s", "h", &rehash));
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches("p", NULL, "h", &rehash));
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches("p", "s", NULL, &rehash));
    TEST_ASSERT_EQUAL_INT(0, auth_password_matches("p", "s", "", &rehash));
}

static void test_confirmar_variantes(void)
{
    g_confirmar_resultado = -1;
    mono_guion(envoltorio_confirmar_s, "s\n");
    TEST_ASSERT_EQUAL_INT(1, g_confirmar_resultado);

    g_confirmar_resultado = -1;
    mono_guion(envoltorio_confirmar_s, "S\n");
    TEST_ASSERT_EQUAL_INT(1, g_confirmar_resultado);

    g_confirmar_resultado = -1;
    mono_guion(envoltorio_confirmar_s, "n\n");
    TEST_ASSERT_EQUAL_INT(0, g_confirmar_resultado);

    g_confirmar_resultado = -1;
    mono_guion(envoltorio_confirmar_s, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_confirmar_resultado);

    g_confirmar_resultado = -1;
    mono_guion(envoltorio_confirmar_s, "otra\n");
    TEST_ASSERT_EQUAL_INT(0, g_confirmar_resultado);
}

static void test_texto_a_int_variantes(void)
{
    TEST_ASSERT_EQUAL_INT(42, texto_a_int("42", 0));
    TEST_ASSERT_EQUAL_INT(-7, texto_a_int("  -7", 0));
    TEST_ASSERT_EQUAL_INT(-1, texto_a_int("abc", -1));
    TEST_ASSERT_EQUAL_INT(5, texto_a_int(NULL, 5));
    TEST_ASSERT_EQUAL_INT(0, texto_a_int("9999999999", 0));
    TEST_ASSERT_EQUAL_INT(12, texto_a_int("12abc", 0));
}

static void test_texto_a_double_variantes(void)
{
    TEST_ASSERT_TRUE(fabs(texto_a_double("3.5", 0.0) - 3.5) < 1e-9);
    TEST_ASSERT_TRUE(fabs(texto_a_double("abc", -1.0) + 1.0) < 1e-9);
    TEST_ASSERT_TRUE(fabs(texto_a_double("1e999", 0.0)) < 1e-9);
    TEST_ASSERT_TRUE(fabs(texto_a_double("nan", 0.0)) < 1e-9);
    TEST_ASSERT_TRUE(fabs(texto_a_double(NULL, 7.5) - 7.5) < 1e-9);
}

static void test_format_double_en_us_y_es(void)
{
    char buf[32];
    format_double_en_us(3.14159, buf, sizeof(buf), 2);
    TEST_ASSERT_EQUAL_STRING("3.14", buf);
    format_double_es(3.14159, buf, sizeof(buf), 2);
    TEST_ASSERT_EQUAL_STRING("3,14", buf);
    format_double_en_us(0.5, buf, sizeof(buf), 3);
    TEST_ASSERT_EQUAL_STRING("0.500", buf);
    format_double_es(10.0, buf, sizeof(buf), 0);
    TEST_ASSERT_EQUAL_STRING("10", buf);
}

static void test_pedir_nombre_usuario_guion(void)
{
    MonoFin fin = mono_guion(pedir_nombre_usuario, "Carlos\n\n");
    TEST_ASSERT_EQUAL_INT((int)MONO_OK, (int)fin);
    TEST_ASSERT_EQUAL_STRING("Carlos",
                             entorno_texto("SELECT nombre FROM usuario WHERE id=1"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Bienvenido, Carlos!"));
}

static void test_pedir_nombre_usuario_descarta_vacios(void)
{
    MonoFin fin = mono_guion(pedir_nombre_usuario, "\n\nPedro\n\n");
    TEST_ASSERT_EQUAL_INT((int)MONO_OK, (int)fin);
    TEST_ASSERT_EQUAL_STRING("Pedro",
                             entorno_texto("SELECT nombre FROM usuario WHERE id=1"));
}

static void test_mostrar_nombre_usuario(void)
{
    TEST_ASSERT_EQUAL_INT(1, set_user_name("Ana"));
    MonoFin fin = mono_guion(mostrar_nombre_usuario, "\n");
    TEST_ASSERT_EQUAL_INT((int)MONO_OK, (int)fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Tu nombre actual es: Ana"));
}

static void test_editar_nombre_usuario(void)
{
    TEST_ASSERT_EQUAL_INT(1, set_user_name("Viejo"));
    MonoFin fin = mono_guion(editar_nombre_usuario, "Nuevo\n\n");
    TEST_ASSERT_EQUAL_INT((int)MONO_OK, (int)fin);
    TEST_ASSERT_EQUAL_STRING("Nuevo",
                             entorno_texto("SELECT nombre FROM usuario WHERE id=1"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Nombre actualizado exitosamente a: Nuevo"));
}

static void test_menu_usuario_mostrar_nombre(void)
{
    TEST_ASSERT_EQUAL_INT(1, set_user_name("Ana"));
    MonoFin fin = mono_guion(menu_usuario, "1\n\n0\n");
    TEST_ASSERT_EQUAL_INT((int)MONO_OK, (int)fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Tu nombre actual es: Ana"));
}

static void test_menu_usuario_editar_nombre(void)
{
    TEST_ASSERT_EQUAL_INT(1, set_user_name("Viejo"));
    MonoFin fin = mono_guion(menu_usuario, "2\nNuevo\n\n0\n");
    TEST_ASSERT_EQUAL_INT((int)MONO_OK, (int)fin);
    TEST_ASSERT_EQUAL_STRING("Nuevo",
                             entorno_texto("SELECT nombre FROM usuario WHERE id=1"));
}

static void test_menu_usuario_salir_sin_cambios(void)
{
    TEST_ASSERT_EQUAL_INT(1, set_user_name("Original"));
    MonoFin fin = mono_guion(menu_usuario, "0\n");
    TEST_ASSERT_EQUAL_INT((int)MONO_OK, (int)fin);
    TEST_ASSERT_EQUAL_STRING("Original",
                             entorno_texto("SELECT nombre FROM usuario WHERE id=1"));
}

static void test_configurar_password_inicial_omite(void)
{
    TEST_ASSERT_EQUAL_INT(0, user_has_password());
    MonoFin fin = mono_guion(configurar_password_inicial_opcional, "n\n");
    TEST_ASSERT_EQUAL_INT((int)MONO_OK, (int)fin);
    TEST_ASSERT_EQUAL_INT(0, user_has_password());
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Contrasena omitida"));
}

static void test_autenticar_sin_password_devuelve_1(void)
{
    TEST_ASSERT_EQUAL_INT(0, user_has_password());
    TEST_ASSERT_EQUAL_INT(1, autenticar_usuario_si_tiene_password());
}

int main(void)
{
    if (!entorno_abrir("utils_usuarios"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_clamp_int_limites);
    RUN_TEST(test_clamp_float_limites);
    RUN_TEST(test_auth_generate_salt_hex_valido);
    RUN_TEST(test_auth_generate_salt_hex_buffer_chico);
    RUN_TEST(test_auth_build_password_hash_formato_pbkdf2);
    RUN_TEST(test_auth_build_password_hash_sin_datos);
    RUN_TEST(test_auth_password_matches_pbkdf2_actual);
    RUN_TEST(test_auth_password_matches_legacy_fnv);
    RUN_TEST(test_auth_password_matches_iteraciones_invalidas);
    RUN_TEST(test_auth_password_matches_entradas_invalidas);
    RUN_TEST(test_confirmar_variantes);
    RUN_TEST(test_texto_a_int_variantes);
    RUN_TEST(test_texto_a_double_variantes);
    RUN_TEST(test_format_double_en_us_y_es);
    RUN_TEST(test_pedir_nombre_usuario_guion);
    RUN_TEST(test_pedir_nombre_usuario_descarta_vacios);
    RUN_TEST(test_mostrar_nombre_usuario);
    RUN_TEST(test_editar_nombre_usuario);
    RUN_TEST(test_menu_usuario_mostrar_nombre);
    RUN_TEST(test_menu_usuario_editar_nombre);
    RUN_TEST(test_menu_usuario_salir_sin_cambios);
    RUN_TEST(test_configurar_password_inicial_omite);
    RUN_TEST(test_autenticar_sin_password_devuelve_1);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
