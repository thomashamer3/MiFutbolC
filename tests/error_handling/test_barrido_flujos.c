/*
 * El mismo barrido de fallas (ver helpers/barrido.h) sobre lo que no se abre desde un
 * menu: abrir y migrar una base, copiarla, restaurarla, entrar y sincronizar. Aca no
 * alcanza con no cerrarse: los datos del usuario tienen que seguir estando.
 */
#include "cJSON.h"
#include "helpers/barrido.h"
#include "helpers/entorno.h"
#include "mocks/mock_memoria.h"
#include "sync.h"
#include "sync_internal.h"
#include "usuarios.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Las migraciones quitan columnas que pueden no estar, y siguen. */
#define YA_NO_ESTA "DROP COLUMN"

static BarridoPuntos g_puntos;
static int g_problemas;
static char g_perfil[40];

static void anotar_problema(const char *que)
{
    fprintf(stderr, "%s\n", que);
    g_problemas++;
}

/* ------------------------------------------------------------- abrir la base */

/* Bytes de la base que se abre, escritos de nuevo antes de cada intento. */
static char *g_imagen;
static size_t g_imagen_largo;
static char g_ruta[1200];

static void borrar_base(void)
{
    static const char *const sufijos[] = {"", "-wal", "-shm", "-journal"};
    char aux[1300];
    db_close();
    for (int i = 0; i < 4; i++)
    {
        snprintf(aux, sizeof(aux), "%s%s", g_ruta, sufijos[i]);
        remove(aux);
    }
}

static void poner_imagen(void)
{
    borrar_base();
    if (g_imagen)
    {
        entorno_escribir(g_ruta, g_imagen, g_imagen_largo);
    }
    entorno_fijar_descriptores();
}

static void abrir(void)
{
    (void)db_init();
}

/* Pase lo que pase al actualizarla, la proxima vez la base se abre con sus datos. */
static void sigue_abriendo(void)
{
    db_close();
    if (!db_init())
    {
        anotar_problema("la base ya no se abre");
        return;
    }
    if (g_imagen && (entorno_entero("SELECT SUM(goles) FROM partido") != 3 ||
                     strcmp(entorno_texto("SELECT nombre FROM camiseta"), "Roja") != 0 ||
                     entorno_entero("PRAGMA user_version") != 19))
    {
        anotar_problema("se perdieron datos al actualizar la base");
    }
}

static void barrer_apertura(const char *nombre)
{
    memset(&g_puntos, 0, sizeof(g_puntos));
    const Barrido b = {.nombre = nombre, .accion = abrir, .preparar = poner_imagen, .guion = "",
                       .despues = sigue_abriendo, .tolerar = YA_NO_ESTA
                      };
    g_problemas += barrer(&b, &g_puntos);
}

static void tomar_imagen(const char *sql)
{
    sqlite3 *base = NULL;
    borrar_base();
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(g_ruta, &base));
    char *error = NULL;
    sqlite3_exec(base, sql, NULL, NULL, &error);
    TEST_ASSERT_NULL_MESSAGE(error, error);
    sqlite3_close(base);
    free(g_imagen);
    g_imagen = entorno_leer(g_ruta, &g_imagen_largo);
    TEST_ASSERT_NOT_NULL(g_imagen);
}

#define DATOS                                                                                      \
    "INSERT INTO camiseta(id, nombre) VALUES(4, 'Roja');"                                          \
    "INSERT INTO cancha(id, nombre) VALUES(2, 'Norte');"                                           \
    "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "             \
    "VALUES(7, 2, '15/02/2020 10:00', 3, 1, 4);"                                                   \
    "INSERT INTO lesion(id, jugador, tipo, descripcion, fecha) "                                   \
    "VALUES(1, 'Ana', 'Esguince', 'Tobillo', '16/02/2020');"

static void test_abrir_una_base_nueva(void)
{
    free(g_imagen);
    g_imagen = NULL;
    barrer_apertura("base nueva");
}

static void test_actualizar_una_base_de_la_primera_version(void)
{
    tomar_imagen("CREATE TABLE camiseta(id INTEGER PRIMARY KEY, nombre TEXT NOT NULL);"
                 "CREATE TABLE cancha(id INTEGER PRIMARY KEY, nombre TEXT NOT NULL);"
                 "CREATE TABLE partido(id INTEGER PRIMARY KEY, cancha_id INTEGER NOT NULL, "
                 "fecha_hora TEXT NOT NULL, goles INTEGER NOT NULL, asistencias INTEGER NOT NULL, "
                 "camiseta_id INTEGER NOT NULL);"
                 "CREATE TABLE lesion(id INTEGER PRIMARY KEY, jugador TEXT NOT NULL, tipo TEXT NOT "
                 "NULL, descripcion TEXT NOT NULL, fecha TEXT NOT NULL);" DATOS);
    barrer_apertura("primera version");
}

