/*
 * sync.c - pruebas de flujos de sincronizacion (modulo sync).
 * Cubre SIN CUBRIR: sync_uuid_generar (formato v4, unico, buffer corto) y
 * sync_mostrar_version a traves del menu de conflictos (nombre, fecha_hora,
 * marca y flag de borrado). Ademas cubre sync_normalizar_url,
 * sync_url_esquema_permitido, sync_texto_seguro, sync_conflict_resolve con id
 * inexistente, sync_ejecutar sin sesion, sync_config_set/get y menu de
 * conflictos vacio.
 */
#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "sync.h"
#include "sync_internal.h"

#include <stdio.h>
#include <string.h>

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

/* ------------------------------------------------------------------ Helpers */

static int es_hex(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static void insertar_conflicto(const char *entidad, const char *uuid,
                               const char *local_json, const char *remoto_json)
{
    char sql[2048];
    snprintf(sql, sizeof(sql),
             "INSERT INTO sync_conflicto (entidad, uuid, local_json, remoto_json, creado_en) "
             "VALUES ('%s', '%s', '%s', '%s', '2024-01-01T00:00:00');",
             entidad, uuid, local_json, remoto_json);
    entorno_sql(sql);
}

/* Envoltorio porque mono_guion solo acepta void(*)(void). */
static int g_ret_ejecutar;

static void envol_sync_ejecutar(void)
{
    SyncResultado r;
    g_ret_ejecutar = sync_ejecutar(&r);
}

/* --------------------------------------------------------------------- UUID */

void test_uuid_formato_v4(void)
{
    char uuid[SYNC_UUID_SIZE];
    memset(uuid, '?', sizeof(uuid));
    sync_uuid_generar(uuid, sizeof(uuid));

    TEST_ASSERT_EQUAL_INT(36, (int)strlen(uuid));
    /* Guiones en las posiciones 8, 13, 18 y 23. */
    TEST_ASSERT_EQUAL_INT('-', uuid[8]);
    TEST_ASSERT_EQUAL_INT('-', uuid[13]);
    TEST_ASSERT_EQUAL_INT('-', uuid[18]);
    TEST_ASSERT_EQUAL_INT('-', uuid[23]);
    /* Version 4 en el primer nibble del tercer grupo. */
    TEST_ASSERT_EQUAL_INT('4', uuid[14]);
    /* Variante RFC4122: 8, 9, a o b (minusculas). */
    TEST_ASSERT_TRUE(uuid[19] == '8' || uuid[19] == '9' ||
                     uuid[19] == 'a' || uuid[19] == 'b');
    /* Lo que no es guion debe ser hexadecimal. */
    for (int i = 0; i < 36; i++)
    {
        if (i == 8 || i == 13 || i == 18 || i == 23)
        {
            continue;
        }
        TEST_ASSERT_TRUE(es_hex(uuid[i]));
    }
}

void test_uuid_llamadas_distintas(void)
{
    char a[SYNC_UUID_SIZE];
    char b[SYNC_UUID_SIZE];
    sync_uuid_generar(a, sizeof(a));
    sync_uuid_generar(b, sizeof(b));
    TEST_ASSERT_TRUE(strcmp(a, b) != 0);
}

void test_uuid_buffer_chico_no_escribe(void)
{
    char chico[10];
    memset(chico, 'Z', sizeof(chico));
    sync_uuid_generar(chico, sizeof(chico));
    /* tam < 37: la funcion no toca el buffer. */
    TEST_ASSERT_EQUAL_INT('Z', chico[0]);
    TEST_ASSERT_EQUAL_INT('Z', chico[9]);
}

/* ----------------------------------------------------- sync_mostrar_version */

void test_mostrar_version_local_y_servidor(void)
{
    TEST_ASSERT_TRUE(sync_init_db());
    insertar_conflicto("partido", "uuid-conf-1",
        "{\"payload\":{\"fecha_hora\":\"2024-02-20 18:30\"},"
        "\"updated_at_client\":\"2024-02-21T09:00:00\"}",
        "{\"payload\":{\"fecha_hora\":\"2024-02-25 20:00\"},"
        "\"updated_at_client\":\"2024-03-01T12:00:00\"}");

    /* Opcion 6 = conflictos, "0\n" cancela dentro del submenu, "" neutraliza
     * un eventual pause, "0\n" sale del menu principal. */
    mono_guion(menu_sincronizacion, "6\n0\n\n0\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Local"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "2024-02-20 18:30"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "2024-02-21T09:00:00"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Servidor"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "2024-02-25 20:00"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "2024-03-01T12:00:00"));
}

void test_mostrar_version_nombre_y_borrado(void)
{
    TEST_ASSERT_TRUE(sync_init_db());
    insertar_conflicto("cancha", "uuid-conf-2",
        "{\"payload\":{\"nombre\":\"Cancha Local\"},"
        "\"updated_at_client\":\"2024-05-01T08:00:00\",\"deleted\":true}",
        "{\"payload\":{\"nombre\":\"Cancha Remota\"},"
        "\"updated_at_client\":\"2024-05-02T08:00:00\",\"deleted\":false}");

    mono_guion(menu_sincronizacion, "6\n0\n\n0\n");

    /* Local: nombre + " (borrado)" + marca. */
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(),
        "Cancha Local (borrado) - modificado 2024-05-01T08:00:00"));
    /* Servidor: nombre sin marca de borrado. */
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(),
        "Cancha Remota - modificado 2024-05-02T08:00:00"));
}

