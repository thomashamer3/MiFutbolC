/* settings.c por dentro: eleccion inicial de modo, actualizador sin red y lecturas que fallan. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#include <shellapi.h>
#include "utils.h"

static errno_t falso_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    if (FALLA(fopen_s))
    {
        *f = NULL;
        return 0;
    }
    return fopen_s(f, ruta, modo);
}

/* Cual de los fseek falla (1 = el primero). */
static int g_fseek;

static int falso_fseek(FILE *f, long pos, int desde)
{
    if (FALLA(fseek))
    {
        g_fseek--;
        if (g_fseek == 0)
        {
            return -1;
        }
    }
    return fseek(f, pos, desde);
}

static size_t falso_fread(void *destino, size_t tam, size_t n, FILE *f)
{
    size_t leidos = fread(destino, tam, n, f);
    return FALLA(fread) && leidos ? leidos - 1 : leidos;
}

/* ShellExecuteA: rechaza "open" y contesta esto a "runas". */
static INT_PTR g_runas;
static char g_verbos[64];

static HINSTANCE falso_ShellExecuteA(HWND h, LPCSTR verbo, LPCSTR archivo, LPCSTR param, LPCSTR dir, // NOSONAR: la firma es la de Windows
                                     INT mostrar)
{
    (void)h, (void)archivo, (void)param, (void)dir, (void)mostrar;
    size_t n = strlen(g_verbos);
    snprintf(g_verbos + n, sizeof(g_verbos) - n, "%s|", verbo);
    return (HINSTANCE)(strcmp(verbo, "runas") == 0 ? g_runas : (INT_PTR)2);
}

static DWORD falso_GetTempPathA(DWORD tam, char *ruta)
{
    return FALLA(GetTempPathA) ? 0 : GetTempPathA(tam, ruta);
}

static time_t g_ahora;

static time_t falso_time(time_t *t)
{
    time_t ahora = g_ahora ? g_ahora : time(NULL);
    if (t)
    {
        *t = ahora;
    }
    return ahora;
}

/* La consulta de version nueva sin lanzar ningun proceso. */
static int g_iniciadas;
static int g_terminadas;
static int g_puede_iniciar;
static int g_estado;
static int g_codigo;
static const char *g_respuesta;
static char g_salida_curl[1024];

static int falso_ruta_temporal(char *ruta, size_t tam)
{
    return FALLA(app_ruta_temporal) ? 0 : app_ruta_temporal(ruta, tam);
}

static int falso_proceso_iniciar(const char *const argv[], const AppProceso *p)
{
    (void)p;
    g_iniciadas++;
    for (int i = 0; argv[i] && argv[i + 1]; i++)
    {
        if (strcmp(argv[i], "-o") == 0)
        {
            snprintf(g_salida_curl, sizeof(g_salida_curl), "%s", argv[i + 1]);
            entorno_escribir(g_salida_curl, g_respuesta, strlen(g_respuesta));
        }
    }
    return g_puede_iniciar;
}

static int falso_proceso_estado(const AppProceso *p, int *codigo)
{
    (void)p;
    *codigo = g_codigo;
    return g_estado;
}

static void falso_proceso_terminar(const AppProceso *p)
{
    (void)p;
    g_terminadas++;
}

#define fopen_s falso_fopen_s
#define fseek falso_fseek
#define fread falso_fread
#define ShellExecuteA falso_ShellExecuteA
#define GetTempPathA falso_GetTempPathA
#define time falso_time
#define app_ruta_temporal falso_ruta_temporal
#define app_proceso_iniciar falso_proceso_iniciar
#define app_proceso_estado falso_proceso_estado
#define app_proceso_terminar falso_proceso_terminar
#include "../../settings.c"
#undef fopen_s
#undef fseek
#undef time

#define AHORA 2000000000LL

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static long long guardado(const char *columna)
{
    char sql[96];
    snprintf(sql, sizeof(sql), "SELECT %s FROM settings WHERE id = 1", columna);
    return entorno_entero(sql);
}

