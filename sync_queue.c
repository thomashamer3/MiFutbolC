#include "sync_internal.h"
#include "sync_entidades.h"

#include "db.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void sync_texto_copiar(char *destino, size_t tam, const char *origen)
{
    if (!destino || tam == 0)
    {
        return;
    }
    if (!origen)
    {
        destino[0] = '\0';
        return;
    }
    snprintf(destino, tam, "%s", origen);
}

int sync_sql_ejecutar(const char *sql, const char *modulo_log)
{
    if (!db || !sql)
    {
        return 0;
    }
    char *error = NULL;
    int rc = sqlite3_exec(db, sql, NULL, NULL, &error);
    if (rc != SQLITE_OK)
    {
        if (error)
        {
            app_log_event(modulo_log, error);
            sqlite3_free(error);
        }
        return 0;
    }
    return 1;
}

static int ejecutar(const char *sql)
{
    return sync_sql_ejecutar(sql, "SYNC");
}

int sync_agregar_columna(const char *tabla, const char *columna, const char *definicion)
{
    if (sync_columna_existe(db, tabla, columna))
    {
        return 1;
    }
    char sql[512];
    snprintf(sql, sizeof(sql), "ALTER TABLE %s ADD COLUMN %s %s;", tabla, columna, definicion);
    return ejecutar(sql);
}

/* Tablas de apoyo: config (cursores incluidos), cola por entidad, conflictos
 * y lapidas locales (borrados pendientes de subir con su sync_base). */
static int asegurar_tablas(void)
{
    if (!db)
    {
        return 0;
    }
    const char *sql =
        "CREATE TABLE IF NOT EXISTS sync_config ("
        " clave TEXT PRIMARY KEY,"
        " valor TEXT,"
        " actualizado_en TEXT);"

        "CREATE TABLE IF NOT EXISTS sync_dirty ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " entidad TEXT NOT NULL DEFAULT 'partido',"
        " uuid TEXT,"
        " operacion TEXT NOT NULL DEFAULT 'upsert',"
        " estado TEXT NOT NULL DEFAULT 'pendiente',"
        " ultimo_error TEXT,"
        " creado_en TEXT NOT NULL);"

        "CREATE TABLE IF NOT EXISTS sync_conflicto ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " entidad TEXT NOT NULL DEFAULT 'partido',"
        " uuid TEXT NOT NULL UNIQUE,"
        " local_json TEXT,"
        " remoto_json TEXT,"
        " descripcion TEXT,"
        " creado_en TEXT NOT NULL);"

        "CREATE TABLE IF NOT EXISTS sync_tombstones ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " entidad TEXT NOT NULL,"
        " uuid TEXT NOT NULL,"
        " creado_en TEXT NOT NULL,"
        " sync_base TEXT,"
        " remoto_id TEXT);";

    /* Las bases v1 tienen estas tablas sin las columnas nuevas. */
    return ejecutar(sql) &&
           sync_agregar_columna("sync_dirty", "entidad", "TEXT NOT NULL DEFAULT 'partido'") &&
           sync_agregar_columna("sync_conflicto", "entidad", "TEXT NOT NULL DEFAULT 'partido'") &&
           sync_agregar_columna("sync_tombstones", "sync_base", "TEXT") &&
           sync_agregar_columna("sync_tombstones", "remoto_id", "TEXT") &&
           ejecutar("CREATE INDEX IF NOT EXISTS idx_sync_dirty_estado ON sync_dirty (estado, id);"
                    "CREATE INDEX IF NOT EXISTS idx_sync_dirty_entidad_uuid"
                    " ON sync_dirty (entidad, uuid);"
                    "CREATE UNIQUE INDEX IF NOT EXISTS idx_sync_tombstone_uuid"
                    " ON sync_tombstones (entidad, uuid);");
}

/* Deja en la cola una sola fila por entidad, uuid, operacion y estado y
 * descarta las filas sin uuid (no hay registro remoto al que referirse). */
static void compactar_cola(void)
{
    if (!ejecutar("BEGIN IMMEDIATE;"))
    {
        return;
    }
    if (ejecutar("DELETE FROM sync_dirty WHERE uuid IS NULL OR TRIM(uuid) = '';") &&
            ejecutar("DELETE FROM sync_dirty WHERE id NOT IN ("
                     " SELECT MIN(id) FROM sync_dirty"
                     " GROUP BY entidad, uuid, operacion, estado);"))
    {
        ejecutar("COMMIT;");
    }
    else
    {
        ejecutar("ROLLBACK;");
    }
}

