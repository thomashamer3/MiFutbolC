/*
 * Tests de archivos, rutas y exportaciones de utils.c:
 * construccion/parseo de rutas, extensiones, validacion de paths, lectura,
 * escritura atomica, copias, SHA-256, temporales, comandos/procesos,
 * seleccion de archivos con mock_sistema y exportaciones.
 */

#include "unity/unity.h"
#include "helpers/entorno.h"
#include "compat_port.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "utils.h"
#include "db.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#endif

static void ruta_export(const char *nombre, char *dest, size_t tam)
{
    snprintf(dest, tam, "%s/%s", get_export_dir(), nombre);
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

static void test_build_path_y_nombre_archivo(void)
{
    char ruta[256];
    char nombre[128];

    app_build_path(ruta, sizeof(ruta), "dir", "archivo.txt");
#ifdef _WIN32
    TEST_ASSERT_EQUAL_STRING("dir\\archivo.txt", ruta);
#else
    TEST_ASSERT_EQUAL_STRING("dir/archivo.txt", ruta);
#endif

    TEST_ASSERT_EQUAL_INT(1, app_get_file_name_from_path("C:\\dir\\sub\\archivo.txt",
                         nombre, sizeof(nombre)));
    TEST_ASSERT_EQUAL_STRING("archivo.txt", nombre);

    TEST_ASSERT_EQUAL_INT(1, app_get_file_name_from_path("/a/b/c.bin", nombre,
                         sizeof(nombre)));
    TEST_ASSERT_EQUAL_STRING("c.bin", nombre);

    TEST_ASSERT_EQUAL_INT(1, app_get_file_name_from_path("solo.txt", nombre,
                         sizeof(nombre)));
    TEST_ASSERT_EQUAL_STRING("solo.txt", nombre);

    TEST_ASSERT_EQUAL_INT(0, app_get_file_name_from_path(NULL, nombre, sizeof(nombre)));
}

static void test_rutas_seguras_y_validacion(void)
{
    char ruta[512];

    TEST_ASSERT_EQUAL_INT(1, app_is_path_safe_for_shell("carpeta/archivo.txt"));
    TEST_ASSERT_EQUAL_INT(1, app_is_path_safe_for_shell("a-b_c.1"));
    TEST_ASSERT_EQUAL_INT(0, app_is_path_safe_for_shell(NULL));
    TEST_ASSERT_EQUAL_INT(0, app_is_path_safe_for_shell(""));
    TEST_ASSERT_EQUAL_INT(0, app_is_path_safe_for_shell("a;b"));
    TEST_ASSERT_EQUAL_INT(0, app_is_path_safe_for_shell("a$b"));
    TEST_ASSERT_EQUAL_INT(0, app_is_path_safe_for_shell("a>b"));
    TEST_ASSERT_EQUAL_INT(0, app_is_path_safe_for_shell("../secreto"));

    ruta_export("validacion.txt", ruta, sizeof(ruta));
    entorno_escribir(ruta, "x", 1);
    TEST_ASSERT_EQUAL_INT(1, app_validate_file_exists(ruta));
    TEST_ASSERT_EQUAL_INT(0, app_validate_file_exists(NULL));
    TEST_ASSERT_EQUAL_INT(0, app_validate_file_exists(""));

    ruta_export("no_existe_xyz.txt", ruta, sizeof(ruta));
    TEST_ASSERT_EQUAL_INT(0, app_validate_file_exists(ruta));
}

static void test_leer_archivos_y_ampliar_buffer(void)
{
    char ruta[512];
    const char *texto = "hola mundo";
    long tam_long = 0;
    size_t tam = 0;
    char *buf;
    char *grande;

    ruta_export("lectura.txt", ruta, sizeof(ruta));
    entorno_escribir(ruta, texto, strlen(texto));

    buf = utils_file_read_to_buffer(ruta, &tam_long);
    TEST_ASSERT_NOT_NULL(buf);
    TEST_ASSERT_EQUAL_INT((int)strlen(texto), (int)tam_long);
    TEST_ASSERT_TRUE(memcmp(buf, texto, strlen(texto)) == 0);
    free(buf);

    ruta_export("no_existe_lectura.txt", ruta, sizeof(ruta));
    tam_long = 99;
    TEST_ASSERT_NULL(utils_file_read_to_buffer(ruta, &tam_long));
    TEST_ASSERT_EQUAL_INT(0, (int)tam_long);

    grande = (char *)malloc(20000);
    TEST_ASSERT_NOT_NULL(grande);
    memset(grande, 'A', 20000);
    ruta_export("grande.bin", ruta, sizeof(ruta));
    entorno_escribir(ruta, grande, 20000);
    free(grande);

    buf = app_leer_archivo_completo(ruta, &tam);
    TEST_ASSERT_NOT_NULL(buf);
    TEST_ASSERT_EQUAL_INT(20000, (int)tam);
    TEST_ASSERT_EQUAL_INT('A', buf[0]);
    TEST_ASSERT_EQUAL_INT('A', buf[19999]);
    TEST_ASSERT_TRUE(buf[20000] == '\0');
    free(buf);
}

static void test_escribir_atomico_y_reemplazar(void)
{
    char ruta[512];
    char tmp[600];
    char origen[512];
    char destino[512];
    char *leido;
    size_t largo = 0;

    ruta_export("atomico.dat", ruta, sizeof(ruta));
    TEST_ASSERT_EQUAL_INT(1, app_escribir_archivo_atomico(ruta, "contenido", 9));
    leido = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(leido);
    TEST_ASSERT_EQUAL_INT(9, (int)largo);
    TEST_ASSERT_TRUE(memcmp(leido, "contenido", 9) == 0);
    free(leido);

    snprintf(tmp, sizeof(tmp), "%s.tmp", ruta);
    TEST_ASSERT_EQUAL_INT(0, app_validate_file_exists(tmp));

    TEST_ASSERT_EQUAL_INT(1, app_escribir_archivo_atomico(ruta, "nuevo", 5));
    leido = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(leido);
    TEST_ASSERT_EQUAL_INT(5, (int)largo);
    TEST_ASSERT_TRUE(memcmp(leido, "nuevo", 5) == 0);
    free(leido);

    TEST_ASSERT_EQUAL_INT(0, app_escribir_archivo_atomico(ruta, NULL, 3));
    TEST_ASSERT_EQUAL_INT(0, app_escribir_archivo_atomico(NULL, "x", 1));

    ruta_export("origen_rep.txt", origen, sizeof(origen));
    ruta_export("destino_rep.txt", destino, sizeof(destino));
    entorno_escribir(origen, "ORIGEN", 6);
    entorno_escribir(destino, "VIEJO", 5);

    TEST_ASSERT_EQUAL_INT(1, app_reemplazar_archivo(origen, destino));
    TEST_ASSERT_EQUAL_INT(0, app_validate_file_exists(origen));
    leido = entorno_leer(destino, &largo);
    TEST_ASSERT_NOT_NULL(leido);
    TEST_ASSERT_EQUAL_INT(6, (int)largo);
    TEST_ASSERT_TRUE(memcmp(leido, "ORIGEN", 6) == 0);
    free(leido);

    ruta_export("no_existe_rep.txt", origen, sizeof(origen));
    TEST_ASSERT_EQUAL_INT(0, app_reemplazar_archivo(origen, destino));
    leido = entorno_leer(destino, &largo);
    TEST_ASSERT_NOT_NULL(leido);
    TEST_ASSERT_TRUE(memcmp(leido, "ORIGEN", 6) == 0);
    free(leido);
    TEST_ASSERT_EQUAL_INT(0, app_reemplazar_archivo(NULL, destino));
}

#ifdef _WIN32
/* Lo que hace un antivirus: tener el archivo abierto sin compartirlo. */
static HANDLE g_ocupado = INVALID_HANDLE_VALUE;
static int g_esperas = 0;
static int g_soltar_en = 0;

static void ocupar(const char *ruta)
{
    g_esperas = 0;
    g_ocupado = CreateFileA(ruta, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    TEST_ASSERT_TRUE(g_ocupado != INVALID_HANDLE_VALUE);
}

static void soltar(void)
{
    if (g_ocupado != INVALID_HANDLE_VALUE)
    {
        CloseHandle(g_ocupado);
        g_ocupado = INVALID_HANDLE_VALUE;
    }
}

static void contar_espera(void)
{
    if (++g_esperas == g_soltar_en)
    {
        soltar();
    }
}

static void test_reemplazar_espera_a_que_suelten_el_archivo(void)
{
    char ruta[512];
    ruta_export("ocupado.txt", ruta, sizeof(ruta));
    entorno_escribir(ruta, "viejo", 5);
    mock_sistema.al_dormir = contar_espera;

    g_soltar_en = 2;
    ocupar(ruta);
    int ok = app_escribir_archivo_atomico(ruta, "nuevo", 5);
    soltar();
    TEST_ASSERT_EQUAL_INT(1, ok);
    TEST_ASSERT_EQUAL_INT(2, g_esperas);
    char *leido = entorno_leer(ruta, NULL);
    TEST_ASSERT_EQUAL_STRING("nuevo", leido);
    free(leido);
    mock_sistema.al_dormir = NULL;
}

static void test_reemplazar_un_archivo_que_no_sueltan_no_lo_toca(void)
{
    char ruta[512];
    char temporal[520];
    ruta_export("siempre_ocupado.txt", ruta, sizeof(ruta));
    snprintf(temporal, sizeof(temporal), "%s.tmp", ruta);
    entorno_escribir(ruta, "viejo", 5);
    mock_sistema.al_dormir = contar_espera;

    g_soltar_en = 0;
    ocupar(ruta);
    int ok = app_escribir_archivo_atomico(ruta, "nuevo", 5);
    soltar();
    TEST_ASSERT_EQUAL_INT(0, ok);
    TEST_ASSERT_EQUAL_INT(5, g_esperas);
    char *leido = entorno_leer(ruta, NULL);
    TEST_ASSERT_EQUAL_STRING("viejo", leido);
    free(leido);
    TEST_ASSERT_EQUAL_INT(0, app_validate_file_exists(temporal));

    /* Un origen que no existe no se arregla esperando. */
    g_esperas = 0;
    TEST_ASSERT_EQUAL_INT(0, app_reemplazar_archivo(temporal, ruta));
    TEST_ASSERT_EQUAL_INT(0, g_esperas);
    mock_sistema.al_dormir = NULL;
}
#endif

static void test_copiar_archivos_y_wrappers(void)
{
    char origen[512];
    char destino[512];
    char destino2[512];
    char destino3[512];
    char tmp[600];
    const char datos[] = {'A', '\0', 'B', 'C'};
    char *leido;
    size_t largo = 0;

    ruta_export("copia_src.bin", origen, sizeof(origen));
    ruta_export("copia_dst.bin", destino, sizeof(destino));
    ruta_export("copia_dst2.bin", destino2, sizeof(destino2));
    ruta_export("copia_dst3.bin", destino3, sizeof(destino3));

    entorno_escribir(origen, datos, sizeof(datos));
    TEST_ASSERT_EQUAL_INT(1, app_copy_binary_file(origen, destino));
    leido = entorno_leer(destino, &largo);
    TEST_ASSERT_NOT_NULL(leido);
    TEST_ASSERT_EQUAL_INT((int)sizeof(datos), (int)largo);
    TEST_ASSERT_TRUE(memcmp(leido, datos, sizeof(datos)) == 0);
    free(leido);

    snprintf(tmp, sizeof(tmp), "%s.tmp", destino);
    TEST_ASSERT_EQUAL_INT(0, app_validate_file_exists(tmp));

    TEST_ASSERT_EQUAL_INT(1, app_copy_binary_file(origen, destino2));
    TEST_ASSERT_EQUAL_INT(1, app_optimize_image_file(origen, destino3));
    TEST_ASSERT_EQUAL_INT(1, app_validate_file_exists(destino2));
    TEST_ASSERT_EQUAL_INT(1, app_validate_file_exists(destino3));

    entorno_escribir(destino, "ORIGINAL", 8);
    ruta_export("no_existe_copia.bin", origen, sizeof(origen));
    TEST_ASSERT_EQUAL_INT(0, app_copy_binary_file(origen, destino));
    leido = entorno_leer(destino, &largo);
    TEST_ASSERT_NOT_NULL(leido);
    TEST_ASSERT_EQUAL_INT(8, (int)largo);
    TEST_ASSERT_TRUE(memcmp(leido, "ORIGINAL", 8) == 0);
    free(leido);

    TEST_ASSERT_EQUAL_INT(0, app_copy_binary_file(NULL, destino));
    TEST_ASSERT_EQUAL_INT(0, app_copy_binary_file(NULL, NULL));
    TEST_ASSERT_EQUAL_INT(0, app_optimize_image_file(NULL, NULL));
}

static void test_cerrar_escritura_y_sha256(void)
{
    char ruta[512];
    FILE *f;
    const char *digest_ok =
        "sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    const char *digest_mayus =
        "sha256:BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD";
    const char *digest_mal =
        "sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ae";

    ruta_export("sha.txt", ruta, sizeof(ruta));
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, ruta, "wb"));
    TEST_ASSERT_EQUAL_INT(3, (int)fwrite("abc", 1, 3, f));
    TEST_ASSERT_EQUAL_INT(1, app_fclose_escritura(f));
    TEST_ASSERT_EQUAL_INT(0, app_fclose_escritura(NULL));

    TEST_ASSERT_EQUAL_INT(1, app_archivo_coincide_sha256(ruta, digest_ok));
    TEST_ASSERT_EQUAL_INT(1, app_archivo_coincide_sha256(ruta, digest_mayus));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(ruta, digest_mal));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(
                              ruta,
                              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(ruta, "sha256:abc"));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(ruta, NULL));

    ruta_export("no_existe_sha.txt", ruta, sizeof(ruta));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(ruta, digest_ok));
}