/* Las migraciones se eligen por version: se prueba desde cada una. */
static void test_actualizar_desde_cada_version(void)
{
    char sql[2000];
    char nombre[40];
    for (int version = 1; version <= 19; version++)
    {
        borrar_base();
        TEST_ASSERT_TRUE(db_init());
        db_close();
        sqlite3 *base = NULL;
        TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(g_ruta, &base));
        snprintf(sql, sizeof(sql), DATOS "PRAGMA user_version = %d", version);
        char *error = NULL;
        sqlite3_exec(base, sql, NULL, NULL, &error);
        TEST_ASSERT_NULL_MESSAGE(error, error);
        sqlite3_close(base);
        free(g_imagen);
        g_imagen = entorno_leer(g_ruta, &g_imagen_largo);
        snprintf(nombre, sizeof(nombre), "version %d", version);
        /* De una version a otra solo cambian unos pasos: lo ya probado no se repite. */
        const Barrido b = {.nombre = nombre, .accion = abrir, .preparar = poner_imagen, .guion = "",
                           .despues = sigue_abriendo, .tolerar = YA_NO_ESTA
                          };
        g_problemas += barrer(&b, &g_puntos);
    }
}

/* ----------------------------------------------------- copiar y restaurar */

static char g_copia[1200];

static void base_con_datos(void)
{
    if (!entorno_base_limpia())
    {
        anotar_problema("no se pudo recrear la base");
        return;
    }
    entorno_sql(DATOS);
    entorno_fijar_descriptores();
}

static void restaurar(void)
{
    char detalle[256];
    (void)db_restaurar_desde_archivo(g_copia, detalle, sizeof(detalle));
}

static void copiar(void)
{
    char ruta[1200];
    app_build_path(ruta, sizeof(ruta), get_backups_dir(), "copia_nueva.db");
    (void)db_backup_a_archivo(ruta);
    (void)backup_base_datos_automatico("prueba");
}

/* La copia trae otra camiseta: queda la de antes o la de la copia, nunca nada. */
static void hay_una_sola_base(void)
{
    if (!db)
    {
        anotar_problema("quedo sin base");
        return;
    }
    const char *nombre = entorno_texto("SELECT nombre FROM camiseta");
    if ((strcmp(nombre, "Roja") != 0 && strcmp(nombre, "Azul") != 0) || !entorno_base_integra())
    {
        anotar_problema("la base quedo a medias");
    }
}

static void test_copiar_y_restaurar(void)
{
    static const struct
    {
        const char *nombre;
        void (*accion)(void);
        const char *guion;
    } casos[] =
    {
        {"copiar", copiar, ""},
        {"restaurar", restaurar, ""},
        {"exportar base", exportar_base_datos, "\n\n"},
        {"importar base", importar_base_datos, NULL}
    };
    char importar[1400];
    base_con_datos();
    entorno_sql("UPDATE camiseta SET nombre = 'Azul'; PRAGMA user_version = 17");
    app_build_path(g_copia, sizeof(g_copia), get_import_dir(), "copia.db");
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(g_copia));
    snprintf(importar, sizeof(importar), "%s\ns\ns\n\n\n", g_copia);
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        memset(&g_puntos, 0, sizeof(g_puntos));
        const Barrido b = {.nombre = casos[i].nombre, .accion = casos[i].accion,
                           .preparar = base_con_datos,
                           .guion = casos[i].guion ? casos[i].guion : importar,
                           .despues = hay_una_sola_base, .tolerar = YA_NO_ESTA
                          };
        g_problemas += barrer(&b, &g_puntos);
    }
}

/* ------------------------------------------------------------------ usuarios */

static void entrar(void)
{
    (void)iniciar_sesion_multiusuario_local();
}

static void sin_usuarios(void)
{
    char ruta[1200];
    sqlite3 *usuarios = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    app_build_path(ruta, sizeof(ruta), get_data_dir(), "users.db");
    /* En Linux la ruta es relativa a la carpeta de la prueba. */
    char actual[1200];
    const char *base = ruta[0] == '.' ? getcwd(actual, sizeof(actual)) : ruta;
    TEST_ASSERT_NOT_NULL(base);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(base, "sandbox"), base);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(ruta, &usuarios));
    sqlite3_exec(usuarios, "DROP TABLE IF EXISTS local_users", NULL, NULL, NULL);
    sqlite3_close(usuarios);
    entorno_fijar_descriptores();
}