static int existe(const char *ruta)
{
    return GetFileAttributesA(ruta) != INVALID_FILE_ATTRIBUTES;
}

static const char *descarga_vacia(const char *url)
{
    (void)url;
    return NULL;
}

void setUp(void)
{
    g_falla = NULL;
    g_respuesta = "";
    g_iniciadas = 0;
    g_terminadas = 0;
    g_puede_iniciar = 1;
    g_estado = 0;
    g_codigo = 0;
    g_ahora = 0;
    g_verbos[0] = '\0';
    g_consulta_activa = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    current_settings = (AppSettings){THEME_LIGHT, LANGUAGE_SPANISH, MODE_SIMPLE,
                                     TEXT_SIZE_MEDIUM, 1, ACENTO_CELESTE};
    lang_set("es");
    ensure_settings_schema();
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar_sql(NULL);
    mock_memoria_fallar(0, 0);
    mock_sistema.bloquear = 0;
    mock_sistema.descargar = NULL;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_primer_caracter_salta_los_blancos(void)
{
    char c = '?';
    TEST_ASSERT_EQUAL_INT(0, extraer_primer_caracter(NULL, &c));
    TEST_ASSERT_EQUAL_INT(0, extraer_primer_caracter("s", NULL));
    TEST_ASSERT_EQUAL_INT(0, extraer_primer_caracter(" \t\r\n", &c));
    TEST_ASSERT_EQUAL_INT('?', c);
    TEST_ASSERT_EQUAL_INT(1, extraer_primer_caracter(" \t\r\nsn", &c));
    TEST_ASSERT_EQUAL_INT('s', c);
}

static void elegir_modo(void)
{
    settings_prompt_mode_selection();
}

static void test_elegir_el_modo_al_empezar(void)
{
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(elegir_modo, "2\n"));
    TEST_ASSERT_EQUAL_INT(MODE_ADVANCED, guardado("mode"));
    TEST_ASSERT_TRUE(contiene(get_text("settings_saved")));

    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(elegir_modo, "1\n"));
    TEST_ASSERT_EQUAL_INT(MODE_SIMPLE, guardado("mode"));
    TEST_ASSERT_TRUE(contiene(get_text("settings_saved")));

    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(elegir_modo, "3\n0\n"));
    TEST_ASSERT_EQUAL_INT(MODE_CUSTOM, guardado("mode"));
    TEST_ASSERT_TRUE(contiene("Selecciona los menus"));

    /* Una opcion que no existe deja el modo simple. */
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(elegir_modo, "9\n"));
    TEST_ASSERT_EQUAL_INT(MODE_SIMPLE, guardado("mode"));
}

static void test_elegir_modo_sin_poder_guardar_no_avisa_exito(void)
{
    mock_base_fallar_sql("INSERT INTO settings");
    mono_guion(elegir_modo, "1\n");
    TEST_ASSERT_FALSE(contiene(get_text("settings_saved")));
    mono_guion(elegir_modo, "2\n");
    TEST_ASSERT_FALSE(contiene(get_text("settings_saved")));
}

static void test_elegir_salir_al_empezar_termina_sin_guardar(void)
{
    TEST_ASSERT_TRUE(settings_set_mode(MODE_ADVANCED));
    TEST_ASSERT_EQUAL_INT(MONO_SALIO, mono_guion(elegir_modo, "0\n"));
    TEST_ASSERT_TRUE(entorno_reabrir());
    TEST_ASSERT_EQUAL_INT(MODE_ADVANCED, guardado("mode"));
}

static void test_iniciar_sin_poder_leer_los_ajustes_pregunta_el_modo(void)
{
    mock_base_fallar_sql("SELECT theme, language");
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(settings_init, "2\n"));
    TEST_ASSERT_EQUAL_INT(MODE_ADVANCED, guardado("mode"));
}

