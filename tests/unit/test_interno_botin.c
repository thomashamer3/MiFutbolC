/* botin.c por dentro: datos nulos, cancelaciones, borrado sin botin e imagen que desaparece. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>

static int falso_app_validate_file_exists(const char *ruta)
{
    return FALLA(app_validate_file_exists) ? 0 : app_validate_file_exists(ruta);
}

static const unsigned char *falso_sqlite3_column_text(sqlite3_stmt *stmt, int col)
{
    return FALLA(sqlite3_column_text) ? NULL : sqlite3_column_text(stmt, col);
}

#define app_validate_file_exists falso_app_validate_file_exists
#define sqlite3_column_text falso_sqlite3_column_text
#include "../../botin.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef app_validate_file_exists
#undef sqlite3_column_text

static int g_res;

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
    mock_sistema.abiertos = 0;
    mock_sistema.abrir_ok = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar_sql(NULL);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void un_botin(void)
{
    entorno_sql("INSERT INTO botin(id, nombre, activa) VALUES(1, 'Rayo', 1)");
}

static char g_nombre[32];

static void ficha(void)
{
    g_res = imprimir_ficha_botin(1, g_nombre, sizeof(g_nombre));
}

static void test_la_ficha_muestra_estado_y_predeterminado(void)
{
    un_botin();
    mono_guion(ficha, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_TRUE(contiene("Estado          : ACTIVO"));
    TEST_ASSERT_TRUE(contiene("Predeterminado  : NO"));
    TEST_ASSERT_EQUAL_STRING("Rayo", g_nombre);
    entorno_sql("UPDATE botin SET activa = 0");
    TEST_ASSERT_EQUAL_INT(1, guardar_botin_predeterminado(1));
    mono_guion(ficha, "");
    TEST_ASSERT_TRUE(contiene("Estado          : INACTIVO"));
    TEST_ASSERT_TRUE(contiene("Predeterminado  : SI"));
}

/* Una base de otra version puede traer el nombre sin dato. */
static void test_la_ficha_de_un_botin_sin_nombre(void)
{
    entorno_sql("CREATE TEMP TABLE botin(id INTEGER PRIMARY KEY, nombre TEXT, activa INTEGER);"
                "INSERT INTO botin(id) VALUES(1)");
    snprintf(g_nombre, sizeof(g_nombre), "%s", "antes");
    mono_guion(ficha, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_FALSE(contiene("(null)"));
    TEST_ASSERT_EQUAL_STRING("", g_nombre);
}

static void test_un_paso_del_borrado_que_no_toca_filas(void)
{
    char motivo[64] = "";
    TEST_ASSERT_EQUAL_INT(1, ejecutar_paso_borrado("DELETE FROM botin WHERE id = ?", 9, 0, motivo,
                          sizeof(motivo)));
    TEST_ASSERT_EQUAL_STRING("", motivo);
    TEST_ASSERT_EQUAL_INT(0, ejecutar_paso_borrado("DELETE FROM botin WHERE id = ?", 9, 1, motivo,
                          sizeof(motivo)));
    TEST_ASSERT_EQUAL_STRING("el botin no existe", motivo);
    un_botin();
    entorno_sql("CREATE TEMP TRIGGER no BEFORE DELETE ON botin "
                "BEGIN SELECT RAISE(ABORT, 'prohibido'); END");
    TEST_ASSERT_EQUAL_INT(0, ejecutar_paso_borrado("DELETE FROM botin WHERE id = ?", 1, 1, motivo,
                          sizeof(motivo)));
    TEST_ASSERT_EQUAL_STRING("prohibido", motivo);
    entorno_sql("DROP TRIGGER no");
    TEST_ASSERT_EQUAL_INT(1, ejecutar_paso_borrado("DELETE FROM botin WHERE id = ?", 1, 1, motivo,
                          sizeof(motivo)));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM botin"));
}

static void test_quitar_el_predeterminado(void)
{
    un_botin();
    TEST_ASSERT_EQUAL_INT(1, guardar_botin_predeterminado(1));
    mono_guion(fijar_botin_predeterminado, "0\n\n");
    TEST_ASSERT_TRUE(contiene("Botin predeterminado eliminado."));
    TEST_ASSERT_EQUAL_INT(0, botin_obtener_predeterminado());
    TEST_ASSERT_EQUAL_INT(1, guardar_botin_predeterminado(1));
    mock_base_fallar_sql("INSERT INTO settings");
    mono_guion(fijar_botin_predeterminado, "0\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_FALSE(contiene("Botin predeterminado eliminado."));
    TEST_ASSERT_EQUAL_INT(1, botin_obtener_predeterminado());
}

static void test_cero_cancela_cada_pantalla(void)
{
    static void (*const acciones[])(void) = {cargar_imagen_botin, ver_informacion_botin,
                                             reactivar_botin
                                            };
    un_botin();
    for (int i = 0; i < 3; i++)
    {
        TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(acciones[i], "0\n"));
        TEST_ASSERT_FALSE(contiene("inexistente"));
        TEST_ASSERT_FALSE(contiene("Presione ENTER"));
        TEST_ASSERT_FALSE(contiene("(S/N)"));
    }
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT activa FROM botin"));
}

static void test_sin_lugar_para_la_ruta(void)
{
    char ruta[16] = "antes";
    TEST_ASSERT_EQUAL_INT(0, construir_ruta_absoluta_imagen_por_id(1, NULL, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, construir_ruta_absoluta_imagen_por_id(1, ruta, 0));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
}

static void test_una_imagen_que_desaparece_no_se_abre(void)
{
    char ruta[1200];
    const char *dir = get_images_dir();
    TEST_ASSERT_NOT_NULL(dir);
    snprintf(ruta, sizeof(ruta), "%s\\botin.png", dir);
    entorno_escribir(ruta, "x", 1);
    un_botin();
    entorno_sql("UPDATE botin SET imagen_ruta = 'imagenes/botin.png'");
    g_falla = "app_validate_file_exists";
    mono_guion(ver_imagen_botin, "1\n\n");
    TEST_ASSERT_TRUE(contiene("Ruta de imagen invalida o no existe."));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
    g_falla = NULL;
    mono_guion(ver_imagen_botin, "1\n\n");
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.abiertos);
    remove(ruta);
}

static void test_sin_visor_guardado_se_muestra_auto(void)
{
    entorno_sql("UPDATE settings SET image_viewer = 'mspaint' WHERE id = 1");
    mono_guion(configurar_visor_preferido_imagen, "\n\n");
    TEST_ASSERT_TRUE(contiene("Visor actual: mspaint"));
    TEST_ASSERT_TRUE(contiene("No se realizaron cambios."));
    g_falla = "sqlite3_column_text";
    mono_guion(configurar_visor_preferido_imagen, "\n\n");
    TEST_ASSERT_TRUE(contiene("Visor actual: auto"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_botin"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_la_ficha_muestra_estado_y_predeterminado);
    RUN_TEST(test_la_ficha_de_un_botin_sin_nombre);
    RUN_TEST(test_un_paso_del_borrado_que_no_toca_filas);
    RUN_TEST(test_quitar_el_predeterminado);
    RUN_TEST(test_cero_cancela_cada_pantalla);
    RUN_TEST(test_sin_lugar_para_la_ruta);
    RUN_TEST(test_una_imagen_que_desaparece_no_se_abre);
    RUN_TEST(test_sin_visor_guardado_se_muestra_auto);
    entorno_cerrar();
    return UNITY_END();
}
