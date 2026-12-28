/* random_utils.c por dentro: rangos invalidos y el generador de Windows que falla. */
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
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#include <bcrypt.h>
#include "random_utils.h"
static NTSTATUS falso_BCryptOpenAlgorithmProvider(BCRYPT_ALG_HANDLE *h, LPCWSTR id, LPCWSTR impl, ULONG f)
{
    return FALLA(BCryptOpenAlgorithmProvider) ? (NTSTATUS) -1 : BCryptOpenAlgorithmProvider(h, id, impl, f);
}

static NTSTATUS falso_BCryptGenRandom(BCRYPT_ALG_HANDLE h, PUCHAR b, ULONG n, ULONG f)
{
    return FALLA(BCryptGenRandom) ? (NTSTATUS) -1 : BCryptGenRandom(h, b, n, f);
}

#define BCryptOpenAlgorithmProvider falso_BCryptOpenAlgorithmProvider
#define BCryptGenRandom falso_BCryptGenRandom
#include "../../random_utils.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef BCryptOpenAlgorithmProvider
#undef BCryptGenRandom

static char g_leido[65536];

/* Contenido de un archivo exportado ("" si no existe). */
static const char *exportado(const char *nombre)
{
    size_t largo = 0;
    char *datos = entorno_leer(get_export_path(nombre), &largo);
    snprintf(g_leido, sizeof(g_leido), "%s", datos ? datos : "");
    free(datos);
    return g_leido;
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}


static void test_un_rango_vacio_o_negativo_no_sortea(void)
{
    TEST_ASSERT_EQUAL_INT(-1, secure_rand_range(0));
    TEST_ASSERT_EQUAL_INT(-1, secure_rand_range(-5));
    TEST_ASSERT_EQUAL_INT(0, secure_rand_range(1));
}

static void test_si_el_generador_falla_se_informa(void)
{
    unsigned char b[4];
    TEST_ASSERT_EQUAL_INT(0, secure_random_bytes(b, sizeof(b)));
    g_falla = "BCryptOpenAlgorithmProvider";
    TEST_ASSERT_EQUAL_INT(-1, secure_random_bytes(b, sizeof(b)));
    TEST_ASSERT_EQUAL_INT(-1, secure_rand_range(10));
    g_falla = "BCryptGenRandom";
    TEST_ASSERT_EQUAL_INT(-1, secure_random_bytes(b, sizeof(b)));
    TEST_ASSERT_EQUAL_INT(-1, secure_rand_range(10));
}

int main(void)
{
    if (!entorno_abrir("interno_random_utils"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_un_rango_vacio_o_negativo_no_sortea);
    RUN_TEST(test_si_el_generador_falla_se_informa);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