static void test_colores_de_cada_tema(void)
{
    WORD blanco = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    TEST_ASSERT_EQUAL_HEX16(blanco | BACKGROUND_BLUE, get_theme_color(THEME_BLUE));
    TEST_ASSERT_EQUAL_HEX16(blanco, get_theme_color((ThemeType)99));
}

static void test_que_menus_se_ven_segun_el_modo(void)
{
    current_settings.mode = MODE_SIMPLE;
    TEST_ASSERT_NULL(get_menu_text_by_mode("menu_media", "media", 0, 1, 1));
    TEST_ASSERT_EQUAL_STRING(get_text("menu_media"),
                             get_menu_text_by_mode("menu_media", "media", 1, 0, 0));
    current_settings.mode = MODE_ADVANCED;
    TEST_ASSERT_NULL(get_menu_text_by_mode("menu_media", "media", 1, 0, 1));
    current_settings.mode = MODE_CUSTOM;
    TEST_ASSERT_TRUE(set_custom_menu_enabled("media", 1));
    TEST_ASSERT_EQUAL_STRING(get_text("menu_media"),
                             get_menu_text_by_mode("menu_media", "media", 0, 0, 1));
    TEST_ASSERT_NULL(get_menu_text_by_mode("menu_media", "media", 1, 1, 0));
    TEST_ASSERT_NULL(get_menu_text_by_mode("menu_media", NULL, 1, 1, 1));
}

