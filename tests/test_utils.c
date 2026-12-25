#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

#include "unity/unity.h"
#include "compat_port.h"
#include "usuarios.h"
#include "utils.h"
#include "menu.h"
#include "camiseta.h"
#include "cancha.h"
#include "partido.h"
#include "equipo.h"
#include "lesion.h"
#include "estadisticas.h"
#include "records_rankings.h"
#include "logros.h"
#include "financiamiento.h"
#include "export_all.h"
#include "export_all_mejorado.h"
#include "import.h"
#include "torneo.h"
#include "temporada.h"
#include "entrenador_ia.h"
#include "settings.h"
#include "notificaciones.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#ifdef _WIN32
#include <io.h>
#define fd_dup _dup
#define fd_dup2 _dup2
#define fd_close _close
#define fd_fileno _fileno
#else
#include <unistd.h>
#define fd_dup dup
#define fd_dup2 dup2
#define fd_close close
#define fd_fileno fileno
#endif

/* Relativo al directorio de trabajo de ctest (el de build). */
#define ENTRADA_TEST "test_utils_entrada.txt"

/* Deja stdin leyendo @p guion; devuelve el descriptor original para restaurarlo. */
static int stdin_desde_guion(const char *guion)
{
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, ENTRADA_TEST, "wb"));
    fputs(guion, f);
    fclose(f);
    int guardado = fd_dup(fd_fileno(stdin));
    TEST_ASSERT_TRUE(guardado >= 0);
    TEST_ASSERT_NOT_NULL(freopen(ENTRADA_TEST, "r", stdin));
    return guardado;
}

static void restaurar_stdin(int guardado)
{
    fd_dup2(guardado, fd_fileno(stdin));
    fd_close(guardado);
    clearerr(stdin);
    remove(ENTRADA_TEST);
}

typedef void (*LectorTexto)(const char *, char *, int);

/* El buffer arranca con texto para comprobar que el EOF no deja el valor anterior. */
static void leer_con_guion(LectorTexto leer, const char *guion, char *buffer, int size)
{
    int guardado = stdin_desde_guion(guion);
    snprintf(buffer, (size_t)size, "viejo");
    leer("> ", buffer, size);
    restaurar_stdin(guardado);
}

static double leer_double_con_guion(const char *guion)
{
    int guardado = stdin_desde_guion(guion);
    double valor = input_double("> ");
    restaurar_stdin(guardado);
    return valor;
}

void setUp(void)
{
    // No setup requerido para estos tests.
}

void tearDown(void)
{
    // No cleanup requerido para estos tests.
}

static void test_safe_strnlen_basic(void)
{
    TEST_ASSERT_EQUAL_size_t(5, safe_strnlen("Hola!", 10));
    TEST_ASSERT_EQUAL_size_t(4, safe_strnlen("Hola", 4));
    TEST_ASSERT_EQUAL_size_t(0, safe_strnlen(NULL, 10));
    TEST_ASSERT_EQUAL_size_t(3, safe_strnlen("Hola", 3));
    TEST_ASSERT_EQUAL_size_t(0, safe_strnlen("Hola", 0));
}

static void test_resultado_to_text(void)
{
    TEST_ASSERT_EQUAL_STRING("VICTORIA", resultado_to_text(1));
    TEST_ASSERT_EQUAL_STRING("EMPATE", resultado_to_text(2));
    TEST_ASSERT_EQUAL_STRING("DERROTA", resultado_to_text(3));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", resultado_to_text(99));
}

static void test_clima_to_text(void)
{
    TEST_ASSERT_EQUAL_STRING("Despejado", clima_to_text(1));
    TEST_ASSERT_EQUAL_STRING("Nublado", clima_to_text(2));
    TEST_ASSERT_EQUAL_STRING("Lluvia", clima_to_text(3));
    TEST_ASSERT_EQUAL_STRING("Ventoso", clima_to_text(4));
    TEST_ASSERT_EQUAL_STRING("Mucho Calor", clima_to_text(5));
    TEST_ASSERT_EQUAL_STRING("Mucho Frio", clima_to_text(6));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", clima_to_text(0));
}

