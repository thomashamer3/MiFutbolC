/* pbkdf2_sha256.c por dentro: vectores conocidos en los limites de bloque y de clave.
 * Los esperados se calcularon con una implementacion aparte (RFC 7914 y FIPS 180-4). */
#include "helpers/entorno.h"
#include "utils.h"

#include <stdio.h>
#include <string.h>

#include "../../pbkdf2_sha256.c" // NOSONAR: es la forma de llegar a sus funciones static

void setUp(void)
{
    /* Unity la pide; estas pruebas no preparan nada. */
}

void tearDown(void)
{
    /* Unity la pide; estas pruebas no dejan nada. */
}

static void comprobar_hex(const char *esperado, const unsigned char *datos, size_t n)
{
    char hex[129] = "";
    for (size_t i = 0; i < n; i++)
    {
        snprintf(hex + 2 * i, 3, "%02x", datos[i]);
    }
    TEST_ASSERT_EQUAL_STRING(esperado, hex);
}

static void test_rotar_a_la_derecha(void)
{
    TEST_ASSERT_EQUAL_HEX32(0x80000000u, rotr(1u, 1));
    TEST_ASSERT_EQUAL_HEX32(0x78123456u, rotr(0x12345678u, 8));
}

static void test_sha256_alrededor_del_bloque(void)
{
    static const struct
    {
        size_t largo;
        const char *hash;
    } casos[] =
    {
        {55, "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318"},
        {56, "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a"},
        {64, "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb"},
        {65, "635361c48bb9eab14198e76ea8ab7f1a41685d6ad62aa9146d301d4f17eb0ae0"}
    };
    unsigned char datos[65];
    unsigned char out[SHA256_DIGEST_LEN];
    memset(datos, 'a', sizeof(datos));
    for (int i = 0; i < 4; i++)
    {
        sha256(datos, casos[i].largo, out);
        comprobar_hex(casos[i].hash, out, sizeof(out));
    }
    sha256((const unsigned char *)"abc", 3, out);
    comprobar_hex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", out,
                  sizeof(out));
}

static void derivar(const char *clave, size_t largo, const char *sal, unsigned long vueltas,
                    size_t n, const char *esperado)
{
    unsigned char out[65];
    memset(out, 0xEE, sizeof(out));
    TEST_ASSERT_EQUAL_INT(1, pbkdf2_hmac_sha256((const unsigned char *)clave, largo,
                          (const unsigned char *)sal, sal ? strlen(sal) : 0,
                          vueltas, out, n));
    comprobar_hex(esperado, out, n);
    TEST_ASSERT_EQUAL_HEX8(0xEE, out[n]);
}

static void test_vectores_de_pbkdf2(void)
{
    char clave[65];
    memset(clave, 'k', sizeof(clave));
    derivar("passwd", 6, "salt", 1, 64,
            "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc"
            "49ca9cccf179b645991664b39d77ef317c71b845b1e30bd509112041d3a19783");
    derivar("password", 8, "salt", 2, 32,
            "ae4d0c95af6b46d32d0adff928f06dd02a303f8ef3c251dfd6e2d85a95474c43");
    /* Con 64 la clave entra entera; con 65 se reemplaza por su hash. */
    derivar(clave, 64, "salt", 3, 40,
            "59e38449e5b5499366e8ef715d2cb11880bafafa02ff5699caa77948092dc60c"
            "db79516bbf29fd5c");
    derivar(clave, 65, "salt", 3, 40,
            "37681f3749277f6b4ddde0ffeb99b3fcf332f61ba1ee3612ed0fd921583c6cfe"
            "57ccbada70d4829f");
    derivar(NULL, 0, NULL, 1, 32,
            "f7ce0b653d2d72a4108cf5abe912ffdd777616dbbb27a70e8204f3ae2d0f6fad");
}

static void test_derivar_con_datos_invalidos_no_escribe(void)
{
    const unsigned char x[1] = {'x'};
    unsigned char out[4] = {9, 9, 9, 9};
    TEST_ASSERT_EQUAL_INT(0, pbkdf2_hmac_sha256(x, 1, x, 1, 1, NULL, 4));
    TEST_ASSERT_EQUAL_INT(0, pbkdf2_hmac_sha256(x, 1, x, 1, 0, out, 4));
    TEST_ASSERT_EQUAL_INT(0, pbkdf2_hmac_sha256(NULL, 1, x, 1, 1, out, 4));
    TEST_ASSERT_EQUAL_INT(0, pbkdf2_hmac_sha256(x, 1, NULL, 1, 1, out, 4));
    TEST_ASSERT_EQUAL_HEX32(0x09090909u, *(const unsigned int *)(const void *)out);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rotar_a_la_derecha);
    RUN_TEST(test_sha256_alrededor_del_bloque);
    RUN_TEST(test_vectores_de_pbkdf2);
    RUN_TEST(test_derivar_con_datos_invalidos_no_escribe);
    return UNITY_END();
}