static void test_nombre_del_repositorio(void)
{
    char nombre[32];
    obtener_nombre_repo("dueno/proyecto", nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("proyecto", nombre);
    obtener_nombre_repo("solo", nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("solo", nombre);
    obtener_nombre_repo("dueno/", nombre, sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("dueno/", nombre);
}

static void test_sin_descargador_no_hay_descarga(void)
{
    TEST_ASSERT_FALSE(descargar_archivo(NULL, "http://x", "no_creado"));
    TEST_ASSERT_FALSE(existe("no_creado"));
    liberar_descargador(NULL);
}

static void test_sin_permisos_se_reintenta_como_administrador(void)
{
    g_runas = 33;
    TEST_ASSERT_EQUAL_INT(1, ejecutar_instalador("instalador.exe"));
    TEST_ASSERT_EQUAL_STRING("open|runas|", g_verbos);
    g_runas = 32;
    TEST_ASSERT_EQUAL_INT(0, ejecutar_instalador("instalador.exe"));
}

static void test_comparar_versiones_con_partes_faltantes(void)
{
    int mayor;
    int menor;
    int parche;
    parsear_version_tripleta("4", &mayor, &menor, &parche);
    TEST_ASSERT_EQUAL_INT(4, mayor);
    TEST_ASSERT_EQUAL_INT(0, menor);
    parsear_version_tripleta("4.", &mayor, &menor, &parche);
    TEST_ASSERT_EQUAL_INT(0, menor);
    parsear_version_tripleta("4.7.", &mayor, &menor, &parche);
    TEST_ASSERT_EQUAL_INT(7, menor);
    TEST_ASSERT_EQUAL_INT(0, parche);
    parsear_version_tripleta("4-7", &mayor, &menor, &parche);
    TEST_ASSERT_EQUAL_INT(0, menor);
    parsear_version_tripleta("4.7-9", &mayor, &menor, &parche);
    TEST_ASSERT_EQUAL_INT(0, parche);
    parsear_version_tripleta(NULL, &mayor, &menor, &parche);
    TEST_ASSERT_EQUAL_INT(0, mayor);

    TEST_ASSERT_EQUAL_INT(-1, comparar_versiones("1.2.3", "1.3.0"));
    TEST_ASSERT_EQUAL_INT(1, comparar_versiones("1.3.0", "1.2.9"));
    TEST_ASSERT_EQUAL_INT(-1, comparar_versiones("1.2.3", "v1.2.4"));
    TEST_ASSERT_EQUAL_INT(1, comparar_versiones("1.2.4", "Version-1.2.3"));
    TEST_ASSERT_EQUAL_INT(0, comparar_versiones(NULL, "0.0.0"));
}

static void test_leer_un_archivo_que_no_se_deja_leer(void)
{
    char *datos = NULL;
    entorno_escribir("datos.txt", "hola", 4);
    TEST_ASSERT_EQUAL_INT(0, leer_archivo_completo("no_existe.txt", &datos));
    g_falla = "fopen_s";
    TEST_ASSERT_EQUAL_INT(0, leer_archivo_completo("datos.txt", &datos));
    g_falla = "fseek";
    for (int cual = 1; cual <= 2; cual++)
    {
        g_fseek = cual;
        TEST_ASSERT_EQUAL_INT(0, leer_archivo_completo("datos.txt", &datos));
    }
    g_falla = "fread";
    TEST_ASSERT_EQUAL_INT(0, leer_archivo_completo("datos.txt", &datos));
    g_falla = NULL;
    mock_memoria_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(0, leer_archivo_completo("datos.txt", &datos));
    TEST_ASSERT_NULL(datos);
    mock_memoria_fallar(0, 0);
    TEST_ASSERT_EQUAL_INT(1, leer_archivo_completo("datos.txt", &datos));
    TEST_ASSERT_EQUAL_STRING("hola", datos);
    free(datos);
}

static void test_nombre_de_una_release(void)
{
    cJSON *texto = cJSON_CreateString("v9");
    cJSON *numero = cJSON_CreateNumber(9);
    cJSON vacio = {.type = cJSON_String};
    TEST_ASSERT_EQUAL_STRING("v9", obtener_release_label(numero, texto));
    TEST_ASSERT_EQUAL_STRING("v9", obtener_release_label(&vacio, texto));
    TEST_ASSERT_EQUAL_STRING("(sin nombre)", obtener_release_label(NULL, numero));
    TEST_ASSERT_EQUAL_STRING("(sin nombre)", obtener_release_label(NULL, &vacio));
    cJSON_Delete(texto);
    cJSON_Delete(numero);
}

static void test_elegir_el_instalador_entre_los_adjuntos(void)
{
    const char *url = NULL;
    const char *digest = NULL;
    cJSON *objeto = cJSON_Parse("{\"name\":\"a.exe\"}");
    cJSON *adjuntos = cJSON_Parse("[{\"browser_download_url\":\"u0\"},{\"name\":\"a.exe\"},"
                                  "{\"name\":\"a.exe\",\"browser_download_url\":5},"
                                  "{\"name\":5,\"browser_download_url\":\"u\"},"
                                  "{\"name\":\"a.txt\",\"browser_download_url\":\"u1\"},"
                                  "{\"name\":\"b.exe\",\"browser_download_url\":\"u2\"}]");
    TEST_ASSERT_EQUAL_INT(0, extraer_asset_exe(NULL, &url, &digest));
    TEST_ASSERT_EQUAL_INT(0, extraer_asset_exe(objeto, &url, &digest));
    TEST_ASSERT_NULL(url);
    TEST_ASSERT_EQUAL_INT(1, extraer_asset_exe(adjuntos, &url, &digest));
    TEST_ASSERT_EQUAL_STRING("u2", url);
    TEST_ASSERT_NULL(digest);

    TEST_ASSERT_NULL(buscar_nombre_asset(NULL, "u2"));
    TEST_ASSERT_NULL(buscar_nombre_asset(objeto, "u2"));
    TEST_ASSERT_NULL(buscar_nombre_asset(adjuntos, NULL));
    TEST_ASSERT_NULL(buscar_nombre_asset(adjuntos, "no esta"));
    TEST_ASSERT_NULL(buscar_nombre_asset(adjuntos, "u0"));
    TEST_ASSERT_EQUAL_STRING("b.exe", buscar_nombre_asset(adjuntos, "u2"));
    cJSON_Delete(objeto);
    cJSON_Delete(adjuntos);
}

#define RELEASE(t) "{\"tag_name\":\"" t "\",\"assets\":[{\"name\":\"a.exe\",\"browser_download_url\":\"u\"}]}"

static void test_la_lista_de_versiones_tiene_un_maximo(void)
{
    char *nombres[3] = {0};
    char *urls[3] = {0};
    char *digests[3] = {0};
    cJSON *lista = cJSON_Parse("[" RELEASE("3") "," RELEASE("2") "," RELEASE("1") "]");
    TEST_ASSERT_EQUAL_INT(2, cargar_releases_ejecutables(lista, nombres, urls, digests, 2));
    TEST_ASSERT_EQUAL_STRING("2", nombres[1]);
    TEST_ASSERT_NULL(nombres[2]);
    liberar_releases(nombres, urls, digests, 2);
    TEST_ASSERT_EQUAL_INT(0, cargar_releases_ejecutables(NULL, nombres, urls, digests, 2));

    /* Sin memoria a mitad de la lista quedan las que ya estaban completas. */
    for (int cual = 4; cual <= 6; cual++)
    {
        mock_memoria_fallar(cual, 0);
        TEST_ASSERT_EQUAL_INT(1, cargar_releases_ejecutables(lista, nombres, urls, digests, 3));
        mock_memoria_fallar(0, 0);
        TEST_ASSERT_EQUAL_STRING("3", nombres[0]);
        TEST_ASSERT_NULL(nombres[1]);
        TEST_ASSERT_NULL(urls[1]);
        TEST_ASSERT_NULL(digests[1]);
        liberar_releases(nombres, urls, digests, 1);
    }
    cJSON_Delete(lista);
}

static const char *g_json;

static const char *descargar_json(const char *url)
{
    return strstr(url, "api.github.com") ? g_json : "instalador";
}

static void elegir_version(void)
{
    descargar_y_ejecutar_release_seleccionada("d/p", "p", "");
}

static void ultima_version(void)
{
    descargar_y_ejecutar_latest("d/p", "p", "");
}

static void test_una_lista_que_no_es_json_se_rechaza(void)
{
    mock_sistema.descargar = descargar_json;
    g_json = "esto no es JSON";
    mono_guion(elegir_version, "\n");
    TEST_ASSERT_TRUE(contiene("Respuesta invalida de GitHub"));
}

static void test_un_adjunto_sin_nombre_util_se_guarda_con_el_del_repositorio(void)
{
    mock_sistema.descargar = descargar_json;
    g_json = "{\"assets\":[{\"name\":\"\",\"browser_download_url\":\"u\"},"
             "{\"name\":\"a.exe\",\"browser_download_url\":\"u\"}]}";
    remove("p_latest.exe");
    mono_guion(ultima_version, "\n");
    TEST_ASSERT_TRUE(contiene("Descargando u -> p_latest.exe"));
    /* Sin SHA-256 publicado no se ejecuta ni queda en disco. */
    TEST_ASSERT_EQUAL_STRING("", g_verbos);
    TEST_ASSERT_FALSE(existe("p_latest.exe"));
}

static void test_actualizar_sin_carpeta_temporal(void)
{
    mock_sistema.descargar = descarga_vacia;
    g_falla = "GetTempPathA";
    mono_guion(menu_update, "\n");
    TEST_ASSERT_TRUE(contiene("Error obteniendo carpeta temporal"));
    TEST_ASSERT_FALSE(contiene("Ultima version (latest)"));
}

static void test_nombres_de_tema_tamano_y_acento(void)
{
    static const char *const temas[] = {"theme_light", "theme_dark", "theme_blue", "theme_green",
                                        "theme_red", "theme_purple", "theme_classic",
                                        "theme_high_contrast"};
    for (int i = THEME_LIGHT; i <= THEME_HIGH_CONTRAST; i++)
    {
        current_settings.theme = (ThemeType)i;
        TEST_ASSERT_EQUAL_STRING(get_text(temas[i]), get_current_theme_name());
    }
    current_settings.theme = (ThemeType)99;
    TEST_ASSERT_EQUAL_STRING(get_text("theme_light"), get_current_theme_name());

    current_settings.text_size = TEXT_SIZE_SMALL;
    TEST_ASSERT_EQUAL_STRING(get_text("text_size_small"), get_current_text_size_name());
    current_settings.text_size = TEXT_SIZE_LARGE;
    TEST_ASSERT_EQUAL_STRING(get_text("text_size_large"), get_current_text_size_name());

    TEST_ASSERT_EQUAL_STRING(get_text("accent_cyan"), nombre_acento(-1));
    TEST_ASSERT_EQUAL_STRING(get_text("accent_cyan"), nombre_acento(ACENTO_TOTAL));
    TEST_ASSERT_EQUAL_STRING(get_text("accent_white"), nombre_acento(ACENTO_TOTAL - 1));
}

static void test_restablecer_sin_respuesta_no_cambia_nada(void)
{
    current_settings.theme = THEME_DARK;
    mono_guion(reset_settings_to_defaults, "");
    TEST_ASSERT_TRUE(contiene(get_text("reset_cancelled")));
    mono_guion(reset_settings_to_defaults, "   \n\n");
    TEST_ASSERT_TRUE(contiene(get_text("reset_cancelled")));
    TEST_ASSERT_EQUAL_INT(THEME_DARK, current_settings.theme);
}

/* ---- Consulta de version al iniciar ---- */

static void marca(const char *contenido)
{
    char ruta[1200];
    ruta_marca_actualizacion(ruta, sizeof(ruta));
    remove(ruta);
    RemoveDirectoryA(ruta);
    if (contenido)
    {
        entorno_escribir(ruta, contenido, strlen(contenido));
    }
}

static void test_se_consulta_una_vez_por_dia(void)
{
    g_ahora = AHORA;
    char texto[32];
    marca(NULL);
    TEST_ASSERT_TRUE(actualizacion_corresponde_verificar());
    marca("");
    TEST_ASSERT_TRUE(actualizacion_corresponde_verificar());
    marca("0\n");
    TEST_ASSERT_TRUE(actualizacion_corresponde_verificar());
    snprintf(texto, sizeof(texto), "%lld\n", AHORA);
    marca(texto);
    TEST_ASSERT_FALSE(actualizacion_corresponde_verificar());
    g_falla = "fopen_s";
    TEST_ASSERT_TRUE(actualizacion_corresponde_verificar());
    g_falla = NULL;
    snprintf(texto, sizeof(texto), "%lld\n", AHORA - 86399);
    marca(texto);
    TEST_ASSERT_FALSE(actualizacion_corresponde_verificar());
    snprintf(texto, sizeof(texto), "%lld\n", AHORA - 86400);
    marca(texto);
    TEST_ASSERT_TRUE(actualizacion_corresponde_verificar());
    /* Una marca del futuro (reloj cambiado) no bloquea la consulta. */
    snprintf(texto, sizeof(texto), "%lld\n", AHORA + 1);
    marca(texto);
    TEST_ASSERT_TRUE(actualizacion_corresponde_verificar());
    marca(NULL);
}

static void test_si_no_se_puede_anotar_la_consulta_no_se_rompe(void)
{
    char ruta[1200];
    ruta_marca_actualizacion(ruta, sizeof(ruta));
    marca("1\n");
    g_falla = "fopen_s";
    actualizacion_marcar_verificada();
    g_falla = NULL;
    char *texto = entorno_leer(ruta, NULL);
    TEST_ASSERT_EQUAL_STRING("1\n", texto);
    free(texto);

    marca(NULL);
    TEST_ASSERT_TRUE(CreateDirectoryA(ruta, NULL));
    actualizacion_marcar_verificada();
    TEST_ASSERT_TRUE((GetFileAttributesA(ruta) & FILE_ATTRIBUTE_DIRECTORY) != 0);
    marca(NULL);
}

static void test_una_consulta_por_vez_y_se_cancela_al_salir(void)
{
    marca(NULL);
    g_falla = "app_ruta_temporal";
    actualizacion_iniciar();
    TEST_ASSERT_EQUAL_INT(0, g_iniciadas);
    g_falla = NULL;

    g_puede_iniciar = 0;
    actualizacion_iniciar();
    TEST_ASSERT_EQUAL_INT(0, g_consulta_activa);
    TEST_ASSERT_FALSE(existe(g_salida_curl));

    g_puede_iniciar = 1;
    actualizacion_iniciar();
    actualizacion_iniciar();
    TEST_ASSERT_EQUAL_INT(2, g_iniciadas);
    TEST_ASSERT_TRUE(existe(g_salida_curl));

    actualizacion_finalizar();
    TEST_ASSERT_EQUAL_INT(1, g_terminadas);
    TEST_ASSERT_EQUAL_INT(0, g_consulta_activa);
    TEST_ASSERT_FALSE(existe(g_salida_curl));
    actualizacion_finalizar();
    TEST_ASSERT_EQUAL_INT(1, g_terminadas);
}

static void test_una_consulta_que_falla_no_cuenta_como_hecha(void)
{
    static const int finales[][2] = {{1, 6}, {-1, 0}};
    char ruta[1200];
    ruta_marca_actualizacion(ruta, sizeof(ruta));
    g_respuesta = "{\"tag_name\":\"99.0\"}";
    for (int i = 0; i < 2; i++)
    {
        marca(NULL);
        actualizacion_iniciar();
        g_estado = 0;
        mono_guion(actualizacion_procesar, "\n");
        TEST_ASSERT_TRUE(existe(g_salida_curl));
        g_estado = finales[i][0];
        g_codigo = finales[i][1];
        mono_guion(actualizacion_procesar, "\n");
        TEST_ASSERT_FALSE(contiene("NUEVA VERSION"));
        TEST_ASSERT_FALSE(existe(ruta));
        TEST_ASSERT_FALSE(existe(g_salida_curl));
    }
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_settings"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_primer_caracter_salta_los_blancos);
    RUN_TEST(test_elegir_el_modo_al_empezar);
    RUN_TEST(test_elegir_modo_sin_poder_guardar_no_avisa_exito);
    RUN_TEST(test_elegir_salir_al_empezar_termina_sin_guardar);
    RUN_TEST(test_iniciar_sin_poder_leer_los_ajustes_pregunta_el_modo);
    RUN_TEST(test_colores_de_cada_tema);
    RUN_TEST(test_que_menus_se_ven_segun_el_modo);
    RUN_TEST(test_nombre_del_repositorio);
    RUN_TEST(test_sin_descargador_no_hay_descarga);
    RUN_TEST(test_sin_permisos_se_reintenta_como_administrador);
    RUN_TEST(test_comparar_versiones_con_partes_faltantes);
    RUN_TEST(test_leer_un_archivo_que_no_se_deja_leer);
    RUN_TEST(test_nombre_de_una_release);
    RUN_TEST(test_elegir_el_instalador_entre_los_adjuntos);
    RUN_TEST(test_la_lista_de_versiones_tiene_un_maximo);
    RUN_TEST(test_una_lista_que_no_es_json_se_rechaza);
    RUN_TEST(test_un_adjunto_sin_nombre_util_se_guarda_con_el_del_repositorio);
    RUN_TEST(test_actualizar_sin_carpeta_temporal);
    RUN_TEST(test_nombres_de_tema_tamano_y_acento);
    RUN_TEST(test_restablecer_sin_respuesta_no_cambia_nada);
    RUN_TEST(test_se_consulta_una_vez_por_dia);
    RUN_TEST(test_si_no_se_puede_anotar_la_consulta_no_se_rompe);
    RUN_TEST(test_una_consulta_por_vez_y_se_cancela_al_salir);
    RUN_TEST(test_una_consulta_que_falla_no_cuenta_como_hecha);
    entorno_cerrar();
    return UNITY_END();
}
