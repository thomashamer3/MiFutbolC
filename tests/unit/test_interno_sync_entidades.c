/* sync_entidades.c por dentro: valores sin dato, registros invalidos, rechazos del
 * servidor y conflictos. Nada sale a la red: sync_test_http hace de servidor. */
#include "helpers/entorno.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "sync.h"
#include "sync_entidades.h"
#include "sync_internal.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../sync_entidades.c" // NOSONAR: es la forma de llegar a sus funciones static

#define BASE "http://127.0.0.1"
#define MARCA "2026-01-02T03:04:05.000Z"
#define MARCA_NUEVA "2099-01-02T03:04:05.000Z"

/* Servidor de mentira: contesta en orden; sin mas respuestas, 200 sin items. */
typedef struct
{
    int status;
    const char *cuerpo;
} Contesta;

static const Contesta *g_guion;
static int g_total;
static int g_pedidos;
static char g_metodos[8][8];
static char g_urls[8][1600];

static int servidor(const char *metodo, const char *url, const char *token, const char *body,
                    SyncHttp *salida)
{
    (void)token;
    (void)body;
    if (g_pedidos < 8)
    {
        snprintf(g_metodos[g_pedidos], sizeof(g_metodos[0]), "%s", metodo);
        snprintf(g_urls[g_pedidos], sizeof(g_urls[0]), "%s", url);
    }
    Contesta c = {200, "{\"items\":[]}"};
    if (g_pedidos < g_total)
    {
        c = g_guion[g_pedidos];
    }
    g_pedidos++;
    if (c.status == 0)
    {
        salida->error = strdup("sin red");
        return 0;
    }
    salida->status = c.status;
    salida->body = c.cuerpo ? strdup(c.cuerpo) : NULL;
    return 1;
}

static void contestar(const Contesta *guion, int total)
{
    g_guion = guion;
    g_total = total;
    g_pedidos = 0;
}

static const SyncConfig *config(void)
{
    static SyncConfig cfg;
    snprintf(cfg.token, sizeof(cfg.token), "tk");
    snprintf(cfg.user_id, sizeof(cfg.user_id), "u1");
    return &cfg;
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    TEST_ASSERT_TRUE(sync_init_db());
    entorno_fijar_descriptores();
    sync_test_http = servidor;
    contestar(NULL, 0);
}

void tearDown(void)
{
    sync_test_http = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_memoria_fallar(0, 0);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static const Entidad *cancha(void)
{
    return entidad_por_nombre("cancha");
}

/* Cancha local recien creada: los disparadores le ponen uuid y la encolan. */
static const char *nueva_cancha(const char *nombre)
{
    static char uuid[4][SYNC_UUID_SIZE];
    static int turno;
    turno = (turno + 1) % 4;
    char *u = uuid[turno];
    char sql[200];
    snprintf(sql, sizeof(sql), "INSERT INTO cancha(nombre) VALUES('%s')", nombre);
    entorno_sql(sql);
    snprintf(sql, sizeof(sql), "SELECT uuid FROM cancha WHERE nombre='%s'", nombre);
    snprintf(u, sizeof(uuid[0]), "%s", entorno_texto(sql));
    return u;
}

static void acordada(const char *uuid, const char *base, const char *remoto_id)
{
    char sql[300];
    aplicando(1);
    snprintf(sql, sizeof(sql),
             "UPDATE cancha SET sync_base='%s', remoto_id='%s', actualizado_en='" MARCA "'"
             " WHERE uuid='%s'", base, remoto_id, uuid);
    entorno_sql(sql);
    aplicando(0);
}

static long long pendientes(const char *uuid, const char *estado)
{
    char sql[300];
    snprintf(sql, sizeof(sql), "SELECT COUNT(*) FROM sync_dirty WHERE uuid='%s' AND estado='%s'",
             uuid, estado);
    return entorno_entero(sql);
}

/* ------------------------------------------------------------- utilidades */

static void test_una_entidad_desconocida_o_sin_nombre(void)
{
    TEST_ASSERT_NULL(entidad_por_nombre(NULL));
    TEST_ASSERT_NULL(entidad_por_nombre("canchas"));
    TEST_ASSERT_EQUAL_STRING("canchas_sync", cancha()->coleccion);
}

static void test_sql_sin_base_o_que_falla(void)
{
    sqlite3 *abierta = db;
    db = NULL;
    int sin_base = sql_param("SELECT 1", 0, NULL, 0);
    int init = sync_entidades_init_db();
    db = abierta;
    TEST_ASSERT_EQUAL_INT(0, sin_base);
    TEST_ASSERT_EQUAL_INT(0, init);
    TEST_ASSERT_EQUAL_INT(1, sql_param("SELECT 1", 0, NULL, 0));
    TEST_ASSERT_EQUAL_INT(1, sql_param("SELECT 1", 0, NULL, 1));
    TEST_ASSERT_EQUAL_INT(1, sql_param("SELECT 1 WHERE 0", 0, NULL, 0));
    TEST_ASSERT_EQUAL_INT(0, sql_param("SELECT 1 WHERE 0", 0, NULL, 1));
    mock_base_fallar(2, 0);
    TEST_ASSERT_EQUAL_INT(0, sql_param("SELECT 1", 0, NULL, 0));
}

static void test_patrones_e_identificadores(void)
{
    char largo[SYNC_UUID_SIZE + 1];
    TEST_ASSERT_EQUAL_INT(0, cumple_patron(NULL, "0"));
    TEST_ASSERT_EQUAL_INT(0, marca_valida("2026-01-02T03:04:05.000"));
    TEST_ASSERT_EQUAL_INT(1, marca_valida(MARCA));
    TEST_ASSERT_EQUAL_INT(0, id_valido(NULL));
    TEST_ASSERT_EQUAL_INT(0, id_valido(""));
    memset(largo, 'a', sizeof(largo));
    largo[SYNC_UUID_SIZE] = '\0';
    TEST_ASSERT_EQUAL_INT(0, id_valido(largo));
    largo[SYNC_UUID_SIZE - 1] = '\0';
    TEST_ASSERT_EQUAL_INT(1, id_valido(largo));
    TEST_ASSERT_EQUAL_INT(0, id_valido("a_b"));
}

static void test_codificar_para_la_url_sin_pasarse(void)
{
    char s[64];
    url_codificar("aZ0-_.~ \"", s, sizeof(s));
    TEST_ASSERT_EQUAL_STRING("aZ0-_.~%20%22", s);
    /* Se deja lugar para un %XX entero y el final. */
    url_codificar("abcdef", s, 8);
    TEST_ASSERT_EQUAL_STRING("abcd", s);
    url_codificar("a b", s, 8);
    TEST_ASSERT_EQUAL_STRING("a%20", s);
}

static void test_el_favorito_se_copia_una_sola_vez(void)
{
    sqlite3 *abierta = db;
    sqlite3 *otra = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(":memory:", &otra));
    db = otra;
    entorno_sql("CREATE TABLE partido(id INTEGER PRIMARY KEY);"
                "CREATE TABLE partido_meta(partido_id INTEGER PRIMARY KEY, favorito INTEGER);"
                "INSERT INTO partido VALUES(1); INSERT INTO partido_meta VALUES(1, 1)");
    mock_base_fallar_sql("SET favorito = COALESCE");
    int falla = migrar_favorito();
    mock_base_fallar_sql(NULL);
    entorno_sql("ALTER TABLE partido DROP COLUMN favorito");
    int bien = migrar_favorito();
    long long copiado = entorno_entero("SELECT favorito FROM partido");
    entorno_sql("UPDATE partido SET favorito = 0");
    int otra_vez = migrar_favorito();
    long long queda = entorno_entero("SELECT favorito FROM partido");
    db = abierta;
    sqlite3_close(otra);
    TEST_ASSERT_EQUAL_INT(0, falla);
    TEST_ASSERT_EQUAL_INT(1, bien);
    TEST_ASSERT_EQUAL_INT(1, copiado);
    TEST_ASSERT_EQUAL_INT(1, otra_vez);
    TEST_ASSERT_EQUAL_INT(0, queda);
}

