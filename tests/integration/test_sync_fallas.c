/*
 * La sincronizacion cuando algo sale mal: servidor que rechaza, respuestas rotas,
 * curl que no arranca y base ocupada. Nada sale a la red: sync_test_captura
 * reemplaza a curl.
 */
#include "helpers/entorno.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"
#include "sync.h"
#include "sync_internal.h"
#include "utils.h"
#ifdef _WIN32
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define URL "http://127.0.0.1"

/* Lo que contesta el curl de mentira. */
static const char *g_respuesta;
static int g_codigo;
static int g_llamadas;
static char g_url[1024];
static int g_con_token;
static int g_con_cuerpo;

static int curl_falso(const char *const argv[], char **salida, int *codigo)
{
    g_llamadas++;
    g_con_token = 0;
    g_con_cuerpo = 0;
    int n = 0;
    for (; argv[n]; n++)
    {
        g_con_cuerpo |= strcmp(argv[n], "--data-binary") == 0;
        g_con_token |= argv[n][0] == '-' && argv[n][1] == 'H' && strchr(argv[n + 1], '@') != NULL;
    }
    snprintf(g_url, sizeof(g_url), "%s", argv[n - 1]);
    *codigo = g_codigo;
    *salida = strdup(g_respuesta);
    return 1;
}

static int curl_no_arranca([[maybe_unused]] const char *const argv[], [[maybe_unused]] char **salida,
                           [[maybe_unused]] int *codigo)
{
    g_llamadas++;
    return 0;
}

static void contestar(const char *respuesta, int codigo)
{
    g_respuesta = respuesta;
    g_codigo = codigo;
    g_llamadas = 0;
    sync_test_captura = curl_falso;
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    TEST_ASSERT_TRUE(sync_init_db());
}

