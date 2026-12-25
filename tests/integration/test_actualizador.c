/*
 * Ajustes > Actualizar y el aviso de version nueva, con descargas simuladas: que
 * version se ofrece, que solo se ejecuta un instalador con el SHA-256 publicado y
 * que pasa cuando algo falla. Solo existe en Windows.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "settings.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#endif

void menu_update(void);

#ifdef _WIN32

/* SHA-256 de "instalador". */
#define DIGEST "sha256:3cd492e850ae757a18f455783b25fe60f15354d84c1002fe987a15b18531c5c6"
#define EXE(digest)                                                                                \
    "\"assets\":[{\"name\":\"notas.txt\",\"browser_download_url\":\"http://x/notas\"},{\"name\":7},"\
    "{\"name\":\"MiFutbolC_Prueba.exe\",\"browser_download_url\":\"http://x/exe\"" digest "}]"
#define CON_DIGEST ",\"digest\":\"%s\""

static const char *g_ultima;
static const char *g_lista;
static const char *g_exe;
static char g_pedidas[512];
static char g_json[4096];

static const char *descargar(const char *url)
{
    size_t n = strlen(g_pedidas);
    snprintf(g_pedidas + n, sizeof(g_pedidas) - n, "%s|", url);
    if (strstr(url, "/releases/latest"))
    {
        return g_ultima;
    }
    return strstr(url, "/releases") ? g_lista : g_exe;
}

/* Arma el JSON con el digest de "instalador". */
static const char *con_digest(const char *formato)
{
    snprintf(g_json, sizeof(g_json), formato, DIGEST); // NOSONAR: el formato siempre es un literal de esta prueba
    return g_json;
}

static const char *actualizar(const char *teclas)
{
    g_pedidas[0] = '\0';
    mock_sistema.abiertos = 0;
    mock_sistema.ultimo[0] = '\0';
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(menu_update, teclas));
    return mono_salida();
}

static void ruta_temporal(char *ruta, size_t tam, const char *nombre)
{
    char dir[MAX_PATH];
    TEST_ASSERT_TRUE(GetTempPathA(sizeof(dir), dir) > 0);
    snprintf(ruta, tam, "%s%s", dir, nombre);
}

static int existe(const char *ruta)
{
    return GetFileAttributesA(ruta) != INVALID_FILE_ATTRIBUTES;
}