static void con_dos_usuarios(void)
{
    sin_usuarios();
    mono_guion(entrar, "Ana\nn\n1\n");
    mono_guion(menu_usuario, "2\nLuis\nn\n\n0\n");
    entorno_fijar_descriptores();
}

static void volver_al_perfil(void)
{
    TEST_ASSERT_TRUE(db_set_active_user(g_perfil));
}

static void test_entrar(void)
{
    memset(&g_puntos, 0, sizeof(g_puntos));
    const Barrido casos[] =
    {
        {.nombre = "primer usuario", .accion = entrar, .preparar = sin_usuarios,
         .guion = "Ana\nn\n1\n", .despues = volver_al_perfil},
        {.nombre = "varios usuarios", .accion = entrar, .preparar = con_dos_usuarios,
         .guion = "2\nMara\nn\n1\n1\n2\n0\n", .despues = volver_al_perfil},
        {.nombre = "menu de usuario", .accion = menu_usuario, .preparar = con_dos_usuarios,
         .guion = "1\n\n2\nEva\nn\n\n3\nAna2\n\n6\n\n0\n", .despues = volver_al_perfil}
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        g_problemas += barrer(&casos[i], &g_puntos);
    }
}

/* ------------------------------------------------------------ sincronizacion */

/* Que hace el servidor con lo que se le sube: 0 lo acepta, 1 ya lo tiene igual,
 * 2 lo tiene distinto, 3 lo rechaza. */
static int g_servidor;
static char *g_paginas[5];
static const char *const g_entidades[] = {"cancha", "camiseta", "botin", "partido", "partido_lapida"};

static char *responder(int status, const char *cuerpo)
{
    size_t tam = strlen(cuerpo) + 64;
    char *texto = malloc(tam);
    if (texto)
    {
        snprintf(texto, tam, "%s\n__MIFUTBOL_STATUS__:%d", cuerpo, status);
    }
    return texto;
}

/* Una pagina por coleccion; la siguiente viene vacia. */
static const char *pagina(const char *url)
{
    const char *cuerpo = "{\"items\":[]}";
    for (int i = 0; i < 4 && !strstr(url, "updated%3E"); i++)
    {
        cuerpo = strstr(url, g_entidades[i]) ? g_paginas[i] : cuerpo;
    }
    return cuerpo;
}

static int servidor(const char *const argv[], char **salida, int *codigo)
{
    const char *metodo = "";
    const char *url = "";
    for (int i = 0; argv[i]; i++)
    {
        metodo = strcmp(argv[i], "-X") == 0 && argv[i + 1] ? argv[i + 1] : metodo;
        url = argv[i];
    }
    *codigo = 0;
    if (strstr(url, "/auth-refresh"))
    {
        *salida = responder(200, "{\"token\":\"nuevo\",\"record\":{\"id\":\"u1\"}}");
    }
    else if (strcmp(metodo, "GET") == 0 && strstr(url, "sort=updated"))
    {
        *salida = responder(200, pagina(url));
    }
    else if (strcmp(metodo, "GET") == 0)
    {
        static const char remoto[] = "{\"id\":\"rem1\",\"uuid\":\"x\",\"deleted\":false,"
                                     "\"updated_at_client\":\"2020-01-01T00:00:00.000Z\","
                                     "\"schema_version\":2,\"payload\":{}}";
        char lista[400];
        snprintf(lista, sizeof(lista), "{\"items\":[%s]}", g_servidor ? remoto : "");
        *salida = responder(g_servidor ? 200 : 404, strstr(url, "/records/") ? remoto : lista);
    }
    else if (g_servidor == 3)
    {
        *salida = responder(500, "{\"message\":\"no\"}");
    }
    else if (strcmp(metodo, "POST") == 0 && g_servidor)
    {
        *salida = responder(400, "{\"data\":{\"uuid\":{\"code\":\"validation_not_unique\"}}}");
    }
    else
    {
        *salida = responder(200, "{\"id\":\"rem1\"}");
    }
    return *salida != NULL;
}

