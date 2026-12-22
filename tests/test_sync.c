#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

/*
 * Parte local de la sincronizacion v2 (MiFutbolServidor/CONTRATO_SYNC.md), sin
 * red: migracion desde una base v1, triggers que encolan cambios locales,
 * ida y vuelta de los fixtures del contrato (tests/fixtures/sync_v2), LWW,
 * conflictos, lapidas, relaciones por uuid y cursor de la bajada. Usa un
 * perfil propio (mifutbol_test_sync.db en el directorio de datos) y lo borra
 * al terminar. No configura servidores ni hace llamadas HTTP.
 */

#include "test_db_fixture.h"
#include "cJSON.h"
#include "sync.h"
#include "sync_internal.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

#define PERFIL_TEST "test_sync"
#define UUID_OTRO "22222222-2222-4222-8222-222222222222"
#define UUID_CANCHA "0b7e3c1a-5d2f-4a8e-9c61-2f4d8a1b6e37"
#define UUID_PARTIDO "a1d4f7c2-3b6e-4e91-8f2a-c5b07d9e1f64"
#define MARCA_GLOB                                                        \
    "'[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]T[0-9][0-9]:[0-9][0-9]:"  \
    "[0-9][0-9].[0-9][0-9][0-9]Z'"

static char g_fixtures[1024];

/* Copia el primer valor de texto de la consulta (vacio si no hay fila). */
static void consultar_texto(const char *sql, char *salida, size_t tam)
{
    sqlite3_stmt *stmt = NULL;
    salida[0] = '\0';
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return;
    }
    if (sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_text(stmt, 0))
    {
        snprintf(salida, tam, "%s", (const char *)sqlite3_column_text(stmt, 0));
    }
    sqlite3_finalize(stmt);
}

/* Fixture del contrato parseado (el llamador lo libera). */
static cJSON *fixture(const char *nombre)
{
    char ruta[1200];
    FILE *f = NULL;
    snprintf(ruta, sizeof(ruta), "%s%s", g_fixtures, nombre);
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, ruta, "rb"));
    TEST_ASSERT_NOT_NULL(f);
    char *texto = calloc(1, 65536);
    TEST_ASSERT_NOT_NULL(texto);
    fread(texto, 1, 65535, f);
    fclose(f);
    cJSON *json = cJSON_Parse(texto);
    free(texto);
    TEST_ASSERT_NOT_NULL(json);
    return json;
}

static int aplicar(const char *entidad, const cJSON *registro)
{
    char *texto = cJSON_PrintUnformatted(registro);
    int rc = sync_test_aplicar_remoto(entidad, texto);
    free(texto);
    return rc;
}

static int aplicar_fixture(const char *entidad, const char *nombre)
{
    cJSON *f = fixture(nombre);
    int rc = aplicar(entidad, f);
    cJSON_Delete(f);
    return rc;
}

/* Payload serializado de la fila == payload del fixture (sin importar el orden). */
static void assert_payload(const char *entidad, const char *nombre, int con_preservado)
{
    cJSON *f = fixture(nombre);
    const char *uuid = cJSON_GetObjectItemCaseSensitive(f, "uuid")->valuestring;
    char *texto = sync_test_serializar(entidad, uuid, con_preservado);
    TEST_ASSERT_NOT_NULL(texto);
    cJSON *obtenido = cJSON_Parse(texto);
    const cJSON *esperado = cJSON_GetObjectItemCaseSensitive(f, "payload");
    if (!cJSON_Compare(esperado, obtenido, 1))
    {
        char *e = cJSON_PrintUnformatted(esperado);
        printf("%s (preservado=%d)\n  esperado: %s\n  obtenido: %s\n", nombre, con_preservado,
               e, texto);
        free(e);
        TEST_FAIL_MESSAGE("El payload serializado no coincide con el fixture");
    }
    cJSON_Delete(obtenido);
    free(texto);
    cJSON_Delete(f);
}

/* Copia del fixture con otra marca y, si @p clave no es NULL, un texto cambiado. */
static cJSON *variante(const char *nombre, const char *marca, const char *clave,
                       const char *valor)
{
    cJSON *f = fixture(nombre);
    cJSON_ReplaceItemInObjectCaseSensitive(f, "updated_at_client", cJSON_CreateString(marca));
    if (clave)
    {
        cJSON *payload = cJSON_GetObjectItemCaseSensitive(f, "payload");
        cJSON_ReplaceItemInObjectCaseSensitive(payload, clave, cJSON_CreateString(valor));
    }
    return f;
}

static void aplicar_entidades(void)
{
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("cancha", "cancha.json"));
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("camiseta", "camiseta.json"));
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("botin", "botin.json"));
}

static void insertar_partido(int id, const char *uuid)
{
    char sql[320];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
             "mes_anio, uuid) VALUES(%d, 1, '2025-05-%02d 20:00', 1, 0, 1, '2025-05', %s);",
             id, id, uuid ? uuid : "NULL");
    exec_ok(sql);
}

void setUp(void)
{
    borrar_base(g_db_path);
    TEST_ASSERT_TRUE(db_init());
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Titular');");
    exec_ok("INSERT INTO cancha(id, nombre) VALUES(1, 'Club Norte');");
    TEST_ASSERT_TRUE(sync_init_db());
    exec_ok("DELETE FROM sync_dirty;");
}

void tearDown(void)
{
    db_close();
    borrar_base(g_db_path);
}

/* Una base v1 con datos (uuid repetidos o faltantes, fechas en hora local,
 * cola v1 y favorito en partido_meta) migra sin perder filas. */