void tearDown(void)
{
    sync_test_captura = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_memoria_fallar(0, 0);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* --------------------------------------------------------------------- HTTP */

/* Pide y comprueba que no se llego a llamar a curl y cual es el motivo. */
static void comprobar_rechazo(const char *metodo, const char *url, const char *token,
                              const char *error)
{
    SyncHttp r;
    contestar("{}\n__MIFUTBOL_STATUS__:200", 0);
    TEST_ASSERT_EQUAL_INT(0, sync_http_request(metodo, url, token, NULL, &r));
    TEST_ASSERT_EQUAL_INT(0, g_llamadas);
    TEST_ASSERT_EQUAL_STRING(error, r.error);
    TEST_ASSERT_NULL(r.body);
    sync_http_free(&r);
    TEST_ASSERT_NULL(r.error);
}

static void test_no_se_pide_una_direccion_o_un_token_peligrosos(void)
{
    static const char *const urls[] = {NULL, "", "ftp://x", "http://a\"b", "http://a\\b", "http://a\nb", // NOSONAR: la prueba no sale a la red
        "http://a\x7f", "http://a\x1f"}; // NOSONAR: la prueba no sale a la red
    for (size_t i = 0; i < sizeof(urls) / sizeof(urls[0]); i++)
    {
        comprobar_rechazo("GET", urls[i], NULL, "URL de servidor invalida");
    }
    comprobar_rechazo(NULL, URL, NULL, "URL de servidor invalida");
    static const char *const tokens[] = {"a b", "a\"b", "a\nb", "a:b", "a%b"};
    for (size_t i = 0; i < sizeof(tokens) / sizeof(tokens[0]); i++)
    {
        comprobar_rechazo("GET", URL, tokens[i], "Token de sesion invalido");
    }
    TEST_ASSERT_EQUAL_INT(0, sync_http_request("GET", URL, NULL, NULL, NULL));
    sync_http_free(NULL);
}

static void test_se_acepta_cada_signo_de_un_token(void)
{
    SyncHttp r;
    contestar("\n__MIFUTBOL_STATUS__:204", 0);
    /* 0x20 es el primer caracter que la direccion admite. */
    TEST_ASSERT_EQUAL_INT(1, sync_http_request("GET", URL "/a b", "aZ09.-_~+/=", "", &r));
    TEST_ASSERT_EQUAL_INT(1, g_llamadas);
    TEST_ASSERT_TRUE(g_con_token);
    TEST_ASSERT_FALSE(g_con_cuerpo);
    TEST_ASSERT_EQUAL_STRING(URL "/a b", g_url);
    TEST_ASSERT_EQUAL_INT(204, r.status);
    TEST_ASSERT_EQUAL_STRING("", r.body);
    TEST_ASSERT_NULL(r.error);
    sync_http_free(&r);

    TEST_ASSERT_EQUAL_INT(1, sync_http_request("GET", URL, "", NULL, &r));
    TEST_ASSERT_FALSE(g_con_token);
    sync_http_free(&r);
}

static void test_respuestas_de_curl(void)
{
    SyncHttp r;
    contestar("{\"a\":1}\r\n\n__MIFUTBOL_STATUS__:500", 0);
    TEST_ASSERT_EQUAL_INT(1, sync_http_request("GET", URL, NULL, NULL, &r));
    TEST_ASSERT_EQUAL_INT(500, r.status);
    TEST_ASSERT_EQUAL_STRING("{\"a\":1}", r.body);
    TEST_ASSERT_NULL(r.error);
    sync_http_free(&r);

    /* Estado 0: curl no llego a hablar con el servidor. */
    contestar("curl: (7) sin conexion\n__MIFUTBOL_STATUS__:000", 7);
    TEST_ASSERT_EQUAL_INT(1, sync_http_request("GET", URL, NULL, NULL, &r));
    TEST_ASSERT_EQUAL_INT(0, r.status);
    TEST_ASSERT_EQUAL_STRING("curl: (7) sin conexion", r.error);
    sync_http_free(&r);

    contestar("\n__MIFUTBOL_STATUS__:000", 7);
    TEST_ASSERT_EQUAL_INT(1, sync_http_request("GET", URL, NULL, NULL, &r));
    TEST_ASSERT_EQUAL_STRING("No se pudo conectar al servidor", r.error);
    sync_http_free(&r);

    contestar("sin marca", 0);
    TEST_ASSERT_EQUAL_INT(0, sync_http_request("GET", URL, NULL, NULL, &r));
    TEST_ASSERT_EQUAL_STRING("Respuesta HTTP invalida", r.error);
    sync_http_free(&r);

    contestar("sin marca", 6);
    TEST_ASSERT_EQUAL_INT(0, sync_http_request("GET", URL, NULL, NULL, &r));
    TEST_ASSERT_EQUAL_STRING("No se pudo conectar al servidor", r.error);
    sync_http_free(&r);

    sync_test_captura = curl_no_arranca;
    TEST_ASSERT_EQUAL_INT(0, sync_http_request("GET", URL, NULL, NULL, &r));
    TEST_ASSERT_EQUAL_STRING("No se pudo ejecutar curl", r.error);
    sync_http_free(&r);
}

/* Sin donde escribir los archivos privados no se manda nada. */
static void test_sin_carpeta_temporal_no_se_pide(void)
{
    SyncHttp r;
    contestar("{}\n__MIFUTBOL_STATUS__:200", 0);
    char largo[9000];
    memset(largo, 'a', sizeof(largo) - 1);
    largo[sizeof(largo) - 1] = '\0';
    TEST_ASSERT_EQUAL_INT(0, sync_http_request("GET", URL, largo, NULL, &r));
    TEST_ASSERT_EQUAL_STRING("No se pudo preparar el token de sesion", r.error);
    sync_http_free(&r);
#ifdef _WIN32
    char tmp[MAX_PATH] = "";
    GetEnvironmentVariableA("TMP", tmp, sizeof(tmp));
    SetEnvironmentVariableA("TMP", "C:\\no_existe_mifutbolc");
    int ok_token = sync_http_request("GET", URL, "tok", NULL, &r);
    char error_token[80];
    snprintf(error_token, sizeof(error_token), "%s", r.error ? r.error : "");
    sync_http_free(&r);
    int ok_cuerpo = sync_http_request("POST", URL, NULL, "{}", &r);
    SetEnvironmentVariableA("TMP", tmp);
    TEST_ASSERT_EQUAL_INT(0, ok_token);
    TEST_ASSERT_EQUAL_STRING("No se pudo preparar el token de sesion", error_token);
    TEST_ASSERT_EQUAL_INT(0, ok_cuerpo);
    TEST_ASSERT_EQUAL_STRING("No se pudo preparar el cuerpo HTTP", r.error);
    sync_http_free(&r);
#endif
    TEST_ASSERT_EQUAL_INT(0, g_llamadas);
}

/* --------------------------------------------------------- Inicio de sesion */

typedef struct
{
    char token[32];
    char usuario[32];
    char error[96];
    SyncAuthDestino destino;
} Sesion;

static int entrar(Sesion *s)
{
    snprintf(s->token, sizeof(s->token), "viejo");
    snprintf(s->usuario, sizeof(s->usuario), "viejo");
    s->error[0] = '\0';
    s->destino = (SyncAuthDestino){s->token, sizeof(s->token), s->usuario, sizeof(s->usuario),
                                   s->error, sizeof(s->error)};
    return sync_http_auth(URL, "a@b.c", "clave", &s->destino);
}

static void test_inicio_de_sesion(void)
{
    Sesion s;
    contestar("{\"token\":\"tok\",\"record\":{\"id\":\"u1\"}}\n__MIFUTBOL_STATUS__:200", 0);
    TEST_ASSERT_EQUAL_INT(1, entrar(&s));
    TEST_ASSERT_EQUAL_STRING("tok", s.token);
    TEST_ASSERT_EQUAL_STRING("u1", s.usuario);
    TEST_ASSERT_EQUAL_STRING("", s.error);
    TEST_ASSERT_EQUAL_STRING(URL "/api/collections/users/auth-with-password", g_url);
    TEST_ASSERT_TRUE(g_con_cuerpo);
}

static void test_inicio_de_sesion_rechazado(void)
{
    static const struct
    {
        const char *respuesta;
        const char *error;
    } casos[] =
    {
        {"{}\n__MIFUTBOL_STATUS__:400", "Correo o contrasena incorrectos"},
        {"{}\n__MIFUTBOL_STATUS__:401", "Correo o contrasena incorrectos"},
        {"{}\n__MIFUTBOL_STATUS__:199", "El servidor rechazo el inicio de sesion (199)"},
        {"{}\n__MIFUTBOL_STATUS__:300", "El servidor rechazo el inicio de sesion (300)"},
        {"no es json\n__MIFUTBOL_STATUS__:200", "Respuesta de autenticacion invalida"},
        {"{\"record\":{\"id\":\"u1\"}}\n__MIFUTBOL_STATUS__:200",
         "El servidor no devolvio token/usuario"},
        {"{\"token\":\"tok\"}\n__MIFUTBOL_STATUS__:200", "El servidor no devolvio token/usuario"},
        {"{\"token\":\"tok\",\"record\":{\"id\":7}}\n__MIFUTBOL_STATUS__:200",
         "El servidor no devolvio token/usuario"},
        {"sin marca", "Respuesta HTTP invalida"},
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        Sesion s;
        contestar(casos[i].respuesta, 0);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, entrar(&s), casos[i].respuesta);
        TEST_ASSERT_EQUAL_STRING(casos[i].error, s.error);
        TEST_ASSERT_EQUAL_STRING("", s.token);
        TEST_ASSERT_EQUAL_STRING("", s.usuario);

        /* Sin donde escribir el motivo tampoco entra. */
        s.destino.error_tam = 0;
        TEST_ASSERT_EQUAL_INT(0, sync_http_auth(URL, "a", "b", &s.destino));
        s.destino.error = NULL;
        TEST_ASSERT_EQUAL_INT(0, sync_http_auth(URL, "a", "b", &s.destino));
    }
}

