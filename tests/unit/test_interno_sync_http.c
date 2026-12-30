/* sync_http.c por dentro: temporales que no se escriben y respuestas sin datos.
 * Nada sale a la red: sync_test_captura reemplaza a curl. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "mocks/mock_memoria.h"

#include "compat_port.h"
#include "sync_internal.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char g_temporal[1024];

static errno_t falso_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    snprintf(g_temporal, sizeof(g_temporal), "%s", ruta);
    if (FALLA(fopen_s))
    {
        *f = NULL;
        return 0;
    }
    return fopen_s(f, ruta, modo);
}

static size_t falso_fwrite(const void *d, size_t tam, size_t n, FILE *f)
{
    return FALLA(fwrite) ? 0 : fwrite(d, tam, n, f);
}

static int falso_fclose_escritura(FILE *f)
{
    int ok = app_fclose_escritura(f);
    return FALLA(fclose) ? 0 : ok;
}

static const unsigned char *falso_column_text(sqlite3_stmt *stmt, int col)
{
    return FALLA(column_text) ? NULL : sqlite3_column_text(stmt, col);
}

#define fopen_s falso_fopen_s
#define fwrite falso_fwrite
#define app_fclose_escritura falso_fclose_escritura
#define sqlite3_column_text falso_column_text
#include "../../sync_http.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef fopen_s
#undef fwrite
#undef app_fclose_escritura
#undef sqlite3_column_text

static const char *g_salida;
static int g_codigo;

static int curl_falso(const char *const argv[], char **salida, int *codigo)
{
    (void)argv;
    *codigo = g_codigo;
    *salida = strdup(g_salida);
    return 1;
}

static int sin_red_y_sin_motivo(const char *metodo, const char *url, const char *token,
                                const char *body, SyncHttp *salida) // NOSONAR: la firma la pide sync_test_http
{
    (void)metodo;
    (void)url;
    (void)token;
    (void)body;
    (void)salida;
    return 0;
}

void setUp(void)
{
    g_falla = NULL;
}

void tearDown(void)
{
    g_falla = NULL;
    sync_test_captura = NULL;
    sync_test_http = NULL;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static int existe(const char *ruta)
{
    FILE *f = NULL;
    if (fopen_s(&f, ruta, "rb") != 0 || !f)
    {
        return 0;
    }
    fclose(f);
    return 1;
}

static void test_sin_direccion_ni_token(void)
{
    TEST_ASSERT_EQUAL_INT(0, caracteres_seguros_url(NULL));
    TEST_ASSERT_EQUAL_INT(0, caracteres_seguros_url(""));
    TEST_ASSERT_EQUAL_INT(0, token_seguro(NULL));
    TEST_ASSERT_EQUAL_INT(0, token_seguro(""));
}

static void test_un_temporal_sin_contenido_queda_vacio(void)
{
    char *ruta = escribir_temporal(NULL);
    TEST_ASSERT_NOT_NULL(ruta);
    size_t largo = 9;
    char *datos = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(datos);
    TEST_ASSERT_EQUAL_size_t(0, largo);
    free(datos);
    liberar_temporal(ruta);
}

/* Un cuerpo cortado se mandaria como completo: el temporal no puede quedar. */
static void test_un_temporal_que_no_se_escribe_se_borra(void)
{
    static const char *const fallos[] = {"fopen_s", "fwrite", "fclose"};
    for (int i = 0; i < 3; i++)
    {
        g_falla = fallos[i];
        g_temporal[0] = '\0';
        TEST_ASSERT_NULL_MESSAGE(escribir_temporal("secreto"), fallos[i]);
        TEST_ASSERT_TRUE(g_temporal[0] != '\0');
        TEST_ASSERT_FALSE_MESSAGE(existe(g_temporal), fallos[i]);
    }
}

static void test_un_encabezado_que_no_entra_no_se_manda_cortado(void)
{
    static char token[SYNC_BUF];
    /* "Authorization: " y el salto de linea son 16 caracteres. */
    memset(token, 'a', SYNC_BUF - 16);
    token[SYNC_BUF - 16] = '\0';
    TEST_ASSERT_NULL(escribir_encabezado_auth(token));
    token[SYNC_BUF - 17] = '\0';
    char *ruta = escribir_encabezado_auth(token);
    TEST_ASSERT_NOT_NULL(ruta);
    liberar_temporal(ruta);
}