static void test_migracion_desde_v1(void)
{
    db_close();
    borrar_base(g_db_path);
    TEST_ASSERT_TRUE(db_init());
    exec_ok("INSERT INTO cancha(id, nombre) VALUES(1, 'Club Norte'), (2, 'Lanús');");
    exec_ok("INSERT INTO camiseta(id, nombre) VALUES(1, 'Titular');");
    exec_ok("INSERT INTO botin(id, nombre) VALUES(1, 'Viejo');");
    exec_ok("ALTER TABLE partido ADD COLUMN uuid TEXT;");
    exec_ok("ALTER TABLE partido ADD COLUMN actualizado_en TEXT;");
    exec_ok("ALTER TABLE camiseta ADD COLUMN uuid TEXT;");
    exec_ok("ALTER TABLE camiseta ADD COLUMN actualizado_en TEXT;");
    exec_ok("UPDATE camiseta SET uuid = '" UUID_OTRO "', actualizado_en = '2026-01-10T15:00:00Z';");
    insertar_partido(1, "'11111111-1111-4111-8111-111111111111'");
    insertar_partido(2, "'11111111-1111-4111-8111-111111111111'");
    insertar_partido(3, NULL);
    exec_ok("UPDATE partido SET actualizado_en = '2026-01-10 12:00:00' WHERE id = 1;");
    exec_ok("CREATE TABLE partido_meta (partido_id INTEGER PRIMARY KEY, favorito INTEGER DEFAULT 0);");
    exec_ok("INSERT INTO partido_meta VALUES (2, 1);");
    exec_ok("CREATE TABLE sync_dirty (id INTEGER PRIMARY KEY AUTOINCREMENT, partido_id INTEGER,"
            " uuid TEXT, operacion TEXT NOT NULL DEFAULT 'upsert', estado TEXT NOT NULL"
            " DEFAULT 'pendiente', ultimo_error TEXT, creado_en TEXT NOT NULL);");
    exec_ok("INSERT INTO sync_dirty (partido_id, uuid, creado_en) VALUES"
            " (1, '11111111-1111-4111-8111-111111111111', '2026-01-10 12:00:00');");

    TEST_ASSERT_TRUE(sync_init_db());

    TEST_ASSERT_EQUAL_INT(3, consultar_int("SELECT COUNT(*) FROM partido;"));
    TEST_ASSERT_EQUAL_INT(2, consultar_int("SELECT COUNT(*) FROM cancha;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM botin WHERE nombre = 'Viejo';"));
    static const char *const tablas[] = {"cancha", "camiseta", "botin", "partido"};
    for (int i = 0; i < 4; i++)
    {
        char sql[256];
        snprintf(sql, sizeof(sql),
                 "SELECT COUNT(*) FROM %s WHERE uuid IS NULL OR LENGTH(uuid) <> 36"
                 " OR actualizado_en NOT GLOB " MARCA_GLOB ";", tablas[i]);
        TEST_ASSERT_EQUAL_INT(0, consultar_int(sql));
    }
    TEST_ASSERT_EQUAL_INT(3, consultar_int("SELECT COUNT(DISTINCT uuid) FROM partido;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM camiseta WHERE uuid = '" UUID_OTRO
                                           "' AND actualizado_en = '2026-01-10T15:00:00.000Z';"));
    /* La hora local sin zona se pasa a UTC. */
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT actualizado_en = strftime('%Y-%m-%dT%H:%M:%fZ',"
                                           " '2026-01-10 12:00:00', 'utc') FROM partido WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT favorito FROM partido WHERE id = 2;"));
    /* Primera migracion: cada registro queda pendiente de subir una vez, por entidad. */
    TEST_ASSERT_EQUAL_INT(7, sync_queue_count_pending());
    TEST_ASSERT_EQUAL_INT(3, consultar_int("SELECT COUNT(DISTINCT uuid) FROM sync_dirty"
                                           " WHERE entidad = 'partido';"));

    /* Idempotente: un segundo arranque no cambia uuid ni cola. */
    char antes[512];
    char despues[512];
    consultar_texto("SELECT GROUP_CONCAT(uuid || actualizado_en, ',') FROM partido;", antes,
                    sizeof(antes));
    TEST_ASSERT_TRUE(sync_init_db());
    consultar_texto("SELECT GROUP_CONCAT(uuid || actualizado_en, ',') FROM partido;", despues,
                    sizeof(despues));
    TEST_ASSERT_EQUAL_STRING(antes, despues);
    TEST_ASSERT_EQUAL_INT(7, sync_queue_count_pending());
    TEST_ASSERT_TRUE(sqlite3_get_autocommit(db));
}

/* Los triggers encolan altas, cambios y bajas una vez por uuid; la
 * renumeracion de ids no es un cambio. */