static void test_inicio_de_sesion_sin_datos(void)
{
    char token[8] = "x";
    char usuario[8] = "x";
    SyncAuthDestino d = {token, sizeof(token), usuario, sizeof(usuario), NULL, 0};
    contestar("{}\n__MIFUTBOL_STATUS__:200", 0);
    TEST_ASSERT_EQUAL_INT(0, sync_http_auth(NULL, "a", "b", &d));
    TEST_ASSERT_EQUAL_INT(0, sync_http_auth(URL, NULL, "b", &d));
    TEST_ASSERT_EQUAL_INT(0, sync_http_auth(URL, "a", NULL, &d));
    TEST_ASSERT_EQUAL_INT(0, sync_http_auth(URL, "a", "b", NULL));
    TEST_ASSERT_EQUAL_STRING("x", token);
    d.token = NULL;
    TEST_ASSERT_EQUAL_INT(0, sync_http_auth(URL, "a", "b", &d));
    d.token = token;
    d.user_id = NULL;
    TEST_ASSERT_EQUAL_INT(0, sync_http_auth(URL, "a", "b", &d));
    TEST_ASSERT_EQUAL_INT(0, g_llamadas);
}

static void test_inicio_de_sesion_sin_memoria(void)
{
    Sesion s;
    contestar("{}\n__MIFUTBOL_STATUS__:200", 0);
    mock_memoria_fallar(1, 1);
    int ok = entrar(&s);
    mock_memoria_fallar(0, 0);
    TEST_ASSERT_EQUAL_INT(0, ok);
    TEST_ASSERT_EQUAL_INT(0, g_llamadas);
}