static void test_dia_to_text(void)
{
    TEST_ASSERT_EQUAL_STRING("Madrugada", dia_to_text(1));
    TEST_ASSERT_EQUAL_STRING("Manana", dia_to_text(2));
    TEST_ASSERT_EQUAL_STRING("Mediodia", dia_to_text(3));
    TEST_ASSERT_EQUAL_STRING("Tarde", dia_to_text(4));
    TEST_ASSERT_EQUAL_STRING("Atardecer", dia_to_text(5));
    TEST_ASSERT_EQUAL_STRING("Noche", dia_to_text(6));
    TEST_ASSERT_EQUAL_STRING("DESCONOCIDO", dia_to_text(99));
}

static void test_trim_trailing_spaces(void)
{
    char buffer1[32] = "Hola   ";
    char buffer2[32] = "Hola\t\n\r";
    char buffer3[32] = "Hola";
    char buffer4[32] = "Hola   \t\n";

    TEST_ASSERT_EQUAL_STRING("Hola", trim_trailing_spaces(buffer1));
    TEST_ASSERT_EQUAL_STRING("Hola", trim_trailing_spaces(buffer2));
    TEST_ASSERT_EQUAL_STRING("Hola", trim_trailing_spaces(buffer3));
    TEST_ASSERT_EQUAL_STRING("Hola", trim_trailing_spaces(buffer4));
}

static void test_format_date_for_display(void)
{
    char output[32];
    format_date_for_display("2026-02-01 10:30", output, sizeof(output));
    TEST_ASSERT_EQUAL_STRING("01/02/2026 10:30", output);
}

static void test_convert_display_date_to_storage(void)
{
    char output[32];
    convert_display_date_to_storage("31/12/2025 23:59", output, sizeof(output));
    TEST_ASSERT_EQUAL_STRING("2025-12-31 23:59", output);
}

static void test_remover_tildes(void)
{
    const char input1[] = "Camiseta \xE1\xE9\xED\xF3\xFA";
    const char input2[] = "Ni\xF1o y ping\xFCino";

    TEST_ASSERT_EQUAL_STRING("Camiseta aeiou", remover_tildes(input1));
    TEST_ASSERT_EQUAL_STRING("Nino y pinguino", remover_tildes(input2));
}

static void test_menu_items_metadata(void)
{
    int count = menu_get_item_count();
    const MenuItem *items = menu_get_items();

    TEST_ASSERT_TRUE(count > 0);
    TEST_ASSERT_NOT_NULL(items);
    TEST_ASSERT_EQUAL_INT(0, items[count - 1].opcion);
    TEST_ASSERT_EQUAL_STRING("Salir", items[count - 1].texto);
    TEST_ASSERT_TRUE(items[count - 1].accion == NULL);

    TEST_ASSERT_EQUAL_INT(1, items[0].opcion);
    TEST_ASSERT_NOT_NULL(items[0].texto);
    TEST_ASSERT_TRUE(items[0].accion != NULL);
}

static void test_menu_buscar_item(void)
{
    int count = menu_get_item_count();
    const MenuItem *items = menu_get_items();

    const MenuItem *found = menu_buscar_item(items, count, 1);
    TEST_ASSERT_NOT_NULL(found);
    TEST_ASSERT_EQUAL_STRING(items[0].texto, found->texto);

    const MenuItem *not_found = menu_buscar_item(items, count, 999);
    TEST_ASSERT_TRUE(not_found == NULL);
}

static void test_create_filtered_menu(void)
{
    int count = 0;
    const MenuItem *items = menu_get_items();
    int base_count = menu_get_item_count();

    /* El modo Avanzado muestra todos los modulos. */
    settings_get()->mode = MODE_ADVANCED;
    MenuItem *filtered = create_filtered_menu(&count);
    settings_get()->mode = MODE_SIMPLE;
    TEST_ASSERT_NOT_NULL(filtered);
    TEST_ASSERT_EQUAL_INT(base_count, count);

    for (int i = 0; i < count - 1; i++)
    {
        TEST_ASSERT_EQUAL_INT(i + 1, filtered[i].opcion);
        TEST_ASSERT_NOT_NULL(filtered[i].texto);
        TEST_ASSERT_TRUE(filtered[i].accion != NULL);
        TEST_ASSERT_TRUE(filtered[i].accion == items[i].accion);
    }

    TEST_ASSERT_EQUAL_INT(0, filtered[count - 1].opcion);
    TEST_ASSERT_EQUAL_STRING("Salir", filtered[count - 1].texto);
    TEST_ASSERT_TRUE(filtered[count - 1].accion == NULL);

    free(filtered);
}

