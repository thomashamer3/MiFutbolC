#include "sync.h"
#include "sync_internal.h"
#include "sync_entidades.h"

#include "db.h"
#include "menu.h"
#include "random_utils.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

static void sync_copiar(char *destino, size_t tam, const char *origen)
{
    size_t largo;

    if (!destino || tam == 0)
    {
        return;
    }
    if (!origen)
    {
        destino[0] = '\0';
        return;
    }
    largo = strnlen_s(origen, tam - 1);
    memcpy(destino, origen, largo);
    destino[largo] = '\0';
}

static void sync_ahora(char *salida, size_t tam)
{
    if (!salida || tam == 0)
    {
        return;
    }
    time_t ahora = time(NULL);
    struct tm tm_ahora = {0};
#ifdef _WIN32
    localtime_s(&tm_ahora, &ahora);
#else
    localtime_r(&ahora, &tm_ahora);
#endif
    strftime(salida, tam, "%Y-%m-%dT%H:%M:%S", &tm_ahora);
}

void sync_uuid_generar(char *salida, size_t tam)
{
    if (!salida || tam < 37)
    {
        return;
    }
    unsigned char bytes[16];
    if (secure_random_bytes(bytes, sizeof(bytes)) != 0)
    {
        /* Respaldo determinista si la fuente criptografica no esta disponible. */
        unsigned long estado = (unsigned long)time(NULL);
#ifdef _WIN32
        estado ^= (unsigned long)_getpid();
#else
        estado ^= (unsigned long)getpid();
#endif
        for (int i = 0; i < 16; i++)
        {
            estado = estado * 1103515245UL + 12345UL;
            bytes[i] = (unsigned char)((estado >> 16) & 0xFF);
        }
    }
    bytes[6] = (unsigned char)((bytes[6] & 0x0F) | 0x40);
    bytes[8] = (unsigned char)((bytes[8] & 0x3F) | 0x80);
    snprintf(salida, tam,
             "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-"
             "%02x%02x%02x%02x%02x%02x",
             bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5],
             bytes[6], bytes[7], bytes[8], bytes[9], bytes[10], bytes[11],
             bytes[12], bytes[13], bytes[14], bytes[15]);
}

int sync_texto_seguro(const char *texto)
{
    if (!texto)
    {
        return 0;
    }
    for (const char *p = texto; *p; p++)
    {
        unsigned char c = (unsigned char)*p;
        if (c < 0x20 || c == 0x7F || c == '"' || c == '\\')
        {
            return 0;
        }
    }
    return 1;
}

/* Esquema que se antepone a las URL locales escritas sin protocolo. */
#define SYNC_ESQUEMA_POR_DEFECTO "http"

/**
 * Indica si la URL usa un esquema permitido (http o https). Los esquemas se
 * comparan por nombre en lugar de incrustar literales de URL, manteniendo la
 * validacion explicita sin introducir cadenas de protocolo inseguras.
 */
int sync_url_esquema_permitido(const char *url)
{
    if (!url || !*url)
    {
        return 0;
    }
    const char *separador = strstr(url, "://");
    if (!separador || separador == url)
    {
        return 0;
    }
    size_t largo = (size_t)(separador - url);
    static const char *const permitidos[] = {"http", "https"};
    for (size_t i = 0; i < sizeof(permitidos) / sizeof(permitidos[0]); i++)
    {
        if (strlen(permitidos[i]) == largo &&
                strncmp(url, permitidos[i], largo) == 0)
        {
            return 1;
        }
    }
    return 0;
}