/* ------------------------------------------------------------------ Textos */

static void test_textos(void)
{
    char texto[16] = "a b \r\n ";
    sync_recortar(texto);
    TEST_ASSERT_EQUAL_STRING("a b", texto);
    snprintf(texto, sizeof(texto), " \n");
    sync_recortar(texto);
    TEST_ASSERT_EQUAL_STRING("", texto);
    sync_recortar(NULL);

    sync_texto_copiar(texto, 4, "abcdef");
    TEST_ASSERT_EQUAL_STRING("abc", texto);
    sync_texto_copiar(texto, 0, "zzz");
    TEST_ASSERT_EQUAL_STRING("abc", texto);
    sync_texto_copiar(NULL, 4, "zzz");
    sync_texto_copiar(texto, sizeof(texto), NULL);
    TEST_ASSERT_EQUAL_STRING("", texto);

    TEST_ASSERT_NULL(sync_json_imprimir(NULL));
    TEST_ASSERT_NULL(sync_json_texto(NULL, "a"));
    cJSON *obj = cJSON_Parse("{\"a\":\"b\",\"n\":1}");
    TEST_ASSERT_NULL(sync_json_texto(obj, NULL));
    TEST_ASSERT_NULL(sync_json_texto(obj, "n"));
    TEST_ASSERT_EQUAL_STRING("b", sync_json_texto(obj, "a"));
    cJSON_Delete(obj);
}

/* -------------------------------------------------------------------- Cola */

static void encolar(const char *uuid, const char *estado)
{
    char sql[300];
    snprintf(sql, sizeof(sql), "INSERT INTO sync_dirty(entidad, uuid, estado, creado_en) "
             "VALUES('cancha', %s, '%s', '2024-01-02')", uuid, estado);
    entorno_sql(sql);
}

