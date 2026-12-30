/* sync.c por dentro: datos invalidos, orden de los servidores, sesion vencida y
 * pantallas. Nada sale a la red: sync_test_http reemplaza al servidor. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "menu.h"
#include "random_utils.h"
#include "sync.h"
#include "sync_entidades.h"
#include "sync_internal.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Lo que devuelve cada llamada a una fase, en orden; despues, 1. */
static int g_fases[4];
static int g_total_fases;
static int g_resoluciones;
static int g_conservo_local;

static int fase_falsa(void)
{
    int fase = g_total_fases;
    g_total_fases++;
    return fase >= 0 && fase < 4 && g_fases[fase] ? g_fases[fase] : 1;
}

static int falso_bajar(const char *base, const SyncConfig *cfg, SyncResultado *res)
{
    (void)base;
    (void)cfg;
    (void)res;
    return fase_falsa();
}

static int falso_subir(const char *base, const SyncConfig *cfg, SyncResultado *res)
{
    (void)base;
    (void)cfg;
    (void)res;
    return fase_falsa();
}

static int falso_resolver(const char *entidad, const char *uuid, const char *remoto,
                          int conservar_local)
{
    (void)entidad;
    (void)uuid;
    (void)remoto;
    g_resoluciones++;
    g_conservo_local = conservar_local;
    return !FALLA(resolver);
}

static int falso_sync_init_db(void)
{
    return FALLA(sync_init_db) ? 0 : sync_init_db();
}

static int falso_enqueue_all(void)
{
    return FALLA(enqueue) ? 0 : sync_queue_enqueue_all();
}

static int falso_leer_contrasena(const char *prompt, char *buf, int tam)
{
    return FALLA(leer_contrasena) ? 0 : leer_contrasena_no_vacia(prompt, buf, tam);
}

#define sync_entidades_bajar falso_bajar
#define sync_entidades_subir falso_subir
#define sync_entidades_resolver falso_resolver
#define sync_init_db falso_sync_init_db
#define leer_contrasena_no_vacia falso_leer_contrasena
#define sync_queue_enqueue_all falso_enqueue_all
#include "../../sync.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef sync_entidades_bajar
#undef sync_entidades_subir
#undef sync_entidades_resolver
#undef sync_init_db
#undef leer_contrasena_no_vacia
#undef sync_queue_enqueue_all

/* Servidor de mentira. */
static int g_status;
static const char *g_cuerpo;
static int g_pedidos;
static char g_urls[8][600];

static int servidor(const char *metodo, const char *url, const char *token, const char *body,
                    SyncHttp *salida)
{
    (void)metodo;
    (void)token;
    (void)body;
    if (g_pedidos < 8)
    {
        snprintf(g_urls[g_pedidos], sizeof(g_urls[0]), "%s", url);
    }
    g_pedidos++;
    if (g_status < 0)
    {
        salida->error = strdup("sin red");
        return 0;
    }
    salida->status = g_status;
    salida->body = g_cuerpo ? strdup(g_cuerpo) : NULL;
    return 1;
}

static int g_res;
static SyncResultado g_resultado;

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static const char *config(const char *clave)
{
    static char valor[1024];
    sync_config_get(clave, valor, sizeof(valor));
    return valor;
}

static void con_sesion(void)
{
    TEST_ASSERT_TRUE(sync_config_set("url_local", "http://127.0.0.1"));
    TEST_ASSERT_TRUE(sync_config_set("token", "viejo"));
    TEST_ASSERT_TRUE(sync_config_set("user_id", "u1"));
}

void setUp(void)
{
    g_falla = NULL;
    random_test_fallar = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    TEST_ASSERT_TRUE(sync_init_db());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
    sync_test_http = servidor;
    g_status = 200;
    g_cuerpo = "{\"token\":\"nuevo\"}";
    g_pedidos = 0;
    memset(g_fases, 0, sizeof(g_fases));
    g_total_fases = 0;
    g_resoluciones = 0;
}