static void test_una_respuesta_sin_marca_dice_por_que(void)
{
    static const struct
    {
        int rc;
        const char *error;
    } casos[] = {{0, "Respuesta HTTP invalida"}, {7, "No se pudo conectar al servidor"}};
    for (int i = 0; i < 2; i++)
    {
        SyncHttp r;
        g_salida = "basura";
        g_codigo = casos[i].rc;
        sync_test_captura = curl_falso;
        TEST_ASSERT_EQUAL_INT(0, sync_http_request("GET", "http://127.0.0.1", NULL, NULL, &r));
        TEST_ASSERT_EQUAL_STRING(casos[i].error, r.error);
        sync_http_free(&r);
    }
}

static void test_sin_codigo_http_el_error_es_lo_que_dijo_el_servidor(void)
{
    static const struct
    {
        const char *salida;
        const char *error;
    } casos[] =
    {
        {"\n__MIFUTBOL_STATUS__:000", "No se pudo conectar al servidor"},
        {"cortado\n__MIFUTBOL_STATUS__:000", "cortado"}
    };
    for (int i = 0; i < 2; i++)
    {
        SyncHttp r;
        g_salida = casos[i].salida;
        g_codigo = 0;
        sync_test_captura = curl_falso;
        TEST_ASSERT_EQUAL_INT(1, sync_http_request("GET", "http://127.0.0.1", NULL, NULL, &r));
        TEST_ASSERT_EQUAL_INT(0, r.status);
        TEST_ASSERT_EQUAL_STRING(casos[i].error, r.error);
        sync_http_free(&r);
    }
}

static void test_un_error_de_acceso_sin_donde_anotarlo(void)
{
    char texto[64] = "antes";
    SyncAuthDestino sin_buffer = {.error = NULL, .error_tam = sizeof(texto)};
    SyncAuthDestino sin_lugar = {.error = texto, .error_tam = 0};
    auth_error(NULL, "x");
    auth_error(&sin_buffer, "x");
    auth_error(&sin_lugar, "x");
    auth_error_status(NULL, 401);
    auth_error_status(&sin_buffer, 401);
    auth_error_status(&sin_lugar, 401);
    TEST_ASSERT_EQUAL_STRING("antes", texto);
}

static void test_un_acceso_sin_respuesta(void)
{
    char token[64];
    char usuario[64];
    char error[128] = "";
    SyncAuthDestino d = {token, sizeof(token), usuario, sizeof(usuario), error, sizeof(error)};
    TEST_ASSERT_EQUAL_INT(0, auth_extraer_campos(NULL, &d));
    TEST_ASSERT_EQUAL_STRING("Respuesta de autenticacion invalida", error);
    sync_test_http = sin_red_y_sin_motivo;
    TEST_ASSERT_EQUAL_INT(0, sync_http_auth("http://127.0.0.1", "a@b", "clave", &d));
    TEST_ASSERT_EQUAL_STRING("Error de red", error);
    TEST_ASSERT_EQUAL_STRING("", token);
}

static void test_una_columna_sin_nombre_no_coincide(void)
{
    sqlite3 *base = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(":memory:", &base));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_exec(base, "CREATE TABLE t(c)", NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(1, sync_columna_existe(base, "t", "c"));
    g_falla = "column_text";
    TEST_ASSERT_EQUAL_INT(0, sync_columna_existe(base, "t", "c"));
    sqlite3_close(base);
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_sync_http"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sin_direccion_ni_token);
    RUN_TEST(test_un_temporal_sin_contenido_queda_vacio);
    RUN_TEST(test_un_temporal_que_no_se_escribe_se_borra);
    RUN_TEST(test_un_encabezado_que_no_entra_no_se_manda_cortado);
    RUN_TEST(test_una_respuesta_sin_marca_dice_por_que);
    RUN_TEST(test_sin_codigo_http_el_error_es_lo_que_dijo_el_servidor);
    RUN_TEST(test_un_error_de_acceso_sin_donde_anotarlo);
    RUN_TEST(test_un_acceso_sin_respuesta);
    RUN_TEST(test_una_columna_sin_nombre_no_coincide);
    entorno_cerrar();
    return UNITY_END();
}