static void test_triggers_encolan_cambios(void)
{
    insertar_partido(1, "'" UUID_OTRO "'");
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM sync_dirty WHERE uuid = '" UUID_OTRO
                                           "' AND entidad = 'partido' AND operacion = 'upsert';"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM partido WHERE actualizado_en GLOB "
                                           MARCA_GLOB ";"));
    exec_ok("UPDATE partido SET goles = 3 WHERE id = 1;");
    exec_ok("UPDATE partido SET id = 7 WHERE id = 1;");
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM sync_dirty;"));

    exec_ok("DELETE FROM partido WHERE id = 7;");
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM sync_dirty WHERE uuid = '" UUID_OTRO
                                           "' AND operacion = 'eliminar';"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM sync_tombstones WHERE uuid = '"
                                           UUID_OTRO "' AND entidad = 'partido';"));
    TEST_ASSERT_EQUAL_INT(1, sync_queue_count_pending());

    /* Una cancha nueva sin uuid recibe uno y queda pendiente como cancha. */
    exec_ok("INSERT INTO cancha(nombre) VALUES('Nueva');");
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM sync_dirty d JOIN cancha c"
                                           " ON c.uuid = d.uuid WHERE d.entidad = 'cancha'"
                                           " AND c.nombre = 'Nueva';"));
    /* Marcar un favorito en la UI (partido_meta) cambia el partido y lo encola. */
    insertar_partido(2, NULL);
    exec_ok("DELETE FROM sync_dirty;");
    exec_ok("INSERT OR REPLACE INTO partido_meta (partido_id, favorito) VALUES (2, 1);");
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT favorito FROM partido WHERE id = 2;"));
    TEST_ASSERT_EQUAL_INT(1, sync_queue_count_pending());

    SyncDirty siguiente;
    TEST_ASSERT_TRUE(sync_queue_next(&siguiente));
    TEST_ASSERT_EQUAL_STRING("partido", siguiente.entidad);
    TEST_ASSERT_TRUE(sync_queue_mark_done(siguiente.uuid));
    TEST_ASSERT_FALSE(sync_queue_next(&siguiente));
}

/* parsear -> fila local -> serializar == fixture, con y sin payload preservado. */
static void test_fixtures_ida_y_vuelta(void)
{
    aplicar_entidades();
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("partido", "partido.json"));
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("partido", "partido_min.json"));
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("partido", "partido_claves_extra.json"));

    assert_payload("cancha", "cancha.json", 1);
    assert_payload("camiseta", "camiseta.json", 1);
    assert_payload("botin", "botin.json", 1);
    assert_payload("partido", "partido.json", 1);
    assert_payload("partido", "partido_min.json", 1);
    assert_payload("partido", "partido_claves_extra.json", 1);
    /* Sin preservado se escriben todas las claves: las 4 entidades completas. */
    assert_payload("cancha", "cancha.json", 0);
    assert_payload("camiseta", "camiseta.json", 0);
    assert_payload("botin", "botin.json", 0);
    assert_payload("partido", "partido.json", 0);

    /* Columnas locales: pesos, fecha con segundos, enums, tri-estado y relaciones. */
    TEST_ASSERT_EQUAL_INT(1, consultar_int(
                              "SELECT precio = 6500 AND fecha_hora = '2026-11-22 21:30:00'"
                              " AND clima = 10 AND tarjeta = 2 AND dia = 6"
                              " AND atajaste_todo_el_partido = 2 AND formato_partido = 'Futbol 7'"
                              " AND cancha_id = (SELECT id FROM cancha WHERE uuid = '" UUID_CANCHA "')"
                              " AND mes_anio = '2026-11' FROM partido WHERE uuid = '" UUID_PARTIDO "';"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT tipo_cancha_codigo = 1003 AND superficie_codigo = 2"
                                           " AND techada_estado_codigo = 1 AND tiene_marcador = 1"
                                           " FROM cancha WHERE uuid = '" UUID_CANCHA "';"));
    /* UTF-8 sin pasar por CP1252: "Tío" es C3 AD en la base. */
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT instr(hex(regalo_de), 'C3AD') > 0 FROM camiseta"
                                           " WHERE regalo_de = 'Tío Carlos';"));
    /* Aplicar cambios remotos nunca encola nada. */
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM sync_dirty;"));
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM sync_tombstones;"));
}

/* Un registro sin clave obligatoria no se aplica. */
static void test_registro_invalido_no_se_aplica(void)
{
    cJSON *f = fixture("partido_min.json");
    cJSON_DeleteItemFromObjectCaseSensitive(cJSON_GetObjectItemCaseSensitive(f, "payload"),
                                            "goles");
    TEST_ASSERT_EQUAL_INT(-1, aplicar("partido", f));
    cJSON_Delete(f);
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM partido;"));
}

/* LWW sin pendiente: el remoto mas nuevo gana, el mas viejo se ignora y el
 * eco (igual a sync_base) no se aplica. */
static void test_lww(void)
{
    char nombre[128];
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("cancha", "cancha.json"));

    cJSON *nuevo = variante("cancha.json", "2026-11-21T00:00:00.000Z", "nombre", "Más nueva");
    TEST_ASSERT_EQUAL_INT(1, aplicar("cancha", nuevo));
    consultar_texto("SELECT nombre FROM cancha WHERE uuid = '" UUID_CANCHA "';", nombre,
                    sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Más nueva", nombre);

    cJSON *viejo = variante("cancha.json", "2026-11-01T00:00:00.000Z", "nombre", "Vieja");
    TEST_ASSERT_EQUAL_INT(0, aplicar("cancha", viejo));
    cJSON *eco = variante("cancha.json", "2026-11-21T00:00:00.000Z", "nombre", "Eco");
    TEST_ASSERT_EQUAL_INT(0, aplicar("cancha", eco));
    consultar_texto("SELECT nombre FROM cancha WHERE uuid = '" UUID_CANCHA "';", nombre,
                    sizeof(nombre));
    TEST_ASSERT_EQUAL_STRING("Más nueva", nombre);
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT sync_base = '2026-11-21T00:00:00.000Z'"
                                           " FROM cancha WHERE uuid = '" UUID_CANCHA "';"));
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM sync_dirty;"));
    cJSON_Delete(nuevo);
    cJSON_Delete(viejo);
    cJSON_Delete(eco);
}