static void test_ruta_temporal(void)
{
    char ruta[512];

    ruta[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, app_ruta_temporal(ruta, sizeof(ruta)));
    TEST_ASSERT_TRUE(app_validate_file_exists(ruta));
    remove(ruta);
    TEST_ASSERT_EQUAL_INT(0, app_validate_file_exists(ruta));

    TEST_ASSERT_EQUAL_INT(0, app_ruta_temporal(NULL, 10));
    TEST_ASSERT_EQUAL_INT(0, app_ruta_temporal(ruta, 0));
}

static void test_command_exists_y_executar_captura(void)
{
    char basura[] = "basura";
    char *salida = basura;
    const char *argv_inexistente[] = {"programa_inexistente_xyz_987", NULL};

    TEST_ASSERT_EQUAL_INT(0, app_command_exists(NULL));
    TEST_ASSERT_EQUAL_INT(0, app_command_exists(""));
    TEST_ASSERT_EQUAL_INT(0, app_command_exists("echo;rm"));
    TEST_ASSERT_EQUAL_INT(0, app_command_exists("no_existe_xyz_987"));
#ifdef _WIN32
    TEST_ASSERT_EQUAL_INT(1, app_command_exists("cmd"));
#else
    TEST_ASSERT_EQUAL_INT(1, app_command_exists("sh"));
#endif

    mock_sistema_reiniciar();
    mock_sistema.bloquear = 1;
    TEST_ASSERT_EQUAL_INT(0, app_executar_captura(argv_inexistente, &salida, NULL));
    TEST_ASSERT_NULL(salida);
    TEST_ASSERT_EQUAL_INT(0, app_executar_captura(NULL, &salida, NULL));
}

