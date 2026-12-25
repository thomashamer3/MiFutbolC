/*
 * Portabilidad: supuestos que cambian entre sistemas y compiladores. Lo mismo se
 * compila en Windows y en Linux (ver la matriz de TESTING_DEPENDENCIES.md).
 */
#include "helpers/entorno.h"
#include "compat_port.h"
#include "import.h"
#include "helpers/mono.h"
#include "utils.h"
#include <locale.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    setlocale(LC_ALL, "C");
}

static void test_tamanos_que_supone_el_codigo(void)
{
    TEST_ASSERT_EQUAL_INT(8, CHAR_BIT);
    TEST_ASSERT_EQUAL_INT(4, sizeof(int));
    TEST_ASSERT_EQUAL_INT(8, sizeof(long long));
    TEST_ASSERT_GREATER_OR_EQUAL_INT(4, sizeof(void *));
}

static void test_c23(void)
{
    TEST_ASSERT_GREATER_OR_EQUAL_INT(202000L, __STDC_VERSION__);
}

/* Con la configuracion regional en espanol, printf escribe la coma decimal. */
static void test_numeros_con_punto_en_cualquier_idioma(void)
{
    static const char *const regiones[] = {"es-AR", "es_AR.UTF-8", "es_ES.UTF-8", "Spanish"};
    int probadas = 0;
    for (size_t i = 0; i < sizeof(regiones) / sizeof(regiones[0]); i++)
    {
        if (setlocale(LC_ALL, regiones[i]))
        {
            char texto[64];
            format_double_en_us(1234.5, texto, sizeof(texto), 2);
            TEST_ASSERT_NOT_NULL_MESSAGE(strstr(texto, ".50"), texto);
            probadas++;
        }
    }
    if (!probadas)
    {
        TEST_IGNORE_MESSAGE("no hay ninguna configuracion regional en espanol instalada");
    }
}

static void importar_con_fin_de_linea(const char *fin)
{
    char csv[300];
    char ruta[1200];
    snprintf(csv, sizeof(csv), "id,nombre%s1,Roja%s2,Azul%s", fin, fin, fin);
    app_build_path(ruta, sizeof(ruta), get_import_dir(), "camisetas.csv");
    entorno_escribir(ruta, csv, strlen(csv));
    mono_guion(importar_camisetas_csv, "\n");
    TEST_ASSERT_EQUAL_STRING("Roja|Azul", entorno_texto("SELECT group_concat(nombre, '|') FROM "
                             "(SELECT nombre FROM camiseta ORDER BY id)"));
}

static void test_importar_con_fin_de_linea_unix(void)
{
    importar_con_fin_de_linea("\n");
}

static void test_importar_con_fin_de_linea_windows(void)
{
    importar_con_fin_de_linea("\r\n");
}

static void test_ruta_con_espacios(void)
{
    char ruta[1200];
    app_build_path(ruta, sizeof(ruta), get_export_dir(), "con espacios y (signos).txt");
    entorno_escribir(ruta, "hola", 4);
    TEST_ASSERT_TRUE(app_validate_file_exists(ruta));
    size_t largo = 0;
    char *texto = app_leer_archivo_completo(ruta, &largo);
    TEST_ASSERT_EQUAL_STRING("hola", texto);
    free(texto);
    remove(ruta);
}

static void test_rutas_con_los_dos_separadores(void)
{
    char nombre[64];
    TEST_ASSERT_TRUE(app_get_file_name_from_path("C:\\a/b\\foto.png", nombre, sizeof(nombre)));
    TEST_ASSERT_EQUAL_STRING("foto.png", nombre);
    TEST_ASSERT_TRUE(app_get_file_name_from_path("/home/a/foto.png", nombre, sizeof(nombre)));
    TEST_ASSERT_EQUAL_STRING("foto.png", nombre);
}

/* compat_port.h da a Linux las funciones *_s de Windows: deben comportarse igual. */
static void test_funciones_seguras_de_texto(void)
{
    char chico[4];
    TEST_ASSERT_EQUAL_INT(0, strcpy_s(chico, sizeof(chico), "abc"));
    TEST_ASSERT_NOT_EQUAL(0, strncpy_s(chico, sizeof(chico), "abcdef", _TRUNCATE));
    TEST_ASSERT_EQUAL_STRING("abc", chico);
    TEST_ASSERT_EQUAL_INT(0, strcpy_s(chico, sizeof(chico), "a"));
    TEST_ASSERT_EQUAL_INT(0, strcat_s(chico, sizeof(chico), "b"));
    TEST_ASSERT_EQUAL_STRING("ab", chico);
    TEST_ASSERT_EQUAL_INT(0, strncat_s(chico, sizeof(chico), "c", _TRUNCATE));
    TEST_ASSERT_NOT_EQUAL(0, strncat_s(chico, sizeof(chico), "d", _TRUNCATE));
    TEST_ASSERT_EQUAL_STRING("abc", chico);
}

static void test_acentos_en_utf8(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Ñandú')");
    TEST_ASSERT_EQUAL_STRING("\xC3\x91" "and\xC3\xBA", entorno_texto("SELECT nombre FROM camiseta"));
    TEST_ASSERT_EQUAL_INT(5, entorno_entero("SELECT length(nombre) FROM camiseta"));
}

int main(void)
{
    if (!entorno_abrir("plataforma"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_tamanos_que_supone_el_codigo);
    RUN_TEST(test_c23);
    RUN_TEST(test_numeros_con_punto_en_cualquier_idioma);
    RUN_TEST(test_importar_con_fin_de_linea_unix);
    RUN_TEST(test_importar_con_fin_de_linea_windows);
    RUN_TEST(test_ruta_con_espacios);
    RUN_TEST(test_rutas_con_los_dos_separadores);
    RUN_TEST(test_funciones_seguras_de_texto);
    RUN_TEST(test_acentos_en_utf8);
    entorno_cerrar();
    return UNITY_END();
}