typedef void (*MenuFunc)(void);

static void assert_menu_exec(MenuFunc func)
{
    MenuTestCapture capture = {0};
    menu_test_set_capture(&capture);

    func();

    menu_test_set_capture(NULL);
    TEST_ASSERT_NOT_NULL(capture.titulo);
    TEST_ASSERT_TRUE(capture.cantidad > 0);
    TEST_ASSERT_TRUE(capture.last_item.accion == NULL);
}

static void test_menu_functions_smoke(void)
{
    assert_menu_exec(&menu_camisetas);
    assert_menu_exec(&menu_canchas);
    assert_menu_exec(&menu_partidos);
    assert_menu_exec(&menu_equipos);
    assert_menu_exec(&menu_lesiones);
    assert_menu_exec(&menu_estadisticas);
    assert_menu_exec(&menu_estadisticas_generales);
    assert_menu_exec(&menu_estadisticas_partidos);
    assert_menu_exec(&menu_estadisticas_goles);
    assert_menu_exec(&menu_estadisticas_asistencias);
    assert_menu_exec(&menu_estadisticas_rendimiento);

    assert_menu_exec(&menu_records_rankings);
    assert_menu_exec(&menu_logros);
    assert_menu_exec(&menu_financiamiento);
    assert_menu_exec(&menu_presupuestos_mensuales);
    assert_menu_exec(&menu_exportar);
    assert_menu_exec(&menu_exportar_mejorado);
    assert_menu_exec(&menu_importar);
    assert_menu_exec(&menu_torneos);
    assert_menu_exec(&menu_temporadas);
    assert_menu_exec(&menu_entrenador_ia);
    assert_menu_exec(&menu_settings);
    assert_menu_exec(&menu_usuario);
}

/* Con la entrada cerrada vuelven con el buffer vacio en vez de repetir para siempre. */
static void test_input_texto_vuelve_con_eof(void)
{
    LectorTexto lectores[] = {input_string, input_string_extended, input_date};
    char buffer[32];

    for (size_t i = 0; i < sizeof(lectores) / sizeof(lectores[0]); i++)
    {
        leer_con_guion(lectores[i], "", buffer, (int)sizeof(buffer));
        TEST_ASSERT_EQUAL_STRING("", buffer);

        /* Una entrada invalida y despues EOF tampoco deja el texto invalido. */
        leer_con_guion(lectores[i], "@@@\n", buffer, (int)sizeof(buffer));
        TEST_ASSERT_EQUAL_STRING("", buffer);
    }
}

static void test_input_texto_entrada_normal(void)
{
    char buffer[32];

    leer_con_guion(input_string, "Juan Perez\n", buffer, (int)sizeof(buffer));
    TEST_ASSERT_EQUAL_STRING("Juan Perez", buffer);

    leer_con_guion(input_string_extended, "@\n-34.6, -58.4\n", buffer, (int)sizeof(buffer));
    TEST_ASSERT_EQUAL_STRING("-34.6, -58.4", buffer);

    leer_con_guion(input_date, "31/12/2025 23:59\n", buffer, (int)sizeof(buffer));
    TEST_ASSERT_EQUAL_STRING("2025-12-31 23:59", buffer);
}

