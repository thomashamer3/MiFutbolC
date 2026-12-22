#include "sync_internal.h"

#include "compat_port.h"
#include "utils.h"

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SYNC_BUF 8192
#define SYNC_MARCA "__MIFUTBOL_STATUS__:"

static int caracteres_seguros_url(const char *url)
{
    if (!url || !*url)
    {
        return 0;
    }
    if (!sync_url_esquema_permitido(url))
    {
        return 0;
    }
    for (const char *p = url; *p; p++)
    {
        unsigned char c = (unsigned char)*p;
        if (c < 0x20 || c == 0x7F)
        {
            return 0;
        }
        /* Se descartan caracteres que rompen la linea de comandos de cmd. */
        if (c == '"' || c == '\\')
        {
            return 0;
        }
    }
    return 1;
}

static int token_seguro(const char *token)
{
    if (!token || !*token)
    {
        return 0;
    }
    for (const char *p = token; *p; p++)
    {
        unsigned char c = (unsigned char)*p;
        if (!(isalnum(c) || c == '.' || c == '-' || c == '_' || c == '~' ||
                c == '+' || c == '/' || c == '='))
        {
            return 0;
        }
    }
    return 1;
}

/* Escribe @p contenido en un archivo temporal que solo puede leer el usuario:
 * lleva la contrasena o el token. */
static char *escribir_temporal(const char *contenido)
{
    char ruta[1024];
    if (!app_ruta_temporal(ruta, sizeof(ruta)))
    {
        return NULL;
    }

    FILE *f = NULL;
    if (fopen_s(&f, ruta, "wb") != 0 || !f)
    {
        remove(ruta);
        return NULL;
    }
    size_t largo = contenido ? strlen(contenido) : 0;
    int ok = largo == 0 || fwrite(contenido, 1, largo, f) == largo;
    /* Un cuerpo cortado se enviaria al servidor como si estuviera completo. */
    if (!app_fclose_escritura(f) || !ok)
    {
        remove(ruta);
        return NULL;
    }
    char *copia = strdup(ruta);
    if (!copia)
    {
        remove(ruta);
    }
    return copia;
}

static void liberar_temporal(char *temporal)
{
    if (temporal)
    {
        remove(temporal);
        free(temporal);
    }
}

static int parsear_respuesta_http(char *datos, int rc, SyncHttp *salida)
{
    char *marca = strstr(datos, SYNC_MARCA);
    if (!marca)
    {
        salida->error = rc == 0 ? strdup("Respuesta HTTP invalida")
                        : strdup("No se pudo conectar al servidor");
        return 0;
    }
    salida->status = texto_a_int(marca + strlen(SYNC_MARCA), 0);
    *marca = '\0';
    size_t len = strlen(datos);
    while (len > 0 && (datos[len - 1] == '\n' || datos[len - 1] == '\r'))
    {
        datos[--len] = '\0';
    }
    salida->body = datos;
    if (salida->status == 0)
    {
        salida->error = (salida->body && *salida->body)
                        ? strdup(salida->body)
                        : strdup("No se pudo conectar al servidor");
    }
    return 1;
}

/* Valida metodo, URL y token; si algo falla deja el motivo en @p salida. */
static int validar_peticion(const char *metodo, const char *url, const char *token,
                            SyncHttp *salida)
{
    if (!metodo || !url || !caracteres_seguros_url(url))
    {
        salida->error = strdup("URL de servidor invalida");
        return 0;
    }
    if (token && *token && !token_seguro(token))
    {
        salida->error = strdup("Token de sesion invalido");
        return 0;
    }
    return 1;
}

/* Textos de argv que se arman con snprintf: viven mientras corre curl. */
typedef struct
{
    char argumento_auth[SYNC_BUF];
    char argumento_datos[SYNC_BUF];
    char formato_salida[64];
} SyncCurlBuffers;