static void test_cola(void)
{
    SyncDirty d;
    TEST_ASSERT_EQUAL_INT(0, sync_queue_next(&d));
    TEST_ASSERT_EQUAL_INT(0, sync_queue_next(NULL));
    TEST_ASSERT_EQUAL_INT(0, sync_queue_count_pending());

    encolar("'u1'", "pendiente");
    encolar("'u2'", "pendiente");
    TEST_ASSERT_EQUAL_INT(2, sync_queue_count_pending());
    TEST_ASSERT_EQUAL_INT(1, sync_queue_next(&d));
    TEST_ASSERT_EQUAL_INT((int)entorno_entero("SELECT id FROM sync_dirty WHERE uuid = 'u1'"), d.id);
    TEST_ASSERT_EQUAL_STRING("u1", d.uuid);
    TEST_ASSERT_EQUAL_STRING("cancha", d.entidad);
    TEST_ASSERT_EQUAL_STRING("upsert", d.operacion);
    TEST_ASSERT_EQUAL_STRING("pendiente", d.estado);
    TEST_ASSERT_EQUAL_STRING("", d.ultimo_error);
    TEST_ASSERT_EQUAL_STRING("2024-01-02", d.creado_en);

    /* Un error se reintenta: sigue en la cola, con su motivo. */
    TEST_ASSERT_EQUAL_INT(1, sync_queue_mark_error("u1", "sin red"));
    TEST_ASSERT_EQUAL_INT(1, sync_queue_next(&d));
    TEST_ASSERT_EQUAL_STRING("error", d.estado);
    TEST_ASSERT_EQUAL_STRING("sin red", d.ultimo_error);
    TEST_ASSERT_EQUAL_INT(1, sync_queue_mark_error("u2", NULL));
    TEST_ASSERT_EQUAL_STRING("Error de sincronizacion",
                             entorno_texto("SELECT ultimo_error FROM sync_dirty WHERE uuid = 'u2'"));
    TEST_ASSERT_EQUAL_INT(2, sync_queue_count_pending());

    TEST_ASSERT_EQUAL_INT(1, sync_queue_mark_conflict("u1"));
    TEST_ASSERT_EQUAL_INT(1, sync_queue_count_pending());
    TEST_ASSERT_EQUAL_INT(1, sync_queue_mark_done("u2"));
    TEST_ASSERT_EQUAL_INT(0, sync_queue_next(&d));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM sync_dirty"));

    encolar("NULL", "pendiente");
    encolar("' '", "pendiente");
    TEST_ASSERT_EQUAL_INT(1, sync_queue_mark_done(""));
    TEST_ASSERT_EQUAL_STRING("u1", entorno_texto("SELECT group_concat(uuid) FROM sync_dirty"));

    TEST_ASSERT_EQUAL_INT(0, sync_queue_mark_error(NULL, "x"));
    TEST_ASSERT_EQUAL_INT(0, sync_queue_mark_conflict(NULL));
    TEST_ASSERT_EQUAL_INT(0, sync_queue_mark_done(NULL));
}

static void test_conflictos(void)
{
    SyncConflicto c;
    TEST_ASSERT_EQUAL_INT(0, sync_queue_count_conflicts());
    TEST_ASSERT_EQUAL_INT(0, sync_conflict_first(&c));
    TEST_ASSERT_EQUAL_INT(0, sync_conflict_first(NULL));
    entorno_sql("INSERT INTO sync_conflicto(id, entidad, uuid, local_json, remoto_json, creado_en) "
                "VALUES(9, 'botin', 'b', 'L', 'R', ''), (4, 'cancha', 'a', NULL, 'R2', '')");
    TEST_ASSERT_EQUAL_INT(2, sync_queue_count_conflicts());
    TEST_ASSERT_EQUAL_INT(1, sync_conflict_first(&c));
    TEST_ASSERT_EQUAL_INT(4, c.id);
    TEST_ASSERT_EQUAL_STRING("a", c.uuid);
    TEST_ASSERT_EQUAL_STRING("cancha", c.entidad);
    TEST_ASSERT_EQUAL_STRING("", c.local_json);
    TEST_ASSERT_EQUAL_STRING("R2", c.remoto_json);
    sync_conflict_free(&c);
    TEST_ASSERT_NULL(c.local_json);
    TEST_ASSERT_NULL(c.remoto_json);
    sync_conflict_free(NULL);
}