/* "+", "," y ":" valen solo en el texto extendido; "-", "." y "()" en los dos. */
static void test_input_texto_signos_de_cada_variante(void)
{
    LectorTexto lectores[] = {input_string, input_string_extended};
    const char *invalidas[] = {"a+b\n", "a,b\n", "a:b\n"};
    char buffer[32];

    for (size_t i = 0; i < sizeof(lectores) / sizeof(lectores[0]); i++)
    {
        leer_con_guion(lectores[i], "St. Peter-7 (B)\n", buffer, (int)sizeof(buffer));
        TEST_ASSERT_EQUAL_STRING("St. Peter-7 (B)", buffer);

        /* Media letra UTF-8 al final no es valida. */
        leer_con_guion(lectores[i], "a\xC3\n", buffer, (int)sizeof(buffer));
        TEST_ASSERT_EQUAL_STRING("", buffer);
    }
    for (size_t i = 0; i < sizeof(invalidas) / sizeof(invalidas[0]); i++)
    {
        leer_con_guion(input_string, invalidas[i], buffer, (int)sizeof(buffer));
        TEST_ASSERT_EQUAL_STRING("", buffer);
    }
    leer_con_guion(input_string_extended, "a+b, c:d\n", buffer, (int)sizeof(buffer));
    TEST_ASSERT_EQUAL_STRING("a+b, c:d", buffer);
}

/* La enie y las vocales con tilde llegan como dos bytes UTF-8. */
static void test_input_texto_acepta_enie_y_tildes(void)
{
    LectorTexto lectores[] = {input_string, input_string_extended};
    const char *texto = "Mejor Partido del A\xC3\xB1o ataj\xC3\xA9 todo \xC3\x91";
    char linea[96];
    char buffer[96];

    snprintf(linea, sizeof(linea), "%s\n", texto);
    for (size_t i = 0; i < sizeof(lectores) / sizeof(lectores[0]); i++)
    {
        leer_con_guion(lectores[i], linea, buffer, (int)sizeof(buffer));
        TEST_ASSERT_EQUAL_STRING(texto, buffer);

        /* Un caracter a medias o un emoji se siguen rechazando. */
        leer_con_guion(lectores[i], "A\xC3o\n\xB1\n\xF0\x9F\x98\x80\nok\n", buffer,
                       (int)sizeof(buffer));
        TEST_ASSERT_EQUAL_STRING("ok", buffer);
    }
}

/* La sincronizacion pide correos y URLs: '@', ':' y '/' tienen que pasar. */
static void test_input_texto_libre(void)
{
    char buffer[64];

    leer_con_guion(input_texto_libre, "jugador@ejemplo.com\r\n", buffer, (int)sizeof(buffer));
    TEST_ASSERT_EQUAL_STRING("jugador@ejemplo.com", buffer);

    leer_con_guion(input_texto_libre, "https://192.168.0.10:8090\n", buffer, (int)sizeof(buffer));
    TEST_ASSERT_EQUAL_STRING("https://192.168.0.10:8090", buffer);

    leer_con_guion(input_texto_libre, "", buffer, (int)sizeof(buffer));
    TEST_ASSERT_EQUAL_STRING("", buffer);
}

static void test_formato_monto(void)
{
    TEST_ASSERT_EQUAL_STRING("0", formato_monto(0));
    TEST_ASSERT_EQUAL_STRING("500", formato_monto(500));
    TEST_ASSERT_EQUAL_STRING("1.234.567", formato_monto(1234567));
    TEST_ASSERT_EQUAL_STRING("-5", formato_monto(-5));
    TEST_ASSERT_EQUAL_STRING("-500", formato_monto(-500));
    TEST_ASSERT_EQUAL_STRING("-1.500", formato_monto(-1500));
    TEST_ASSERT_EQUAL_STRING("-123.456", formato_monto(-123456));
}

static void test_input_double_eof_y_normal(void)
{
    TEST_ASSERT_TRUE(leer_double_con_guion("") == -1.0);
    TEST_ASSERT_TRUE(leer_double_con_guion("abc\n") == -1.0);
    TEST_ASSERT_TRUE(leer_double_con_guion("250\n") == 250.0);
    TEST_ASSERT_TRUE(leer_double_con_guion("x\n12.5\n") == 12.5);
}

static void test_secure_zero_borra_todo_el_buffer(void)
{
    char clave[32];
    memset(clave, 'x', sizeof(clave));

    secure_zero(clave, sizeof(clave));

    for (size_t i = 0; i < sizeof(clave); i++)
    {
        TEST_ASSERT_EQUAL_CHAR(0, clave[i]);
    }
    secure_zero(NULL, 10); /* no debe romper */
}