int sync_init_db(void)
{
    if (!db)
    {
        return 0;
    }
    if (!asegurar_tablas() || !sync_entidades_init_db())
    {
        return 0;
    }
    compactar_cola();

    char valor[SYNC_URL_SIZE];
    if ((sync_config_get("url_local", valor, sizeof(valor)) != 1 || !valor[0]) &&
            utils_get_env_var_copy("MIFUTBOL_SYNC_URL", valor, sizeof(valor)) &&
            valor[0])
    {
        sync_config_set("url_local", valor);
    }
    if ((sync_config_get("email", valor, sizeof(valor)) != 1 || !valor[0]) &&
            utils_get_env_var_copy("MIFUTBOL_SYNC_EMAIL", valor, sizeof(valor)) &&
            valor[0])
    {
        sync_config_set("email", valor);
    }
    return 1;
}

int sync_config_get(const char *clave, char *salida, size_t tam)
{
    if (salida && tam)
    {
        salida[0] = '\0';
    }
    if (!db || !clave || !salida)
    {
        return 0;
    }
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db,
                           "SELECT valor FROM sync_config WHERE clave=? LIMIT 1;",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, clave, -1, DB_TRANSIENT);
    int ok = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        sync_texto_copiar(salida, tam, (const char *)sqlite3_column_text(stmt, 0));
        ok = 1;
    }
    sqlite3_finalize(stmt);
    return ok;
}

int sync_config_set(const char *clave, const char *valor)
{
    if (!db || !clave)
    {
        return 0;
    }
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db,
                           "INSERT INTO sync_config (clave, valor, actualizado_en)"
                           " VALUES (?, ?, datetime('now','localtime'))"
                           " ON CONFLICT(clave) DO UPDATE SET valor=excluded.valor,"
                           " actualizado_en=excluded.actualizado_en;",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        app_log_event("SYNC", sqlite3_errmsg(db));
        return 0;
    }
    sqlite3_bind_text(stmt, 1, clave, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 2, valor ? valor : "", -1, DB_TRANSIENT);
    int ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    if (!ok)
    {
        char mensaje[192];
        snprintf(mensaje, sizeof(mensaje), "No se pudo guardar %.40s: %.100s", clave,
                 sqlite3_errmsg(db));
        app_log_event("SYNC", mensaje);
    }
    return ok;
}

int sync_config_load(SyncConfig *cfg)
{
    if (!cfg)
    {
        return 0;
    }
    memset(cfg, 0, sizeof(*cfg));
    sync_config_get("url_local", cfg->url_local, sizeof(cfg->url_local));
    sync_config_get("url_remota", cfg->url_remota, sizeof(cfg->url_remota));
    sync_config_get("email", cfg->email, sizeof(cfg->email));
    sync_config_get("token", cfg->token, sizeof(cfg->token));
    sync_config_get("user_id", cfg->user_id, sizeof(cfg->user_id));
    sync_config_get("servidor_activo", cfg->servidor_activo,
                    sizeof(cfg->servidor_activo));
    sync_config_get("ultima_sync", cfg->ultima_sync, sizeof(cfg->ultima_sync));
    char auto_sync[8];
    sync_config_get("auto_sync", auto_sync, sizeof(auto_sync));
    cfg->auto_sync = texto_a_int(auto_sync, 0) == 1;
    return 1;
}

int sync_config_save(const SyncConfig *cfg)
{
    if (!cfg)
    {
        return 0;
    }
    char auto_sync[8];
    snprintf(auto_sync, sizeof(auto_sync), "%d", cfg->auto_sync ? 1 : 0);
    return sync_config_set("url_local", cfg->url_local) &&
           sync_config_set("url_remota", cfg->url_remota) &&
           sync_config_set("email", cfg->email) &&
           sync_config_set("token", cfg->token) &&
           sync_config_set("user_id", cfg->user_id) &&
           sync_config_set("servidor_activo", cfg->servidor_activo) &&
           sync_config_set("ultima_sync", cfg->ultima_sync) &&
           sync_config_set("auto_sync", auto_sync);
}