void setUp(void)
{
    char dir[600];
    TEST_ASSERT_TRUE(entorno_base_limpia());
    /* Los temporales tambien van al sandbox. */
    snprintf(dir, sizeof(dir), "%s\\Temp", mock_sandbox());
    CreateDirectoryA(dir, NULL);
    SetEnvironmentVariableA("TMP", dir);
    mock_sistema.bloquear = 1;
    mock_sistema.abrir_ok = 1;
    mock_sistema.descargar = descargar;
    mock_sistema.en_lugar = NULL;
    g_exe = "instalador";
    g_ultima = NULL;
    g_lista = NULL;
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_sin_version_nueva_no_ofrece_nada(void)
{
    g_ultima = "{\"tag_name\":\"Version-1.0\"," EXE("") "}";
    const char *salida = actualizar("1\n\n");
    TEST_ASSERT_NOT_NULL(strstr(salida, "Ya tienes la ultima version (" APP_VERSION ")"));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
    TEST_ASSERT_NULL(strstr(g_pedidas, "http://x/exe"));

    /* La misma version que esta instalada tampoco es nueva. */
    g_ultima = "{\"tag_name\":\"v" APP_VERSION "\"}";
    TEST_ASSERT_NOT_NULL(strstr(actualizar("1\n\n"), "Ya tienes la ultima version"));
}

static void test_ultima_version_se_descarga_y_se_abre(void)
{
    char esperada[MAX_PATH];
    ruta_temporal(esperada, sizeof(esperada), "MiFutbolC_Prueba.exe");
    g_ultima = con_digest("{\"tag_name\":\"Version-99.1\"," EXE(CON_DIGEST) "}");
    const char *salida = actualizar("1\n\n");
    TEST_ASSERT_NOT_NULL(strstr(salida, "Nueva version disponible: Version-99.1"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Descarga completada"));
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.abiertos);
    TEST_ASSERT_EQUAL_STRING(esperada, mock_sistema.ultimo);
    TEST_ASSERT_TRUE(existe(esperada));
}

static void test_volver_no_descarga(void)
{
    g_ultima = con_digest("{\"name\":\"99.1\"," EXE(CON_DIGEST) "}");
    actualizar("0\n");
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
    TEST_ASSERT_NULL(strstr(g_pedidas, "http://x/exe"));
}

static void test_instalador_alterado_no_se_ejecuta(void)
{
    char ruta[MAX_PATH];
    ruta_temporal(ruta, sizeof(ruta), "MiFutbolC_Prueba.exe");
    g_ultima = con_digest("{\"tag_name\":\"99.1\"," EXE(CON_DIGEST) "}");
    g_exe = "instalador alterado";
    TEST_ASSERT_NOT_NULL(strstr(actualizar("1\n\n"), "no coincide con el publicado"));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
    TEST_ASSERT_FALSE(existe(ruta));

    /* Una release que no publica el SHA-256 tampoco se puede comprobar. */
    g_exe = "instalador";
    g_ultima = "{\"tag_name\":\"99.1\"," EXE("") "}";
    TEST_ASSERT_NOT_NULL(strstr(actualizar("1\n\n"), "no coincide con el publicado"));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
    TEST_ASSERT_FALSE(existe(ruta));
}

static void test_si_windows_no_abre_el_instalador_avisa(void)
{
    mock_sistema.abrir_ok = 0;
    g_ultima = con_digest("{\"tag_name\":\"99.1\"," EXE(CON_DIGEST) "}");
    TEST_ASSERT_NOT_NULL(strstr(actualizar("1\n\n"), "Error al ejecutar el instalador"));
    /* Abrirlo y, si no, pedir permisos de administrador. */
    TEST_ASSERT_EQUAL_INT(2, mock_sistema.abiertos);
}

static void test_fallas_al_pedir_la_ultima_version(void)
{
    TEST_ASSERT_NOT_NULL(strstr(actualizar("1\n\n"), "Error obteniendo informacion de la release"));
    static const char *const invalidas[] = {"", "esto no es JSON", "[1,2]"};
    for (size_t i = 0; i < sizeof(invalidas) / sizeof(invalidas[0]); i++)
    {
        g_ultima = invalidas[i];
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(actualizar("1\n\n"),
                                            "Error obteniendo informacion de la release"),
                                     invalidas[i]);
    }
    g_ultima = "{\"tag_name\":\"99.1\",\"assets\":[]}";
    TEST_ASSERT_NOT_NULL(strstr(actualizar("1\n\n"), "No se encontro ningun asset .exe"));
    g_ultima = "{\"tag_name\":\"99.1\"}";
    TEST_ASSERT_NOT_NULL(strstr(actualizar("1\n\n"), "No se encontro ningun asset .exe"));

    g_ultima = con_digest("{\"tag_name\":\"99.1\"," EXE(CON_DIGEST) "}");
    g_exe = NULL;
    TEST_ASSERT_NOT_NULL(strstr(actualizar("1\n\n"), "Error descargando la release"));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);

    mock_sistema.descargar = NULL;
    TEST_ASSERT_NOT_NULL(strstr(actualizar("1\n\n"), "Error cargando modulo de descarga"));
    TEST_ASSERT_NOT_NULL(strstr(actualizar("2\n\n"), "Error cargando modulo de descarga"));
}

static void test_elegir_una_version_de_la_lista(void)
{
    /* La del medio no trae instalador: no se ofrece ni corre la numeracion. */
    g_lista = con_digest("[{\"tag_name\":\"Version-3\"," EXE(",\"digest\":\"sha256:0\"") "},"
                         "{\"tag_name\":\"Version-2\",\"assets\":[]},"
                         "{\"name\":\"Version-1\"," EXE(CON_DIGEST) "}]");
    const char *salida = actualizar("2\n2\n\n");
    TEST_ASSERT_NOT_NULL(strstr(salida, "1. Version-3"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "2. Version-1"));
    TEST_ASSERT_NULL(strstr(salida, "Version-2"));
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.abiertos);

    TEST_ASSERT_NOT_NULL(strstr(actualizar("2\n1\n\n"), "no coincide con el publicado"));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);

    actualizar("2\n0\n\n");
    TEST_ASSERT_NULL(strstr(g_pedidas, "http://x/exe"));
    actualizar("2\n3\n\n");
    TEST_ASSERT_NULL(strstr(g_pedidas, "http://x/exe"));

    g_exe = NULL;
    TEST_ASSERT_NOT_NULL(strstr(actualizar("2\n2\n\n"), "Error descargando el asset"));
}