/* Argumento "@archivo" con el que curl lee un dato desde @p ruta. */
static void argumento_archivo(char *salida, size_t tam, const char *ruta)
{
#ifdef _WIN32
    /* La carpeta temporal puede tener espacios (perfil "Juan Perez"). */
    snprintf(salida, tam, "\"@%s\"", ruta);
#else
    snprintf(salida, tam, "@%s", ruta);
#endif
}

/* Arma la linea de comandos de curl en @p argv (24 lugares, termina en NULL).
 * El token y el cuerpo van en archivos: la linea de comandos la puede leer
 * cualquier otro proceso. */
static void armar_argv_curl(const char **argv, SyncCurlBuffers *buf, const char *metodo,
                            const char *url, const char *archivo_auth, const char *temporal)
{
    int argc = 0;

    argv[argc++] = app_ruta_curl();
    argv[argc++] = "--silent";
    argv[argc++] = "--show-error";
    argv[argc++] = "--location";
    argv[argc++] = "--connect-timeout";
    argv[argc++] = "5";
    argv[argc++] = "--max-time";
    argv[argc++] = "25";
    argv[argc++] = "--compressed";
    argv[argc++] = "-X";
    argv[argc++] = metodo;
    argv[argc++] = "-H";
    /* Sin espacios: _spawnvp de Windows no entrecomilla los argumentos. */
    argv[argc++] = "Accept:application/json";
    if (archivo_auth)
    {
        argumento_archivo(buf->argumento_auth, sizeof(buf->argumento_auth), archivo_auth);
        argv[argc++] = "-H";
        argv[argc++] = buf->argumento_auth;
    }
    if (temporal)
    {
        argumento_archivo(buf->argumento_datos, sizeof(buf->argumento_datos), temporal);
        argv[argc++] = "-H";
        argv[argc++] = "Content-Type:application/json";
        argv[argc++] = "--data-binary";
        argv[argc++] = buf->argumento_datos;
    }
    snprintf(buf->formato_salida, sizeof(buf->formato_salida), "\n%s%%{http_code}", SYNC_MARCA);
    argv[argc++] = "-w";
    argv[argc++] = buf->formato_salida;
    argv[argc++] = url;
    argv[argc] = NULL;
}

#ifdef UNIT_TEST
int (*sync_test_captura)(const char *const argv[], char **salida, int *codigo_salida);
int (*sync_test_http)(const char *, const char *, const char *, const char *,
                      SyncHttp *) = NULL;

const char *sync_test_argumento_datos(const char *temporal)
{
    static SyncCurlBuffers buf;
    const char *argv[24];
    armar_argv_curl(argv, &buf, "POST", "http://127.0.0.1", NULL, temporal);
    return buf.argumento_datos;
}
#endif

/* Archivo con el encabezado Authorization para "curl -H @archivo". */
static char *escribir_encabezado_auth(const char *token)
{
    char encabezado[SYNC_BUF];
    int largo = snprintf(encabezado, sizeof(encabezado), "Authorization: %s\n", token);
    char *ruta = largo > 0 && (size_t)largo < sizeof(encabezado) ? escribir_temporal(encabezado)
                 : NULL;
    secure_zero(encabezado, sizeof(encabezado));
    return ruta;
}

static int ejecutar_curl(const char *const argv[], char **datos, int *rc)
{
#ifdef UNIT_TEST
    if (sync_test_captura)
    {
        return sync_test_captura(argv, datos, rc);
    }
#endif
    return app_executar_captura(argv, datos, rc);
}