static void test_proceso_invalido(void)
{
    AppProceso p;
    const char *argv_vacio[] = {"", NULL};
    int codigo = 123;

    memset(&p, 0xA5, sizeof(p));
    TEST_ASSERT_EQUAL_INT(0, app_proceso_iniciar(NULL, &p));
    TEST_ASSERT_EQUAL_INT(0, p.activo);
    TEST_ASSERT_EQUAL_INT(-1, p.codigo_salida);

    memset(&p, 0xA5, sizeof(p));
    TEST_ASSERT_EQUAL_INT(0, app_proceso_iniciar(argv_vacio, &p));
    TEST_ASSERT_EQUAL_INT(0, p.activo);
    TEST_ASSERT_EQUAL_INT(0, app_proceso_iniciar(argv_vacio, NULL));

    TEST_ASSERT_EQUAL_INT(-1, app_proceso_estado(NULL, &codigo));
    memset(&p, 0, sizeof(p));
    p.codigo_salida = -1;
    codigo = 55;
    TEST_ASSERT_EQUAL_INT(-1, app_proceso_estado(&p, &codigo));
    TEST_ASSERT_EQUAL_INT(-1, codigo);
}

static void test_abrir_con_default_y_command_invalidos(void)
{
    char archivo[512];
    char inexistente[512];

    ruta_export("abrir_existente.txt", archivo, sizeof(archivo));
    ruta_export("abrir_inexistente.txt", inexistente, sizeof(inexistente));
    entorno_escribir(archivo, "x", 1);

    mock_sistema_reiniciar();
    mock_sistema.bloquear = 1;
    mock_sistema.abrir_ok = 0;

    TEST_ASSERT_EQUAL_INT(0, app_open_with_default_app(NULL));
    TEST_ASSERT_EQUAL_INT(0, app_open_with_default_app(""));
    TEST_ASSERT_EQUAL_INT(0, app_open_with_default_app(inexistente));
    TEST_ASSERT_EQUAL_INT(0, app_open_with_command("cmd", NULL));
    TEST_ASSERT_EQUAL_INT(0, app_open_with_command("cmd", inexistente));
    TEST_ASSERT_EQUAL_INT(0, app_open_with_command("cmd;malo", archivo));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.procesos);
}