/* Como atoi (ignora lo que sigue al numero) pero sin comportamiento indefinido
 * fuera del rango de int. */
static void test_texto_a_int(void)
{
    TEST_ASSERT_EQUAL_INT(42, texto_a_int("42", -1));
    TEST_ASSERT_EQUAL_INT(-7, texto_a_int("  -7", -1));
    TEST_ASSERT_EQUAL_INT(12, texto_a_int("12abc", -1));
    TEST_ASSERT_EQUAL_INT(-2147483647 - 1, texto_a_int("-2147483648", -1));
    TEST_ASSERT_EQUAL_INT(2147483647, texto_a_int("2147483647", -1));
    TEST_ASSERT_EQUAL_INT(-1, texto_a_int("2147483648", -1));
    TEST_ASSERT_EQUAL_INT(-1, texto_a_int("99999999999999999999", -1));
    TEST_ASSERT_EQUAL_INT(-1, texto_a_int("abc", -1));
    TEST_ASSERT_EQUAL_INT(-1, texto_a_int("", -1));
    TEST_ASSERT_EQUAL_INT(-1, texto_a_int(NULL, -1));
}

/* Como atof, pero un valor que no es un numero finito ("1e999", "nan") no
 * llega a la base: devuelve el valor por defecto. Unity se compila sin double,
 * asi que se compara con == (los valores esperados son exactos). */
static void test_texto_a_double(void)
{
    TEST_ASSERT_TRUE(texto_a_double("70.5", -1.0) == 70.5);
    TEST_ASSERT_TRUE(texto_a_double("  -3kg", -1.0) == -3.0);
    TEST_ASSERT_TRUE(texto_a_double("1e999", -1.0) == -1.0);
    TEST_ASSERT_TRUE(texto_a_double("-1e999", -1.0) == -1.0);
    TEST_ASSERT_TRUE(texto_a_double("nan", -1.0) == -1.0);
    TEST_ASSERT_TRUE(texto_a_double("inf", -1.0) == -1.0);
    TEST_ASSERT_TRUE(texto_a_double("abc", -1.0) == -1.0);
    TEST_ASSERT_TRUE(texto_a_double("", -1.0) == -1.0);
    TEST_ASSERT_TRUE(texto_a_double(NULL, -1.0) == -1.0);
}

#define COPIA_ORIGEN "test_utils_copia_origen.bin"
#define COPIA_DESTINO "test_utils_copia_destino.bin"
#define COPIA_TEMPORAL COPIA_DESTINO ".tmp"

static void escribir_texto(const char *ruta, const char *texto)
{
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, ruta, "wb"));
    fputs(texto, f);
    fclose(f);
}

static void assert_contenido(const char *ruta, const char *esperado)
{
    char leido[64] = {0};
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, ruta, "rb"));
    size_t n = fread(leido, 1, sizeof(leido) - 1, f);
    fclose(f);
    leido[n] = '\0';
    TEST_ASSERT_EQUAL_STRING(esperado, leido);
}

static void borrar_archivos_copia(void)
{
    remove(COPIA_ORIGEN);
    remove(COPIA_DESTINO);
    remove(COPIA_TEMPORAL);
}

static void test_fclose_escritura_detecta_error(void)
{
    escribir_texto(COPIA_DESTINO, "x");
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, COPIA_DESTINO, "rb"));
    /* Escribir en un flujo de solo lectura enciende su indicador de error. */
    fputs("no entra", f);
    TEST_ASSERT_EQUAL_INT(0, app_fclose_escritura(f));

    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, COPIA_DESTINO, "wb"));
    fputs("ok", f);
    TEST_ASSERT_EQUAL_INT(1, app_fclose_escritura(f));
    TEST_ASSERT_EQUAL_INT(0, app_fclose_escritura(NULL));
    borrar_archivos_copia();
}