static void test_fallas_al_pedir_la_lista(void)
{
    TEST_ASSERT_NOT_NULL(strstr(actualizar("2\n\n"), "Error descargando lista de releases"));
    g_lista = "";
    TEST_ASSERT_NOT_NULL(strstr(actualizar("2\n\n"), "Error abriendo o leyendo"));
    g_lista = "{\"message\":\"rate limit\"}";
    TEST_ASSERT_NOT_NULL(strstr(actualizar("2\n\n"), "Respuesta invalida de GitHub"));
    g_lista = "[{\"tag_name\":\"Version-3\"}]";
    TEST_ASSERT_NOT_NULL(strstr(actualizar("2\n\n"), "No se encontraron assets .exe"));
}

/* ---- Aviso al iniciar ---- */

static void ruta_marca(char *ruta, size_t tam)
{
    app_build_path(ruta, tam, get_data_dir(), "update_check.stamp");
}

/* Consulta con @p respuesta y codigo de salida segun @p orden; devuelve lo que mostro. */
static const char *consultar(const char *orden, const char *respuesta, char *temporal, size_t tam)
{
    mock_sistema.bloquear = 0;
    mock_sistema.en_lugar = orden;
    mock_sistema.procesos = 0;
    actualizacion_iniciar();
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.procesos);
    /* "curl ... -o <ruta> https://...": ahi va la respuesta. */
    const char *desde = strstr(mock_sistema.ultimo, " -o ");
    TEST_ASSERT_NOT_NULL(desde);
    desde += 4;
    if (*desde == '"')
    {
        desde++;
    }
    const char *hasta = strstr(desde, ".tmp");
    TEST_ASSERT_NOT_NULL(hasta);
    snprintf(temporal, tam, "%.*s", (int)(hasta + 4 - desde), desde);
    entorno_escribir(temporal, respuesta, strlen(respuesta));
    /* Mientras el proceso sigue no muestra nada ni borra el archivo. */
    for (int i = 0; i < 200 && existe(temporal); i++)
    {
        Sleep(50);
        mono_guion(actualizacion_procesar, "\n\n");
    }
    mock_sistema.bloquear = 1;
    return mono_salida();
}

static void test_aviso_al_iniciar(void)
{
    char marca[1200];
    char temporal[1200];
    ruta_marca(marca, sizeof(marca));
    remove(marca);

    /* Fallo la red: no avisa y se vuelve a intentar la proxima vez. */
    const char *salida = consultar("cmd.exe /c exit 6", "{\"tag_name\":\"99.0\"}", temporal,
                                   sizeof(temporal));
    TEST_ASSERT_NULL(strstr(salida, "NUEVA VERSION"));
    TEST_ASSERT_FALSE(existe(marca));
    TEST_ASSERT_FALSE(existe(temporal));

    salida = consultar("cmd.exe /c exit 0", "{\"tag_name\":\"99.0\"}", temporal, sizeof(temporal));
    TEST_ASSERT_NOT_NULL(strstr(salida, "NUEVA VERSION"));
    TEST_ASSERT_TRUE(existe(marca));
    TEST_ASSERT_FALSE(existe(temporal));

    /* Una consulta por dia. */
    mock_sistema.procesos = 0;
    actualizacion_iniciar();
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.procesos);

    char ayer[32];
    snprintf(ayer, sizeof(ayer), "%lld\n", (long long)time(NULL) - 25 * 60 * 60);
    entorno_escribir(marca, ayer, strlen(ayer));
    actualizacion_iniciar(); /* con bloquear en 1 no se puede lanzar curl */
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.procesos);
    mono_guion(actualizacion_procesar, "\n");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
}
#else
void setUp(void)
{
}

void tearDown(void)
{
}

static void test_solo_en_windows(void)
{
    mono_guion(menu_update, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "solo esta soportado en Windows"));
}
#endif

int main(void)
{
    if (!entorno_abrir("actualizador"))
    {
        return 1;
    }
    UNITY_BEGIN();
#ifdef _WIN32
    RUN_TEST(test_sin_version_nueva_no_ofrece_nada);
    RUN_TEST(test_ultima_version_se_descarga_y_se_abre);
    RUN_TEST(test_volver_no_descarga);
    RUN_TEST(test_instalador_alterado_no_se_ejecuta);
    RUN_TEST(test_si_windows_no_abre_el_instalador_avisa);
    RUN_TEST(test_fallas_al_pedir_la_ultima_version);
    RUN_TEST(test_elegir_una_version_de_la_lista);
    RUN_TEST(test_fallas_al_pedir_la_lista);
    RUN_TEST(test_aviso_al_iniciar);
#else
    RUN_TEST(test_solo_en_windows);
#endif
    entorno_cerrar();
    return UNITY_END();
}