#ifdef _WIN32
static void test_abrir_con_mock(void)
{
    char archivo[512];

    ruta_export("abrir_mock.txt", archivo, sizeof(archivo));
    entorno_escribir(archivo, "x", 1);

    mock_sistema_reiniciar();
    mock_sistema.bloquear = 1;
    mock_sistema.abrir_ok = 1;
    TEST_ASSERT_EQUAL_INT(1, app_open_with_default_app(archivo));
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.abiertos);

    mock_sistema_reiniciar();
    mock_sistema.bloquear = 1;
    mock_sistema.abrir_ok = 1;
    TEST_ASSERT_EQUAL_INT(1, app_open_with_command("cmd", archivo));
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.abiertos);
}

static void test_seleccionar_archivo_mock(void)
{
    char archivo[512];
    char elegido[512];

    ruta_export("elegido.txt", archivo, sizeof(archivo));
    entorno_escribir(archivo, "x", 1);

    mock_sistema_reiniciar();
    mock_sistema.dialogo = archivo;
    elegido[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, app_select_existing_file(elegido, sizeof(elegido),
                         "prompt", NULL, NULL));
    TEST_ASSERT_EQUAL_STRING(archivo, elegido);

    mock_sistema_reiniciar();
    mock_sistema.dialogo = NULL;
    TEST_ASSERT_EQUAL_INT(0, app_select_existing_file(elegido, sizeof(elegido),
                         "prompt", NULL, NULL));
}
#endif