static void test_configuracion(void)
{
    SyncConfig cfg;
    SyncConfig leida;
    memset(&cfg, 0, sizeof(cfg));
    snprintf(cfg.url_local, sizeof(cfg.url_local), "l");
    snprintf(cfg.url_remota, sizeof(cfg.url_remota), "r");
    snprintf(cfg.email, sizeof(cfg.email), "e");
    snprintf(cfg.token, sizeof(cfg.token), "t");
    snprintf(cfg.user_id, sizeof(cfg.user_id), "u");
    snprintf(cfg.servidor_activo, sizeof(cfg.servidor_activo), "s");
    snprintf(cfg.ultima_sync, sizeof(cfg.ultima_sync), "f");
    cfg.auto_sync = 5;
    TEST_ASSERT_EQUAL_INT(1, sync_config_save(&cfg));
    TEST_ASSERT_EQUAL_INT(1, sync_config_load(&leida));
    cfg.auto_sync = 1;
    TEST_ASSERT_EQUAL_MEMORY(&cfg, &leida, sizeof(cfg));
    cfg.auto_sync = 0;
    TEST_ASSERT_EQUAL_INT(1, sync_config_save(&cfg));
    TEST_ASSERT_EQUAL_INT(1, sync_config_load(&leida));
    TEST_ASSERT_EQUAL_INT(0, leida.auto_sync);
    TEST_ASSERT_EQUAL_INT(0, sync_config_save(NULL));
    TEST_ASSERT_EQUAL_INT(0, sync_config_load(NULL));

    char valor[8] = "x";
    TEST_ASSERT_EQUAL_INT(1, sync_config_set("k", NULL));
    TEST_ASSERT_EQUAL_INT(1, sync_config_get("k", valor, sizeof(valor)));
    TEST_ASSERT_EQUAL_STRING("", valor);
    valor[0] = 'x';
    TEST_ASSERT_EQUAL_INT(0, sync_config_get("no_esta", valor, sizeof(valor)));
    TEST_ASSERT_EQUAL_STRING("", valor);
    valor[0] = 'x';
    TEST_ASSERT_EQUAL_INT(1, sync_config_get("k", valor, 0));
    TEST_ASSERT_EQUAL_INT('x', valor[0]);
    TEST_ASSERT_EQUAL_INT(0, sync_config_get("k", NULL, 8));
    TEST_ASSERT_EQUAL_INT(0, sync_config_get(NULL, valor, sizeof(valor)));
    TEST_ASSERT_EQUAL_INT(0, sync_config_set(NULL, "v"));
}

#ifdef _WIN32
static void test_el_servidor_se_toma_del_entorno_si_no_hay_otro(void)
{
    char valor[64];
    _putenv("MIFUTBOL_SYNC_URL=http://entorno");
    _putenv("MIFUTBOL_SYNC_EMAIL=yo@entorno");
    TEST_ASSERT_EQUAL_INT(1, sync_init_db());
    TEST_ASSERT_EQUAL_INT(1, sync_config_get("url_local", valor, sizeof(valor)));
    TEST_ASSERT_EQUAL_STRING("http://entorno", valor);
    TEST_ASSERT_EQUAL_INT(1, sync_config_get("email", valor, sizeof(valor)));
    TEST_ASSERT_EQUAL_STRING("yo@entorno", valor);

    /* Lo que el usuario ya eligio manda. */
    sync_config_set("url_local", "http://mio"); // NOSONAR: la prueba no sale a la red
    sync_config_set("email", "yo@mio");
    TEST_ASSERT_EQUAL_INT(1, sync_init_db());
    sync_config_get("url_local", valor, sizeof(valor));
    TEST_ASSERT_EQUAL_STRING("http://mio", valor);
    sync_config_get("email", valor, sizeof(valor));
    TEST_ASSERT_EQUAL_STRING("yo@mio", valor);

    /* Un valor guardado vacio es como no tenerlo. */
    sync_config_set("url_local", "");
    sync_config_set("email", "");
    TEST_ASSERT_EQUAL_INT(1, sync_init_db());
    sync_config_get("url_local", valor, sizeof(valor));
    TEST_ASSERT_EQUAL_STRING("http://entorno", valor);
    sync_config_get("email", valor, sizeof(valor));
    TEST_ASSERT_EQUAL_STRING("yo@entorno", valor);
    _putenv("MIFUTBOL_SYNC_URL=");
    _putenv("MIFUTBOL_SYNC_EMAIL=");
}
#endif