void tearDown(void)
{
    g_falla = NULL;
    random_test_fallar = 0;
    sync_test_http = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_memoria_fallar(0, 0);
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_copiar_un_texto_sin_pasarse(void)
{
    char d[5] = "abcd";
    sync_copiar(NULL, 5, "x");
    sync_copiar(d, 0, "x");
    TEST_ASSERT_EQUAL_STRING("abcd", d);
    sync_copiar(d, sizeof(d), "123456");
    TEST_ASSERT_EQUAL_STRING("1234", d);
    sync_copiar(d, sizeof(d), NULL);
    TEST_ASSERT_EQUAL_STRING("", d);
}

static void test_la_hora_de_la_sincronizacion(void)
{
    char hora[24] = "antes";
    sync_ahora(NULL, sizeof(hora));
    sync_ahora(hora, 0);
    TEST_ASSERT_EQUAL_STRING("antes", hora);
    sync_ahora(hora, sizeof(hora));
    TEST_ASSERT_EQUAL_size_t(19, strlen(hora));
    TEST_ASSERT_EQUAL_CHAR('T', hora[10]);
}

static void comprobar_uuid(const char *u)
{
    TEST_ASSERT_EQUAL_size_t(36, strlen(u));
    TEST_ASSERT_EQUAL_CHAR('-', u[8]);
    TEST_ASSERT_EQUAL_CHAR('4', u[14]);
    TEST_ASSERT_NOT_NULL(strchr("89ab", u[19]));
}

static void test_uuid_v4_con_y_sin_generador(void)
{
    char u[40] = "antes";
    sync_uuid_generar(NULL, sizeof(u));
    sync_uuid_generar(u, 36);
    TEST_ASSERT_EQUAL_STRING("antes", u);
    sync_uuid_generar(u, 37);
    comprobar_uuid(u);
    random_test_fallar = 1;
    sync_uuid_generar(u, sizeof(u));
    comprobar_uuid(u);
    /* El respaldo no deja los 16 bytes iguales. */
    TEST_ASSERT_TRUE(strncmp(u, u + 24, 8) != 0);
}

static void test_normalizar_sin_entrada_o_sin_lugar(void)
{
    char s[32] = "antes";
    TEST_ASSERT_EQUAL_INT(0, sync_normalizar_url("a", NULL, sizeof(s)));
    TEST_ASSERT_EQUAL_INT(0, sync_normalizar_url("a", s, 0));
    TEST_ASSERT_EQUAL_STRING("antes", s);
    TEST_ASSERT_EQUAL_INT(0, sync_normalizar_url(NULL, s, sizeof(s)));
    TEST_ASSERT_EQUAL_STRING("", s);
}

static void test_resolver_un_conflicto_sin_base(void)
{
    sqlite3 *abierta = db;
    db = NULL;
    int r = sync_conflict_resolve(1, 1);
    db = abierta;
    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(0, g_resoluciones);
}

static void agregar_conflicto(int id)
{
    char sql[512];
    snprintf(sql, sizeof(sql),
             "INSERT INTO sync_conflicto(id, entidad, uuid, local_json, remoto_json, creado_en)"
             " VALUES(%d, 'cancha', 'u%d', '{\"payload\":{\"nombre\":\"Mia\"}}',"
             " '{\"payload\":{\"nombre\":\"Suya\"},\"deleted\":true}', 'hoy')", id, id);
    entorno_sql(sql);
}

static void test_resolver_borra_el_conflicto_solo_si_se_aplico(void)
{
    const char *cuantos = "SELECT COUNT(*) FROM sync_conflicto";
    agregar_conflicto(1);
    mock_base_fallar_sql("SELECT entidad, uuid");
    TEST_ASSERT_EQUAL_INT(0, sync_conflict_resolve(1, 1));
    TEST_ASSERT_EQUAL_INT(0, g_resoluciones);
    mock_base_fallar_sql("DELETE FROM sync_conflicto");
    TEST_ASSERT_EQUAL_INT(0, sync_conflict_resolve(1, 1));
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(1, entorno_entero(cuantos));
    g_falla = "resolver";
    TEST_ASSERT_EQUAL_INT(0, sync_conflict_resolve(1, 1));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero(cuantos));
    g_falla = NULL;
    TEST_ASSERT_EQUAL_INT(1, sync_conflict_resolve(1, 0));
    TEST_ASSERT_EQUAL_INT(0, g_conservo_local);
    TEST_ASSERT_EQUAL_INT(0, entorno_entero(cuantos));
}

