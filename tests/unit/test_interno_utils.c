/* utils.c por dentro: datos invalidos, buffers justos y respuestas de error del sistema. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_archivos.h"
#include "mocks/mock_base.h"
#include "mocks/mock_consola.h"
#include "mocks/mock_memoria.h"

#include <io.h>
#include <locale.h>
#include <math.h>
#include <process.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#include <commdlg.h>
#include <conio.h>
#include <shellapi.h>

static int falso_fputs(const char *texto, FILE *f)
{
    return FALLA(fputs) ? EOF : fputs(texto, f);
}

static int falso_fputc(int c, FILE *f)
{
    return FALLA(fputc) ? EOF : fputc(c, f);
}

static int falso_fclose(FILE *f)
{
    int rc = fclose(f);
    return FALLA(fclose) ? EOF : rc;
}

/* Cuantas aperturas salen bien antes de fallar. */
static int g_saltear;

/* Un fopen_s que dice que abrio y no da nada. */
static errno_t falso_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    if (FALLA(fopen_s))
    {
        g_saltear--;
        if (g_saltear < 0)
        {
            *f = NULL;
            return 0;
        }
    }
    return fopen_s(f, ruta, modo);
}

static char *falso_setlocale(int categoria, const char *local)
{
    return FALLA(setlocale) ? NULL : setlocale(categoria, local);
}

static int g_dia_semana;

static time_t falso_mktime(struct tm *t)
{
    if (FALLA(mktime))
    {
        t->tm_wday = g_dia_semana;
        return g_dia_semana == -99 ? (time_t)-1 : 0;
    }
    return mktime(t);
}

static DWORD g_largo_temporal;

static DWORD falso_GetTempPathA(DWORD tam, char *ruta)
{
    return FALLA(GetTempPathA) ? g_largo_temporal : GetTempPathA(tam, ruta);
}

static UINT falso_GetTempFileNameA(const char *dir, const char *prefijo, UINT unico, char *ruta)
{
    return FALLA(GetTempFileNameA) ? 0 : GetTempFileNameA(dir, prefijo, unico, ruta);
}

static UINT falso_GetSystemDirectoryA(char *ruta, UINT tam)
{
    return FALLA(GetSystemDirectoryA) ? g_largo_temporal : GetSystemDirectoryA(ruta, tam);
}

static int falso__dup(int fd)
{
    return FALLA(_dup) ? -1 : _dup(fd);
}

static int falso__dup2(int de, int a)
{
    return FALLA(_dup2) ? -1 : _dup2(de, a);
}

static DWORD falso_WaitForSingleObject(HANDLE h, DWORD ms)
{
    return FALLA(WaitForSingleObject) ? WAIT_FAILED : WaitForSingleObject(h, ms);
}

static BOOL falso_GetExitCodeProcess(HANDLE h, DWORD *codigo)
{
    return FALLA(GetExitCodeProcess) ? FALSE : GetExitCodeProcess(h, codigo);
}

static char *falso_getenv(const char *nombre) // NOSONAR: la usa utils.c por el #define
{
    static char vacia[1];
    return FALLA(getenv) ? vacia : getenv(nombre); // NOSONAR: solo lectura
}

/* sscanf lee un numero que no entra en un double. */
static int leer_infinito(const char *formato, ...) // NOSONAR: la usa utils.c por el #define
{
    va_list args;
    va_start(args, formato);
    *va_arg(args, double *) = INFINITY;
    va_end(args);
    g_falla = NULL;
    return 1;
}

static int g_escritos;

static int falso_snprintf(char *b, size_t tam, const char *formato, ...) // NOSONAR: misma firma que snprintf
{
    va_list args;
    va_start(args, formato);
    int rc = vsnprintf(b, tam, formato, args); // NOSONAR: el formato es el de la app
    va_end(args);
    return FALLA(snprintf) ? g_escritos : rc;
}

static DWORD falso_SearchPathA(const char *en, const char *nombre, const char *extension, DWORD tam,
                               char *ruta, char **final)
{
    return FALLA(SearchPathA) ? tam : SearchPathA(en, nombre, extension, tam, ruta, final);
}

static DWORD g_error;
static int g_intentos;

static BOOL falso_MoveFileExA(const char *de, const char *a, DWORD modo)
{
    g_intentos++;
    if (FALLA(MoveFileExA))
    {
        SetLastError(g_error);
        return FALSE;
    }
    return MoveFileExA(de, a, modo);
}

static const char *falso_get_images_dir(void)
{
    return FALLA(get_images_dir) ? NULL : get_images_dir();
}

#define fputs falso_fputs
#define fputc falso_fputc
#define fclose falso_fclose
#define fopen_s falso_fopen_s
#define setlocale falso_setlocale
#define mktime falso_mktime
#define GetTempPathA falso_GetTempPathA
#define GetTempFileNameA falso_GetTempFileNameA
#define GetSystemDirectoryA falso_GetSystemDirectoryA
#define _dup falso__dup
#define _dup2 falso__dup2
#define WaitForSingleObject falso_WaitForSingleObject
#define GetExitCodeProcess falso_GetExitCodeProcess
#define get_images_dir falso_get_images_dir
#define getenv falso_getenv
/* Los formatos son los de utils.c: todos leen numeros, ninguno un texto. */
#define sscanf(texto, ...) /* Flawfinder: ignore */ \
    (FALLA(sscanf) ? leer_infinito(__VA_ARGS__) : sscanf(texto, __VA_ARGS__)) /* Flawfinder: ignore */
#define snprintf falso_snprintf
#define SearchPathA falso_SearchPathA
#define MoveFileExA falso_MoveFileExA
#include "../../utils.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef fputs
#undef fputc
#undef fclose
#undef fopen_s
#undef setlocale
#undef mktime
#undef GetTempPathA
#undef GetTempFileNameA
#undef GetSystemDirectoryA
#undef _dup
#undef _dup2
#undef WaitForSingleObject
#undef GetExitCodeProcess
#undef get_images_dir
#undef getenv
#undef sscanf
#undef snprintf
#undef SearchPathA
#undef MoveFileExA

static int g_res;

/* Archivo del sandbox con ese contenido. */
static const char *archivo(const char *nombre, const char *datos, size_t largo)
{
    static char ruta[4][1100];
    static int turno;
    turno = (turno + 1) % 4;
    char *r = ruta[turno];
    snprintf(r, sizeof(ruta[0]), "%s\\%s", mock_sandbox(), nombre);
    if (datos)
    {
        entorno_escribir(r, datos, largo);
    }
    else
    {
        remove(r);
    }
    return r;
}

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    g_falla = NULL;
    g_saltear = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_memoria_fallar(0, 0);
    mock_archivos_fallar(0, 0);
    mock_sistema.dialogo = NULL;
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* --------------------------------------------------------------------- base */

static void preparar_mal(void)
{
    sqlite3_stmt *stmt = NULL;
    mock_base_fallar(1, 0);
    g_res = db_prepare_stmt_with_error(&stmt, "SELECT 1", NULL);
}

static void preparar_mal_con_aviso(void)
{
    sqlite3_stmt *stmt = NULL;
    mock_base_fallar(1, 0);
    g_res = db_prepare_stmt_with_error(&stmt, "SELECT 1", "No se pudo leer");
}