/* Pendiente local + remoto distinto de sync_base = conflicto manual; la fila
 * no se toca. Si el remoto es la base, no hay conflicto. "Gana el servidor"
 * aplica el remoto y borra el pendiente. */
static void test_conflicto(void)
{
    aplicar_entidades();
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("partido", "partido.json"));
    exec_ok("UPDATE partido SET goles = 9 WHERE uuid = '" UUID_PARTIDO "';");
    TEST_ASSERT_EQUAL_INT(1, sync_queue_count_pending());

    TEST_ASSERT_EQUAL_INT(0, aplicar_fixture("partido", "partido.json"));
    TEST_ASSERT_EQUAL_INT(0, sync_queue_count_conflicts());

    cJSON *remoto = variante("partido.json", "2026-11-23T10:00:00.000Z", "rival_nombre", "Otro");
    TEST_ASSERT_EQUAL_INT(2, aplicar("partido", remoto));
    cJSON_Delete(remoto);
    TEST_ASSERT_EQUAL_INT(1, sync_queue_count_conflicts());
    TEST_ASSERT_EQUAL_INT(9, consultar_int("SELECT goles FROM partido WHERE uuid = '" UUID_PARTIDO "';"));
    TEST_ASSERT_EQUAL_INT(0, sync_queue_count_pending()); /* queda en estado conflicto */

    SyncConflicto c;
    TEST_ASSERT_TRUE(sync_conflict_first(&c));
    TEST_ASSERT_EQUAL_STRING("partido", c.entidad);
    TEST_ASSERT_EQUAL_STRING(UUID_PARTIDO, c.uuid);
    TEST_ASSERT_TRUE(sync_conflict_resolve(c.id, 0));
    sync_conflict_free(&c);
    TEST_ASSERT_EQUAL_INT(0, sync_queue_count_conflicts());
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM sync_dirty;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT goles = 2 AND rival_nombre = 'Otro'"
                                           " AND sync_base = '2026-11-23T10:00:00.000Z'"
                                           " FROM partido WHERE uuid = '" UUID_PARTIDO "';"));
}

/* "Gana lo local": la base pasa a ser la del remoto y el pendiente vuelve a la cola. */
static void test_conflicto_gana_local(void)
{
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("cancha", "cancha.json"));
    exec_ok("UPDATE cancha SET telefono = '123' WHERE uuid = '" UUID_CANCHA "';");
    cJSON *remoto = variante("cancha.json", "2026-11-22T00:00:00.000Z", NULL, NULL);
    TEST_ASSERT_EQUAL_INT(2, aplicar("cancha", remoto));
    cJSON_Delete(remoto);
    SyncConflicto c;
    TEST_ASSERT_TRUE(sync_conflict_first(&c));
    TEST_ASSERT_EQUAL_STRING("cancha", c.entidad);
    TEST_ASSERT_TRUE(sync_conflict_resolve(c.id, 1));
    sync_conflict_free(&c);
    TEST_ASSERT_EQUAL_INT(1, sync_queue_count_pending());
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT telefono = '123' AND sync_base ="
                                           " '2026-11-22T00:00:00.000Z' AND actualizado_en <> '2026-11-20T18:45:12.345Z'"
                                           " AND actualizado_en GLOB " MARCA_GLOB " FROM cancha WHERE uuid = '"
                                           UUID_CANCHA "';"));
}

/* La lapida borra el partido (con dependencias); una cancha usada por un
 * partido se desactiva; un botin sin uso se borra. Nada se encola. */
static void test_lapida_borra_o_desactiva(void)
{
    aplicar_entidades();
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("partido", "partido.json"));
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("partido", "partido_claves_extra.json"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM partido_meta WHERE favorito = 1;"));

    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("partido", "partido_lapida.json"));
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM partido WHERE uuid = '"
                                           UUID_PARTIDO "';"));
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM partido_meta WHERE favorito = 1;"));
    /* Otra vez la misma lapida: no hay fila, no hace nada. */
    TEST_ASSERT_EQUAL_INT(0, aplicar_fixture("partido", "partido_lapida.json"));

    cJSON *lapida = variante("partido_lapida.json", "2026-11-24T09:00:00.000Z", NULL, NULL);
    cJSON_ReplaceItemInObjectCaseSensitive(lapida, "uuid", cJSON_CreateString(UUID_CANCHA));
    TEST_ASSERT_EQUAL_INT(1, aplicar("cancha", lapida));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT activa = 0 AND sync_payload = '{}' FROM cancha"
                                           " WHERE uuid = '" UUID_CANCHA "';"));
    cJSON_ReplaceItemInObjectCaseSensitive(lapida, "uuid",
                                           cJSON_CreateString("e3f81b62-4c97-4d05-b8a1-96c2d7e0f413"));
    TEST_ASSERT_EQUAL_INT(1, aplicar("botin", lapida));
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM botin WHERE nombre ="
                                           " 'Predator Accuracy.1';"));
    cJSON_Delete(lapida);
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM sync_dirty;"));
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM sync_tombstones;"));
}

/* Un partido que llega antes que su cancha queda con "Sin cancha" y se
 * resuelve por uuid cuando la cancha baja. Nunca se adopta por nombre. */
