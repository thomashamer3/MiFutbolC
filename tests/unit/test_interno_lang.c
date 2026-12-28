/* lang.c por dentro: archivos de idioma rotos o ausentes y el limite de claves. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "cJSON.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h> // NOSONAR: Windows no distingue mayusculas

/* Ningun archivo de idioma se abre, o ninguno en espanol. */
static int g_sin_archivos;

static errno_t falso_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    if (FALLA(fopen_s) && (g_sin_archivos || strstr(ruta, "es.json")))
    {
        *f = NULL;
        return 0;
    }
    return fopen_s(f, ruta, modo);
}

static DWORD falso_GetModuleFileNameA(HMODULE m, char *ruta, DWORD tam)
{
    return FALLA(GetModuleFileNameA) ? 0 : GetModuleFileNameA(m, ruta, tam);
}

/* Entradas que cJSON nunca arma al leer un texto: sin clave o sin valor. */
static cJSON *falso_cJSON_Parse(const char *texto)
{
    if (!FALLA(cJSON_Parse))
    {
        return cJSON_Parse(texto);
    }
    cJSON *raiz = cJSON_CreateObject();
    cJSON *textos = cJSON_AddObjectToObject(raiz, "strings");
    cJSON_AddItemToArray(textos, cJSON_CreateString("sin clave"));
    cJSON_AddItemToObject(textos, "sin_valor", cJSON_CreateStringReference(NULL));
    cJSON_AddStringToObject(textos, "buena", "vale");
    return raiz;
}

#define fopen_s falso_fopen_s
#define GetModuleFileNameA falso_GetModuleFileNameA
#define cJSON_Parse falso_cJSON_Parse
#include "../../lang.c"
#undef fopen_s

void setUp(void)
{
    g_falla = NULL;
    g_sin_archivos = 0;
    s_count = 0;
    strncpy_s(s_current, sizeof(s_current), "en", _TRUNCATE);
}

void tearDown(void)
{
    g_falla = NULL;
}

static void test_cambiar_un_texto_no_lo_mueve(void)
{
    guardar_texto("a", "uno");
    guardar_texto("b", "dos");
    const char *a = tr("a");
    const char *b = tr("b");
    guardar_texto("b", "tres");
    guardar_texto("a", "cuatro");
    TEST_ASSERT_EQUAL_INT(2, s_count);
    TEST_ASSERT_EQUAL_PTR(a, tr("a"));
    TEST_ASSERT_EQUAL_STRING("cuatro", a);
    TEST_ASSERT_EQUAL_STRING("tres", b);
}

static void test_no_entran_mas_claves_que_el_maximo(void)
{
    char clave[16];
    for (int i = 0; i < LANG_MAX_KEYS; i++)
    {
        snprintf(clave, sizeof(clave), "k%d", i);
        guardar_texto(clave, "v");
    }
    guardar_texto("de_mas", "x");
    TEST_ASSERT_EQUAL_INT(LANG_MAX_KEYS, s_count);
    TEST_ASSERT_EQUAL_STRING("de_mas", tr("de_mas"));
    /* Las que ya estan se siguen pudiendo cambiar. */
    guardar_texto("k2047", "nuevo");
    TEST_ASSERT_EQUAL_STRING("nuevo", tr("k2047"));
    load_fallback();
    TEST_ASSERT_EQUAL_INT(LANG_MAX_KEYS, s_count);
    TEST_ASSERT_EQUAL_STRING("menu_title", tr("menu_title"));
}

static void test_un_archivo_que_no_se_abre_no_se_carga(void)
{
    g_falla = "fopen_s";
    g_sin_archivos = 1;
    TEST_ASSERT_EQUAL_INT(0, load_file("cualquiera.json"));
    TEST_ASSERT_EQUAL_INT(0, s_count);
    TEST_ASSERT_EQUAL_INT(0, lang_init());
    TEST_ASSERT_EQUAL_STRING("en", lang_get_current());
    TEST_ASSERT_EQUAL_STRING("MI FUTBOL C", tr("menu_title"));
}

static void test_sin_espanol_arranca_en_ingles(void)
{
    g_falla = "fopen_s";
    TEST_ASSERT_EQUAL_INT(1, lang_init());
    TEST_ASSERT_EQUAL_STRING("en", lang_get_current());
    TEST_ASSERT_TRUE(s_count > 0);
}

static void test_sin_saber_donde_esta_el_programa_solo_se_busca_aca(void)
{
    g_falla = "GetModuleFileNameA";
    TEST_ASSERT_EQUAL_INT(0, try_load("es"));
    TEST_ASSERT_EQUAL_INT(0, s_count);
}

static void test_las_entradas_sin_clave_o_sin_valor_se_saltean(void)
{
    entorno_escribir("raro.json", "{}", 2);
    g_falla = "cJSON_Parse";
    TEST_ASSERT_EQUAL_INT(1, load_file("raro.json"));
    TEST_ASSERT_EQUAL_INT(1, s_count);
    TEST_ASSERT_EQUAL_STRING("vale", tr("buena"));
}

int main(void)
{
    if (!entorno_abrir("interno_lang"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_cambiar_un_texto_no_lo_mueve);
    RUN_TEST(test_no_entran_mas_claves_que_el_maximo);
    RUN_TEST(test_un_archivo_que_no_se_abre_no_se_carga);
    RUN_TEST(test_sin_espanol_arranca_en_ingles);
    RUN_TEST(test_sin_saber_donde_esta_el_programa_solo_se_busca_aca);
    RUN_TEST(test_las_entradas_sin_clave_o_sin_valor_se_saltean);
    entorno_cerrar();
    return UNITY_END();
}
