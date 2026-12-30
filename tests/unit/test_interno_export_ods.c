/* export_ods.c por dentro: limites del buffer, escapado XML, el ZIP y sus fallos. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"

#include "export.h"
#include "utils.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static errno_t falso_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    if (FALLA(fopen_s))
    {
        *f = NULL;
        return 0;
    }
    return fopen_s(f, ruta, modo);
}

static const char *g_ruta_falsa;

static char *falso_get_export_path(const char *nombre)
{
    return FALLA(get_export_path) ? (char *)g_ruta_falsa : get_export_path(nombre); // NOSONAR: la funcion de la app devuelve char *
}

#define fopen_s falso_fopen_s
#define get_export_path falso_get_export_path
#include "../../export_ods.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef fopen_s
#undef get_export_path

static char g_ruta[1100];
static DynBuf g_buf;
static int g_res;

void setUp(void)
{
    g_falla = NULL;
    g_ruta_falsa = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    snprintf(g_ruta, sizeof(g_ruta), "%s\\planilla.bin", mock_sandbox());
    remove(g_ruta);
    dynbuf_init(&g_buf);
}

void tearDown(void)
{
    g_falla = NULL;
    dynbuf_free(&g_buf);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* El buffer no termina en cero. */
static const char *texto(void)
{
    static char copia[8192];
    TEST_ASSERT_TRUE(g_buf.len < sizeof(copia));
    memcpy(copia, g_buf.data, g_buf.len);
    copia[g_buf.len] = '\0';
    return copia;
}

static void test_cabecera_zip_sin_nombre_ni_posicion(void)
{
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, g_ruta, "wb"));
    uint32_t donde = 99;
    zip_write_local_header(f, "a", 0x01020304U, 7, 0, 0, &donde);
    zip_write_local_header(f, NULL, 0, 0, 0, 0, NULL);
    zip_write_central_dir(f, NULL, 0, 0, 0, 0, 5);
    fclose(f);
    size_t largo = 0;
    char *datos = entorno_leer(g_ruta, &largo);
    TEST_ASSERT_EQUAL_UINT32(0, donde);
    TEST_ASSERT_EQUAL_INT(31 + 30 + 46, (int)largo);
    TEST_ASSERT_EQUAL_MEMORY("PK\3\4", datos + 31, 4);
    TEST_ASSERT_EQUAL_INT(0, datos[31 + 26]);
    TEST_ASSERT_EQUAL_MEMORY("PK\1\2", datos + 61, 4);
    TEST_ASSERT_EQUAL_INT(0, datos[61 + 28]);
    free(datos);
}

static void test_el_buffer_rechaza_tamanios_que_desbordan(void)
{
    TEST_ASSERT_EQUAL_INT(1, dynbuf_write(&g_buf, "x", 0));
    TEST_ASSERT_NULL(g_buf.data);
    uint8_t dato[1] = {0};
    DynBuf lleno = {.data = dato, .len = 1, .cap = 1};
    TEST_ASSERT_EQUAL_INT(0, dynbuf_write(&lleno, "x", SIZE_MAX));
    TEST_ASSERT_EQUAL_UINT64(1, lleno.len);
    DynBuf enorme = {.data = dato, .len = SIZE_MAX / 2 + 1, .cap = SIZE_MAX / 2 + 1};
    TEST_ASSERT_EQUAL_INT(0, dynbuf_write(&enorme, "x", 1));
    TEST_ASSERT_EQUAL_UINT64(SIZE_MAX / 2 + 1, enorme.len);
}

static void test_un_formato_imposible_o_muy_largo(void)
{
    /* La configuracion regional "C" no puede convertir este caracter. */
    TEST_ASSERT_EQUAL_INT(0, dynbuf_printf(&g_buf, "%ls", L"\x0100"));
    TEST_ASSERT_EQUAL_UINT64(0, g_buf.len);
    static char largo[5000];
    memset(largo, 'a', sizeof(largo) - 1);
    TEST_ASSERT_EQUAL_INT(1, dynbuf_printf(&g_buf, "%s", largo));
    TEST_ASSERT_EQUAL_UINT64(4095, g_buf.len);
}

static void test_escapar_xml(void)
{
    escribir_xml(&g_buf, NULL);
    TEST_ASSERT_EQUAL_UINT64(0, g_buf.len);
    escribir_xml(&g_buf, "a&<>\"'\x1f\n b");
    TEST_ASSERT_EQUAL_STRING("a&amp;&lt;&gt;&quot;&apos;   b", texto());
}

static void test_celdas_numericas_y_vacias(void)
{
    const char *encabezados[] = {"N", NULL, "V"};
    escribir_filas(&g_buf, &FORMATO_XLSX, "SELECT 2.5, NULL, 7", encabezados, 3);
    TEST_ASSERT_NOT_NULL(strstr(texto(), "<c><v>2.5</v></c>"));
    TEST_ASSERT_NOT_NULL(strstr(texto(), "preserve\"></t></is></c><c><v>7</v></c></row>"));
    TEST_ASSERT_NOT_NULL(strstr(texto(), ">N</t></is></c><c t=\"inlineStr\"><is><t xml:space=\"preserve\"></t>"));
}

static void guardar(void)
{
    ParteZip partes[] = {parte_texto("a", "b")};
    g_res = guardar_zip(g_ruta, partes, 1);
}

static void test_si_el_archivo_no_se_abre_no_hay_zip(void)
{
    g_falla = "fopen_s";
    g_res = 1;
    mono_guion(guardar, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Error al crear archivo: "));
    size_t largo = 0;
    TEST_ASSERT_NULL(entorno_leer(g_ruta, &largo));
}

static void exportar(void)
{
    const char *encabezados[] = {"N"};
    g_res = exportar_tabla(&FORMATO_ODS, "Hoja", "SELECT 1", encabezados, 1);
}

static void test_sin_ruta_de_exportacion_no_se_genera(void)
{
    const char *const rutas[] = {NULL, ""};
    g_falla = "get_export_path";
    for (int i = 0; i < 2; i++)
    {
        g_ruta_falsa = rutas[i];
        g_res = 1;
        mono_guion(exportar, "");
        TEST_ASSERT_EQUAL_INT(0, g_res);
        TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Error al obtener ruta de exportacion."));
    }
}

int main(void)
{
    if (!entorno_abrir("interno_export_ods"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_cabecera_zip_sin_nombre_ni_posicion);
    RUN_TEST(test_el_buffer_rechaza_tamanios_que_desbordan);
    RUN_TEST(test_un_formato_imposible_o_muy_largo);
    RUN_TEST(test_escapar_xml);
    RUN_TEST(test_celdas_numericas_y_vacias);
    RUN_TEST(test_si_el_archivo_no_se_abre_no_hay_zip);
    RUN_TEST(test_sin_ruta_de_exportacion_no_se_genera);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