static void test_exportacion_fallida_se_cuenta(void)
{
    int antes = app_exportaciones_fallidas();
    escribir_texto(COPIA_DESTINO, "x");
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, COPIA_DESTINO, "rb"));
    fputs("no entra", f);
    TEST_ASSERT_EQUAL_INT(0, app_cerrar_exportacion(f, COPIA_DESTINO, "Exportado a: "));
    TEST_ASSERT_NULL(abrir_archivo_exportacion("carpeta_inexistente/x.csv", "Error esperado"));
    TEST_ASSERT_EQUAL_INT(antes + 2, app_exportaciones_fallidas());

    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, COPIA_DESTINO, "wb"));
    TEST_ASSERT_EQUAL_INT(1, app_cerrar_exportacion(f, COPIA_DESTINO, "Exportado a: "));
    TEST_ASSERT_EQUAL_INT(antes + 2, app_exportaciones_fallidas());
    borrar_archivos_copia();
}

static void test_archivo_coincide_sha256(void)
{
    /* SHA-256 de "abc" (FIPS 180-4, ejemplo B.1), con el formato del campo digest de GitHub. */
    static const char digest[] =
        "sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    escribir_texto(COPIA_DESTINO, "abc");
    TEST_ASSERT_EQUAL_INT(1, app_archivo_coincide_sha256(COPIA_DESTINO, digest));
    TEST_ASSERT_EQUAL_INT(1, app_archivo_coincide_sha256(COPIA_DESTINO,
                          "sha256:BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD"));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(COPIA_DESTINO,
                          "sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ae"));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(COPIA_DESTINO, digest + 7));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(COPIA_DESTINO, "sha256:ba7816bf"));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(COPIA_DESTINO,
                          "sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad0"));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(COPIA_DESTINO,
                          "sha256:gggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggg"));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(COPIA_DESTINO, NULL));
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(NULL, digest));

    escribir_texto(COPIA_DESTINO, "abd");
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(COPIA_DESTINO, digest));
    borrar_archivos_copia();
    TEST_ASSERT_EQUAL_INT(0, app_archivo_coincide_sha256(COPIA_DESTINO, digest));
}

static void test_copia_binaria_reemplaza_sin_dejar_temporal(void)
{
    escribir_texto(COPIA_ORIGEN, "nuevo");
    escribir_texto(COPIA_DESTINO, "viejo contenido");
    TEST_ASSERT_EQUAL_INT(1, app_copy_binary_file(COPIA_ORIGEN, COPIA_DESTINO));
    assert_contenido(COPIA_DESTINO, "nuevo");
    TEST_ASSERT_FALSE(app_validate_file_exists(COPIA_TEMPORAL));
    borrar_archivos_copia();
}

static void test_copia_binaria_fallida_conserva_destino(void)
{
    escribir_texto(COPIA_DESTINO, "viejo");
    TEST_ASSERT_EQUAL_INT(0, app_copy_binary_file("test_utils_no_existe.bin", COPIA_DESTINO));
    assert_contenido(COPIA_DESTINO, "viejo");

    /* En POSIX fopen abre un directorio y la lectura falla a mitad de la copia. */
    TEST_ASSERT_EQUAL_INT(0, app_copy_binary_file(".", COPIA_DESTINO));
    assert_contenido(COPIA_DESTINO, "viejo");
    TEST_ASSERT_FALSE(app_validate_file_exists(COPIA_TEMPORAL));

    /* El temporal se escribe bien pero el reemplazo falla: un directorio
     * (el de build, donde corre ctest) no se puede pisar con un archivo. */
    escribir_texto(COPIA_ORIGEN, "nuevo");
    TEST_ASSERT_EQUAL_INT(0, app_copy_binary_file(COPIA_ORIGEN, "CMakeFiles"));
    TEST_ASSERT_FALSE(app_validate_file_exists("CMakeFiles.tmp"));
    TEST_ASSERT_TRUE(app_validate_file_exists("CMakeFiles"));
    borrar_archivos_copia();
}

static void test_reemplazar_archivo_pisa_destino(void)
{
    escribir_texto(COPIA_ORIGEN, "reemplazo");
    escribir_texto(COPIA_DESTINO, "anterior");
    TEST_ASSERT_EQUAL_INT(1, app_reemplazar_archivo(COPIA_ORIGEN, COPIA_DESTINO));
    assert_contenido(COPIA_DESTINO, "reemplazo");
    TEST_ASSERT_FALSE(app_validate_file_exists(COPIA_ORIGEN));
    borrar_archivos_copia();
}