int sync_http_request(const char *metodo, const char *url, const char *token,
                      const char *body, SyncHttp *salida)
{
    if (!salida)
    {
        return 0;
    }
    memset(salida, 0, sizeof(*salida));
    if (!validar_peticion(metodo, url, token, salida))
    {
        return 0;
    }
#ifdef UNIT_TEST
    if (sync_test_http)
    {
        return sync_test_http(metodo, url, token, body, salida);
    }
#endif

    char *archivo_auth = NULL;
    if (token && *token)
    {
        archivo_auth = escribir_encabezado_auth(token);
        if (!archivo_auth)
        {
            salida->error = strdup("No se pudo preparar el token de sesion");
            return 0;
        }
    }

    char *temporal = NULL;
    if (body && *body)
    {
        temporal = escribir_temporal(body);
        if (!temporal)
        {
            liberar_temporal(archivo_auth);
            salida->error = strdup("No se pudo preparar el cuerpo HTTP");
            return 0;
        }
    }

    SyncCurlBuffers buf;
    const char *argv[24];
    armar_argv_curl(argv, &buf, metodo, url, archivo_auth, temporal);

    char *datos = NULL;
    int rc = 0;
    int ejecutado = ejecutar_curl(argv, &datos, &rc);
    liberar_temporal(archivo_auth);
    liberar_temporal(temporal);
    if (!ejecutado)
    {
        salida->error = strdup("No se pudo ejecutar curl");
        return 0;
    }
    if (!parsear_respuesta_http(datos, rc, salida))
    {
        free(datos);
        return 0;
    }
    return 1;
}

void sync_http_free(SyncHttp *respuesta)
{
    if (!respuesta)
    {
        return;
    }
    free(respuesta->body);
    free(respuesta->error);
    respuesta->body = NULL;
    respuesta->error = NULL;
}

static void auth_error(SyncAuthDestino *destino, const char *mensaje)
{
    if (destino && destino->error && destino->error_tam)
    {
        snprintf(destino->error, destino->error_tam, "%s", mensaje);
    }
}

static void auth_error_status(SyncAuthDestino *destino, int status)
{
    if (!destino || !destino->error || !destino->error_tam)
    {
        return;
    }
    if (status == 400 || status == 401)
    {
        snprintf(destino->error, destino->error_tam,
                 "Correo o contrasena incorrectos");
    }
    else
    {
        snprintf(destino->error, destino->error_tam,
                 "El servidor rechazo el inicio de sesion (%d)", status);
    }
}

static char *auth_cuerpo_json(const char *email, const char *password)
{
    cJSON *cuerpo = cJSON_CreateObject();
    if (!cuerpo)
    {
        return NULL;
    }
    cJSON_AddStringToObject(cuerpo, "identity", email);
    cJSON_AddStringToObject(cuerpo, "password", password);
    char *json = sync_json_imprimir(cuerpo);
    cJSON_Delete(cuerpo);
    return json;
}

static int auth_extraer_campos(const char *body, SyncAuthDestino *destino)
{
    cJSON *raiz = body ? cJSON_Parse(body) : NULL;
    if (!raiz)
    {
        auth_error(destino, "Respuesta de autenticacion invalida");
        return 0;
    }
    const char *tok = sync_json_texto(raiz, "token");
    const cJSON *record = cJSON_GetObjectItemCaseSensitive(raiz, "record");
    const char *uid = record ? sync_json_texto(record, "id") : NULL;
    int ok = 0;
    if (!tok || !uid)
    {
        auth_error(destino, "El servidor no devolvio token/usuario");
    }
    else
    {
        snprintf(destino->token, destino->token_tam, "%s", tok);
        snprintf(destino->user_id, destino->user_tam, "%s", uid);
        ok = 1;
    }
    cJSON_Delete(raiz);
    return ok;
}

int sync_http_auth(const char *base, const char *email, const char *password,
                   SyncAuthDestino *destino)
{
    if (!base || !email || !password || !destino || !destino->token ||
            !destino->user_id)
    {
        return 0;
    }
    destino->token[0] = '\0';
    destino->user_id[0] = '\0';

    char *json = auth_cuerpo_json(email, password);
    if (!json)
    {
        return 0;
    }

    char url[SYNC_URL_SIZE + 128];
    snprintf(url, sizeof(url), "%s/api/collections/users/auth-with-password",
             base);
    SyncHttp respuesta;
    int ok = sync_http_request("POST", url, NULL, json, &respuesta);
    secure_zero(json, strlen(json)); /* lleva la contrasena en claro */
    free(json);
    if (!ok)
    {
        auth_error(destino, respuesta.error ? respuesta.error : "Error de red");
        sync_http_free(&respuesta);
        return 0;
    }

    if (respuesta.status < 200 || respuesta.status >= 300)
    {
        auth_error_status(destino, respuesta.status);
        sync_http_free(&respuesta);
        return 0;
    }

    ok = auth_extraer_campos(respuesta.body, destino);
    sync_http_free(&respuesta);
    return ok;
}

