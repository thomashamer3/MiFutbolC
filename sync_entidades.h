#ifndef SYNC_ENTIDADES_H
#define SYNC_ENTIDADES_H

#include "sync.h"

/** Migra cancha, camiseta, botin y partido al esquema v2: uuid unico,
 *  actualizado_en UTC, sync_base, sync_payload, remoto_id, favorito y
 *  triggers que encolan los cambios locales. Idempotente. */
int sync_entidades_init_db(void);

/** Baja las 4 colecciones (cancha, camiseta, botin, partido) con el cursor
 *  del servidor. Devuelve 1, -1 (red/servidor) o -2 (sesion vencida). */
int sync_entidades_bajar(const char *base, const SyncConfig *cfg,
                         SyncResultado *res);

/** Sube los pendientes de las 4 colecciones con deteccion de conflicto.
 *  Devuelve 1, -1 (red/servidor) o -2 (sesion vencida). */
int sync_entidades_subir(const char *base, const SyncConfig *cfg,
                         SyncResultado *res);

/** Resuelve un conflicto: conserva la version local o aplica la remota. */
int sync_entidades_resolver(const char *entidad, const char *uuid,
                            const char *remoto_json, int conservar_local);

#endif /* SYNC_ENTIDADES_H */