/* ----------------------------------------------------------------- valores */

static void test_comparar_valores(void)
{
    Valor a = v_int(1);
    Valor b = v_real(1.0);
    Valor c = v_null();
    TEST_ASSERT_EQUAL_INT(0, v_igual(&a, &b));
    TEST_ASSERT_EQUAL_INT(1, v_igual(&c, &c));
}

static void test_tablas_de_valores_sin_dato(void)
{
    TEST_ASSERT_NULL(enum_texto(NULL, 1));
    TEST_ASSERT_NULL(enum_texto(E_RESULTADO, 9));
    TEST_ASSERT_EQUAL_INT(7, enum_codigo(NULL, "victoria", 7));
    TEST_ASSERT_EQUAL_INT(7, enum_codigo(E_RESULTADO, NULL, 7));
    TEST_ASSERT_EQUAL_INT(2, enum_codigo(E_RESULTADO, "empate", 7));
}

static long long mascara(const Campo *c, const char *json)
{
    cJSON *item = cJSON_Parse(json);
    long long m = mascara_parsear(c, item);
    cJSON_Delete(item);
    return m;
}

static void test_una_mascara_ignora_lo_que_no_conoce(void)
{
    const Campo *c = &CAMPOS_CANCHA[7]; /* superficie, base 2000 */
    TEST_ASSERT_EQUAL_STRING("superficie", c->clave);
    TEST_ASSERT_EQUAL_INT64(0, mascara(c, "\"natural\""));
    TEST_ASSERT_EQUAL_INT64(0, mascara(c, "[3, \"arena\"]"));
    /* "otra" y "tierra" son el mismo valor: cuenta una vez. */
    TEST_ASSERT_EQUAL_INT64(4, mascara(c, "[\"otra\", \"tierra\", \"arena\", 1]"));
    TEST_ASSERT_EQUAL_INT64(2003, mascara(c, "[\"natural\", \"sintetico\"]"));
}

static void comprobar_texto(Valor v, const char *esperado)
{
    TEST_ASSERT_EQUAL_INT(SQLITE_TEXT, v.tipo);
    TEST_ASSERT_EQUAL_STRING(esperado, v.s);
    free(v.s);
}