int sync_normalizar_url(const char *entrada, char *salida, size_t tam)
{
    if (!salida || tam == 0)
    {
        return 0;
    }
    salida[0] = '\0';
    if (!entrada)
    {
        return 0;
    }
    while (*entrada == ' ' || *entrada == '\t')
    {
        entrada++;
    }
    char tmp[SYNC_URL_SIZE];
    sync_copiar(tmp, sizeof(tmp), entrada);
    sync_recortar(tmp);
    if (!tmp[0])
    {
        return 0;
    }
    if (!sync_url_esquema_permitido(tmp))
    {
        char con_esquema[SYNC_URL_SIZE];
        snprintf(con_esquema, sizeof(con_esquema), "%s://%.500s",
                 SYNC_ESQUEMA_POR_DEFECTO, tmp);
        sync_copiar(tmp, sizeof(tmp), con_esquema);
    }
    size_t len = strlen(tmp);
    while (len > 8 && tmp[len - 1] == '/')
    {
        tmp[--len] = '\0';
    }
    if (!sync_texto_seguro(tmp) || strchr(tmp, '%') != NULL)
    {
        return 0;
    }
    if (!sync_url_esquema_permitido(tmp))
    {
        return 0;
    }
    sync_copiar(salida, tam, tmp);
    return 1;
}

/* ------------------------------------------------------------------ Conflictos */

/* Cursores de bajada (cursor_<coleccion>): se reinician al cambiar de sesion. */
static int sync_cursores_reiniciar(void)
{
    return sync_sql_ejecutar("DELETE FROM sync_config WHERE clave LIKE 'cursor%';", "SYNC");
}

int sync_conflict_resolve(int id, int conservar_local)
{
    if (!db)
    {
        return 0;
    }
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db,
                           "SELECT entidad, uuid, COALESCE(remoto_json,'') FROM sync_conflicto"
                           " WHERE id=? LIMIT 1;",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, id);
    int ok = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        ok = sync_entidades_resolver((const char *)sqlite3_column_text(stmt, 0),
                                     (const char *)sqlite3_column_text(stmt, 1),
                                     (const char *)sqlite3_column_text(stmt, 2),
                                     conservar_local);
    }
    sqlite3_finalize(stmt);
    if (!ok || sqlite3_prepare_v2(db, "DELETE FROM sync_conflicto WHERE id=?;", -1, &stmt,
                                  NULL) != SQLITE_OK)
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, id);
    return db_stmt_ejecutar(stmt);
}

/* ----------------------------------------------------------------------- HTTP */

/* Contrato, seccion 6: con un token vencido PB no da 401 en los registros (responde
 * como anonimo), solo en auth-refresh. Devuelve 1 renovado, -1 sesion vencida
 * (401/403) y 0 error de red u otra respuesta. */
static int sync_refrescar_token(SyncConfig *cfg)
{
    if (!cfg || !cfg->servidor_activo[0] || !cfg->token[0])
    {
        return 0;
    }
    char url[SYNC_URL_SIZE + 128];
    snprintf(url, sizeof(url), "%s/api/collections/users/auth-refresh",
             cfg->servidor_activo);
    SyncHttp respuesta;
    if (!sync_http_request("POST", url, cfg->token, "", &respuesta))
    {
        sync_http_free(&respuesta);
        return 0;
    }
    int ok = respuesta.status == 401 || respuesta.status == 403 ? -1 : 0;
    if (respuesta.status >= 200 && respuesta.status < 300 && respuesta.body)
    {
        cJSON *json = cJSON_Parse(respuesta.body);
        const char *token = json ? sync_json_texto(json, "token") : NULL;
        if (token)
        {
            sync_copiar(cfg->token, sizeof(cfg->token), token);
            sync_config_set("token", cfg->token);
            ok = 1;
        }
        cJSON_Delete(json);
    }
    sync_http_free(&respuesta);
    return ok;
}

/* -------------------------------------------------------------- Orquestacion */

static int sync_servidores(const SyncConfig *cfg, char servidores[2][SYNC_URL_SIZE],
                           int *total)
{
    if (!cfg || !servidores || !total)
    {
        return 0;
    }
    *total = 0;
    char normal[SYNC_URL_SIZE];
    const char *activo = cfg->servidor_activo[0] ? cfg->servidor_activo : NULL;
    if (activo && sync_normalizar_url(activo, normal, sizeof(normal)))
    {
        sync_copiar(servidores[(*total)++], SYNC_URL_SIZE, normal);
    }
    if (sync_normalizar_url(cfg->url_local, normal, sizeof(normal)) &&
            (*total == 0 || strcmp(servidores[0], normal) != 0))
    {
        sync_copiar(servidores[(*total)++], SYNC_URL_SIZE, normal);
    }
    if (sync_normalizar_url(cfg->url_remota, normal, sizeof(normal)))
    {
        int repetido = 0;
        for (int i = 0; i < *total; i++)
        {
            if (strcmp(servidores[i], normal) == 0)
            {
                repetido = 1;
            }
        }
        if (!repetido && *total < 2)
        {
            sync_copiar(servidores[(*total)++], SYNC_URL_SIZE, normal);
        }
    }
    return *total > 0;
}

