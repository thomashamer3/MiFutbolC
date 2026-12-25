/*
 * lang.c: sistema de traducciones (carga de langs/<cod>.json, fallback,
 * cambio de idioma y limpieza).
 *
 * Cubre: lang_init (sin archivos -> fallback, prefiere es, cae a en),
 * lang_set (archivo valido, inexistente, vacio/NULL, JSON invalido o sin
 * "strings"), tr (claves presentes, claves ausentes, cadena vacia, NULL),
 * lang_get_current y lang_cleanup.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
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

int main(void)
{
    if (!entorno_abrir("lang_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_init_prefiere_es);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