static void test_abrir_exportacion_y_cerrar(void)
{
    char ruta[512];
    char *leido;
    size_t largo = 0;
    int antes = app_exportaciones_fallidas();
    FILE *f;

    ruta_export("export_ok.csv", ruta, sizeof(ruta));
    f = abrir_archivo_exportacion("export_ok.csv", "no se pudo crear");
    TEST_ASSERT_NOT_NULL(f);
    fputs("hola", f);
    TEST_ASSERT_EQUAL_INT(1, app_cerrar_exportacion(f, ruta, "OK: "));
    TEST_ASSERT_EQUAL_INT(antes, app_exportaciones_fallidas());

    leido = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(leido);
    TEST_ASSERT_EQUAL_INT(4, (int)largo);
    TEST_ASSERT_TRUE(memcmp(leido, "hola", 4) == 0);
    free(leido);
}

static void test_exportacion_fallida_incrementa(void)
{
    int antes = app_exportaciones_fallidas();
    FILE const *f = abrir_archivo_exportacion("subdir_inexistente_xyz/archivo.csv",
                                        "fallo esperado");

    TEST_ASSERT_NULL(f);
    TEST_ASSERT_EQUAL_INT(antes + 1, app_exportaciones_fallidas());
}

static void test_exportar_record_simple_csv(void)
{
    char ruta[512];
    char *leido;
    size_t largo = 0;
    const char *esperado =
        "Mi Record\nValor,Camiseta,Fecha\n7,Camiseta X,2025-01-01\n";

    ruta_export("record_simple.csv", ruta, sizeof(ruta));
    exportar_record_simple_csv("Mi Record",
                               "SELECT 7, 'Camiseta X', '2025-01-01'",
                               "record_simple.csv");

    leido = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(leido);
    TEST_ASSERT_EQUAL_INT((int)strlen(esperado), (int)largo);
    TEST_ASSERT_TRUE(memcmp(leido, esperado, strlen(esperado)) == 0);
    free(leido);
}