void test_mostrar_version_sin_payload(void)
{
    TEST_ASSERT_TRUE(sync_init_db());
    /* JSON vacio: dato y marca deben salir como guion. */
    insertar_conflicto("cancha", "uuid-conf-3", "{}", "{}");

    mono_guion(menu_sincronizacion, "6\n0\n\n0\n");

    const char *p1 = strstr(mono_salida(), "- - modificado -");
    TEST_ASSERT_NOT_NULL(p1);
    /* Debe aparecer dos veces (una por version). */
    const char *p2 = strstr(p1 + 1, "- - modificado -");
    TEST_ASSERT_NOT_NULL(p2);
}

void test_conflictos_vacio(void)
{
    TEST_ASSERT_TRUE(sync_init_db());

    /* Opcion 6 sin conflictos, luego "0" para salir. */
    mono_guion(menu_sincronizacion, "6\n\n0\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No hay conflictos pendientes."));
}

/* ------------------------------------------------------- sync_normalizar_url */

void test_normalizar_url_agrega_http(void)
{
    char out[SYNC_URL_SIZE];
    TEST_ASSERT_EQUAL_INT(1, sync_normalizar_url("example.com", out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("http://example.com", out);
}

void test_normalizar_url_quita_barras_finales(void)
{
    char out[SYNC_URL_SIZE];
    TEST_ASSERT_EQUAL_INT(1, sync_normalizar_url("https://example.com///",
        out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("https://example.com", out);
}

void test_normalizar_url_quita_espacios(void)
{
    char out[SYNC_URL_SIZE];
    TEST_ASSERT_EQUAL_INT(1, sync_normalizar_url("  https://example.com  ",
        out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("https://example.com", out);
}

void test_normalizar_url_rechaza_vacio(void)
{
    char out[SYNC_URL_SIZE];
    TEST_ASSERT_EQUAL_INT(0, sync_normalizar_url("", out, sizeof(out)));
}

void test_normalizar_url_rechaza_comillas(void)
{
    char out[SYNC_URL_SIZE];
    TEST_ASSERT_EQUAL_INT(0, sync_normalizar_url("a\"b.com", out, sizeof(out)));
}

void test_normalizar_url_rechaza_porcentaje(void)
{
    char out[SYNC_URL_SIZE];
    TEST_ASSERT_EQUAL_INT(0, sync_normalizar_url("a%b.com", out, sizeof(out)));
}

/* -------------------------------------------------- sync_url_esquema_permitido */

void test_url_esquema_permitido(void)
{
    TEST_ASSERT_EQUAL_INT(1, sync_url_esquema_permitido("http://example.com"));
    TEST_ASSERT_EQUAL_INT(1, sync_url_esquema_permitido("https://example.com"));
    TEST_ASSERT_EQUAL_INT(0, sync_url_esquema_permitido("ftp://example.com"));
    TEST_ASSERT_EQUAL_INT(0, sync_url_esquema_permitido("example.com"));
    TEST_ASSERT_EQUAL_INT(0, sync_url_esquema_permitido(NULL));
    TEST_ASSERT_EQUAL_INT(0, sync_url_esquema_permitido(""));
    TEST_ASSERT_EQUAL_INT(0, sync_url_esquema_permitido("://example.com"));
}

/* ------------------------------------------------------- sync_texto_seguro */

void test_texto_seguro_ok(void)
{
    TEST_ASSERT_EQUAL_INT(1, sync_texto_seguro("hola mundo"));
    TEST_ASSERT_EQUAL_INT(1, sync_texto_seguro(""));
    TEST_ASSERT_EQUAL_INT(1, sync_texto_seguro("http://example.com/a"));
}

void test_texto_seguro_rechaza_peligrosos(void)
{
    TEST_ASSERT_EQUAL_INT(0, sync_texto_seguro(NULL));
    TEST_ASSERT_EQUAL_INT(0, sync_texto_seguro("con \"comillas\""));
    TEST_ASSERT_EQUAL_INT(0, sync_texto_seguro("con \\ barra"));
    TEST_ASSERT_EQUAL_INT(0, sync_texto_seguro("con\nsalto"));
    /* 0x7F (DEL). */
    TEST_ASSERT_EQUAL_INT(0, sync_texto_seguro("borrar\x7f"));
}

/* ------------------------------------------------ sync_conflict_resolve (id) */

void test_conflict_resolve_id_inexistente(void)
{
    TEST_ASSERT_TRUE(sync_init_db());
    /* No hay conflictos cargados: el id 999 no existe. */
    TEST_ASSERT_EQUAL_INT(0, sync_conflict_resolve(999, 1));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
        "SELECT COUNT(*) FROM sync_conflicto;"));
}

/* -------------------------------------------------------------- sync_ejecutar */

void test_ejecutar_sin_sesion(void)
{
    g_ret_ejecutar = -1;
    mono_guion(envol_sync_ejecutar, "");
    TEST_ASSERT_EQUAL_INT(0, g_ret_ejecutar);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Inicia sesion de sincronizacion"));
}

void test_ejecutar_sesion_sin_url(void)
{
    TEST_ASSERT_TRUE(sync_init_db());
    /* Con sesion pero sin URLs configuradas debe avisar y salir antes de red. */
    sync_config_set("user_id", "u1");
    sync_config_set("token", "t1");

    g_ret_ejecutar = -1;
    mono_guion(envol_sync_ejecutar, "");
    TEST_ASSERT_EQUAL_INT(0, g_ret_ejecutar);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Configura una URL local o remota"));
}

/* ------------------------------------------------------ sync_config_set/get */

void test_config_roundtrip(void)
{
    TEST_ASSERT_TRUE(sync_init_db());
    sync_config_set("clave_test", "valor_test");

    char buf[64];
    TEST_ASSERT_EQUAL_INT(1, sync_config_get("clave_test", buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("valor_test", buf);

    /* Y reflejado en la base. */
    TEST_ASSERT_EQUAL_STRING("valor_test",
        entorno_texto("SELECT valor FROM sync_config WHERE clave='clave_test';"));
}

/* ----------------------------------------------------------------------- main */

int main(void)
{
    if (!entorno_abrir("sync_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_uuid_formato_v4);
    RUN_TEST(test_uuid_llamadas_distintas);
    RUN_TEST(test_uuid_buffer_chico_no_escribe);
    RUN_TEST(test_mostrar_version_local_y_servidor);
    RUN_TEST(test_mostrar_version_nombre_y_borrado);
    RUN_TEST(test_mostrar_version_sin_payload);
    RUN_TEST(test_conflictos_vacio);
    RUN_TEST(test_normalizar_url_agrega_http);
    RUN_TEST(test_normalizar_url_quita_barras_finales);
    RUN_TEST(test_normalizar_url_quita_espacios);
    RUN_TEST(test_normalizar_url_rechaza_vacio);
    RUN_TEST(test_normalizar_url_rechaza_comillas);
    RUN_TEST(test_normalizar_url_rechaza_porcentaje);
    RUN_TEST(test_url_esquema_permitido);
    RUN_TEST(test_texto_seguro_ok);
    RUN_TEST(test_texto_seguro_rechaza_peligrosos);
    RUN_TEST(test_conflict_resolve_id_inexistente);
    RUN_TEST(test_ejecutar_sin_sesion);
    RUN_TEST(test_ejecutar_sesion_sin_url);
    RUN_TEST(test_config_roundtrip);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