static void test_relacion_pendiente_se_resuelve(void)
{
    exec_ok("INSERT INTO cancha(nombre) VALUES('Complejo La Bombonera del Sur');");
    exec_ok("DELETE FROM sync_dirty;");
    TEST_ASSERT_EQUAL_INT(1, aplicar_fixture("partido", "partido.json"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT c.nombre = 'Sin cancha' FROM partido p JOIN"
                                           " cancha c ON c.id = p.cancha_id;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT botin_id IS NULL FROM partido;"));

    cJSON *cancha = fixture("cancha.json");
    cJSON *pagina = cJSON_CreateObject();
    cJSON *items = cJSON_AddArrayToObject(pagina, "items");
    cJSON_AddStringToObject(cancha, "id", "abc123def456ghi");
    cJSON_AddStringToObject(cancha, "updated", "2026-11-25 18:04:05.123Z");
    cJSON_AddItemToArray(items, cancha);
    char *texto = cJSON_PrintUnformatted(pagina);
    TEST_ASSERT_TRUE(sync_test_aplicar_pagina("cancha", texto));
    free(texto);
    cJSON_Delete(pagina);

    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT c.uuid = '" UUID_CANCHA "' FROM partido p JOIN"
                                           " cancha c ON c.id = p.cancha_id;"));
    assert_payload("partido", "partido.json", 1);
    TEST_ASSERT_EQUAL_INT(0, consultar_int("SELECT COUNT(*) FROM sync_dirty;"));
}

/* El cursor de la bajada es (updated, id) del ultimo item de la pagina, por
 * coleccion, y se guarda al aplicarla. */
static void test_cursor_por_pagina(void)
{
    cJSON *a = fixture("camiseta.json");
    cJSON *b = variante("camiseta.json", "2026-11-22T00:00:00.000Z", "nombre", "Suplente");
    cJSON_ReplaceItemInObjectCaseSensitive(b, "uuid", cJSON_CreateString(UUID_OTRO));
    cJSON_AddStringToObject(a, "id", "aaaaaaaaaaaaaaa");
    cJSON_AddStringToObject(a, "updated", "2026-11-25 10:00:00.000Z");
    cJSON_AddStringToObject(b, "id", "bbbbbbbbbbbbbbb");
    cJSON_AddStringToObject(b, "updated", "2026-11-25 10:00:00.000Z");
    cJSON *pagina = cJSON_CreateObject();
    cJSON *items = cJSON_AddArrayToObject(pagina, "items");
    cJSON_AddItemToArray(items, a);
    cJSON_AddItemToArray(items, b);
    char *texto = cJSON_PrintUnformatted(pagina);
    TEST_ASSERT_TRUE(sync_test_aplicar_pagina("camiseta", texto));
    free(texto);
    cJSON_Delete(pagina);

    char cursor[128];
    TEST_ASSERT_TRUE(sync_config_get("cursor_camisetas_sync", cursor, sizeof(cursor)));
    TEST_ASSERT_EQUAL_STRING("2026-11-25 10:00:00.000Z|bbbbbbbbbbbbbbb", cursor);
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM camiseta WHERE remoto_id ="
                                           " 'bbbbbbbbbbbbbbb' AND nombre = 'Suplente';"));
    TEST_ASSERT_TRUE(sqlite3_get_autocommit(db));
}

/* PB falso: auth-refresh responde g_refresh_status y los registros, una lista vacia. */
static int g_refresh_status;
static int g_llamadas_registros;
static char g_token_refresh[128];

static int http_falso([[maybe_unused]] const char *metodo, const char *url, const char *token,
                      [[maybe_unused]] const char *body, SyncHttp *salida)
{
    if (strstr(url, "/api/collections/users/auth-refresh"))
    {
        snprintf(g_token_refresh, sizeof(g_token_refresh), "%s", token ? token : "");
        salida->status = g_refresh_status;
        salida->body = strdup(g_refresh_status == 200
                              ? "{\"token\":\"token-nuevo\",\"record\":{\"id\":\"usuario1\"}}"
                              : "{\"status\":401,\"message\":\"Missing auth\",\"data\":{}}");
        return 1;
    }
    g_llamadas_registros++;
    salida->status = 200;
    salida->body = strdup("{\"items\":[]}");
    return 1;
}

static int sync_con_refresh(int status, SyncResultado *res)
{
    g_refresh_status = status;
    g_llamadas_registros = 0;
    g_token_refresh[0] = '\0';
    sync_config_set("url_local", "http://127.0.0.1:8090");
    sync_config_set("user_id", "usuario1");
    sync_config_set("token", "token-viejo");
    sync_test_http = http_falso;
    int ok = sync_ejecutar(res);
    sync_test_http = NULL;
    return ok;
}

/* Contrato, seccion 6: la sync empieza con auth-refresh y guarda el token nuevo. */
static void test_refresh_ok_renueva_token(void)
{
    SyncResultado res;
    TEST_ASSERT_TRUE(sync_con_refresh(200, &res));
    char token[128];
    TEST_ASSERT_TRUE(sync_config_get("token", token, sizeof(token)));
    TEST_ASSERT_EQUAL_STRING("token-viejo", g_token_refresh);
    TEST_ASSERT_EQUAL_STRING("token-nuevo", token);
    TEST_ASSERT_FALSE(res.sesion_vencida);
    TEST_ASSERT_TRUE(g_llamadas_registros > 0);
}