static void test_renovar_la_sesion_sin_datos(void)
{
    SyncConfig cfg = {0};
    TEST_ASSERT_EQUAL_INT(0, sync_refrescar_token(NULL));
    snprintf(cfg.token, sizeof(cfg.token), "viejo");
    TEST_ASSERT_EQUAL_INT(0, sync_refrescar_token(&cfg));
    cfg.token[0] = '\0';
    snprintf(cfg.servidor_activo, sizeof(cfg.servidor_activo), "http://a"); // NOSONAR: la prueba no sale a la red
    TEST_ASSERT_EQUAL_INT(0, sync_refrescar_token(&cfg));
    TEST_ASSERT_EQUAL_INT(0, g_pedidos);
    snprintf(cfg.token, sizeof(cfg.token), "viejo");
    g_cuerpo = NULL;
    TEST_ASSERT_EQUAL_INT(0, sync_refrescar_token(&cfg));
    TEST_ASSERT_EQUAL_INT(1, g_pedidos);
    TEST_ASSERT_EQUAL_STRING("viejo", cfg.token);
}

static void test_orden_de_los_servidores_sin_repetir(void)
{
    static SyncConfig cfg;
    char s[2][SYNC_URL_SIZE];
    int total = 9;
    memset(&cfg, 0, sizeof(cfg));
    TEST_ASSERT_EQUAL_INT(0, sync_servidores(NULL, s, &total));
    TEST_ASSERT_EQUAL_INT(0, sync_servidores(&cfg, NULL, &total));
    TEST_ASSERT_EQUAL_INT(0, sync_servidores(&cfg, s, NULL));
    TEST_ASSERT_EQUAL_INT(9, total);
    TEST_ASSERT_EQUAL_INT(0, sync_servidores(&cfg, s, &total));
    TEST_ASSERT_EQUAL_INT(0, total);

    snprintf(cfg.servidor_activo, sizeof(cfg.servidor_activo), "a\"b");
    snprintf(cfg.url_local, sizeof(cfg.url_local), "http://l"); // NOSONAR: la prueba no sale a la red
    snprintf(cfg.url_remota, sizeof(cfg.url_remota), "http://r"); // NOSONAR: la prueba no sale a la red
    TEST_ASSERT_EQUAL_INT(1, sync_servidores(&cfg, s, &total));
    TEST_ASSERT_EQUAL_INT(2, total);
    TEST_ASSERT_EQUAL_STRING("http://l", s[0]);
    TEST_ASSERT_EQUAL_STRING("http://r", s[1]);

    /* El activo va primero y no entran mas de dos. */
    snprintf(cfg.servidor_activo, sizeof(cfg.servidor_activo), "http://x"); // NOSONAR: la prueba no sale a la red
    TEST_ASSERT_EQUAL_INT(1, sync_servidores(&cfg, s, &total));
    TEST_ASSERT_EQUAL_INT(2, total);
    TEST_ASSERT_EQUAL_STRING("http://x", s[0]);
    TEST_ASSERT_EQUAL_STRING("http://l", s[1]);

    snprintf(cfg.servidor_activo, sizeof(cfg.servidor_activo), "http://l"); // NOSONAR: la prueba no sale a la red
    snprintf(cfg.url_remota, sizeof(cfg.url_remota), "http://l/"); // NOSONAR: la prueba no sale a la red
    TEST_ASSERT_EQUAL_INT(1, sync_servidores(&cfg, s, &total));
    TEST_ASSERT_EQUAL_INT(1, total);
}

static void ejecutar(void)
{
    g_res = sync_ejecutar(&g_resultado);
}

static void test_no_se_sincroniza_sin_sesion_completa(void)
{
    TEST_ASSERT_EQUAL_INT(0, sync_ejecutar(NULL));
    TEST_ASSERT_TRUE(sync_config_set("url_local", "http://127.0.0.1"));
    TEST_ASSERT_TRUE(sync_config_set("user_id", "u1"));
    mono_guion(ejecutar, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("Inicia sesion de sincronizacion primero."));
    TEST_ASSERT_EQUAL_INT(0, g_pedidos);
}