static void test_la_cola_se_compacta_al_abrir(void)
{
    entorno_sql("DROP INDEX IF EXISTS idx_sync_dirty_unico");
    encolar("'u1'", "pendiente");
    encolar("'u1'", "pendiente");
    encolar("'u1'", "error");
    encolar("NULL", "pendiente");
    encolar("'  '", "pendiente");
    TEST_ASSERT_EQUAL_INT(1, sync_init_db());
    TEST_ASSERT_EQUAL_STRING("pendiente,error",
                             entorno_texto("SELECT group_concat(estado) FROM "
                                 "(SELECT estado FROM sync_dirty ORDER BY id)"));

    /* Si algo falla no queda la transaccion abierta (lo mira tearDown). */
    static const char *const pasos[] = {"BEGIN IMMEDIATE", "DELETE FROM sync_dirty WHERE uuid",
        "DELETE FROM sync_dirty WHERE id", "COMMIT"};
    for (size_t i = 0; i < sizeof(pasos) / sizeof(pasos[0]); i++)
    {
        encolar("NULL", "pendiente");
        long long antes = entorno_entero("SELECT COUNT(*) FROM sync_dirty");
        mock_base_fallar_sql(pasos[i]);
        (void)sync_init_db();
        mock_base_fallar_sql(NULL);
        TEST_ASSERT_EQUAL_INT((int)antes, (int)entorno_entero("SELECT COUNT(*) FROM sync_dirty"));
    }
}

/* ------------------------------------------------------------ Base ocupada */

static int marcar_hecho(void) { return sync_queue_mark_done("u1"); }
static int marcar_vacios(void) { return sync_queue_mark_done(""); }
static int marcar_error(void) { return sync_queue_mark_error("u1", "x"); }
static int marcar_conflicto(void) { return sync_queue_mark_conflict("u1"); }
static int guardar_clave(void) { return sync_config_set("k", "v"); }
static int contar_pendientes(void) { return sync_queue_count_pending(); }
static int contar_conflictos(void) { return sync_queue_count_conflicts(); }
static int leer_clave(void) { char v[8]; return sync_config_get("url", v, sizeof(v)); }
static int siguiente(void) { SyncDirty d; return sync_queue_next(&d); }
static int ejecutar_sql(void) { return sync_sql_ejecutar("SELECT 1;", "SYNC"); }
static int agregar_columna(void) { return sync_agregar_columna("sync_dirty", "nueva", "TEXT"); }
static int primer_conflicto(void)
{
    SyncConflicto c;
    int ok = sync_conflict_first(&c);
    if (ok)
    {
        sync_conflict_free(&c);
    }
    return ok;
}

/* Cada operacion avisa que no pudo falle donde falle, y no cambia nada. */
static void test_base_ocupada_en_cada_paso(void)
{
    static int (*const acciones[])(void) = {marcar_hecho, marcar_vacios, marcar_error, marcar_conflicto,
        guardar_clave, contar_pendientes, contar_conflictos, leer_clave, siguiente, ejecutar_sql,
        primer_conflicto, sync_init_db};
    encolar("'u1'", "pendiente");
    sync_config_set("url", "x");
    entorno_sql("INSERT INTO sync_conflicto(uuid, creado_en) VALUES('c', '')");
    for (size_t i = 0; i < sizeof(acciones) / sizeof(acciones[0]); i++)
    {
        char paso[32];
        snprintf(paso, sizeof(paso), "accion %d", (int)i);
        mock_base_fallar(1, 1);
        int ok = acciones[i]();
        mock_base_fallar(0, 0);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, ok, paso);
        if (acciones[i] != &sync_init_db && acciones[i] != &marcar_vacios && acciones[i] != &ejecutar_sql)
        {
            mock_base_fallar(2, 0);
            ok = acciones[i]();
            mock_base_fallar(0, 0);
            TEST_ASSERT_EQUAL_INT_MESSAGE(0, ok, paso);
        }
        TEST_ASSERT_EQUAL_STRING("u1:pendiente",
                                 entorno_texto("SELECT group_concat(uuid || ':' || estado) FROM sync_dirty"));
    }
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM sync_config WHERE clave = 'k'"));
    mock_base_fallar_sql("ALTER TABLE");
    int ok = agregar_columna();
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, ok);
    TEST_ASSERT_EQUAL_INT(1, agregar_columna());
    TEST_ASSERT_EQUAL_INT(1, agregar_columna());
    TEST_ASSERT_EQUAL_INT(1, sync_columna_existe(db, "sync_dirty", "nueva"));
}