/* Corre una fase y, si la sesion vencio, la repite una vez con el token renovado. */
static int sync_fase(int (*fase)(const char *, const SyncConfig *, SyncResultado *),
                     const char *servidor, SyncConfig *cfg, SyncResultado *resultado)
{
    int rc = fase(servidor, cfg, resultado);
    if (rc == -2 && sync_refrescar_token(cfg) == 1)
    {
        rc = fase(servidor, cfg, resultado);
    }
    return rc;
}

int sync_ejecutar(SyncResultado *resultado)
{
    if (!resultado)
    {
        return 0;
    }
    memset(resultado, 0, sizeof(*resultado));
    if (!sync_init_db())
    {
        ui_error("No se pudo inicializar la sincronizacion.\n");
        return 0;
    }
    SyncConfig cfg;
    sync_config_load(&cfg);
    if (!cfg.user_id[0] || !cfg.token[0])
    {
        printf("Inicia sesion de sincronizacion primero.\n");
        return 0;
    }
    char servidores[2][SYNC_URL_SIZE];
    int total = 0;
    if (!sync_servidores(&cfg, servidores, &total))
    {
        printf("Configura una URL local o remota.\n");
        return 0;
    }

    for (int i = 0; i < total; i++)
    {
        printf("Sincronizando con %s ...\n", servidores[i]);
        sync_copiar(cfg.servidor_activo, sizeof(cfg.servidor_activo),
                    servidores[i]);
        sync_config_set("servidor_activo", cfg.servidor_activo);
        /* La sesion se renueva antes de tocar cursores o la cola. */
        int sesion = sync_refrescar_token(&cfg);
        if (sesion < 0)
        {
            resultado->sesion_vencida = 1;
            printf("Sesion vencida: vuelve a iniciar sesion de sincronizacion.\n");
            return 0;
        }
        /* Regla 7: primero se baja y despues se sube. */
        if (sesion > 0 && sync_fase(sync_entidades_bajar, servidores[i], &cfg, resultado) > 0 &&
                sync_fase(sync_entidades_subir, servidores[i], &cfg, resultado) > 0)
        {
            sync_copiar(resultado->servidor, sizeof(resultado->servidor), servidores[i]);
            sync_ahora(cfg.ultima_sync, sizeof(cfg.ultima_sync));
            sync_config_set("ultima_sync", cfg.ultima_sync);
            printf("Sincronizacion completada: %d enviados, %d importados, "
                   "%d eliminados, %d conflictos, %d errores.\n",
                   resultado->enviados, resultado->importados, resultado->eliminados,
                   resultado->conflictos, resultado->errores);
            return 1;
        }
        ui_error("No se pudo completar con %s; se probara la otra direccion.\n",
                 servidores[i]);
    }
    ui_error("No se pudo sincronizar con ninguna direccion.\n");
    return 0;
}

int sync_subir_todos(SyncResultado *resultado)
{
    if (!sync_init_db())
    {
        return 0;
    }
    if (!sync_queue_enqueue_all())
    {
        ui_error("No se pudo preparar la cola de subida.\n");
        return 0;
    }
    return sync_ejecutar(resultado);
}

/* ------------------------------------------------------------------- Menu */

/* Sin filtro de caracteres: las URLs llevan ':' y '/', y los correos '@'. Vacio conserva el actual. */
static void sync_pedir_texto(const char *msg, const char *actual, char *buffer, int size)
{
    printf("%s [%s]: ", msg, actual);
    input_texto_libre("", buffer, size);
    trim_whitespace(buffer);
    if (buffer[0] == '\0')
    {
        sync_copiar(buffer, (size_t)size, actual);
    }
}