/* Refresh 401/403: no se toca ninguna ruta de registros, ni cursores ni cola. */
static void test_refresh_rechazado_corta_sin_tocar_nada(void)
{
    static const int estados[] = {401, 403};
    insertar_partido(1, "'" UUID_PARTIDO "'");
    sync_config_set("cursor_partidos_sync", "2026-11-25 10:00:00.000Z|aaaaaaaaaaaaaaa");
    int pendientes = consultar_int("SELECT COUNT(*) FROM sync_dirty;");
    TEST_ASSERT_TRUE(pendientes > 0);
    for (size_t i = 0; i < sizeof(estados) / sizeof(estados[0]); i++)
    {
        SyncResultado res;
        TEST_ASSERT_FALSE(sync_con_refresh(estados[i], &res));
        TEST_ASSERT_TRUE(res.sesion_vencida);
        TEST_ASSERT_EQUAL_INT(0, g_llamadas_registros);
        char valor[128];
        TEST_ASSERT_TRUE(sync_config_get("cursor_partidos_sync", valor, sizeof(valor)));
        TEST_ASSERT_EQUAL_STRING("2026-11-25 10:00:00.000Z|aaaaaaaaaaaaaaa", valor);
        TEST_ASSERT_TRUE(sync_config_get("token", valor, sizeof(valor)));
        TEST_ASSERT_EQUAL_STRING("token-viejo", valor);
        TEST_ASSERT_EQUAL_INT(pendientes, consultar_int("SELECT COUNT(*) FROM sync_dirty;"));
    }
}

/* Numeros del servidor fuera de rango: convertirlos a int seria comportamiento
 * indefinido, asi que se usa el valor por defecto. */
static void test_entero_desde_json_fuera_de_rango(void)
{
    cJSON *obj = cJSON_Parse("{\"n\":7,\"s\":\"15\",\"grande\":1e20,\"negativo\":-1e20,"
                             "\"texto_grande\":\"99999999999\",\"basura\":\"abc\","
                             "\"d\":\"2.5\",\"d_mal\":\"x\"}");
    TEST_ASSERT_NOT_NULL(obj);
    TEST_ASSERT_EQUAL_INT(7, sync_entero_desde_json(obj, "n", -1));
    TEST_ASSERT_EQUAL_INT(15, sync_entero_desde_json(obj, "s", -1));
    TEST_ASSERT_EQUAL_INT(-1, sync_entero_desde_json(obj, "grande", -1));
    TEST_ASSERT_EQUAL_INT(-1, sync_entero_desde_json(obj, "negativo", -1));
    TEST_ASSERT_EQUAL_INT(-1, sync_entero_desde_json(obj, "texto_grande", -1));
    TEST_ASSERT_EQUAL_INT(-1, sync_entero_desde_json(obj, "basura", -1));
    TEST_ASSERT_EQUAL_INT(-1, sync_entero_desde_json(obj, "falta", -1));
    TEST_ASSERT_TRUE(sync_double_desde_json(obj, "d", -1.0) == 2.5);
    TEST_ASSERT_TRUE(sync_double_desde_json(obj, "d_mal", -1.0) == -1.0);
    cJSON_Delete(obj);
}

/* PB falso para la subida: cuenta las consultas previas (GET por id o por
 * filtro de uuid) y los POST/PATCH. Con g_remoto_existe el registro ya esta
 * en el servidor con updated_at_client = g_marca_remota. */
static int g_remoto_existe;
static char g_marca_remota[48];
static int g_get_previos;
static int g_posts;
static int g_patches;

static char *registro_remoto(void)
{
    char texto[512];
    snprintf(texto, sizeof(texto),
             "{\"id\":\"rem1\",\"uuid\":\"" UUID_PARTIDO "\",\"deleted\":false,"
             "\"updated_at_client\":\"%s\",\"schema_version\":2,\"payload\":{}}",
             g_marca_remota);
    return strdup(texto);
}

static int servidor_falso(const char *metodo, const char *url, [[maybe_unused]] const char *token,
                          [[maybe_unused]] const char *body, SyncHttp *salida)
{
    salida->status = 200;
    if (strstr(url, "/auth-refresh"))
    {
        salida->body = strdup("{\"token\":\"token-nuevo\",\"record\":{\"id\":\"usuario1\"}}");
    }
    else if (strcmp(metodo, "GET") == 0 && strstr(url, "sort=updated"))
    {
        salida->body = strdup("{\"items\":[]}");
    }
    else if (strcmp(metodo, "GET") == 0 && strstr(url, "/records/rem1"))
    {
        g_get_previos++;
        salida->status = g_remoto_existe ? 200 : 404;
        salida->body = g_remoto_existe ? registro_remoto() : strdup("{}");
    }
    else if (strcmp(metodo, "GET") == 0)
    {
        g_get_previos++;
        char *registro = g_remoto_existe ? registro_remoto() : NULL;
        char texto[640];
        snprintf(texto, sizeof(texto), "{\"items\":[%s]}", registro ? registro : "");
        free(registro);
        salida->body = strdup(texto);
    }
    else if (strcmp(metodo, "POST") == 0)
    {
        g_posts++;
        salida->status = g_remoto_existe ? 400 : 200;
        salida->body = strdup(g_remoto_existe
                              ? "{\"status\":400,\"message\":\"Failed to create record.\","
                              "\"data\":{\"uuid\":{\"code\":\"validation_not_unique\"}}}"
                              : "{\"id\":\"rem1\"}");
    }
    else
    {
        g_patches++;
        salida->body = strdup("{\"id\":\"rem1\"}");
    }
    return 1;
}