static void test_escribir_archivo_atomico(void)
{
    escribir_texto(COPIA_DESTINO, "anterior");
    TEST_ASSERT_EQUAL_INT(1, app_escribir_archivo_atomico(COPIA_DESTINO, "[1,2]", 5));
    assert_contenido(COPIA_DESTINO, "[1,2]");
    TEST_ASSERT_FALSE(app_validate_file_exists(COPIA_TEMPORAL));

    TEST_ASSERT_EQUAL_INT(0, app_escribir_archivo_atomico(COPIA_DESTINO, NULL, 5));
    TEST_ASSERT_EQUAL_INT(0, app_escribir_archivo_atomico(NULL, "x", 1));
    assert_contenido(COPIA_DESTINO, "[1,2]");
    borrar_archivos_copia();
}

static void test_estado_cumpleanos(void)
{
    char estado[32] = "sin tocar";
    TEST_ASSERT_EQUAL_INT(1, notificaciones_estado_cumpleanos("2000-12-25", 12, 22, estado, sizeof(estado)));
    TEST_ASSERT_EQUAL_STRING("En 3 dias", estado);
    TEST_ASSERT_EQUAL_INT(1, notificaciones_estado_cumpleanos("2000-12-23", 12, 22, estado, sizeof(estado)));
    TEST_ASSERT_EQUAL_STRING("En 1 dia", estado);
    TEST_ASSERT_EQUAL_INT(1, notificaciones_estado_cumpleanos("2000-12-22", 12, 22, estado, sizeof(estado)));
    TEST_ASSERT_EQUAL_STRING("HOY!", estado);
    TEST_ASSERT_EQUAL_INT(1, notificaciones_estado_cumpleanos("2000-12-01", 12, 22, estado, sizeof(estado)));
    TEST_ASSERT_EQUAL_STRING("Pasado", estado);
    TEST_ASSERT_EQUAL_INT(0, notificaciones_estado_cumpleanos("2000-11-25", 12, 22, estado, sizeof(estado)));
    /* Sin dia no se puede calcular nada. */
    TEST_ASSERT_EQUAL_INT(0, notificaciones_estado_cumpleanos("2000-12", 12, 22, estado, sizeof(estado)));
}

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_safe_strnlen_basic);
    RUN_TEST(test_resultado_to_text);
    RUN_TEST(test_clima_to_text);
    RUN_TEST(test_dia_to_text);
    RUN_TEST(test_trim_trailing_spaces);
    RUN_TEST(test_format_date_for_display);
    RUN_TEST(test_convert_display_date_to_storage);
    RUN_TEST(test_remover_tildes);
    RUN_TEST(test_menu_items_metadata);
    RUN_TEST(test_menu_buscar_item);
    RUN_TEST(test_create_filtered_menu);
    RUN_TEST(test_menu_functions_smoke);
    RUN_TEST(test_input_texto_vuelve_con_eof);
    RUN_TEST(test_input_texto_entrada_normal);
    RUN_TEST(test_input_texto_acepta_enie_y_tildes);
    RUN_TEST(test_input_texto_signos_de_cada_variante);
    RUN_TEST(test_input_texto_libre);
    RUN_TEST(test_input_double_eof_y_normal);
    RUN_TEST(test_formato_monto);
    RUN_TEST(test_secure_zero_borra_todo_el_buffer);
    RUN_TEST(test_texto_a_int);
    RUN_TEST(test_texto_a_double);
    RUN_TEST(test_fclose_escritura_detecta_error);
    RUN_TEST(test_exportacion_fallida_se_cuenta);
    RUN_TEST(test_archivo_coincide_sha256);
    RUN_TEST(test_copia_binaria_reemplaza_sin_dejar_temporal);
    RUN_TEST(test_copia_binaria_fallida_conserva_destino);
    RUN_TEST(test_reemplazar_archivo_pisa_destino);
    RUN_TEST(test_escribir_archivo_atomico);
    RUN_TEST(test_estado_cumpleanos);

    return UNITY_END();
}
