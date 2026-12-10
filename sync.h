/**
 * @file sync.h
 * @brief Sincronizacion v2 de canchas, camisetas, botines y partidos con
 * PocketBase (contrato en MiFutbolServidor/CONTRATO_SYNC.md).
 *
 * MiFutbolC sigue siendo local-first: SQLite es la fuente de trabajo. La cola
 * `sync_dirty (entidad, uuid)` se alimenta de triggers sobre las 4 tablas, de
 * modo que alta, modificacion, borrado e importaciones quedan pendientes sin
 * tocar cada modulo. Lo que aplica la sincronizacion nunca se encola.
 */

#ifndef SYNC_H
#define SYNC_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SYNC_URL_SIZE 512
#define SYNC_TOKEN_SIZE 1024
#define SYNC_UUID_SIZE 64
#define SYNC_ERROR_SIZE 512

/** Configuracion persistida en la tabla `sync_config`. */
typedef struct
{
    char url_local[SYNC_URL_SIZE];
    char url_remota[SYNC_URL_SIZE];
    char email[256];
    char token[SYNC_TOKEN_SIZE];
    char user_id[128];
    char servidor_activo[SYNC_URL_SIZE];
    char ultima_sync[64];
    int auto_sync;
} SyncConfig;

/** Operacion pendiente de la cola local. */
typedef struct
{
    int id;
    char entidad[16];
    char uuid[SYNC_UUID_SIZE];
    char operacion[16];
    char estado[16];
    char ultimo_error[SYNC_ERROR_SIZE];
    char creado_en[64];
} SyncDirty;

/** Conflicto entre una version local y una remota. */
typedef struct
{
    int id;
    char entidad[16];
    char uuid[SYNC_UUID_SIZE];
    char *local_json;
    char *remoto_json;
} SyncConflicto;

/** Resumen de una sincronizacion. */
typedef struct
{
    int enviados;
    int importados;
    int eliminados;
    int conflictos;
    int errores;
    char servidor[SYNC_URL_SIZE];
    int sesion_vencida; /* auth-refresh dio 401/403: hay que volver a iniciar sesion */
} SyncResultado;

/* ------------------------------------------------------------------ Init/BD */

/** Crea tablas, triggers y columnas necesarias. Idempotente. */
[[nodiscard]] int sync_init_db(void);

/** Carga/guarda la configuracion. */
int sync_config_load(SyncConfig *cfg);
int sync_config_save(const SyncConfig *cfg);
int sync_config_set(const char *clave, const char *valor);
int sync_config_get(const char *clave, char *salida, size_t tam);

/* ------------------------------------------------------------------- Cola */

int sync_queue_next(SyncDirty *salida);
int sync_queue_mark_done(const char *uuid);
int sync_queue_mark_error(const char *uuid, const char *error);
int sync_queue_mark_conflict(const char *uuid);
int sync_queue_count_pending(void);
int sync_queue_count_conflicts(void);
[[nodiscard]] int sync_queue_enqueue_all(void);

int sync_conflict_first(SyncConflicto *salida);
void sync_conflict_free(SyncConflicto *c);
int sync_conflict_resolve(int id, int conservar_local);

/* --------------------------------------------------------------- Operacion */

/** Baja (cancha, camiseta, botin, partido) y despues sube los pendientes. */
int sync_ejecutar(SyncResultado *resultado);

/** Marca todas las filas de las 4 entidades como pendientes y sincroniza. */
int sync_subir_todos(SyncResultado *resultado);

/** Menu interactivo del modulo (se registra en el menu principal). */
void menu_sincronizacion(void);

/* -------------------------------------------------------------- Utilidades */

/** Normaliza una URL (quita espacios y barras finales). Devuelve 1 si vale. */
int sync_normalizar_url(const char *entrada, char *salida, size_t tam);

/** Genera un UUID v4 en [salida]. */
void sync_uuid_generar(char *salida, size_t tam);

#ifdef UNIT_TEST
/* Ganchos de prueba: exponen la parte local (sin red) de la sincronizacion. */
/** Aplica un registro PB (JSON) de @p entidad como si viniera del servidor.
 *  Devuelve 1 aplicado, 0 ignorado, 2 conflicto y -1 invalido. */
int sync_test_aplicar_remoto(const char *entidad, const char *registro_json);
/** Aplica una pagina de la bajada ({"items":[...]}) y guarda el cursor. */
int sync_test_aplicar_pagina(const char *entidad, const char *pagina_json);
/** Payload v2 de la fila local (malloc, liberar con free). Con
 *  @p con_preservado = 0 se serializa como si la fila naciera localmente. */
char *sync_test_serializar(const char *entidad, const char *uuid, int con_preservado);
#endif

#ifdef __cplusplus
}
#endif

#endif /* SYNC_H */
