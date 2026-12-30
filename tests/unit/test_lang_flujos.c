/*
 * lang.c: sistema de traducciones (carga de langs/<cod>.json, fallback y
 * cambio de idioma).
 *
 * Cubre: lang_init (sin archivos -> fallback, prefiere es, cae a en),
 * lang_set (archivo valido, inexistente, vacio/NULL, JSON invalido o sin
 * "strings"), tr (claves presentes, claves ausentes, cadena vacia, NULL),
 * lang_get_current.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_archivos.h"
#include "mocks/mock_sistema.h"
#include "lang.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/types.h>
#include <sys/stat.h>
#endif

/* Quita los archivos de idioma que hayan quedado de otro test. */
static void borrar_archivos_idioma(void)
{
    static const char *archivos[] =
    {
        "langs/es.json",
        "langs/en.json",
        "langs/fr.json",
        "langs/raro.json"
    };

    for (size_t i = 0; i < sizeof(archivos) / sizeof(archivos[0]); i++)
    {
        remove(archivos[i]);
    }
}

static void crear_directorio_langs(void)
{
#ifdef _WIN32
    (void)_mkdir("langs");
#else
    (void)mkdir("langs", 0777);
#endif
}

/* Escribe langs/<codigo>.json y confirma que quedo en disco.
 * Devuelve 1 si se pudo crear, 0 si el sandbox no lo permitio. */
static int escribir_lang(const char *codigo, const char *contenido)
{
    char ruta[64];
    size_t largo = 0;
    size_t esperado = strlen(contenido);
    char *leido = NULL;

    crear_directorio_langs();
    snprintf(ruta, sizeof(ruta), "langs/%s.json", codigo);
    entorno_escribir(ruta, contenido, esperado);
    leido = entorno_leer(ruta, &largo);
    if (!leido)
    {
        return 0;
    }
    free(leido);
    return (largo == esperado) ? 1 : 0;
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

/* Si existe langs/es.json, lang_init lo prefiere y devuelve 1. */
static void test_init_prefiere_es(void)
{
    borrar_archivos_idioma();

    if (!escribir_lang("es", "{\"strings\":{\"menu_title\":\"MI FUTBOL C ES\","
                            "\"invalid_option\":\"Opcion invalida ES\","
                            "\"press_enter\":\"Pulse ENTER ES\"}}") ||
        !escribir_lang("en", "{\"strings\":{\"menu_title\":\"MY FOOTBALL C\","
                             "\"invalid_option\":\"Invalid option EN\"}}"))
    {
        TEST_IGNORE_MESSAGE("no se pudo crear langs/ en el sandbox");
    }

    TEST_ASSERT_EQUAL_INT(1, lang_init());
    TEST_ASSERT_EQUAL_STRING("es", lang_get_current());
    TEST_ASSERT_EQUAL_STRING("MI FUTBOL C ES", tr("menu_title"));
    TEST_ASSERT_EQUAL_STRING("Opcion invalida ES", tr("invalid_option"));
    TEST_ASSERT_EQUAL_STRING("Pulse ENTER ES", tr("press_enter"));
    /* No se cargo fallback: una clave ausente devuelve la propia clave. */
    TEST_ASSERT_EQUAL_STRING("menu_exit", tr("menu_exit"));

    borrar_archivos_idioma();
}

/* Sin ningun archivo de idioma la app se muestra igual, en ingles. */
static void test_sin_archivos_usa_los_textos_incluidos(void)
{
    mock_archivos_fallar(1, 1);
    int cargo = lang_init();
    mock_archivos_fallar(0, 0);
    TEST_ASSERT_EQUAL_INT(0, cargo);
    TEST_ASSERT_EQUAL_STRING("en", lang_get_current());
    TEST_ASSERT_EQUAL_STRING("Calendar", tr("menu_calendario"));
    TEST_ASSERT_EQUAL_STRING("Reset Settings", tr("reset_settings"));
    TEST_ASSERT_EQUAL_STRING("no_existe", tr("no_existe"));
    TEST_ASSERT_EQUAL_STRING("", tr(NULL));
}

/* Un archivo ilegible, vacio o con otra forma no cambia el idioma. */
static void test_archivo_roto_deja_el_idioma_anterior(void)
{
    static const char *const rotos[] = {"", "{", "[]", "{\"strings\":[1]}", "{\"otra\":{}}"};
    TEST_ASSERT_TRUE(escribir_lang("es", "{\"strings\":{\"k\":\"bien\",\"n\":3}}"));
    TEST_ASSERT_EQUAL_INT(1, lang_init());
    /* Un valor que no es texto se ignora. */
    TEST_ASSERT_EQUAL_STRING("n", tr("n"));
    for (size_t i = 0; i < sizeof(rotos) / sizeof(rotos[0]); i++)
    {
        TEST_ASSERT_TRUE(escribir_lang("raro", rotos[i]));
        lang_set("raro");
        TEST_ASSERT_EQUAL_STRING("es", lang_get_current());
        TEST_ASSERT_EQUAL_STRING("bien", tr("k"));
    }
    lang_set(NULL);
    lang_set("");
    TEST_ASSERT_EQUAL_STRING("es", lang_get_current());
    /* Si falla al medirlo o al leerlo, tampoco. */
    TEST_ASSERT_TRUE(escribir_lang("raro", "{\"strings\":{\"k\":\"otro\"}}"));
    for (long n = 2; n <= 3; n++)
    {
        mock_archivos_fallar(n, 1);
        lang_set("raro");
        mock_archivos_fallar(0, 0);
        TEST_ASSERT_EQUAL_STRING("bien", tr("k"));
    }
    lang_set("raro");
    TEST_ASSERT_EQUAL_STRING("raro", lang_get_current());
    TEST_ASSERT_EQUAL_STRING("otro", tr("k"));
    borrar_archivos_idioma();
}

/* Comprueba que cada clave que sigue a "marca" en el codigo este en el archivo de idioma. */
static void revisar_claves(const char *codigo, const char *marca, const char *textos)
{
    char clave[128];
    const char *p = strstr(codigo, marca);
    while (p)
    {
        p = strchr(p, '"');
        TEST_ASSERT_NOT_NULL(p);
        size_t largo = strcspn(p + 1, "\"");
        snprintf(clave, sizeof(clave), "\"%.*s\":", (int)largo, p + 1);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(textos, clave), clave);
        p = strstr(p + largo + 1, marca);
    }
}