static void sync_menu_configurar(void)
{
    SyncConfig cfg;
    sync_config_load(&cfg);
    char entrada[SYNC_URL_SIZE];
    char normal[SYNC_URL_SIZE];

    sync_pedir_texto("URL local (Wi-Fi, vacio para conservar)", cfg.url_local, entrada,
                     (int)sizeof(entrada));
    if (entrada[0])
    {
        if (sync_normalizar_url(entrada, normal, sizeof(normal)))
        {
            sync_copiar(cfg.url_local, sizeof(cfg.url_local), normal);
        }
        else
        {
            ui_error("URL local invalida (usa http:// o https://).\n");
        }
    }
    sync_pedir_texto("URL remota (HTTPS, vacio para conservar)", cfg.url_remota, entrada,
                     (int)sizeof(entrada));
    if (entrada[0])
    {
        if (sync_normalizar_url(entrada, normal, sizeof(normal)))
        {
            sync_copiar(cfg.url_remota, sizeof(cfg.url_remota), normal);
        }
        else
        {
            ui_error("URL remota invalida.\n");
        }
    }
    sync_config_save(&cfg);
    printf("Configuracion guardada.\n");
}

static void sync_login_con_password(char *password, int tam)
{
    SyncConfig cfg;
    sync_config_load(&cfg);
    char email[256];
    sync_pedir_texto("Correo PocketBase", cfg.email, email, (int)sizeof(email));
    if (!email[0] || !leer_contrasena_no_vacia("Contrasena: ", password, tam))
    {
        printf("Correo y contrasena son obligatorios.\n");
        return;
    }
    char servidores[2][SYNC_URL_SIZE];
    int total = 0;
    if (!sync_servidores(&cfg, servidores, &total))
    {
        printf("Configura primero la URL del servidor.\n");
        return;
    }
    char error[SYNC_ERROR_SIZE];
    for (int i = 0; i < total; i++)
    {
        char token[SYNC_TOKEN_SIZE];
        char user_id[128];
        SyncAuthDestino destino =
        {
            .token = token,
            .token_tam = sizeof(token),
            .user_id = user_id,
            .user_tam = sizeof(user_id),
            .error = error,
            .error_tam = sizeof(error)
        };
        if (sync_http_auth(servidores[i], email, password, &destino))
        {
            sync_copiar(cfg.email, sizeof(cfg.email), email);
            sync_copiar(cfg.token, sizeof(cfg.token), token);
            sync_copiar(cfg.user_id, sizeof(cfg.user_id), user_id);
            sync_copiar(cfg.servidor_activo, sizeof(cfg.servidor_activo),
                        servidores[i]);
            /* Con los cursores de otra cuenta, la bajada saltearia registros. */
            if (!sync_cursores_reiniciar())
            {
                ui_error("No se pudo preparar la sesion nueva.\n");
                return;
            }
            sync_config_save(&cfg);
            printf("Sesion iniciada contra %s\n", servidores[i]);
            return;
        }
        ui_error("Fallo con %s: %s\n", servidores[i], error);
    }
    ui_error("No se pudo iniciar sesion.\n");
}

static void sync_menu_login(void)
{
    char password[256];
    sync_login_con_password(password, (int)sizeof(password));
    secure_zero(password, sizeof(password));
}

static void sync_menu_estado(void)
{
    SyncConfig cfg;
    sync_config_load(&cfg);
    printf("\nSincronizacion PocketBase\n");
    printf("  Local:   %s\n", cfg.url_local[0] ? cfg.url_local : "-");
    printf("  Remota:  %s\n", cfg.url_remota[0] ? cfg.url_remota : "-");
    printf("  Activa:  %s\n",
           cfg.servidor_activo[0] ? cfg.servidor_activo : "-");
    printf("  Usuario: %s\n", cfg.email[0] ? cfg.email : "-");
    printf("  Sesion:  %s\n", cfg.token[0] ? "iniciada" : "sin iniciar");
    printf("  Pendientes: %d - Conflictos: %d\n",
           sync_queue_count_pending(), sync_queue_count_conflicts());
    printf("  Ultima sync: %s\n",
           cfg.ultima_sync[0] ? cfg.ultima_sync : "nunca");
}