static void test_fechas_sin_hora_o_mal_escritas(void)
{
    comprobar_texto(parsear_fecha_hora(NULL), "");
    comprobar_texto(parsear_fecha_hora("2026-01-02"), "");
    comprobar_texto(parsear_fecha_hora("2026-01-02T10:11"), "2026-01-02 10:11:00");
    comprobar_texto(leer_fecha_local(NULL), "");
    comprobar_texto(leer_fecha_local("2026-01-02 10:1"), "2026-01-02 10:1");
    comprobar_texto(leer_fecha_local("2026-01-02 10:11"), "2026-01-02 10:11:00");

    cJSON *corta = serializar_fecha("2026-01-02");
    TEST_ASSERT_EQUAL_STRING("2026-01-02", corta->valuestring);
    cJSON_Delete(corta);
    cJSON *larga = serializar_fecha("2026-01-02 10:11:12");
    TEST_ASSERT_EQUAL_STRING("2026-01-02T10:11", larga->valuestring);
    cJSON_Delete(larga);
}

static void test_un_entero_negativo_es_sin_dato(void)
{
    const Campo c = NEG("x");
    cJSON *n = cJSON_CreateNumber(-5);
    TEST_ASSERT_EQUAL_INT64(-1, parsear(&c, n, 0).i);
    cJSON_SetNumberValue(n, 0);
    TEST_ASSERT_EQUAL_INT64(0, parsear(&c, n, 0).i);
    cJSON_Delete(n);
    TEST_ASSERT_EQUAL_INT64(-1, parsear(&c, NULL, 0).i);
}

static void test_cada_tipo_sin_dato(void)
{
    static const struct
    {
        TipoCampo tipo;
        int sql;
        long long valor;
    } casos[] =
    {
        {C_ENTERO_NEG, SQLITE_INTEGER, -1}, {C_BOOL, SQLITE_INTEGER, 9},
        {C_ENTERO, SQLITE_INTEGER, 9}, {C_ENUM, SQLITE_INTEGER, 9}, {C_TRI, SQLITE_INTEGER, 0},
        {C_MASCARA, SQLITE_INTEGER, 0}, {C_PESOS, SQLITE_INTEGER, 0}, {C_NUMERO_NULL, SQLITE_NULL, 0},
        {C_ENTERO_NULL, SQLITE_NULL, 0}, {C_RELACION, SQLITE_NULL, 0}, {(TipoCampo)99, SQLITE_NULL, 0}
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        const Campo c = CAMPO("x", "x", casos[i].tipo, 9, NULL);
        Valor v = valor_si_es_nulo(&c);
        TEST_ASSERT_EQUAL_INT((int)casos[i].sql, v.tipo);
        TEST_ASSERT_EQUAL_INT64(casos[i].valor, v.i);
    }
    static const TipoCampo textos[] = {C_TEXTO, C_FORMATO, C_FECHA_HORA};
    for (int i = 0; i < 3; i++)
    {
        const Campo c = CAMPO("x", "x", textos[i], 9, NULL);
        comprobar_texto(valor_si_es_nulo(&c), "");
    }
}

static void test_un_si_o_no_sin_cargar(void)
{
    const Campo c = TRI("x");
    static const char *const esperado[] = {"null", "true", "false"};
    for (int i = 0; i < 3; i++)
    {
        Valor v = v_int(i);
        cJSON *json = serializar_valor(&c, &v);
        char *texto = cJSON_PrintUnformatted(json);
        TEST_ASSERT_EQUAL_STRING(esperado[i], texto);
        free(texto);
        cJSON_Delete(json);
    }
}

static void test_un_tipo_que_no_existe(void)
{
    const Campo c = CAMPO("x", "x", (TipoCampo)99, 9, NULL);
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_NULL, parsear(&c, NULL, 0).tipo);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, "SELECT 5", -1, &stmt, NULL));
    sqlite3_step(stmt);
    Valor leido = leer_local(&c, stmt, 0);
    sqlite3_finalize(stmt);
    TEST_ASSERT_EQUAL_INT(SQLITE_NULL, leido.tipo);
    Valor v = v_int(5);
    cJSON *json = serializar_valor(&c, &v);
    TEST_ASSERT_TRUE(cJSON_IsNull(json));
    cJSON_Delete(json);
}

/* -------------------------------------------------------------- fila local */

static void test_columnas_que_no_entran_no_se_cortan(void)
{
    char sql[16];
    static const Campo dos[] = {TXT("abc"), TXT("de")};
    const Entidad e = {"cancha", "c", dos, 2, NULL, NULL, NULL};
    TEST_ASSERT_EQUAL_INT(1, lista_columnas(&e, "", sql, 8));
    TEST_ASSERT_EQUAL_STRING("abc, de", sql);
    TEST_ASSERT_EQUAL_INT(0, lista_columnas(&e, "", sql, 7));

    static char enorme[SQL_TAM];
    memset(enorme, 'a', sizeof(enorme) - 1);
    const Campo uno[] = {CAMPO(enorme, enorme, C_TEXTO, 0, NULL)};
    const Entidad mala = {"cancha", "c", uno, 1, NULL, NULL, NULL};
    TEST_ASSERT_NULL(serializar_local(&mala, "u", 0));
    TEST_ASSERT_EQUAL_INT(0, escribir_remoto(&mala, NULL, "u", MARCA, NULL, 1));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM cancha"));
}