/* Una clave que falta se ve tal cual en pantalla: "menu_racha: D D V". */
static void test_los_idiomas_tienen_todas_las_claves(void)
{
    static const char *const idiomas[] = {"es", "en"};
    static const char *const fuentes[] = {"analisis.c", "calendario.c", "camiseta.c", "db.c", "export_all.c",
                                          "import.c", "logros.c", "menu.c", "settings.c"
                                         };
    char ruta[1024];

    for (size_t i = 0; i < 2; i++)
    {
        snprintf(ruta, sizeof(ruta), "%s/../langs/%s.json", TESTS_DIR, idiomas[i]);
        char *textos = entorno_leer(ruta, NULL);
        TEST_ASSERT_NOT_NULL_MESSAGE(textos, ruta);
        for (size_t f = 0; f < sizeof(fuentes) / sizeof(fuentes[0]); f++)
        {
            snprintf(ruta, sizeof(ruta), "%s/../%s", TESTS_DIR, fuentes[f]);
            char *codigo = entorno_leer(ruta, NULL);
            TEST_ASSERT_NOT_NULL_MESSAGE(codigo, ruta);
            revisar_claves(codigo, "get_text(\"", textos);
            revisar_claves(codigo, "\"menu_", textos);
            free(codigo);
        }
        free(textos);
    }
}

int main(void)
{
    if (!entorno_abrir("lang_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_init_prefiere_es);
    RUN_TEST(test_sin_archivos_usa_los_textos_incluidos);
    RUN_TEST(test_archivo_roto_deja_el_idioma_anterior);
    RUN_TEST(test_los_idiomas_tienen_todas_las_claves);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