static void cargar_paginas(void)
{
    for (int i = 0; i < 4; i++)
    {
        char ruta[600];
        cJSON *lista = cJSON_CreateObject();
        cJSON *items = cJSON_AddArrayToObject(lista, "items");
        for (int k = i; k < 5; k += k == 3 ? 1 : 5)
        {
            snprintf(ruta, sizeof(ruta), TESTS_DIR "/fixtures/sync_v2/%s.json", g_entidades[k]);
            char *texto = entorno_leer(ruta, NULL);
            TEST_ASSERT_NOT_NULL_MESSAGE(texto, ruta);
            cJSON *registro = cJSON_Parse(texto);
            free(texto);
            cJSON_AddStringToObject(registro, "id", k == 4 ? "r2" : "r1");
            cJSON_AddStringToObject(registro, "updated", "2026-11-24 08:00:00.000Z");
            cJSON_AddItemToArray(items, registro);
        }
        g_paginas[i] = cJSON_PrintUnformatted(lista);
        cJSON_Delete(lista);
    }
}

static void base_para_sincronizar(void)
{
    base_con_datos();
    TEST_ASSERT_TRUE(sync_init_db());
    entorno_sql("INSERT INTO botin(id, nombre) VALUES(1, 'Nike');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "sync_base, remoto_id) VALUES(8, 2, '2025-02-15 10:00', 0, 0, 4, "
                "'2020-01-01T00:00:00.000Z', 'rem1');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(9, 2, '2025-02-16 10:00', 0, 0, 4);"
                "DELETE FROM partido WHERE id = 9");
    sync_config_set("url_local", "http://127.0.0.1:9");
    sync_config_set("user_id", "u1");
    sync_config_set("token", "viejo");
    entorno_fijar_descriptores();
}

static void sincronizar(void)
{
    SyncResultado res;
    (void)sync_ejecutar(&res);
}

static void subir_todo(void)
{
    SyncResultado res;
    (void)sync_subir_todos(&res);
}

/* Una sincronizacion cortada no borra lo del usuario ni pierde lo que falta subir. */
static void lo_local_sigue(void)
{
    if (entorno_entero("SELECT COUNT(*) FROM partido WHERE id IN (7, 8)") != 2 ||
            entorno_entero("SELECT SUM(goles) FROM partido WHERE id = 7") != 3)
    {
        anotar_problema("se perdio un partido al sincronizar");
    }
}

static void test_sincronizar(void)
{
    cargar_paginas();
    memset(&g_puntos, 0, sizeof(g_puntos));
    sync_test_captura = servidor;
    for (g_servidor = 0; g_servidor < 4; g_servidor++)
    {
        const Barrido b = {.nombre = "sincronizar", .accion = sincronizar,
                           .preparar = base_para_sincronizar, .guion = "", .despues = lo_local_sigue
                          };
        g_problemas += barrer(&b, &g_puntos);
    }
    g_servidor = 0;
    const Barrido b = {.nombre = "subir todo", .accion = subir_todo,
                       .preparar = base_para_sincronizar, .guion = "", .despues = lo_local_sigue
                      };
    g_problemas += barrer(&b, &g_puntos);
    sync_test_captura = NULL;
    for (int i = 0; i < 4; i++)
    {
        free(g_paginas[i]);
    }
}

void setUp(void)
{
    g_problemas = 0;
}

void tearDown(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_problemas, "ver el detalle arriba");
}

/* Con argumentos "parte total" corre una de cada total pruebas. */
int main(int argc, char **argv)
{
    int parte = argc == 3 ? atoi(argv[1]) : 0;
    int partes = argc == 3 ? atoi(argv[2]) : 1;
    snprintf(g_perfil, sizeof(g_perfil), "barrido_flujos_%d", parte);
    mock_memoria_iniciar();
    if (!entorno_abrir(g_perfil))
    {
        return 1;
    }
    snprintf(g_ruta, sizeof(g_ruta), "%s", entorno_ruta_db());
    UNITY_BEGIN();
    static void (*const pruebas[])(void) =
    {
        test_abrir_una_base_nueva, test_actualizar_una_base_de_la_primera_version,
        test_actualizar_desde_cada_version, test_copiar_y_restaurar, test_entrar, test_sincronizar
    };
    static const char *const nombres[] =
    {
        "abrir_una_base_nueva", "actualizar_una_base_de_la_primera_version",
        "actualizar_desde_cada_version", "copiar_y_restaurar", "entrar", "sincronizar"
    };
    for (int i = parte; i < 6; i += partes)
    {
        UnityDefaultTestRun(pruebas[i], nombres[i], __LINE__);
    }
    free(g_imagen);
    entorno_cerrar();
    return UNITY_END();
}