static void test_preparar_una_consulta(void)
{
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_EQUAL_INT(0, db_prepare_stmt(NULL, "SELECT 1"));
    TEST_ASSERT_EQUAL_INT(0, db_prepare_stmt(&stmt, NULL));
    g_res = 1;
    mono_guion(preparar_mal, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    g_res = 1;
    mono_guion(preparar_mal_con_aviso, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No se pudo leer: "));
}

static void test_sin_tabla_no_se_consulta(void)
{
    char texto[20] = "antes";
    TEST_ASSERT_EQUAL_INT(0, obtener_nombre_entidad(NULL, 1, texto, sizeof(texto)));
    TEST_ASSERT_EQUAL_INT(0, obtener_nombre_entidad("equipo", 1, NULL, sizeof(texto)));
    TEST_ASSERT_EQUAL_INT(0, obtener_nombre_entidad("equipo", 1, texto, 0));
    TEST_ASSERT_EQUAL_INT(0, hay_registros(NULL));
    TEST_ASSERT_EQUAL_INT(0, contar_registros_activos(NULL));
    TEST_ASSERT_EQUAL_INT(0, sorteo_contar(NULL, 0));
    TEST_ASSERT_EQUAL_INT(-1, sorteo_reiniciar(NULL));
    TEST_ASSERT_EQUAL_INT(-1, sorteo_tomar_pendiente(NULL, texto, sizeof(texto)));
    TEST_ASSERT_EQUAL_INT(-1, sorteo_tomar_pendiente("camiseta", NULL, sizeof(texto)));
    TEST_ASSERT_EQUAL_INT(-1, sorteo_tomar_pendiente("camiseta", texto, 0));
    TEST_ASSERT_EQUAL_INT(-1, obtener_id_por_nombre(NULL, "x"));
    TEST_ASSERT_EQUAL_INT(-1, obtener_id_por_nombre("camiseta", NULL));
    TEST_ASSERT_EQUAL_STRING("antes", texto);
}

/* La columna no admite NULL en la app; una tabla de otra version si puede traerlo. */
static void test_un_nombre_nulo(void)
{
    char texto[20] = "antes";
    entorno_sql("CREATE TEMP TABLE sin_nombre(id INTEGER PRIMARY KEY, nombre TEXT, "
                "sorteada INTEGER, activa INTEGER);"
                "INSERT INTO sin_nombre(id) VALUES(3)");
    TEST_ASSERT_EQUAL_INT(0, obtener_nombre_entidad("sin_nombre", 3, texto, sizeof(texto)));
    TEST_ASSERT_EQUAL_STRING("antes", texto);
    TEST_ASSERT_EQUAL_INT(3, sorteo_tomar_pendiente("sin_nombre", texto, sizeof(texto)));
    TEST_ASSERT_EQUAL_STRING("", texto);
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT sorteada FROM sin_nombre"));
}

/* Un id repetido no corre la cuenta. */
static void test_siguiente_id_con_repetidos(void)
{
    entorno_sql("CREATE TEMP TABLE repetidos(id INTEGER);"
                "INSERT INTO repetidos VALUES(1), (1), (2), (4)");
    TEST_ASSERT_EQUAL_INT64(3, obtener_siguiente_id("repetidos"));
}

static void test_reiniciar_sorteo_con_la_base_ocupada(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre, sorteada) VALUES(1, 'Roja', 1)");
    mock_base_fallar(2, 0);
    TEST_ASSERT_EQUAL_INT(-1, sorteo_reiniciar("camiseta"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT sorteada FROM camiseta"));
}

static void listar_sin_datos(void)
{
    listar_entidades(NULL, "T", "vacio");
    listar_entidades("camiseta", NULL, "vacio");
    listar_entidades("camiseta", "T", NULL);
    mostrar_no_hay_registros(NULL);
    mostrar_no_existe(NULL);
    mostrar_error_operacion(NULL, "crear");
    mostrar_error_operacion("equipo", NULL);
}

static void listar_equipamiento(void)
{
    listar_entidades("equipamiento_historial", "Equipamiento", "vacio");
}

static void listar_camisetas(void)
{
    listar_entidades("camiseta", "Camisetas", "vacio");
}

static void test_listar_entidades(void)
{
    mono_guion(listar_sin_datos, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    mono_guion(listar_equipamiento, "\n");
    TEST_ASSERT_TRUE(contiene("vacio"));
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(4, 'Roja')");
    mono_guion(listar_camisetas, "\n");
    TEST_ASSERT_TRUE(contiene("Roja"));
    TEST_ASSERT_FALSE(contiene("vacio"));
}

static void equipos_sin_pausa(void)
{
    g_res = list_available_teams("equipos", 0);
}

static void equipo_sin_pausa(void)
{
    g_res = select_team_id("Equipo: ", "equipos", 0);
}

static void test_elegir_equipo_sin_pausas(void)
{
    g_res = 7;
    mono_guion(equipos_sin_pausa, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No hay equipos registrados."));

    mock_base_fallar(1, 0);
    g_res = 7;
    mono_guion(equipos_sin_pausa, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);

    entorno_sql("INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES(1, 'Uno', 0, 0, 5)");
    mono_guion(equipo_sin_pausa, "9\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("ID de equipo invalido."));
    mono_guion(equipo_sin_pausa, "1\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
}

static void records(void)
{
    mostrar_record_simple("Uno", "SELECT 11");
    mostrar_record_simple("Dos", "SELECT 22, 'Roja'");
    mostrar_record_simple("Tres", "SELECT 33, 'Azul', 'hoy'");
}

static void test_record_con_una_dos_o_tres_columnas(void)
{
    mono_guion(records, "");
    TEST_ASSERT_TRUE(contiene("Valor: 11\r\n"));
    TEST_ASSERT_TRUE(contiene("Valor: 22\r\nCamiseta: Roja\r\n"));
    TEST_ASSERT_TRUE(contiene("Valor: 33\r\nCamiseta: Azul\r\nFecha: hoy\r\n"));
    TEST_ASSERT_FALSE(contiene("Valor: 22\r\nCamiseta: Roja\r\nFecha"));
}

static void ver_fila([[maybe_unused]] sqlite3_stmt *stmt, [[maybe_unused]] void *ctx)
{
    g_res++;
}

/* Un listado guarda los ids que entran y muestra todas las filas. */
static void test_listado_con_filtro_y_lugar_para_pocos_ids(void)
{
    static const char sql[] = "SELECT id FROM camiseta WHERE nombre LIKE ? ORDER BY id LIMIT ? OFFSET ?";
    int ids[3] = {-1, -1, -1};
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja'), (2, 'Azul'), (3, 'Rosa'), "
                "(4, 'Rota')");
    g_res = 0;
    TEST_ASSERT_EQUAL_INT(3, listado_render_pagina(sql, ver_fila, NULL, 1, ids, 2, "Ro%"));
    TEST_ASSERT_EQUAL_INT(3, g_res);
    TEST_ASSERT_EQUAL_INT(1, ids[0]);
    TEST_ASSERT_EQUAL_INT(3, ids[1]);
    TEST_ASSERT_EQUAL_INT(-1, ids[2]);
    TEST_ASSERT_EQUAL_INT(3, listado_render_pagina(sql, ver_fila, NULL, 1, NULL, 0, "Ro%"));
    TEST_ASSERT_EQUAL_INT(0, listado_render_pagina(sql, ver_fila, NULL, 2, ids, 2, "Ro%"));
    TEST_ASSERT_EQUAL_INT(3, listado_contar_filas("SELECT COUNT(*) FROM camiseta WHERE nombre LIKE ?",
                          "Ro%"));
    TEST_ASSERT_EQUAL_INT(0, listado_procesar_opcion(1, 3, NULL));
}

static void test_listado_incompleto_no_se_abre(void)
{
    ListadoConfig cfg = {"T", "SELECT 0", "SELECT 0", ver_fila, NULL, NULL, NULL, NULL, NULL, NULL};
    TEST_ASSERT_TRUE(listado_config_valida(&cfg));
    TEST_ASSERT_FALSE(listado_config_valida(NULL));
    cfg.render_fila = NULL;
    TEST_ASSERT_FALSE(listado_config_valida(&cfg));
    cfg.sql_pagina = NULL;
    TEST_ASSERT_FALSE(listado_config_valida(&cfg));
    cfg.sql_conteo = NULL;
    TEST_ASSERT_FALSE(listado_config_valida(&cfg));
    cfg.titulo = NULL;
    TEST_ASSERT_FALSE(listado_config_valida(&cfg));
}

/* ------------------------------------------------------------------- textos */

static void test_textos_sin_lugar_o_sin_dato(void)
{
    char b[16] = "antes";
    uppercase_ascii("abc", NULL, sizeof(b));
    uppercase_ascii("abc", b, 0);
    TEST_ASSERT_EQUAL_STRING("antes", b);
    uppercase_ascii("abcdef", b, 4);
    TEST_ASSERT_EQUAL_STRING("ABC", b);
    uppercase_ascii(NULL, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("", b);

    snprintf(b, sizeof(b), "%s", "antes");
    TEST_ASSERT_EQUAL_INT(0, utils_get_env_var_copy(NULL, b, sizeof(b)));
    TEST_ASSERT_EQUAL_INT(0, utils_get_env_var_copy("PATH", NULL, sizeof(b)));
    TEST_ASSERT_EQUAL_INT(0, utils_get_env_var_copy("PATH", b, 0));
    TEST_ASSERT_EQUAL_STRING("antes", b);
    g_falla = "getenv";
    TEST_ASSERT_EQUAL_INT(0, utils_get_env_var_copy("PATH", b, sizeof(b)));
    g_falla = NULL;
    TEST_ASSERT_EQUAL_STRING("", b);
    TEST_ASSERT_EQUAL_INT(1, utils_get_env_var_copy("PATH", b, sizeof(b)));
    snprintf(b, sizeof(b), "%s", "antes");
    sanitizar_ascii_basico("x", NULL, sizeof(b));
    sanitizar_ascii_basico("x", b, 0);
    html_escape_a(NULL, sizeof(b), "x");
    html_escape_a(b, 0, "x");
    format_date_for_display(NULL, b, sizeof(b));
    format_date_for_display("2026-01-02", b, 0);
    format_date_with_weekday_for_display("2026-01-02", NULL, sizeof(b));
    format_date_with_weekday_for_display("2026-01-02", b, 0);
    convert_display_date_to_storage(NULL, b, sizeof(b));
    convert_display_date_to_storage("02/01/2026", b, 0);
    TEST_ASSERT_EQUAL_STRING("antes", b);
    format_date_with_weekday_for_display(NULL, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("", b);
    trim_whitespace(NULL);
    secure_zero(NULL, 4);
    snprintf(b, sizeof(b), "%s", "antes");
    secure_zero(b, 0);
    TEST_ASSERT_EQUAL_STRING("antes", b);
}

static void test_dia_de_la_semana_que_no_se_puede_calcular(void)
{
    static const int dias[] = {-99, -1, 7};
    char b[40];
    format_date_with_weekday_for_display("2026-12-28", b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("Lunes 28/12/2026", b);
    g_falla = "mktime";
    for (int i = 0; i < 3; i++)
    {
        g_dia_semana = dias[i];
        format_date_with_weekday_for_display("2026-12-28", b, sizeof(b));
        TEST_ASSERT_EQUAL_STRING("28/12/2026", b);
    }
}

static void test_escapar_para_json_y_csv(void)
{
    char largo[5000];
    TEST_ASSERT_EQUAL_STRING("", json_texto(NULL));
    TEST_ASSERT_EQUAL_STRING("a\\\"b\\\\c d", json_texto("a\"b\\c\nd"));
    memset(largo, 'x', sizeof(largo) - 1);
    largo[sizeof(largo) - 1] = '\0';
    TEST_ASSERT_LESS_THAN(sizeof(largo) - 1, strlen(json_texto(largo)));

    TEST_ASSERT_EQUAL_STRING("\"a b c\"", csv_texto("a\rb\nc"));
    TEST_ASSERT_EQUAL_STRING("\"a\"\"b\"", csv_texto("a\"b"));
    /* Uno que no entra se corta, pero las comillas quedan cerradas. */
    largo[0] = ',';
    const char *cortado = csv_texto(largo);
    size_t n = strlen(cortado);
    TEST_ASSERT_LESS_THAN(sizeof(largo), n);
    TEST_ASSERT_EQUAL_CHAR('"', cortado[0]);
    TEST_ASSERT_EQUAL_CHAR('"', cortado[n - 1]);
}

static void test_titulo_y_regla_de_cabecera(void)
{
    HeaderAsciiRule regla = {"arte", "CANCHA", NULL};
    TEST_ASSERT_FALSE(titulo_coincide_regla_ascii(NULL, &regla));
    TEST_ASSERT_FALSE(titulo_coincide_regla_ascii("CANCHA", NULL));
    TEST_ASSERT_TRUE(titulo_coincide_regla_ascii("LA CANCHA", &regla));
    TEST_ASSERT_FALSE(titulo_coincide_regla_ascii("OTRA", &regla));
    regla.keyword_primary = NULL;
    TEST_ASSERT_FALSE(titulo_coincide_regla_ascii("CANCHA", &regla));
}

static void cabecera_sin_titulo(void)
{
    print_header(NULL);
    free_nombre_usuario_if_needed(NULL);
}

static void test_cabecera_sin_titulo(void)
{
    mono_guion(cabecera_sin_titulo, "");
    TEST_ASSERT_TRUE(contiene("Usuario:"));
}

static void test_avisos_de_fecha(void)
{
    static const char *const con_fecha[] = {"DD/MM HH:MM", "dd hh:mm", "YYYY HH:MM", "AAAA HH:MM",
                                            "a/b HH:MM"
                                           };
    TEST_ASSERT_FALSE(msg_pide_datetime(NULL));
    TEST_ASSERT_FALSE(msg_pide_hora(NULL));
    for (int i = 0; i < 5; i++)
    {
        TEST_ASSERT_TRUE_MESSAGE(msg_pide_datetime(con_fecha[i]), con_fecha[i]);
        TEST_ASSERT_FALSE_MESSAGE(msg_pide_hora(con_fecha[i]), con_fecha[i]);
    }
    TEST_ASSERT_FALSE(msg_pide_datetime("Hora (HH:MM)"));
    TEST_ASSERT_TRUE(msg_pide_hora("Hora (HH:MM)"));
    TEST_ASSERT_TRUE(msg_pide_hora("Hora (hh:mm)"));
    TEST_ASSERT_FALSE(msg_pide_hora("Nombre"));
    TEST_ASSERT_TRUE(es_hora_sola("10:30"));
    TEST_ASSERT_FALSE(es_hora_sola("1030"));
    TEST_ASSERT_FALSE(es_hora_sola("01/02 10:30"));
    TEST_ASSERT_FALSE(es_hora_sola("2026-01-02 10:30"));
}

static void test_validar_fecha(void)
{
    char iso[11];
    static const char *const malas[] = {NULL, "", "1/1/2026", "01-01/2026", "01/01-2026",
                                        "0a/01/2026", "00/01/2026", "32/01/2026", "01/00/2026",
                                        "01/13/2026"
                                       };
    for (int i = 0; i < 10; i++)
    {
        TEST_ASSERT_FALSE_MESSAGE(convertir_fecha_iso(malas[i], iso, sizeof(iso)), malas[i]);
    }
    TEST_ASSERT_FALSE(convertir_fecha_iso("31/12/2026", iso, 10));
    TEST_ASSERT_TRUE(convertir_fecha_iso("31/12/2026", iso, 11));
    TEST_ASSERT_EQUAL_STRING("2026-12-31", iso);
}

static char g_fecha[11];

static void pedir(void)
{
    pedir_fecha("Fecha: ", g_fecha, sizeof(g_fecha));
}

/* Si el reloj falla, Enter no sirve y se vuelve a preguntar. */
static void test_pedir_fecha_sin_reloj(void)
{
    mock_archivos_fallar(1, 0);
    mono_guion(pedir, "\n05/06/2026\n");
    TEST_ASSERT_EQUAL_STRING("2026-06-05", g_fecha);
    TEST_ASSERT_TRUE(contiene("Fecha invalida."));
}

static void test_numeros_con_coma_o_punto(void)
{
    char salida[8];
    size_t j;
    static const struct
    {
        const char *entrada;
        const char *salida;
    } casos[] =
    {
        {"1.500", "1500"}, {"1,5", "1.5"}, {"1.5", "1.5"}, {"1.50.000", "1.50000"}, {"-3", "-3"},
        {"3-1", "31"}, {"1,2,3", "1.23"}, {"12345678901", "1234567"}, {"$ 5", "5"},
        {"1.5\xE1", "1.5"}
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        process_numeric_input(casos[i].entrada, salida, sizeof(salida));
        TEST_ASSERT_EQUAL_STRING_MESSAGE(casos[i].salida, salida, casos[i].entrada);
    }
    process_numeric_input(NULL, salida, sizeof(salida));
    TEST_ASSERT_EQUAL_STRING("", salida);
    process_numeric_input(NULL, NULL, sizeof(salida));
    process_numeric_input("1", NULL, sizeof(salida));
    snprintf(salida, sizeof(salida), "%s", "x");
    process_numeric_input("1", salida, 0);
    process_numeric_input(NULL, salida, 0);
    TEST_ASSERT_EQUAL_STRING("x", salida);

    /* Sin lugar no se escribe nada. */
    static const char sin_lugar[] = {',', '.', '7'};
    for (int i = 0; i < 3; i++)
    {
        int decimal = 0;
        j = sizeof(salida) - 1;
        TEST_ASSERT_EQUAL_INT(-1, process_character(sin_lugar[i], salida, &j, sizeof(salida), &decimal,
                              ".1", 0));
        TEST_ASSERT_EQUAL_size_t(sizeof(salida) - 1, j);
        TEST_ASSERT_EQUAL_INT(0, decimal);
    }
    TEST_ASSERT_FALSE(is_thousands_separator("1.23,456", 1));
    TEST_ASSERT_FALSE(is_thousands_separator("1.23.456", 1));
    TEST_ASSERT_TRUE(is_thousands_separator("1.234", 1));
}

static void leer_linea_invalida(void)
{
    char b[4] = "ab";
    g_res = app_leer_linea(NULL, 4) + app_leer_linea(b, 0) + leer_contrasena_no_vacia("", NULL, 9) +
            leer_contrasena_no_vacia("", b, 1);
}

static double g_doble;

static void leer_doble(void)
{
    g_falla = "sscanf";
    g_doble = input_double("Monto: ");
}

static void preguntar(void)
{
    g_res = confirmar("Seguro?");
}

static void leer_entero_con_retorno(void)
{
    g_res = input_int("Numero: ");
}

static char g_clave[6];

static void leer_clave(void)
{
    g_res = leer_contrasena_no_vacia("Clave: ", g_clave, sizeof(g_clave));
}

static void test_leer_del_teclado(void)
{
    g_res = 5;
    mono_guion(leer_linea_invalida, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    mono_guion(leer_entero_con_retorno, "42\r\n");
    TEST_ASSERT_EQUAL_INT(42, g_res);
    mono_guion(leer_doble, "9\n1,5\n");
    TEST_ASSERT_TRUE(contiene("Entrada invalida."));
    TEST_ASSERT_EQUAL_DOUBLE(1.5, g_doble);

    /* Una respuesta mas larga que el lugar llega sin el Enter. */
    char larga[400];
    memset(larga, 's', sizeof(larga) - 2); // NOSONAR: falso positivo, la asercion anterior no corta la prueba
    larga[sizeof(larga) - 2] = '\n';
    larga[sizeof(larga) - 1] = '\0';
    mono_guion(preguntar, larga);
    TEST_ASSERT_EQUAL_INT(1, g_res);
    mono_guion(preguntar, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);

    /* Retroceso (8 o 127) borra; sobre vacio no hace nada; lo que no entra se ignora. */
    mono_guion(leer_clave, "\b\x7F" "a\bbx\x7F\x01\xE1" "cdefghi\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("bcdef", g_clave);
    mono_guion(leer_clave, "wxyz\r");
    TEST_ASSERT_EQUAL_STRING("wxyz", g_clave);
    mono_guion(leer_clave, "abc\nabcd\n");
    TEST_ASSERT_TRUE(contiene("al menos 4 caracteres"));
    TEST_ASSERT_EQUAL_STRING("abcd", g_clave);
}

static void test_escribir_en_pantalla_puede_fallar(void)
{
    g_falla = "fputs";
    int a = ui_puts("x");
    g_falla = "fputc";
    int b = ui_puts("");
    g_falla = NULL;
    TEST_ASSERT_EQUAL_INT(EOF, a);
    TEST_ASSERT_EQUAL_INT(EOF, b);
    TEST_ASSERT_EQUAL_INT(0, ui_puts(NULL));
}

static void test_consola_que_no_responde(void)
{
    TEST_ASSERT_FALSE(clear_windows_console_buffer(INVALID_HANDLE_VALUE));
}

static void test_resultado_desconocido(void)
{
    TEST_ASSERT_NOT_NULL(strstr(resultado_badge_html(1), "Victoria"));
    TEST_ASSERT_NOT_NULL(strstr(resultado_badge_html(2), "Empate"));
    TEST_ASSERT_NOT_NULL(strstr(resultado_badge_html(3), "Derrota"));
    TEST_ASSERT_NOT_NULL(strstr(resultado_badge_html(0), "N/A"));
}

static void test_rachas(void)
{
    int v = 0;
    int max_v = 0;
    int d = 0;
    int max_d = 0;
    static const int resultados[] = {3, 3, 1, 3, 2, 1, 1};
    for (int i = 0; i < 7; i++)
    {
        actualizar_rachas(resultados[i], &v, &max_v, &d, &max_d);
    }
    TEST_ASSERT_EQUAL_INT(2, v);
    TEST_ASSERT_EQUAL_INT(2, max_v);
    TEST_ASSERT_EQUAL_INT(0, d);
    TEST_ASSERT_EQUAL_INT(2, max_d);
}

static void test_numero_sin_configuracion_regional(void)
{
    char b[20];
    g_falla = "setlocale";
    format_double_en_us(1.5, b, sizeof(b), 2);
    TEST_ASSERT_EQUAL_STRING("1.50", b);
    g_falla = NULL;
    format_double_es(1.5, b, sizeof(b), 2);
    TEST_ASSERT_EQUAL_STRING("1,50", b);
    format_double_es(3, b, sizeof(b), 0);
    TEST_ASSERT_EQUAL_STRING("3", b);
    format_double_es(1.5, b, 0, 2);
    TEST_ASSERT_EQUAL_STRING("3", b);
}

/* Las tres filas de exportacion ven igual un arquero sin dato y uno que no atajo. */
static void test_atajaste_sin_dato(void)
{
    static const char *const valores[] = {"NULL", "0", "1"};
    for (int i = 0; i < 3; i++)
    {
        char sql[300];
        snprintf(sql, sizeof(sql), "SELECT 'Norte', '2026-01-02', 1, 0, 'Roja', 1, 1, 5, 5, 5, '', 1, "
                 "%s, 0, 0", valores[i]);
        const char *ruta = archivo("fila.txt", "", 0);
        FILE *f = NULL;
        sqlite3_stmt *stmt = NULL;
        TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, ruta, "wb"));
        TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, sql, -1, &stmt, NULL));
        TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
        write_partido_txt_row(f, stmt);
        write_partido_html_row(f, stmt);
        cJSON *item = cJSON_CreateObject();
        write_partido_json_object(item, stmt);
        char *json = cJSON_PrintUnformatted(item);
        fprintf(f, "%s", json);
        free(json);
        cJSON_Delete(item);
        sqlite3_finalize(stmt);
        fclose(f);
        char *texto = entorno_leer(ruta, NULL);
        TEST_ASSERT_NOT_NULL(strstr(texto, "Norte"));
        TEST_ASSERT_NOT_NULL(strstr(texto, i == 2 ? "Atajaste:SI" : "Atajaste:-"));
        free(texto);
    }
}

/* ----------------------------------------------------------------- programas */

static void test_que_ordenes_existen(void)
{
    char largo[400];
    char curl[MAX_PATH + 20];
    char sistema[MAX_PATH];
    TEST_ASSERT_TRUE(GetSystemDirectoryA(sistema, sizeof(sistema)) > 0);
    snprintf(curl, sizeof(curl), "%s\\cmd.exe", sistema);
    memset(largo, 'a', sizeof(largo) - 1);
    largo[sizeof(largo) - 1] = '\0';

    TEST_ASSERT_FALSE(app_command_has_path_separator(NULL));
    TEST_ASSERT_TRUE(app_command_has_path_separator("a/b"));
    TEST_ASSERT_TRUE(app_command_has_path_separator("a\\b"));
    TEST_ASSERT_FALSE(app_path_is_executable_file(NULL));
    TEST_ASSERT_FALSE(app_path_is_executable_file(""));
    TEST_ASSERT_FALSE(app_path_is_executable_file("C:\\no_existe.exe"));
    TEST_ASSERT_FALSE(app_path_is_executable_file(sistema));

    TEST_ASSERT_TRUE(app_command_exists_windows(curl));
    TEST_ASSERT_TRUE(app_command_exists_windows("cmd.exe"));
    TEST_ASSERT_TRUE(app_command_exists_windows("tasklist"));
    TEST_ASSERT_FALSE(app_command_exists_windows("no_existe_mifutbol"));
    TEST_ASSERT_FALSE(app_command_exists_windows("no_existe.exe"));
    TEST_ASSERT_FALSE(app_command_exists_windows(largo));
    g_falla = "SearchPathA"; /* la ruta encontrada no entra */
    TEST_ASSERT_FALSE(app_command_exists_windows("cmd.exe"));
    g_falla = "snprintf";
    g_escritos = -1;
    /* No "cmd" ni "notepad": hay equipos con algo de ese nombre, sin extension, en el PATH. */
    TEST_ASSERT_FALSE(app_command_exists_windows("tasklist"));
    g_falla = NULL;

    TEST_ASSERT_TRUE(app_command_has_safe_chars("a_b-c.d/e\\f:1"));
    TEST_ASSERT_FALSE(app_command_has_safe_chars("a b"));
    TEST_ASSERT_FALSE(app_command_has_safe_chars("a&b"));
}

static void test_abrir_un_archivo_con_un_programa(void)
{
    const char *ruta = archivo("abrir.txt", "x", 1);
    mock_sistema.abiertos = 0;
    mock_sistema.abrir_ok = 1;
    TEST_ASSERT_FALSE(app_open_with_command("cmd", NULL));
    TEST_ASSERT_FALSE(app_open_with_command("cmd", ""));
    TEST_ASSERT_FALSE(app_open_with_command("cmd", "C:\\no_existe.txt"));
    TEST_ASSERT_FALSE(app_open_with_command("cmd & x", ruta));
    TEST_ASSERT_FALSE(app_open_with_command("no_existe_mifutbol", ruta));
    static const int largos[] = {-1, 2048};
    for (int i = 0; i < 2; i++)
    {
        g_falla = "snprintf";
        g_escritos = largos[i];
        TEST_ASSERT_FALSE(app_open_with_command("cmd.exe", ruta));
    }
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
    g_escritos = 2047;
    TEST_ASSERT_TRUE(app_open_with_command("cmd.exe", ruta));
    mock_sistema.abiertos = 0;
    g_falla = NULL;
    TEST_ASSERT_TRUE(app_open_with_command("cmd", ruta));
    TEST_ASSERT_TRUE(app_open_with_command(NULL, ruta));
    TEST_ASSERT_TRUE(app_open_with_command("", ruta));
    TEST_ASSERT_EQUAL_INT(3, mock_sistema.abiertos);
}

/* Las comillas y barras siguen las reglas de CommandLineToArgvW, y nunca se pasa del
 * lugar que hay. */
static void test_linea_de_ordenes(void)
{
    static const char *const args[] = {"uno", "", "dos tres", "a\\b", "c d\\\\e", "f\\\\\"g", "h i\\\\"};
    static const char esperada[] = "uno \"\" \"dos tres\" a\\b \"c d\\\\e\" \"f\\\\\\\\\\\"g\" \"h i\\\\\\\\\"";
    char linea[sizeof(esperada)];
    for (size_t tam = sizeof(linea); tam > 0; tam--)
    {
        size_t pos = 0;
        int ok = 1;
        int i = 0;
        while (i < 7 && ok)
        {
            ok = app_proceso_agregar_arg(linea, tam, &pos, args[i]);
            i++;
        }
        TEST_ASSERT_EQUAL_INT(tam == sizeof(linea), ok);
        if (ok)
        {
            TEST_ASSERT_EQUAL_STRING(esperada, linea);
        }
    }
    int cantidad = 0;
    size_t pos = 0;
    for (int i = 0; i < 7; i++)
    {
        TEST_ASSERT_TRUE(app_proceso_agregar_arg(linea, sizeof(linea), &pos, args[i]));
    }
    wchar_t ancha[sizeof(linea)];
    MultiByteToWideChar(CP_ACP, 0, linea, -1, ancha, (int)sizeof(linea));
    wchar_t **partes = CommandLineToArgvW(ancha, &cantidad);
    TEST_ASSERT_EQUAL_INT(7, cantidad);
    for (int i = 0; i < 7; i++)
    {
        char parte[40];
        WideCharToMultiByte(CP_ACP, 0, partes[i], -1, parte, sizeof(parte), NULL, NULL);
        TEST_ASSERT_EQUAL_STRING(args[i], parte);
    }
    LocalFree(partes);
}

static void test_procesos(void)
{
    char largo[5000];
    AppProceso p;
    const char *const vacio[] = {NULL};
    const char *const sin_nombre[] = {"", NULL};
    const char *const no_entra[] = {"cmd", largo, NULL};
    const char *const salir[] = {"cmd.exe", "/c", "exit", "3", NULL};
    const char *const esperar[] = {"cmd.exe", "/c", "pause", NULL};
    int codigo = 9;
    memset(largo, 'a', sizeof(largo) - 1);
    largo[sizeof(largo) - 1] = '\0';
    mock_sistema.bloquear = 0;
    TEST_ASSERT_FALSE(app_proceso_iniciar(NULL, &p));
    TEST_ASSERT_FALSE(app_proceso_iniciar(vacio, &p));
    TEST_ASSERT_FALSE(app_proceso_iniciar(sin_nombre, &p));
    TEST_ASSERT_FALSE(app_proceso_iniciar(no_entra, &p));
    TEST_ASSERT_EQUAL_INT(-1, app_proceso_estado(&p, NULL));
    TEST_ASSERT_EQUAL_INT(-1, app_proceso_estado(&p, &codigo));
    TEST_ASSERT_EQUAL_INT(-1, codigo);

    /* Termina solo: el codigo se puede volver a pedir. */
    TEST_ASSERT_TRUE(app_proceso_iniciar(salir, &p));
    int estado = 0;
    int intentos = 0;
    while (intentos < 500 && estado == 0)
    {
        estado = app_proceso_estado(&p, NULL);
        Sleep(10);
        intentos++;
    }
    TEST_ASSERT_EQUAL_INT(1, estado);
    TEST_ASSERT_EQUAL_INT(1, app_proceso_estado(&p, &codigo));
    TEST_ASSERT_EQUAL_INT(3, codigo);
    app_proceso_terminar(&p);
    TEST_ASSERT_EQUAL_INT(-1, app_proceso_estado(&p, NULL));

    /* Windows no puede decir como esta: se da por perdido. */
    static const char *const fallas[] = {"WaitForSingleObject", "GetExitCodeProcess"};
    for (int i = 0; i < 2; i++)
    {
        TEST_ASSERT_TRUE(app_proceso_iniciar(salir, &p));
        (WaitForSingleObject)((HANDLE)p.handle, 5000);
        g_falla = fallas[i];
        TEST_ASSERT_EQUAL_INT_MESSAGE(-1, app_proceso_estado(&p, NULL), fallas[i]);
        g_falla = NULL;
        TEST_ASSERT_EQUAL_INT(0, p.activo);
        TEST_ASSERT_NULL(p.handle);
    }

    /* Uno que sigue corriendo se corta. */
    TEST_ASSERT_TRUE(app_proceso_iniciar(esperar, &p));
    HANDLE copia = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)p.pid);
    app_proceso_terminar(&p);
    TEST_ASSERT_EQUAL_UINT32(WAIT_OBJECT_0, WaitForSingleObject(copia, 0));
    CloseHandle(copia);
    TEST_ASSERT_EQUAL_INT(0, p.activo);
    p.pid = 5;
    p.handle = &p; /* a medio cerrar: no se sabe como termino */
    TEST_ASSERT_EQUAL_INT(-1, app_proceso_estado(&p, NULL));
    p.handle = NULL;
    p.activo = 1;
    app_proceso_terminar(&p);
    TEST_ASSERT_EQUAL_INT(0, p.activo);
    app_proceso_terminar(NULL);
}

static void test_capturar_la_salida_de_una_orden(void)
{
    const char *const orden[] = {"cmd.exe", "/c", "echo", "hola", NULL};
    const char *const vacio[] = {NULL};
    const char *const sin_nombre[] = {"", NULL};
    const char *const no_existe[] = {"no_existe_mifutbol", NULL};
    char *salida = NULL;
    int codigo = 9;
    mock_sistema.bloquear = 0;
    TEST_ASSERT_FALSE(app_executar_captura(NULL, &salida, &codigo));
    TEST_ASSERT_FALSE(app_executar_captura(vacio, &salida, &codigo));
    TEST_ASSERT_FALSE(app_executar_captura(sin_nombre, &salida, &codigo));
    TEST_ASSERT_FALSE(app_executar_captura(orden, NULL, &codigo));
    TEST_ASSERT_EQUAL_INT(9, codigo);
    TEST_ASSERT_FALSE(app_executar_captura(no_existe, &salida, &codigo));

    static const char *const fallas[] = {"GetTempPathA", "GetTempFileNameA", "_dup", "_dup2",
                                         "fopen_s"
                                        };
    for (int i = 0; i < 5; i++)
    {
        g_falla = fallas[i];
        g_largo_temporal = 0;
        codigo = 9;
        TEST_ASSERT_FALSE_MESSAGE(app_executar_captura(orden, &salida, &codigo), fallas[i]);
        TEST_ASSERT_NULL(salida);
    }
    g_falla = "GetTempPathA";
    g_largo_temporal = MAX_PATH;
    TEST_ASSERT_FALSE(app_executar_captura(orden, &salida, NULL));
    g_falla = NULL;
    mock_archivos_fallar(1, 0);
    TEST_ASSERT_FALSE(app_executar_captura(orden, &salida, NULL));
    mock_archivos_fallar(0, 0);

    TEST_ASSERT_TRUE(app_executar_captura(orden, &salida, &codigo));
    TEST_ASSERT_EQUAL_INT(0, codigo);
    TEST_ASSERT_EQUAL_STRING_LEN("hola", salida, 4);
    free(salida);
}

static void test_ruta_de_curl(void)
{
    char buena[MAX_PATH + 16];
    static const UINT malos[] = {0, MAX_PATH};
    snprintf(buena, sizeof(buena), "%s", app_ruta_curl());
    TEST_ASSERT_NOT_NULL(strstr(buena, "\\curl.exe"));
    /* La ruta se calcula una vez: vaciarla obliga a pedirla de nuevo. */
    char *guardada = (char *)(uintptr_t)app_ruta_curl();
    for (int i = 0; i < 2; i++)
    {
        guardada[0] = '\0';
        g_falla = "GetSystemDirectoryA";
        g_largo_temporal = malos[i];
        TEST_ASSERT_EQUAL_STRING("", app_ruta_curl());
    }
    g_falla = NULL;
    TEST_ASSERT_EQUAL_STRING(buena, app_ruta_curl());
}

/* ----------------------------------------------------------------- archivos */

static void test_ampliar_la_captura(void)
{
    char *datos = malloc(8);
    size_t capacidad = SIZE_MAX / 2 + 1;
    TEST_ASSERT_FALSE(app_captura_ampliar(&datos, &capacidad));
    TEST_ASSERT_EQUAL_size_t(SIZE_MAX / 2 + 1, capacidad);
    capacidad = 8;
    mock_memoria_fallar(1, 0);
    TEST_ASSERT_FALSE(app_captura_ampliar(&datos, &capacidad));
    mock_memoria_fallar(0, 0);
    TEST_ASSERT_EQUAL_size_t(8, capacidad);
    TEST_ASSERT_TRUE(app_captura_ampliar(&datos, &capacidad));
    TEST_ASSERT_EQUAL_size_t(16, capacidad);
    free(datos);
}

static void test_leer_un_archivo_largo(void)
{
    static char largo[20000];
    size_t tam = 0;
    memset(largo, 'z', sizeof(largo));
    const char *ruta = archivo("largo.txt", largo, sizeof(largo));
    char *leido = app_leer_archivo_completo(ruta, &tam);
    TEST_ASSERT_NOT_NULL(leido);
    TEST_ASSERT_EQUAL_size_t(sizeof(largo), tam);
    TEST_ASSERT_EQUAL_MEMORY(largo, leido, sizeof(largo));
    free(leido);
    /* Se queda sin memoria al agrandar. */
    mock_memoria_fallar(2, 0);
    TEST_ASSERT_NULL(app_leer_archivo_completo(ruta, &tam));
    TEST_ASSERT_EQUAL_size_t(0, tam);
    mock_memoria_fallar(0, 0);
    TEST_ASSERT_NULL(app_leer_archivo_completo(NULL, &tam));
    TEST_ASSERT_NULL(app_leer_archivo_completo("", &tam));
    g_falla = "fopen_s";
    TEST_ASSERT_NULL(app_leer_archivo_completo(ruta, &tam));
    g_falla = NULL;

    long n = 9;
    TEST_ASSERT_NULL(utils_file_read_to_buffer(NULL, &n));
    TEST_ASSERT_EQUAL_INT(0, n);
    TEST_ASSERT_NULL(utils_file_read_to_buffer(NULL, NULL));
    TEST_ASSERT_NULL(utils_file_read_to_buffer("C:\\no_existe.txt", NULL));
    TEST_ASSERT_NULL(utils_file_read_to_buffer(archivo("vacio.txt", "", 0), NULL));
    mock_memoria_fallar(1, 0);
    TEST_ASSERT_NULL(utils_file_read_to_buffer(ruta, NULL));
    mock_memoria_fallar(0, 0);
    g_falla = "fopen_s";
    n = 9;
    TEST_ASSERT_NULL(utils_file_read_to_buffer(ruta, &n));
    TEST_ASSERT_EQUAL_INT(0, n);
    g_falla = NULL;
    leido = utils_file_read_to_buffer(ruta, NULL);
    TEST_ASSERT_EQUAL_size_t(sizeof(largo), strlen(leido));
    free(leido);
    /* Se abre y se mide, pero no se puede leer: queda vacio y no basura. */
    mock_archivos_fallar(3, 0);
    leido = utils_file_read_to_buffer(ruta, &n);
    TEST_ASSERT_EQUAL_STRING("", leido);
    TEST_ASSERT_EQUAL_INT(0, n);
    free(leido);
}

static void test_ruta_temporal_sin_lugar(void)
{
    char ruta[MAX_PATH] = "antes";
    TEST_ASSERT_FALSE(app_ruta_temporal(NULL, sizeof(ruta)));
    TEST_ASSERT_FALSE(app_ruta_temporal(ruta, 0));
    TEST_ASSERT_FALSE(app_ruta_temporal(ruta, 5));
    TEST_ASSERT_EQUAL_STRING("", ruta);
    g_falla = "GetTempPathA";
    g_largo_temporal = 0;
    TEST_ASSERT_FALSE(app_ruta_temporal(ruta, sizeof(ruta)));
    g_largo_temporal = MAX_PATH;
    TEST_ASSERT_FALSE(app_ruta_temporal(ruta, sizeof(ruta)));
    g_falla = "GetTempFileNameA";
    TEST_ASSERT_FALSE(app_ruta_temporal(ruta, sizeof(ruta)));
    g_falla = NULL;
    TEST_ASSERT_TRUE(app_ruta_temporal(ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, remove(ruta));
}

static void test_armar_una_ruta(void)
{
    char ruta[20] = "antes";
    app_build_path(NULL, sizeof(ruta), "a", "b");
    app_build_path(ruta, 0, "a", "b");
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
    app_build_path(ruta, sizeof(ruta), "a", NULL);
    TEST_ASSERT_EQUAL_STRING("a\\", ruta);
    app_build_path(ruta, sizeof(ruta), NULL, "b");
    TEST_ASSERT_EQUAL_STRING("\\b", ruta);
    TEST_ASSERT_FALSE(app_get_file_name_from_path(NULL, ruta, sizeof(ruta)));
    TEST_ASSERT_FALSE(app_get_file_name_from_path("a", NULL, sizeof(ruta)));
    TEST_ASSERT_FALSE(app_get_file_name_from_path("a", ruta, 0));
    TEST_ASSERT_FALSE(app_get_file_extension(NULL, ruta, sizeof(ruta)));
    TEST_ASSERT_FALSE(app_get_file_extension("a.b", NULL, sizeof(ruta)));
    TEST_ASSERT_FALSE(app_get_file_extension("a.b", ruta, 0));
    TEST_ASSERT_EQUAL_STRING("\\b", ruta);
}

/* El limite de largo se comparaba con un largo ya recortado y no cortaba nunca. */
static void test_una_ruta_demasiado_larga_no_es_segura(void)
{
    static char ruta[4200];
    memset(ruta, 'a', 4096);
    TEST_ASSERT_TRUE(app_is_path_safe_for_shell(ruta));
    ruta[4096] = 'a';
    TEST_ASSERT_FALSE(app_is_path_safe_for_shell(ruta));
}

/* Solo se insiste si otro programa tiene tomado el archivo. */
static void test_cuando_se_reintenta_un_reemplazo(void)
{
    static const struct
    {
        DWORD error;
        int intentos;
    } casos[] =
    {
        {ERROR_ACCESS_DENIED, 6}, {ERROR_SHARING_VIOLATION, 6}, {ERROR_FILE_NOT_FOUND, 1},
        {ERROR_DISK_FULL, 1}
    };
    const char *origen = archivo("origen.txt", "nuevo", 5);
    const char *destino = archivo("destino.txt", "viejo", 5);
    g_falla = "MoveFileExA";
    for (int i = 0; i < 4; i++)
    {
        g_error = casos[i].error;
        g_intentos = 0;
        TEST_ASSERT_FALSE(app_reemplazar_archivo(origen, destino));
        TEST_ASSERT_EQUAL_INT(casos[i].intentos, g_intentos);
    }
    char ruta[1200];
    memset(ruta, 'a', sizeof(ruta) - 1);
    ruta[sizeof(ruta) - 1] = '\0';
    TEST_ASSERT_FALSE(app_escribir_archivo_atomico(ruta, "x", 1));
}

/* Un disco lleno puede aparecer recien al cerrar: el archivo de antes queda igual. */
static void test_guardar_y_copiar_con_el_disco_lleno(void)
{
    const char *origen = archivo("origen.txt", "nuevo", 5);
    const char *destino = archivo("destino.txt", "viejo", 5);
    TEST_ASSERT_FALSE(app_reemplazar_archivo(NULL, destino));
    TEST_ASSERT_FALSE(app_reemplazar_archivo(origen, NULL));
    TEST_ASSERT_FALSE(app_escribir_archivo_atomico(destino, NULL, 3));
    TEST_ASSERT_FALSE(app_escribir_archivo_atomico(NULL, "x", 1));
    TEST_ASSERT_FALSE(app_copy_binary_file(NULL, destino));
    TEST_ASSERT_FALSE(app_copy_binary_file(origen, NULL));
    TEST_ASSERT_FALSE(app_copy_binary_file("C:\\no_existe.txt", destino));
    TEST_ASSERT_FALSE(app_optimize_image_file(NULL, destino));
    TEST_ASSERT_FALSE(app_optimize_image_file(origen, NULL));

    static const char *const fallas[] = {"fclose", "fopen_s"};
    for (int i = 0; i < 2; i++)
    {
        g_falla = fallas[i];
        TEST_ASSERT_FALSE_MESSAGE(app_escribir_archivo_atomico(destino, "x", 1), fallas[i]);
        TEST_ASSERT_FALSE_MESSAGE(app_copy_binary_file(origen, destino), fallas[i]);
        g_falla = NULL;
        char *texto = entorno_leer(destino, NULL);
        TEST_ASSERT_EQUAL_STRING("viejo", texto);
        free(texto);
    }
    g_falla = "fopen_s";
    g_saltear = 1;
    TEST_ASSERT_FALSE(app_copy_binary_file(origen, destino));
    g_falla = NULL;
    /* Falla cada paso, de a uno. */
    for (int n = 1; n < 6; n++)
    {
        mock_archivos_fallar(n, 0);
        int ok = app_copy_binary_file(origen, destino);
        int usadas = mock_archivos_llamadas() >= n;
        mock_archivos_fallar(0, 0);
        char *texto = entorno_leer(destino, NULL);
        TEST_ASSERT_EQUAL_STRING(ok ? "nuevo" : "viejo", texto);
        free(texto);
        if (!usadas)
        {
            break;
        }
        entorno_escribir(destino, "viejo", 5);
    }
    TEST_ASSERT_TRUE(app_escribir_archivo_atomico(destino, NULL, 0));
    char *texto = entorno_leer(destino, NULL);
    TEST_ASSERT_EQUAL_STRING("", texto);
    free(texto);

    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, origen, "rb"));
    fputc('x', f); /* abierto para leer: deja el error anotado */
    TEST_ASSERT_FALSE(app_fclose_escritura(f));
    TEST_ASSERT_FALSE(app_fclose_escritura(NULL));
    g_falla = "fopen_s";
    TEST_ASSERT_NULL(abrir_archivo_exportacion("x.csv", "no se pudo"));
}

static void test_elegir_un_archivo(void)
{
    char ruta[1100];
    char usuario[600];
    const char *foto = archivo("foto.png", "x", 1);
    mock_sistema.dialogo = foto;
    TEST_ASSERT_FALSE(app_select_existing_file(NULL, sizeof(ruta), "", "", ""));
    TEST_ASSERT_FALSE(app_select_existing_file(ruta, 0, "", "", ""));
    TEST_ASSERT_FALSE(app_select_existing_file(ruta, 5, "", "", ""));
    TEST_ASSERT_TRUE(app_select_existing_file(ruta, sizeof(ruta), "", "", NULL));
    TEST_ASSERT_EQUAL_STRING(foto, ruta);
    snprintf(usuario, sizeof(usuario), "%s", getenv("USERPROFILE")); // NOSONAR: solo lectura
    _putenv_s("USERPROFILE", "");
    TEST_ASSERT_TRUE(app_select_existing_file(ruta, sizeof(ruta), "", "", "\\Pictures"));
    _putenv_s("USERPROFILE", usuario);
}

static void test_elegir_una_imagen(void)
{
    char ruta[1100] = "antes";
    char config[1100];
    snprintf(config, sizeof(config), "%s", archivo("config.txt", NULL, 0));
    TEST_ASSERT_FALSE(app_seleccionar_y_copiar_imagen(NULL, "a", ruta, sizeof(ruta)));
    TEST_ASSERT_FALSE(app_seleccionar_y_copiar_imagen(config, "a", NULL, sizeof(ruta)));
    TEST_ASSERT_FALSE(app_seleccionar_y_copiar_imagen(config, "a", ruta, 0));
    TEST_ASSERT_FALSE(app_cargar_imagen_entidad(1, NULL, config));
    TEST_ASSERT_FALSE(app_cargar_imagen_entidad(1, "camiseta", NULL));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);

    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    mock_sistema.dialogo = archivo("sin_extension", "x", 1);
    g_falla = "get_images_dir";
    TEST_ASSERT_FALSE(app_seleccionar_y_copiar_imagen(config, "a", ruta, sizeof(ruta)));
    TEST_ASSERT_FALSE(app_cargar_imagen_entidad(1, "camiseta", config));
    g_falla = NULL;

    TEST_ASSERT_TRUE(app_seleccionar_y_copiar_imagen(config, NULL, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING_LEN("imagenes/imagen_", ruta, 16);
    TEST_ASSERT_EQUAL_STRING(".img", strrchr(ruta, '.'));
    char *guardado = entorno_leer(config, NULL);
    TEST_ASSERT_EQUAL_STRING(ruta + 9, guardado);
    free(guardado);
    /* Sin poder anotar cual fue, la imagen se copia igual. */
    g_falla = "fopen_s";
    g_saltear = 2;
    TEST_ASSERT_TRUE(app_seleccionar_y_copiar_imagen(config, "p", ruta, sizeof(ruta)));
    g_falla = NULL;
    TEST_ASSERT_TRUE(app_seleccionar_y_copiar_imagen("C:\\no\\existe.txt", "p", ruta, sizeof(ruta)));

    TEST_ASSERT_TRUE(app_cargar_imagen_entidad(1, "camiseta", config));
    TEST_ASSERT_EQUAL_STRING("png", strrchr(entorno_texto("SELECT imagen_ruta FROM camiseta"), '.') + 1);
}

static void alerta(void)
{
    mostrar_alerta_operacion(NULL, NULL, NULL);
}

static void test_alerta_sin_datos(void)
{
    mono_guion(alerta, "\n");
    TEST_ASSERT_TRUE(contiene("Entidad  : Entidad"));
    TEST_ASSERT_TRUE(contiene("Operacion: Procesada"));
    TEST_ASSERT_FALSE(contiene("Detalle"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_utils"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_preparar_una_consulta);
    RUN_TEST(test_sin_tabla_no_se_consulta);
    RUN_TEST(test_un_nombre_nulo);
    RUN_TEST(test_siguiente_id_con_repetidos);
    RUN_TEST(test_reiniciar_sorteo_con_la_base_ocupada);
    RUN_TEST(test_listar_entidades);
    RUN_TEST(test_elegir_equipo_sin_pausas);
    RUN_TEST(test_record_con_una_dos_o_tres_columnas);
    RUN_TEST(test_listado_con_filtro_y_lugar_para_pocos_ids);
    RUN_TEST(test_listado_incompleto_no_se_abre);
    RUN_TEST(test_textos_sin_lugar_o_sin_dato);
    RUN_TEST(test_dia_de_la_semana_que_no_se_puede_calcular);
    RUN_TEST(test_escapar_para_json_y_csv);
    RUN_TEST(test_titulo_y_regla_de_cabecera);
    RUN_TEST(test_cabecera_sin_titulo);
    RUN_TEST(test_avisos_de_fecha);
    RUN_TEST(test_validar_fecha);
    RUN_TEST(test_pedir_fecha_sin_reloj);
    RUN_TEST(test_numeros_con_coma_o_punto);
    RUN_TEST(test_leer_del_teclado);
    RUN_TEST(test_escribir_en_pantalla_puede_fallar);
    RUN_TEST(test_consola_que_no_responde);
    RUN_TEST(test_resultado_desconocido);
    RUN_TEST(test_rachas);
    RUN_TEST(test_numero_sin_configuracion_regional);
    RUN_TEST(test_atajaste_sin_dato);
    RUN_TEST(test_que_ordenes_existen);
    RUN_TEST(test_abrir_un_archivo_con_un_programa);
    RUN_TEST(test_linea_de_ordenes);
    RUN_TEST(test_procesos);
    RUN_TEST(test_capturar_la_salida_de_una_orden);
    RUN_TEST(test_ruta_de_curl);
    RUN_TEST(test_ampliar_la_captura);
    RUN_TEST(test_leer_un_archivo_largo);
    RUN_TEST(test_ruta_temporal_sin_lugar);
    RUN_TEST(test_armar_una_ruta);
    RUN_TEST(test_una_ruta_demasiado_larga_no_es_segura);
    RUN_TEST(test_cuando_se_reintenta_un_reemplazo);
    RUN_TEST(test_guardar_y_copiar_con_el_disco_lleno);
    RUN_TEST(test_elegir_un_archivo);
    RUN_TEST(test_elegir_una_imagen);
    RUN_TEST(test_alerta_sin_datos);
    entorno_cerrar();
    return UNITY_END();
}