static void test_write_partido_csv_row_trim(void)
{
    char ruta[512];
    sqlite3_stmt *stmt = NULL;
    FILE *f;
    char *leido;
    size_t largo = 0;
    const char *esperado =
        "Cancha,2025-01-01 10:00,2,1,Camiseta,VICTORIA,Nublado,Mediodia,8,5,6,ok,-\n";

    TEST_ASSERT_EQUAL_INT(1, db_prepare_stmt(&stmt,
                         "SELECT 'Cancha   ', '2025-01-01 10:00', 2, 1, 'Camiseta', 1, "
                         "2, 3, 8, 5, 6, 'ok', NULL"));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));

    ruta_export("fila_partido.csv", ruta, sizeof(ruta));
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, ruta, "wb"));
    write_partido_csv_row(f, stmt);
    fclose(f);
    db_stmt_release(stmt);

    leido = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(leido);
    TEST_ASSERT_EQUAL_INT((int)strlen(esperado), (int)largo);
    TEST_ASSERT_TRUE(memcmp(leido, esperado, strlen(esperado)) == 0);
    free(leido);
}

static void test_exportar_partido_sin_registros(void)
{
    char ruta_csv[512];
    char ruta_txt[512];

    ruta_export("vacio_partido.csv", ruta_csv, sizeof(ruta_csv));
    ruta_export("vacio_partido.txt", ruta_txt, sizeof(ruta_txt));

    exportar_partido_especifico_csv("id", "vacio_partido.csv");
    exportar_partido_especifico_txt("id", "vacio_partido.txt", "Titulo");

    TEST_ASSERT_EQUAL_INT(0, app_validate_file_exists(ruta_csv));
    TEST_ASSERT_EQUAL_INT(0, app_validate_file_exists(ruta_txt));
}

static void envolver_informar_exito(void)
{
    int antes = app_exportaciones_fallidas();
    app_informar_fin_exportacion(antes, "EXPORTACION_OK");
}

static void test_informar_fin_exportacion(void)
{
    MonoFin fin = mono_guion(envolver_informar_exito, "");

    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "EXPORTACION_OK"));
}

int main(void)
{
    if (!entorno_abrir("utils_archivos"))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_build_path_y_nombre_archivo);
    RUN_TEST(test_rutas_seguras_y_validacion);
    RUN_TEST(test_leer_archivos_y_ampliar_buffer);
    RUN_TEST(test_escribir_atomico_y_reemplazar);
#ifdef _WIN32
    RUN_TEST(test_reemplazar_espera_a_que_suelten_el_archivo);
    RUN_TEST(test_reemplazar_un_archivo_que_no_sueltan_no_lo_toca);
#endif
    RUN_TEST(test_copiar_archivos_y_wrappers);
    RUN_TEST(test_cerrar_escritura_y_sha256);
    RUN_TEST(test_ruta_temporal);
    RUN_TEST(test_command_exists_y_executar_captura);
    RUN_TEST(test_proceso_invalido);
    RUN_TEST(test_abrir_con_default_y_command_invalidos);
#ifdef _WIN32
    RUN_TEST(test_abrir_con_mock);
    RUN_TEST(test_seleccionar_archivo_mock);
#endif
    RUN_TEST(test_abrir_exportacion_y_cerrar);
    RUN_TEST(test_exportacion_fallida_incrementa);
    RUN_TEST(test_exportar_record_simple_csv);
    RUN_TEST(test_write_partido_csv_row_trim);
    RUN_TEST(test_exportar_partido_sin_registros);
    RUN_TEST(test_informar_fin_exportacion);

    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