static void test_una_sesion_vencida_en_la_fase_se_renueva_una_vez(void)
{
    con_sesion();
    g_fases[0] = -2;
    mono_guion(ejecutar, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_INT(3, g_total_fases); /* bajar, bajar de nuevo y subir */
    TEST_ASSERT_EQUAL_INT(2, g_pedidos);
    TEST_ASSERT_EQUAL_STRING("nuevo", config("token"));
    TEST_ASSERT_EQUAL_STRING("http://127.0.0.1", g_resultado.servidor);
}

static void test_si_no_se_renueva_la_fase_no_se_repite(void)
{
    static const SyncConfig vacia;
    SyncConfig cfg = vacia;
    g_fases[0] = -2;
    TEST_ASSERT_EQUAL_INT(-2, sync_fase(falso_bajar, "s", &cfg, &g_resultado));
    TEST_ASSERT_EQUAL_INT(1, g_total_fases);
}

static void subir_todos(void)
{
    g_res = sync_subir_todos(&g_resultado);
}

static void test_subir_todo_que_no_puede_empezar(void)
{
    con_sesion();
    g_falla = "sync_init_db";
    g_res = 7;
    mono_guion(subir_todos, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    g_res = 7;
    mono_guion(ejecutar, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No se pudo inicializar la sincronizacion."));
    mono_guion(menu_sincronizacion, "\n");
    TEST_ASSERT_TRUE(contiene("No se pudo preparar la sincronizacion."));
    TEST_ASSERT_FALSE(contiene("Configurar servidor"));
    g_falla = "enqueue";
    g_res = 7;
    mono_guion(subir_todos, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No se pudo preparar la cola de subida."));
    TEST_ASSERT_EQUAL_INT(0, g_pedidos);
}

static void test_una_url_mala_no_reemplaza_la_guardada(void)
{
    TEST_ASSERT_TRUE(sync_config_set("url_local", "http://l"));
    TEST_ASSERT_TRUE(sync_config_set("url_remota", "http://r"));
    mono_guion(sync_menu_configurar, "a\"b\nc%d\n");
    TEST_ASSERT_TRUE(contiene("URL local invalida"));
    TEST_ASSERT_TRUE(contiene("URL remota invalida."));
    TEST_ASSERT_EQUAL_STRING("http://l", config("url_local"));
    TEST_ASSERT_EQUAL_STRING("http://r", config("url_remota"));
    mono_guion(sync_menu_configurar, "nueva/\n\n");
    TEST_ASSERT_EQUAL_STRING("http://nueva", config("url_local"));
    TEST_ASSERT_EQUAL_STRING("http://r", config("url_remota"));
}

static void test_sin_correo_o_sin_contrasena_no_se_entra(void)
{
    mono_guion(sync_menu_login, "\n");
    TEST_ASSERT_TRUE(contiene("Correo y contrasena son obligatorios."));
    g_falla = "leer_contrasena";
    mono_guion(sync_menu_login, "a@b\n");
    TEST_ASSERT_TRUE(contiene("Correo y contrasena son obligatorios."));
    TEST_ASSERT_EQUAL_INT(0, g_pedidos);
}

static void test_entrar_guarda_la_sesion_y_reinicia_los_cursores(void)
{
    const char *cursores = "SELECT COUNT(*) FROM sync_config WHERE clave LIKE 'cursor%'";
    TEST_ASSERT_TRUE(sync_config_set("url_local", "http://l"));
    TEST_ASSERT_TRUE(sync_config_set("cursor_cancha", "5"));
    g_cuerpo = "{\"token\":\"t1\",\"record\":{\"id\":\"u9\"}}";

    mock_base_fallar_sql("LIKE 'cursor%'");
    mono_guion(sync_menu_login, "a@b\nsecreta\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE(contiene("No se pudo preparar la sesion nueva."));
    TEST_ASSERT_EQUAL_STRING("", config("token"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero(cursores));

    mono_guion(sync_menu_login, "a@b\nsecreta\n");
    TEST_ASSERT_TRUE(contiene("Sesion iniciada contra http://l"));
    TEST_ASSERT_EQUAL_STRING("t1", config("token"));
    TEST_ASSERT_EQUAL_STRING("u9", config("user_id"));
    TEST_ASSERT_EQUAL_STRING("a@b", config("email"));
    TEST_ASSERT_EQUAL_STRING("http://l", config("servidor_activo"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero(cursores));
}

static void test_estado_con_y_sin_datos(void)
{
    mono_guion(sync_menu_estado, "");
    TEST_ASSERT_TRUE(contiene("Activa:  -"));
    TEST_ASSERT_TRUE(contiene("Usuario: -"));
    TEST_ASSERT_TRUE(contiene("Sesion:  sin iniciar"));
    TEST_ASSERT_TRUE(contiene("Ultima sync: nunca"));
    con_sesion();
    TEST_ASSERT_TRUE(sync_config_set("servidor_activo", "http://act"));
    TEST_ASSERT_TRUE(sync_config_set("email", "a@b"));
    TEST_ASSERT_TRUE(sync_config_set("ultima_sync", "ayer"));
    mono_guion(sync_menu_estado, "");
    TEST_ASSERT_TRUE(contiene("Activa:  http://act"));
    TEST_ASSERT_TRUE(contiene("Usuario: a@b"));
    TEST_ASSERT_TRUE(contiene("Sesion:  iniciada"));
    TEST_ASSERT_TRUE(contiene("Ultima sync: ayer"));
}

static void test_el_conflicto_se_muestra_y_se_resuelve_lo_elegido(void)
{
    agregar_conflicto(1);
    mono_guion(sync_menu_conflictos, "7\n0\n");
    TEST_ASSERT_TRUE(contiene("Conflicto 1 - cancha u1"));
    TEST_ASSERT_TRUE(contiene("Mia - modificado -"));
    TEST_ASSERT_TRUE(contiene("Suya (borrado)"));
    TEST_ASSERT_FALSE(contiene("Conflicto resuelto."));
    TEST_ASSERT_EQUAL_INT(0, g_resoluciones);

    mono_guion(sync_menu_conflictos, "1\n");
    TEST_ASSERT_TRUE(contiene("Conflicto resuelto."));
    TEST_ASSERT_TRUE(contiene("No hay conflictos pendientes."));
    TEST_ASSERT_EQUAL_INT(1, g_conservo_local);
    agregar_conflicto(2);
    mono_guion(sync_menu_conflictos, "2\n");
    TEST_ASSERT_EQUAL_INT(0, g_conservo_local);
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM sync_conflicto"));
}

/* Sin memoria para copiar una version: se muestra un guion, sin caerse. */
static void test_un_conflicto_sin_memoria_para_una_version(void)
{
    agregar_conflicto(1);
    mock_memoria_fallar(1, 0);
    mono_guion(sync_menu_conflictos, "0\n");
    TEST_ASSERT_TRUE(contiene("Local     - - modificado -"));
    mock_memoria_fallar(2, 0);
    mono_guion(sync_menu_conflictos, "0\n");
    TEST_ASSERT_TRUE(contiene("Servidor  - - modificado -"));
}

static void test_activar_y_desactivar_al_iniciar(void)
{
    mono_guion(sync_menu_auto, "");
    TEST_ASSERT_TRUE(contiene("al iniciar: activada"));
    TEST_ASSERT_EQUAL_STRING("1", config("auto_sync"));
    mono_guion(sync_menu_auto, "");
    TEST_ASSERT_TRUE(contiene("al iniciar: desactivada"));
    TEST_ASSERT_EQUAL_STRING("0", config("auto_sync"));
}

static void test_un_conflicto_que_no_se_pudo_resolver_no_se_da_por_resuelto(void)
{
    agregar_conflicto(1);
    mock_base_fallar_sql("DELETE FROM sync_conflicto");
    mono_guion(sync_menu_conflictos, "1\n0\n");
    TEST_ASSERT_FALSE(contiene("Conflicto resuelto."));
    TEST_ASSERT_TRUE(contiene("No se pudo resolver el conflicto."));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM sync_conflicto"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_sync"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_copiar_un_texto_sin_pasarse);
    RUN_TEST(test_la_hora_de_la_sincronizacion);
    RUN_TEST(test_uuid_v4_con_y_sin_generador);
    RUN_TEST(test_normalizar_sin_entrada_o_sin_lugar);
    RUN_TEST(test_resolver_un_conflicto_sin_base);
    RUN_TEST(test_resolver_borra_el_conflicto_solo_si_se_aplico);
    RUN_TEST(test_renovar_la_sesion_sin_datos);
    RUN_TEST(test_orden_de_los_servidores_sin_repetir);
    RUN_TEST(test_no_se_sincroniza_sin_sesion_completa);
    RUN_TEST(test_una_sesion_vencida_en_la_fase_se_renueva_una_vez);
    RUN_TEST(test_si_no_se_renueva_la_fase_no_se_repite);
    RUN_TEST(test_subir_todo_que_no_puede_empezar);
    RUN_TEST(test_una_url_mala_no_reemplaza_la_guardada);
    RUN_TEST(test_sin_correo_o_sin_contrasena_no_se_entra);
    RUN_TEST(test_entrar_guarda_la_sesion_y_reinicia_los_cursores);
    RUN_TEST(test_estado_con_y_sin_datos);
    RUN_TEST(test_el_conflicto_se_muestra_y_se_resuelve_lo_elegido);
    RUN_TEST(test_un_conflicto_sin_memoria_para_una_version);
    RUN_TEST(test_activar_y_desactivar_al_iniciar);
    RUN_TEST(test_un_conflicto_que_no_se_pudo_resolver_no_se_da_por_resuelto);
    entorno_cerrar();
    return UNITY_END();
}