static void test_un_payload_guardado_que_no_sirve_se_ignora(void)
{
    const char *uuid = nueva_cancha("Norte");
    static const char *const guardados[] = {"[1]", "{}", "roto"};
    for (int i = 0; i < 3; i++)
    {
        char sql[200];
        aplicando(1);
        snprintf(sql, sizeof(sql), "UPDATE cancha SET sync_payload='%s'", guardados[i]);
        entorno_sql(sql);
        aplicando(0);
        char *json = sync_test_serializar("cancha", uuid, 1);
        TEST_ASSERT_NOT_NULL_MESSAGE(json, guardados[i]);
        TEST_ASSERT_EQUAL_CHAR('{', json[0]);
        TEST_ASSERT_NOT_NULL(strstr(json, "\"nombre\":\"Norte\""));
        free(json);
    }
    /* Sin memoria para copiar lo guardado no se devuelve un payload a medias. */
    entorno_sql("UPDATE cancha SET sync_payload='{\"extra\":1}'");
    for (int n = 1; n < 12; n++)
    {
        mock_memoria_fallar(n, 1);
        char *json = sync_test_serializar("cancha", uuid, 1);
        mock_memoria_fallar(0, 0);
        TEST_ASSERT_TRUE(json == NULL || json[0] == '{');
        free(json);
    }
}

static int valido(const char *entidad, const char *json)
{
    cJSON *p = cJSON_Parse(json);
    int r = payload_valido(entidad_por_nombre(entidad), p);
    cJSON_Delete(p);
    return r;
}

static void test_un_payload_sin_lo_obligatorio_no_vale(void)
{
    TEST_ASSERT_EQUAL_INT(0, valido("cancha", "[]"));
    TEST_ASSERT_EQUAL_INT(0, valido("cancha", "{\"nombre\":1}"));
    TEST_ASSERT_EQUAL_INT(1, valido("cancha", "{\"nombre\":\"a\"}"));
    TEST_ASSERT_EQUAL_INT(1, valido("partido", "{\"fecha_hora\":\"2026-01-02T10:11\",\"goles\":0,"
                                    "\"asistencias\":0}"));
    TEST_ASSERT_EQUAL_INT(0, valido("partido", "{\"fecha_hora\":5,\"goles\":0,\"asistencias\":0}"));
    TEST_ASSERT_EQUAL_INT(0, valido("partido", "{\"fecha_hora\":\"ayer\",\"goles\":0,"
                                    "\"asistencias\":0}"));
    TEST_ASSERT_EQUAL_INT(0, valido("partido", "{\"fecha_hora\":\"2026-01-02T10:11\","
                                    "\"goles\":\"0\",\"asistencias\":0}"));
}

static void test_si_no_se_puede_borrar_se_desactiva(void)
{
    const char *uuid = nueva_cancha("Norte");
    Local l;
    TEST_ASSERT_EQUAL_INT(1, buscar_local(cancha(), uuid, &l));
    aplicando(1);
    mock_base_fallar_sql("DELETE FROM cancha");
    int r = borrar_o_desactivar(cancha(), &l, MARCA, NULL);
    mock_base_fallar_sql(NULL);
    aplicando(0);
    TEST_ASSERT_EQUAL_INT(1, r);
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT activa FROM cancha"));
    TEST_ASSERT_EQUAL_STRING(MARCA, entorno_texto("SELECT sync_base FROM cancha"));
}