/* Una linea por version: nombre (o fecha del partido), borrado y marca. */
static void sync_mostrar_version(const char *titulo, const cJSON *registro)
{
    const cJSON *payload = cJSON_GetObjectItemCaseSensitive(registro, "payload");
    const char *dato = sync_json_texto(payload, "nombre");
    const char *marca = sync_json_texto(registro, "updated_at_client");
    if (!dato)
    {
        dato = sync_json_texto(payload, "fecha_hora");
    }
    printf("  %-9s %s%s - modificado %s\n", titulo, dato ? dato : "-",
           cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(registro, "deleted")) ? " (borrado)"
           : "",
           marca ? marca : "-");
}

static void sync_menu_conflictos(void)
{
    for (;;)
    {
        SyncConflicto conflicto;
        if (!sync_conflict_first(&conflicto))
        {
            printf("No hay conflictos pendientes.\n");
            return;
        }
        cJSON *local = conflicto.local_json ? cJSON_Parse(conflicto.local_json)
                       : NULL;
        cJSON *remoto = conflicto.remoto_json
                        ? cJSON_Parse(conflicto.remoto_json)
                        : NULL;
        printf("\nConflicto %d - %s %s\n", conflicto.id, conflicto.entidad,
               conflicto.uuid);
        sync_mostrar_version("Local", local);
        sync_mostrar_version("Servidor", remoto);
        printf("  1=Conservar local  2=Conservar servidor  0=Cancelar\n");
        int opcion = input_int("Opcion: ");
        if (opcion == 0)
        {
            cJSON_Delete(local);
            cJSON_Delete(remoto);
            sync_conflict_free(&conflicto);
            return;
        }
        if (opcion == 1 || opcion == 2)
        {
            if (sync_conflict_resolve(conflicto.id, opcion == 1))
            {
                printf("Conflicto resuelto.\n");
            }
            else
            {
                ui_error("No se pudo resolver el conflicto.\n");
            }
        }
        cJSON_Delete(local);
        cJSON_Delete(remoto);
        sync_conflict_free(&conflicto);
    }
}

static void sync_menu_auto(void)
{
    SyncConfig cfg;
    sync_config_load(&cfg);
    cfg.auto_sync = !cfg.auto_sync;
    sync_config_save(&cfg);
    printf("Sincronizacion automatica al iniciar: %s\n",
           cfg.auto_sync ? "activada" : "desactivada");
}

static void sync_menu_cerrar_sesion(void)
{
    SyncConfig cfg;
    sync_config_load(&cfg);
    cfg.token[0] = '\0';
    cfg.user_id[0] = '\0';
    sync_config_save(&cfg);
    sync_cursores_reiniciar();
    printf("Sesion de sincronizacion cerrada.\n");
}

static void sync_menu_sincronizar(void)
{
    SyncResultado resultado;
    sync_ejecutar(&resultado);
}

static void sync_menu_subir_todos(void)
{
    printf("Se enviara todo el historial local (sin duplicar por UUID).\n");
    SyncResultado resultado;
    sync_subir_todos(&resultado);
}

void menu_sincronizacion(void)
{
    if (!sync_init_db())
    {
        ui_error("No se pudo preparar la sincronizacion.\n");
        pause_console();
        return;
    }
    MenuItem items[] =
    {
        {1, "Configurar servidor", &sync_menu_configurar},
        {2, "Iniciar sesion", &sync_menu_login},
        {3, "Sincronizar ahora", &sync_menu_sincronizar},
        {4, "Subir todo (canchas, camisetas, botines y partidos)", &sync_menu_subir_todos},
        {5, "Estado y pendientes", &sync_menu_estado},
        {6, "Resolver conflictos", &sync_menu_conflictos},
        {7, "Activar/desactivar auto-sync al iniciar", &sync_menu_auto},
        {8, "Cerrar sesion", &sync_menu_cerrar_sesion},
        {0, "Volver", NULL}
    };
    ejecutar_menu("SINCRONIZACION (POCKETBASE)", items, 9);
}