static void subir_con_servidor_falso(int remoto_existe, const char *marca_remota,
                                     SyncResultado *res)
{
    g_remoto_existe = remoto_existe;
    snprintf(g_marca_remota, sizeof(g_marca_remota), "%s", marca_remota ? marca_remota : "");
    g_get_previos = 0;
    g_posts = 0;
    g_patches = 0;
    sync_config_set("url_local", "http://127.0.0.1:8090");
    sync_config_set("user_id", "usuario1");
    sync_config_set("token", "token-viejo");
    sync_test_http = servidor_falso;
    sync_ejecutar(res);
    sync_test_http = NULL;
}

static int pendientes_partido(void)
{
    return consultar_int("SELECT COUNT(*) FROM sync_dirty WHERE entidad = 'partido'"
                         " AND estado = 'pendiente';");
}

/* Un partido que nunca se subio va directo al POST: la unicidad (owner, uuid)
 * del servidor reemplaza a la consulta previa. */
static void test_subida_nueva_sin_consulta_previa(void)
{
    insertar_partido(1, "'" UUID_PARTIDO "'");
    SyncResultado res;
    subir_con_servidor_falso(0, NULL, &res);
    TEST_ASSERT_EQUAL_INT(0, g_get_previos);
    TEST_ASSERT_EQUAL_INT(1, g_posts);
    TEST_ASSERT_EQUAL_INT(1, res.enviados);
    TEST_ASSERT_EQUAL_INT(0, res.conflictos);
    TEST_ASSERT_EQUAL_INT(0, pendientes_partido());
    char valor[64];
    consultar_texto("SELECT remoto_id FROM partido WHERE id = 1;", valor, sizeof(valor));
    TEST_ASSERT_EQUAL_STRING("rem1", valor);
}

/* Ya estaba en el servidor con la misma version (se perdio la confirmacion):
 * el POST rebota por unicidad, se consulta y se confirma sin conflicto. */
static void test_subida_nueva_que_ya_existe_se_confirma(void)
{
    insertar_partido(1, "'" UUID_PARTIDO "'");
    char marca[48];
    consultar_texto("SELECT actualizado_en FROM partido WHERE id = 1;", marca, sizeof(marca));
    SyncResultado res;
    subir_con_servidor_falso(1, marca, &res);
    TEST_ASSERT_EQUAL_INT(1, g_get_previos);
    TEST_ASSERT_EQUAL_INT(0, g_patches);
    TEST_ASSERT_EQUAL_INT(0, res.conflictos);
    TEST_ASSERT_EQUAL_INT(0, pendientes_partido());
    char base[48];
    consultar_texto("SELECT sync_base FROM partido WHERE id = 1;", base, sizeof(base));
    TEST_ASSERT_EQUAL_STRING(marca, base);
}

/* Ya estaba en el servidor con otra version: conflicto, y nada se pisa. */
static void test_subida_nueva_que_ya_existe_distinta_es_conflicto(void)
{
    insertar_partido(1, "'" UUID_PARTIDO "'");
    SyncResultado res;
    subir_con_servidor_falso(1, "2020-01-01T00:00:00.000Z", &res);
    TEST_ASSERT_EQUAL_INT(1, g_get_previos);
    TEST_ASSERT_EQUAL_INT(0, g_patches);
    TEST_ASSERT_EQUAL_INT(1, res.conflictos);
    TEST_ASSERT_EQUAL_INT(1, consultar_int("SELECT COUNT(*) FROM sync_conflicto;"));
}

/* Un partido ya acordado con el servidor se sigue consultando antes del PATCH. */
static void test_subida_ya_sincronizada_consulta_antes(void)
{
    insertar_partido(1, "'" UUID_PARTIDO "'");
    exec_ok("UPDATE partido SET sync_base = '2025-01-01T00:00:00.000Z', remoto_id = 'rem1'"
            " WHERE id = 1;");
    SyncResultado res;
    subir_con_servidor_falso(1, "2025-01-01T00:00:00.000Z", &res);
    TEST_ASSERT_EQUAL_INT(1, g_get_previos);
    TEST_ASSERT_EQUAL_INT(1, g_patches);
    TEST_ASSERT_EQUAL_INT(0, g_posts);
    TEST_ASSERT_EQUAL_INT(1, res.enviados);
    TEST_ASSERT_EQUAL_INT(0, pendientes_partido());
}

static void test_argumento_datos_con_espacios_llega_entero(void)
{
#ifdef _WIN32
    /* _spawnvp une los argumentos con espacios sin entrecomillar. */
    TEST_ASSERT_EQUAL_STRING("\"@C:\\Users\\Juan Perez\\Temp\\x.json\"",
                             sync_test_argumento_datos("C:\\Users\\Juan Perez\\Temp\\x.json"));
#else
    TEST_ASSERT_EQUAL_STRING("@/tmp/con espacio/x.json",
                             sync_test_argumento_datos("/tmp/con espacio/x.json"));
#endif
}

#define TOKEN_PRUEBA "tok.de-prueba_123"
#define CUERPO_PRUEBA "{\"password\":\"clave secreta\"}"

static char g_archivos_curl[2][1100]; /* [0] encabezado con el token, [1] cuerpo */
static int g_curl_llamado;
static int g_curl_falla;

/* Comprueba que @p arg es "@archivo" (en Windows, entre comillas), que el
 * archivo contiene @p contenido y que solo lo puede leer su dueño. */