/* Falta una tabla o una columna de apoyo: la sincronizacion no arranca a medias. */
static void test_inicio_falla_en_cada_paso(void)
{
    mock_base_fallar(0, 0);
    TEST_ASSERT_EQUAL_INT(1, sync_init_db());
    long pasos = mock_base_llamadas();
    TEST_ASSERT_GREATER_THAN(5, (int)pasos);
    for (long n = 1; n <= pasos; n++)
    {
        mock_base_fallar(n, 1);
        (void)sync_init_db();
        mock_base_fallar(0, 0);
        TEST_ASSERT_TRUE(entorno_base_integra());
        TEST_ASSERT_EQUAL_INT(1, sync_init_db());
    }
}

static void test_sin_base_abierta(void)
{
    sqlite3 *abierta = db;
    db = NULL;
    SyncDirty d;
    SyncConflicto c;
    char v[8];
    int suma = sync_init_db() + sync_config_get("k", v, sizeof(v)) + sync_config_set("k", "v") +
               sync_queue_next(&d) + sync_queue_mark_done("u") + sync_queue_mark_error("u", "e") +
               sync_queue_mark_conflict("u") + sync_queue_count_pending() + sync_queue_count_conflicts() +
               sync_conflict_first(&c) + sync_sql_ejecutar("SELECT 1;", "SYNC") +
               sync_columna_existe(NULL, "a", "b");
    db = abierta;
    TEST_ASSERT_EQUAL_INT(0, suma);
    TEST_ASSERT_EQUAL_INT(0, sync_sql_ejecutar(NULL, "SYNC"));
    TEST_ASSERT_EQUAL_INT(0, sync_columna_existe(db, NULL, "b"));
    TEST_ASSERT_EQUAL_INT(0, sync_columna_existe(db, "sync_dirty", NULL));
    TEST_ASSERT_EQUAL_INT(0, sync_columna_existe(db, "sync_dirty", "no_esta"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("sync_fallas"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_no_se_pide_una_direccion_o_un_token_peligrosos);
    RUN_TEST(test_se_acepta_cada_signo_de_un_token);
    RUN_TEST(test_respuestas_de_curl);
    RUN_TEST(test_sin_carpeta_temporal_no_se_pide);
    RUN_TEST(test_inicio_de_sesion);
    RUN_TEST(test_inicio_de_sesion_rechazado);
    RUN_TEST(test_inicio_de_sesion_sin_datos);
    RUN_TEST(test_inicio_de_sesion_sin_memoria);
    RUN_TEST(test_textos);
    RUN_TEST(test_cola);
    RUN_TEST(test_conflictos);
    RUN_TEST(test_configuracion);
#ifdef _WIN32
    RUN_TEST(test_el_servidor_se_toma_del_entorno_si_no_hay_otro);
#endif
    RUN_TEST(test_la_cola_se_compacta_al_abrir);
    RUN_TEST(test_base_ocupada_en_cada_paso);
    RUN_TEST(test_inicio_falla_en_cada_paso);
    RUN_TEST(test_sin_base_abierta);
    entorno_cerrar();
    return UNITY_END();
}