const char *sync_json_texto(const cJSON *obj, const char *clave)
{
    if (!obj || !clave)
    {
        return NULL;
    }
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, clave);
    return cJSON_IsString(item) ? item->valuestring : NULL;
}

int sync_json_copiar_texto(const cJSON *obj, const char *clave, char *salida,
                           size_t tam)
{
    if (!salida || tam == 0)
    {
        return 0;
    }
    salida[0] = '\0';
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, clave);
    if (!item)
    {
        return 0;
    }
    if (cJSON_IsString(item) && item->valuestring)
    {
        snprintf(salida, tam, "%s", item->valuestring);
        return 1;
    }
    if (cJSON_IsNumber(item))
    {
        snprintf(salida, tam, "%g", item->valuedouble);
        return 1;
    }
    if (cJSON_IsBool(item))
    {
        snprintf(salida, tam, "%s", cJSON_IsTrue(item) ? "1" : "0");
        return 1;
    }
    return 0;
}

char *sync_json_imprimir(const cJSON *obj)
{
    return obj ? cJSON_PrintUnformatted(obj) : NULL;
}

int sync_entero_desde_json(const cJSON *obj, const char *clave, int defecto)
{
    const cJSON *item = obj ? cJSON_GetObjectItemCaseSensitive(obj, clave) : NULL;
    if (!item)
    {
        return defecto;
    }
    if (cJSON_IsNumber(item))
    {
        /* Convertir a int un double fuera de rango (o NaN) es comportamiento indefinido. */
        double valor = item->valuedouble;
        return valor >= INT_MIN && valor <= INT_MAX ? (int)valor : defecto;
    }
    if (cJSON_IsString(item) && item->valuestring)
    {
        return texto_a_int(item->valuestring, defecto);
    }
    if (cJSON_IsBool(item))
    {
        return cJSON_IsTrue(item) ? 1 : 0;
    }
    return defecto;
}

double sync_double_desde_json(const cJSON *obj, const char *clave, double defecto)
{
    const cJSON *item = obj ? cJSON_GetObjectItemCaseSensitive(obj, clave) : NULL;
    if (!item)
    {
        return defecto;
    }
    if (cJSON_IsNumber(item))
    {
        return item->valuedouble;
    }
    if (cJSON_IsString(item) && item->valuestring)
    {
        char *fin = NULL;
        double valor = strtod(item->valuestring, &fin);
        return fin == item->valuestring ? defecto : valor;
    }
    return defecto;
}

void sync_recortar(char *texto)
{
    if (!texto)
    {
        return;
    }
    size_t len = strlen(texto);
    while (len > 0 && (texto[len - 1] == '\n' || texto[len - 1] == '\r' ||
                       texto[len - 1] == ' '))
    {
        texto[--len] = '\0';
    }
}

int sync_columna_existe(sqlite3 *conexion, const char *tabla, const char *columna)
{
    if (!conexion || !tabla || !columna)
    {
        return 0;
    }
    char sql[256];
    snprintf(sql, sizeof(sql), "PRAGMA table_info(\"%s\")", tabla);
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(conexion, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    int existe = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const unsigned char *nombre = sqlite3_column_text(stmt, 1);
        if (nombre && strcmp((const char *)nombre, columna) == 0)
        {
            existe = 1;
            break;
        }
    }
    sqlite3_finalize(stmt);
    return existe;
}