int sync_queue_next(SyncDirty *salida)
{
    if (!db || !salida)
    {
        return 0;
    }
    memset(salida, 0, sizeof(*salida));
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db,
                           "SELECT id, entidad, uuid, operacion, estado,"
                           " COALESCE(ultimo_error,''), COALESCE(creado_en,'')"
                           " FROM sync_dirty"
                           " WHERE estado IN ('pendiente','error')"
                           " ORDER BY id ASC LIMIT 1;",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    int ok = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        salida->id = sqlite3_column_int(stmt, 0);
        sync_texto_copiar(salida->entidad, sizeof(salida->entidad),
                          (const char *)sqlite3_column_text(stmt, 1));
        sync_texto_copiar(salida->uuid, sizeof(salida->uuid),
                          (const char *)sqlite3_column_text(stmt, 2));
        sync_texto_copiar(salida->operacion, sizeof(salida->operacion),
                          (const char *)sqlite3_column_text(stmt, 3));
        sync_texto_copiar(salida->estado, sizeof(salida->estado),
                          (const char *)sqlite3_column_text(stmt, 4));
        sync_texto_copiar(salida->ultimo_error, sizeof(salida->ultimo_error),
                          (const char *)sqlite3_column_text(stmt, 5));
        sync_texto_copiar(salida->creado_en, sizeof(salida->creado_en),
                          (const char *)sqlite3_column_text(stmt, 6));
        ok = 1;
    }
    sqlite3_finalize(stmt);
    return ok;
}

int sync_queue_mark_done(const char *uuid)
{
    if (!db || !uuid)
    {
        return 0;
    }
    /* Una fila sin uuid no coincide con "uuid=?": hay que borrarla aparte o
     * la subida la volveria a tomar indefinidamente. */
    if (uuid[0] == '\0')
    {
        return ejecutar("DELETE FROM sync_dirty WHERE uuid IS NULL OR TRIM(uuid) = '';");
    }
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, "DELETE FROM sync_dirty WHERE uuid=?;", -1,
                           &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, uuid, -1, DB_TRANSIENT);
    int ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

int sync_queue_mark_error(const char *uuid, const char *error)
{
    if (!db || !uuid)
    {
        return 0;
    }
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db,
                           "UPDATE sync_dirty SET estado='error', ultimo_error=?"
                           " WHERE uuid=?;",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, error ? error : "Error de sincronizacion", -1,
                      DB_TRANSIENT);
    sqlite3_bind_text(stmt, 2, uuid, -1, DB_TRANSIENT);
    int ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

int sync_queue_mark_conflict(const char *uuid)
{
    if (!db || !uuid)
    {
        return 0;
    }
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db,
                           "UPDATE sync_dirty SET estado='conflicto' WHERE uuid=?;",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, uuid, -1, DB_TRANSIENT);
    int ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

int sync_queue_count_pending(void)
{
    if (!db)
    {
        return 0;
    }
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db,
                           "SELECT COUNT(DISTINCT uuid) FROM sync_dirty"
                           " WHERE estado IN ('pendiente','error');",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    int total = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        total = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return total;
}

int sync_queue_count_conflicts(void)
{
    if (!db)
    {
        return 0;
    }
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, "SELECT COUNT(*) FROM sync_conflicto;", -1, &stmt,
                           NULL) != SQLITE_OK)
    {
        return 0;
    }
    int total = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        total = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return total;
}

int sync_conflict_first(SyncConflicto *salida)
{
    if (!db || !salida)
    {
        return 0;
    }
    memset(salida, 0, sizeof(*salida));
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db,
                           "SELECT id, uuid, COALESCE(local_json,''),"
                           " COALESCE(remoto_json,''), entidad"
                           " FROM sync_conflicto ORDER BY id ASC LIMIT 1;",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    int ok = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        salida->id = sqlite3_column_int(stmt, 0);
        sync_texto_copiar(salida->uuid, sizeof(salida->uuid),
                          (const char *)sqlite3_column_text(stmt, 1));
        const char *local = (const char *)sqlite3_column_text(stmt, 2);
        const char *remoto = (const char *)sqlite3_column_text(stmt, 3);
        salida->local_json = local ? strdup(local) : NULL;
        salida->remoto_json = remoto ? strdup(remoto) : NULL;
        sync_texto_copiar(salida->entidad, sizeof(salida->entidad),
                          (const char *)sqlite3_column_text(stmt, 4));
        ok = 1;
    }
    sqlite3_finalize(stmt);
    return ok;
}

void sync_conflict_free(SyncConflicto *c)
{
    if (!c)
    {
        return;
    }
    free(c->local_json);
    free(c->remoto_json);
    c->local_json = NULL;
    c->remoto_json = NULL;
}