static void comprobar_archivo_curl(const char *arg, const char *contenido, char *ruta, size_t tam)
{
    const char *inicio = arg[0] == '"' ? arg + 1 : arg;
    TEST_ASSERT_EQUAL_INT('@', inicio[0]);
    snprintf(ruta, tam, "%s", inicio + 1);
    size_t largo = strlen(ruta);
    if (largo > 0 && ruta[largo - 1] == '"')
    {
        ruta[largo - 1] = '\0';
    }
    char *texto = app_leer_archivo_completo(ruta, NULL);
    TEST_ASSERT_NOT_NULL(texto);
    TEST_ASSERT_EQUAL_STRING(contenido, texto);
    free(texto);
#if !defined(_WIN32) && !defined(__CYGWIN__) /* MSYS informa 0644 aunque sea 0600 */
    struct stat info;
    TEST_ASSERT_EQUAL_INT(0, stat(ruta, &info));
    TEST_ASSERT_EQUAL_INT(0, (int)(info.st_mode & 077));
#endif
}

static int curl_falso(const char *const argv[], char **salida, int *codigo_salida)
{
    int encabezados_archivo = 0;
    int cuerpos = 0;
    g_curl_llamado++;
#ifdef _WIN32
    TEST_ASSERT_EQUAL_STRING(app_ruta_curl(), argv[0]);
#endif
    for (int i = 0; argv[i]; i++)
    {
        /* La linea de comandos la puede leer cualquier otro proceso. */
        TEST_ASSERT_NULL(strstr(argv[i], TOKEN_PRUEBA));
        TEST_ASSERT_NULL(strstr(argv[i], "clave secreta"));
        if (strcmp(argv[i], "-H") == 0 && strchr(argv[i + 1], '@'))
        {
            encabezados_archivo++;
            comprobar_archivo_curl(argv[i + 1], "Authorization: " TOKEN_PRUEBA "\n",
                                   g_archivos_curl[0], sizeof(g_archivos_curl[0]));
        }
        if (strcmp(argv[i], "--data-binary") == 0)
        {
            cuerpos++;
            comprobar_archivo_curl(argv[i + 1], CUERPO_PRUEBA, g_archivos_curl[1],
                                   sizeof(g_archivos_curl[1]));
        }
    }
    TEST_ASSERT_EQUAL_INT(1, encabezados_archivo);
    TEST_ASSERT_EQUAL_INT(1, cuerpos);
    if (g_curl_falla)
    {
        return 0;
    }
    *salida = strdup("{}\n__MIFUTBOL_STATUS__:200");
    *codigo_salida = 0;
    return 1;
}

/* El token y la contrasena viajan en archivos privados, no en la linea de
 * comandos, y los archivos se borran tanto si curl anda como si falla. */
static void test_token_y_cuerpo_no_van_en_la_linea_de_comandos(void)
{
    for (g_curl_falla = 0; g_curl_falla < 2; g_curl_falla++)
    {
        SyncHttp r;
        g_curl_llamado = 0;
        sync_test_captura = curl_falso;
        int ok = sync_http_request("POST", "http://127.0.0.1/x", TOKEN_PRUEBA, CUERPO_PRUEBA, &r);
        sync_test_captura = NULL;
        TEST_ASSERT_EQUAL_INT(1, g_curl_llamado);
        TEST_ASSERT_EQUAL_INT(!g_curl_falla, ok);
        TEST_ASSERT_EQUAL_INT(g_curl_falla ? 0 : 200, r.status);
        sync_http_free(&r);
        TEST_ASSERT_FALSE(app_validate_file_exists(g_archivos_curl[0]));
        TEST_ASSERT_FALSE(app_validate_file_exists(g_archivos_curl[1]));
    }
}

int main(void)
{
    if (!fixture_iniciar(PERFIL_TEST, NULL, 0, NULL))
    {
        return 1;
    }
    /* Los fixtures estan junto a este archivo: tests/fixtures/sync_v2/. */
    snprintf(g_fixtures, sizeof(g_fixtures), "%s", __FILE__);
    char *barra = strrchr(g_fixtures, '/');
    char *contrabarra = strrchr(g_fixtures, '\\');
    char *fin = barra > contrabarra ? barra : contrabarra;
    snprintf(fin ? fin + 1 : g_fixtures, sizeof(g_fixtures) - (size_t)(fin ? fin + 1 - g_fixtures : 0),
             "fixtures/sync_v2/");

    UNITY_BEGIN();

    RUN_TEST(test_migracion_desde_v1);
    RUN_TEST(test_triggers_encolan_cambios);
    RUN_TEST(test_fixtures_ida_y_vuelta);
    RUN_TEST(test_registro_invalido_no_se_aplica);
    RUN_TEST(test_lww);
    RUN_TEST(test_conflicto);
    RUN_TEST(test_conflicto_gana_local);
    RUN_TEST(test_lapida_borra_o_desactiva);
    RUN_TEST(test_entero_desde_json_fuera_de_rango);
    RUN_TEST(test_relacion_pendiente_se_resuelve);
    RUN_TEST(test_cursor_por_pagina);
    RUN_TEST(test_refresh_ok_renueva_token);
    RUN_TEST(test_refresh_rechazado_corta_sin_tocar_nada);
    RUN_TEST(test_subida_nueva_sin_consulta_previa);
    RUN_TEST(test_subida_nueva_que_ya_existe_se_confirma);
    RUN_TEST(test_subida_nueva_que_ya_existe_distinta_es_conflicto);
    RUN_TEST(test_subida_ya_sincronizada_consulta_antes);
    RUN_TEST(test_argumento_datos_con_espacios_llega_entero);
    RUN_TEST(test_token_y_cuerpo_no_van_en_la_linea_de_comandos);

    return fixture_terminar();
}