static void test_un_pendiente_sin_fila_se_descarta(void)
{
    entorno_sql("INSERT INTO sync_dirty(entidad, uuid, operacion, estado, creado_en)"
                " VALUES('cancha', 'fantasma', 'upsert', 'pendiente', 'x')");
    TEST_ASSERT_EQUAL_INT(1, sync_test_aplicar_remoto("cancha",
                          "{\"uuid\":\"fantasma\",\"updated_at_client\":\"" MARCA "\","
                          "\"payload\":{\"nombre\":\"Sur\"}}"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM sync_dirty"));
    TEST_ASSERT_EQUAL_STRING("Sur", entorno_texto("SELECT nombre FROM cancha"));
}

/* ------------------------------------------------------------------ bajada */

static const char *cursor(void)
{
    static char c[128];
    sync_config_get("cursor_canchas_sync", c, sizeof(c));
    return c;
}

static void pagina(const char *items)
{
    char json[600];
    snprintf(json, sizeof(json), "{\"items\":%s}", items);
    TEST_ASSERT_EQUAL_INT(1, sync_test_aplicar_pagina("cancha", json));
}

static void test_el_cursor_solo_avanza_con_una_marca_segura(void)
{
    SyncResultado res = {0};
    TEST_ASSERT_EQUAL_INT(1, aplicar_pagina(cancha(), NULL, &res));
    pagina("[{\"updated\":\"2026\",\"id\":\"a b\"}]");
    pagina("[{\"updated\":\"20\\\"26\",\"id\":\"abc\"}]");
    pagina("[{\"updated\":\"20\\\\26\",\"id\":\"abc\"}]");
    pagina("[{\"id\":\"abc\"}]");
    TEST_ASSERT_EQUAL_STRING("", cursor());
    pagina("[{\"updated\":\"2026\",\"id\":\"abc\"}]");
    TEST_ASSERT_EQUAL_STRING("2026|abc", cursor());
}

static void test_bajar_sin_datos_no_pide_nada(void)
{
    SyncResultado res = {0};
    TEST_ASSERT_EQUAL_INT(0, sync_entidades_bajar(NULL, config(), &res));
    TEST_ASSERT_EQUAL_INT(0, sync_entidades_bajar(BASE, NULL, &res));
    TEST_ASSERT_EQUAL_INT(0, sync_entidades_bajar(BASE, config(), NULL));
    TEST_ASSERT_EQUAL_INT(0, sync_entidades_subir(NULL, config(), &res));
    TEST_ASSERT_EQUAL_INT(0, sync_entidades_subir(BASE, NULL, &res));
    TEST_ASSERT_EQUAL_INT(0, sync_entidades_subir(BASE, config(), NULL));
    sqlite3 *abierta = db;
    db = NULL;
    int baja = sync_entidades_bajar(BASE, config(), &res);
    int sube = sync_entidades_subir(BASE, config(), &res);
    db = abierta;
    TEST_ASSERT_EQUAL_INT(0, baja);
    TEST_ASSERT_EQUAL_INT(0, sube);
    TEST_ASSERT_EQUAL_INT(0, g_pedidos);
}

static int bajar(int status, const char *cuerpo)
{
    static Contesta una;
    una.status = status;
    una.cuerpo = cuerpo;
    contestar(&una, 1);
    SyncResultado res = {0};
    return bajar_coleccion(BASE, config(), cancha(), &res);
}

static void test_respuestas_de_la_bajada(void)
{
    TEST_ASSERT_EQUAL_INT(-2, bajar(401, "{}"));
    TEST_ASSERT_EQUAL_INT(-1, bajar(199, "{\"items\":[]}"));
    TEST_ASSERT_EQUAL_INT(-1, bajar(300, "{\"items\":[]}"));
    TEST_ASSERT_EQUAL_INT(-1, bajar(200, "{\"items\":{}}"));
    TEST_ASSERT_EQUAL_INT(-1, bajar(200, NULL));
    TEST_ASSERT_EQUAL_INT(1, bajar(200, "{\"items\":[]}"));
    TEST_ASSERT_NULL(strstr(g_urls[0], "filter"));
}

static void test_la_bajada_sigue_desde_el_cursor_y_pide_otra_pagina_llena(void)
{
    static char llena[200 * 48 + 32];
    size_t n = (size_t)snprintf(llena, sizeof(llena), "{\"items\":[");
    for (int i = 0; i < PB_PAGINA; i++)
    {
        n += (size_t)snprintf(llena + n, sizeof(llena) - n, "%s{\"updated\":\"T9\",\"id\":\"i%d\"}",
                              i ? "," : "", i);
    }
    snprintf(llena + n, sizeof(llena) - n, "]}");
    TEST_ASSERT_TRUE(sync_config_set("cursor_canchas_sync", "T1|abc"));
    Contesta una = {200, llena};
    contestar(&una, 1);
    SyncResultado res = {0};
    TEST_ASSERT_EQUAL_INT(1, bajar_coleccion(BASE, config(), cancha(), &res));
    TEST_ASSERT_EQUAL_INT(2, g_pedidos);
    TEST_ASSERT_EQUAL_STRING(
        BASE "/api/collections/canchas_sync/records?sort=updated,id&perPage=200&skipTotal=1"
        "&filter=%28updated%20%3E%20%22T1%22%20%7C%7C%20%28updated%20%3D%20%22T1%22%20"
        "%26%26%20id%20%3E%20%22abc%22%29%29", g_urls[0]);
    TEST_ASSERT_NOT_NULL(strstr(g_urls[1], "%22i199%22"));
    TEST_ASSERT_EQUAL_STRING("T9|i199", cursor());
}

/* ------------------------------------------------------------------ subida */

static SyncResultado g_res;

static int subir(const char *uuid, const Contesta *guion, int total, int reintento)
{
    contestar(guion, total);
    memset(&g_res, 0, sizeof(g_res));
    aplicando(1);
    int rc = subir_uno(BASE, config(), cancha(), uuid, &g_res, reintento);
    aplicando(0);
    return rc;
}

static void test_lo_que_no_hay_que_subir_sale_de_la_cola(void)
{
    const char *sin = nueva_cancha("Sin cancha");
    TEST_ASSERT_EQUAL_INT(1, subir(sin, NULL, 0, 0));
    TEST_ASSERT_EQUAL_INT(0, pendientes(sin, "pendiente"));
    entorno_sql("INSERT INTO sync_dirty(entidad, uuid, operacion, estado, creado_en)"
                " VALUES('cancha', 'a b', 'upsert', 'pendiente', 'x'),"
                " ('cancha', 'nadie', 'upsert', 'pendiente', 'x')");
    TEST_ASSERT_EQUAL_INT(1, subir("a b", NULL, 0, 0));
    TEST_ASSERT_EQUAL_INT(1, subir("nadie", NULL, 0, 0));
    TEST_ASSERT_EQUAL_INT(0, pendientes("a b", "pendiente") + pendientes("nadie", "pendiente"));
    TEST_ASSERT_EQUAL_INT(0, g_pedidos);
}

static void test_buscar_el_registro_remoto_por_su_id(void)
{
    const char *uuid = nueva_cancha("Norte");
    static const struct
    {
        int status;
        int rc;
    } cortes[] = {{401, -2}, {0, -1}, {500, -1}};
    for (int i = 0; i < 3; i++)
    {
        acordada(uuid, "", "rid1");
        Contesta c = {cortes[i].status, "{}"};
        TEST_ASSERT_EQUAL_INT(cortes[i].rc, subir(uuid, &c, 1, 0));
        TEST_ASSERT_EQUAL_INT(1, g_pedidos);
        TEST_ASSERT_EQUAL_STRING(BASE "/api/collections/canchas_sync/records/rid1", g_urls[0]);
    }
    /* No esta (404, o contesta algo que no es un registro): se busca por uuid. */
    static const Contesta sin_registro[] = {{404, "{}"}, {499, "{}"}, {200, "[1]"}};
    for (int i = 0; i < 3; i++)
    {
        acordada(uuid, "", "rid1");
        Contesta guion[] = {sin_registro[i], {401, "{}"}};
        TEST_ASSERT_EQUAL_INT(-2, subir(uuid, guion, 2, 0));
        TEST_ASSERT_NOT_NULL(strstr(g_urls[1], "&filter=uuid%3D%22"));
    }
    TEST_ASSERT_EQUAL_INT(1, pendientes(uuid, "pendiente"));
}

static void test_buscar_el_registro_remoto_por_uuid(void)
{
    const char *uuid = nueva_cancha("Norte");
    acordada(uuid, "vieja", "");
    static const struct
    {
        int status;
        int rc;
    } cortes[] = {{401, -2}, {199, -1}, {300, -1}};
    for (int i = 0; i < 3; i++)
    {
        Contesta c = {cortes[i].status, "{}"};
        TEST_ASSERT_EQUAL_INT(cortes[i].rc, subir(uuid, &c, 1, 0));
        TEST_ASSERT_EQUAL_INT(1, g_pedidos);
    }
    /* No existe: se crea. */
    Contesta guion[] = {{200, "{\"items\":[]}"}, {201, "{\"id\":\"rid2\"}"}};
    TEST_ASSERT_EQUAL_INT(1, subir(uuid, guion, 2, 0));
    TEST_ASSERT_EQUAL_STRING("POST", g_metodos[1]);
    TEST_ASSERT_EQUAL_INT(1, g_res.enviados);
    TEST_ASSERT_EQUAL_STRING("rid2", entorno_texto("SELECT remoto_id FROM cancha"));
    TEST_ASSERT_EQUAL_STRING(MARCA, entorno_texto("SELECT sync_base FROM cancha"));
    TEST_ASSERT_EQUAL_INT(0, pendientes(uuid, "pendiente"));
}

static void test_si_el_servidor_ya_lo_tiene_se_acuerda_sin_subir(void)
{
    const char *uuid = nueva_cancha("Norte");
    acordada(uuid, "vieja", "");
    Contesta c = {200, "{\"items\":[{\"id\":\"rid3\",\"updated_at_client\":\"" MARCA "\","
                  "\"payload\":7}]}"
                 };
    TEST_ASSERT_EQUAL_INT(1, subir(uuid, &c, 1, 0));
    TEST_ASSERT_EQUAL_INT(1, g_pedidos);
    TEST_ASSERT_EQUAL_STRING(MARCA, entorno_texto("SELECT sync_base FROM cancha"));
    TEST_ASSERT_EQUAL_STRING("{}", entorno_texto("SELECT sync_payload FROM cancha"));
    TEST_ASSERT_EQUAL_STRING("rid3", entorno_texto("SELECT remoto_id FROM cancha"));
}

static void test_un_borrado_que_el_servidor_ya_tiene_quita_la_lapida(void)
{
    const char *uuid = nueva_cancha("Norte");
    acordada(uuid, "vieja", "");
    entorno_sql("DELETE FROM cancha");
    char cuerpo[300];
    snprintf(cuerpo, sizeof(cuerpo), "{\"items\":[{\"updated_at_client\":\"%s\"}]}",
             entorno_texto("SELECT creado_en FROM sync_tombstones"));
    Contesta c = {200, cuerpo};
    TEST_ASSERT_EQUAL_INT(1, subir(uuid, &c, 1, 0));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM sync_tombstones"));
    TEST_ASSERT_EQUAL_INT(0, pendientes(uuid, "pendiente"));
}

static void test_un_registro_sin_marca_se_pisa(void)
{
    const char *uuid = nueva_cancha("Norte");
    Contesta guion[] = {{200, "{\"items\":[{\"id\":\"rid4\"}]}"}, {200, "{}"}};
    TEST_ASSERT_EQUAL_INT(1, subir(uuid, guion, 2, 1));
    TEST_ASSERT_EQUAL_INT(2, g_pedidos);
    TEST_ASSERT_EQUAL_STRING("PATCH", g_metodos[1]);
    TEST_ASSERT_EQUAL_INT(1, g_res.enviados);
}

static void test_un_patch_que_ya_no_encuentra_el_registro_lo_crea(void)
{
    const char *uuid = nueva_cancha("Norte");
    Contesta guion[] = {{200, "{\"items\":[{\"id\":\"rid4\"}]}"}, {404, "{}"}, {200, "{}"}};
    TEST_ASSERT_EQUAL_INT(1, subir(uuid, guion, 3, 1));
    TEST_ASSERT_EQUAL_STRING("POST", g_metodos[2]);
    TEST_ASSERT_EQUAL_STRING(BASE "/api/collections/canchas_sync/records", g_urls[2]);
    TEST_ASSERT_EQUAL_INT(1, g_res.enviados);
}

static void test_rechazos_de_la_subida(void)
{
    const char *uuid = nueva_cancha("Norte");
    static const struct
    {
        int status;
        int rc;
    } cortes[] = {{401, -2}, {0, -1}, {500, -1}};
    for (int i = 0; i < 3; i++)
    {
        Contesta c = {cortes[i].status, "{}"};
        TEST_ASSERT_EQUAL_INT(cortes[i].rc, subir(uuid, &c, 1, 0));
        TEST_ASSERT_EQUAL_INT(0, g_res.errores);
        TEST_ASSERT_EQUAL_INT(1, pendientes(uuid, "pendiente"));
    }
    static const int malos[] = {199, 300, 400, 499};
    for (int i = 0; i < 4; i++)
    {
        Contesta c = {malos[i], "{\"message\":\"no\"}"};
        TEST_ASSERT_EQUAL_INT(1, subir(uuid, &c, 1, 0));
        TEST_ASSERT_EQUAL_INT(1, g_res.errores);
        TEST_ASSERT_EQUAL_INT(0, g_res.enviados);
        TEST_ASSERT_EQUAL_INT(1, pendientes(uuid, "error"));
    }
    TEST_ASSERT_EQUAL_STRING("HTTP 499 no", entorno_texto("SELECT ultimo_error FROM sync_dirty"));
}

static void test_un_duplicado_se_repite_una_sola_vez(void)
{
    const char *uuid = nueva_cancha("Norte");
    const char *repetido = "{\"data\":{\"code\":\"validation_not_unique\"}}";
    Contesta guion[] = {{400, repetido}, {200, "{\"items\":[]}"}, {400, repetido}};
    TEST_ASSERT_EQUAL_INT(1, subir(uuid, guion, 3, 0));
    TEST_ASSERT_EQUAL_INT(3, g_pedidos);
    TEST_ASSERT_EQUAL_INT(1, g_res.errores);
    TEST_ASSERT_EQUAL_INT(1, pendientes(uuid, "error"));
    /* Solo un 400 se repite; y un PATCH nunca. */
    Contesta otro = {409, repetido};
    TEST_ASSERT_EQUAL_INT(1, subir(uuid, &otro, 1, 0));
    TEST_ASSERT_EQUAL_INT(1, g_pedidos);
    Contesta patch[] = {{200, "{\"items\":[{\"id\":\"rid4\"}]}"}, {400, repetido}};
    TEST_ASSERT_EQUAL_INT(1, subir(uuid, patch, 2, 1));
    TEST_ASSERT_EQUAL_INT(2, g_pedidos);
}

static void test_una_fila_que_no_se_puede_leer_queda_con_error(void)
{
    const char *uuid = nueva_cancha("Norte");
    mock_base_fallar_sql("sync_payload FROM cancha");
    TEST_ASSERT_EQUAL_INT(1, subir(uuid, NULL, 0, 0));
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, g_pedidos);
    TEST_ASSERT_EQUAL_INT(1, g_res.errores);
    TEST_ASSERT_EQUAL_STRING("No se pudo leer la fila local",
                             entorno_texto("SELECT ultimo_error FROM sync_dirty"));
}

static void test_la_lista_de_uuids_no_desborda(void)
{
    char (*lista)[SYNC_UUID_SIZE] = NULL;
    size_t cap = 0;
    TEST_ASSERT_EQUAL_INT(1, ampliar_uuids(&lista, &cap));
    TEST_ASSERT_EQUAL_size_t(32, cap);
    TEST_ASSERT_EQUAL_INT(1, ampliar_uuids(&lista, &cap));
    TEST_ASSERT_EQUAL_size_t(64, cap);
    void *antes = lista;
    cap = SIZE_MAX; /* no se puede duplicar */
    TEST_ASSERT_EQUAL_INT(0, ampliar_uuids(&lista, &cap));
    cap = SIZE_MAX / SYNC_UUID_SIZE; /* se duplica, pero los bytes no entran */
    TEST_ASSERT_EQUAL_INT(0, ampliar_uuids(&lista, &cap));
    TEST_ASSERT_EQUAL_PTR(antes, lista);
    free(lista);
}

/* -------------------------------------------------------------- conflictos */

#define REMOTO "{\"uuid\":\"%s\",\"updated_at_client\":\"" MARCA_NUEVA "\"," \
    "\"payload\":{\"nombre\":\"Suya\"}}"

static void test_resolver_sin_los_datos_no_toca_nada(void)
{
    const char *uuid = nueva_cancha("Mia");
    char remoto[300];
    snprintf(remoto, sizeof(remoto), REMOTO, uuid);
    TEST_ASSERT_EQUAL_INT(0, sync_entidades_resolver("otra", uuid, remoto, 0));
    TEST_ASSERT_EQUAL_INT(0, sync_entidades_resolver("cancha", NULL, remoto, 0));
    TEST_ASSERT_EQUAL_INT(0, sync_entidades_resolver("cancha", uuid, NULL, 0));
    TEST_ASSERT_EQUAL_INT(0, sync_entidades_resolver("cancha", uuid, "{}", 0));
    TEST_ASSERT_EQUAL_STRING("Mia", entorno_texto("SELECT nombre FROM cancha"));
    TEST_ASSERT_EQUAL_INT(1, pendientes(uuid, "pendiente"));
}

static void test_conservar_lo_local_informa_si_no_se_pudo_guardar(void)
{
    const char *uuid = nueva_cancha("Mia");
    char remoto[300];
    snprintf(remoto, sizeof(remoto), REMOTO, uuid);
    static const char *const fallos[] = {"UPDATE cancha SET sync_base", "UPDATE sync_tombstones",
                                         "UPDATE sync_dirty SET estado = 'pendiente'"
                                        };
    for (int i = 0; i < 3; i++)
    {
        mock_base_fallar_sql(fallos[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, sync_entidades_resolver("cancha", uuid, remoto, 1),
                                      fallos[i]);
        mock_base_fallar_sql(NULL);
    }
    TEST_ASSERT_EQUAL_INT(1, sync_entidades_resolver("cancha", uuid, remoto, 1));
    TEST_ASSERT_EQUAL_STRING(MARCA_NUEVA, entorno_texto("SELECT sync_base FROM cancha"));
    TEST_ASSERT_EQUAL_STRING("Mia", entorno_texto("SELECT nombre FROM cancha"));
}

static void test_los_ganchos_de_prueba_sin_datos(void)
{
    const char *bueno = "{\"uuid\":\"u1\",\"updated_at_client\":\"" MARCA "\","
                        "\"payload\":{\"nombre\":\"x\"}}";
    TEST_ASSERT_EQUAL_INT(-1, sync_test_aplicar_remoto("otra", bueno));
    TEST_ASSERT_EQUAL_INT(-1, sync_test_aplicar_remoto("cancha", NULL));
    TEST_ASSERT_EQUAL_INT(-1, sync_test_aplicar_remoto("cancha", "roto"));
    TEST_ASSERT_EQUAL_INT(0, sync_test_aplicar_pagina("otra", "{\"items\":[]}"));
    TEST_ASSERT_EQUAL_INT(0, sync_test_aplicar_pagina("cancha", NULL));
    TEST_ASSERT_EQUAL_INT(0, sync_test_aplicar_pagina("cancha", "{\"items\":1}"));
    TEST_ASSERT_NULL(sync_test_serializar("otra", "u1", 0));
    TEST_ASSERT_NULL(sync_test_serializar("cancha", NULL, 0));
    TEST_ASSERT_NULL(sync_test_serializar("cancha", "nadie", 0));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM cancha"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_sync_entidades"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_una_entidad_desconocida_o_sin_nombre);
    RUN_TEST(test_sql_sin_base_o_que_falla);
    RUN_TEST(test_patrones_e_identificadores);
    RUN_TEST(test_codificar_para_la_url_sin_pasarse);
    RUN_TEST(test_el_favorito_se_copia_una_sola_vez);
    RUN_TEST(test_comparar_valores);
    RUN_TEST(test_tablas_de_valores_sin_dato);
    RUN_TEST(test_una_mascara_ignora_lo_que_no_conoce);
    RUN_TEST(test_fechas_sin_hora_o_mal_escritas);
    RUN_TEST(test_un_entero_negativo_es_sin_dato);
    RUN_TEST(test_cada_tipo_sin_dato);
    RUN_TEST(test_un_si_o_no_sin_cargar);
    RUN_TEST(test_un_tipo_que_no_existe);
    RUN_TEST(test_columnas_que_no_entran_no_se_cortan);
    RUN_TEST(test_un_payload_guardado_que_no_sirve_se_ignora);
    RUN_TEST(test_un_payload_sin_lo_obligatorio_no_vale);
    RUN_TEST(test_si_no_se_puede_borrar_se_desactiva);
    RUN_TEST(test_un_pendiente_sin_fila_se_descarta);
    RUN_TEST(test_el_cursor_solo_avanza_con_una_marca_segura);
    RUN_TEST(test_bajar_sin_datos_no_pide_nada);
    RUN_TEST(test_respuestas_de_la_bajada);
    RUN_TEST(test_la_bajada_sigue_desde_el_cursor_y_pide_otra_pagina_llena);
    RUN_TEST(test_lo_que_no_hay_que_subir_sale_de_la_cola);
    RUN_TEST(test_buscar_el_registro_remoto_por_su_id);
    RUN_TEST(test_buscar_el_registro_remoto_por_uuid);
    RUN_TEST(test_si_el_servidor_ya_lo_tiene_se_acuerda_sin_subir);
    RUN_TEST(test_un_borrado_que_el_servidor_ya_tiene_quita_la_lapida);
    RUN_TEST(test_un_registro_sin_marca_se_pisa);
    RUN_TEST(test_un_patch_que_ya_no_encuentra_el_registro_lo_crea);
    RUN_TEST(test_rechazos_de_la_subida);
    RUN_TEST(test_un_duplicado_se_repite_una_sola_vez);
    RUN_TEST(test_una_fila_que_no_se_puede_leer_queda_con_error);
    RUN_TEST(test_la_lista_de_uuids_no_desborda);
    RUN_TEST(test_resolver_sin_los_datos_no_toca_nada);
    RUN_TEST(test_conservar_lo_local_informa_si_no_se_pudo_guardar);
    RUN_TEST(test_los_ganchos_de_prueba_sin_datos);
    entorno_cerrar();
    return UNITY_END();
}
