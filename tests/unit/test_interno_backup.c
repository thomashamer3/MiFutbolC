/* backup.c por dentro: carpetas que no estan, manifiestos rotos y restauraciones que
 * fallan. Ante cada falla la base anterior tiene que seguir entera y con sus datos. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_archivos.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "backup.h"
#include "cJSON.h"
#include "db.h"
#include "menu.h"
#include "utils.h"
#include <dirent.h>
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <windows.h> // NOSONAR: Windows no distingue mayusculas

static const char *falso_get_export_dir(void)
{
    return FALLA(get_export_dir) ? NULL : get_export_dir();
}

static const char *falso_get_data_dir(void)
{
    return FALLA(get_data_dir) ? NULL : get_data_dir();
}

static const char *g_usuario;

static const char *falso_db_get_active_user(void)
{
    return FALLA(db_get_active_user) ? g_usuario : db_get_active_user();
}

/* Un fopen_s que dice que abrio y no da nada. */
static errno_t falso_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    if (FALLA(fopen_s))
    {
        *f = NULL;
        return 0;
    }
    return fopen_s(f, ruta, modo);
}

static int falso_fseek(FILE *f, long donde, int desde)
{
    return FALLA(fseek) ? -1 : fseek(f, donde, desde);
}

static int falso_remove(const char *ruta)
{
    return FALLA(remove) ? -1 : remove(ruta);
}

static time_t falso_mktime(struct tm *t)
{
    return FALLA(mktime) ? (time_t)-1 : mktime(t);
}

static int falso_app_escribir_archivo_atomico(const char *ruta, const void *datos, size_t largo)
{
    return FALLA(escribir) ? 0 : app_escribir_archivo_atomico(ruta, datos, largo);
}

#define get_export_dir falso_get_export_dir
#define get_data_dir falso_get_data_dir
#define db_get_active_user falso_db_get_active_user
#define fopen_s falso_fopen_s
#define fseek falso_fseek
#define remove falso_remove
#define mktime falso_mktime
#define app_escribir_archivo_atomico falso_app_escribir_archivo_atomico
#include "../../backup.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef get_export_dir
#undef get_data_dir
#undef db_get_active_user
#undef fopen_s
#undef fseek
#undef remove
#undef mktime
#undef app_escribir_archivo_atomico

/* ------------------------------------------------------------------ ayudas */

static char g_dir[1024];
static int g_res;

static const char *en_backups(const char *nombre)
{
    static char ruta[4][1200];
    static int turno;
    turno = (turno + 1) % 4;
    char *r = ruta[turno];
    snprintf(r, sizeof(ruta[0]), "%s\\%s", g_dir, nombre);
    return r;
}

static int existe(const char *ruta)
{
    return GetFileAttributesA(ruta) != INVALID_FILE_ATTRIBUTES;
}

static void vaciar_backups(void)
{
    DIR *d = opendir(g_dir);
    for (const struct dirent *e = d ? readdir(d) : NULL; e; e = readdir(d))
    {
        if (e->d_name[0] != '.' && remove(en_backups(e->d_name)) != 0)
        {
            rmdir(en_backups(e->d_name));
        }
    }
    if (d)
    {
        closedir(d);
    }
}

static void manifiesto(const char *json)
{
    entorno_escribir(en_backups("backups.json"), json, strlen(json));
}

static void manifiesto_es(const char *esperado)
{
    char *t = entorno_leer(en_backups("backups.json"), NULL);
    TEST_ASSERT_NOT_NULL(t);
    TEST_ASSERT_EQUAL_STRING(esperado, t);
    free(t);
}

static void sembrar(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
}

static void camisetas_son(const char *esperado)
{
    TEST_ASSERT_EQUAL_INT(1, sqlite3_get_autocommit(db));
    TEST_ASSERT_EQUAL_STRING(esperado,
                             entorno_texto("SELECT group_concat(nombre) FROM camiseta"));
    TEST_ASSERT_TRUE(entorno_base_integra());
}

/* Copia de la base con la camiseta "Azul", registrada en el manifiesto como @p nombre. */
static void respaldo_azul(const char *nombre)
{
    entorno_sql("UPDATE camiseta SET nombre = 'Azul'");
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(en_backups(nombre)));
    entorno_sql("UPDATE camiseta SET nombre = 'Roja'");
    char json[300];
    snprintf(json, sizeof(json), "[{\"filename\":\"%s\"}]", nombre);
    manifiesto(json);
}

/* El unico backup registrado, por su nombre de archivo. */
static const char *registrado(int i)
{
    static char nombre[300];
    cJSON *m = leer_manifest(g_dir);
    const cJSON *f = cJSON_GetObjectItem(cJSON_GetArrayItem(m, i), "filename");
    snprintf(nombre, sizeof(nombre), "%s", f ? f->valuestring : "");
    cJSON_Delete(m);
    return nombre;
}

static int registrados(void)
{
    cJSON *m = leer_manifest(g_dir);
    int n = cJSON_GetArraySize(m);
    cJSON_Delete(m);
    return n;
}

/* La pantalla trae retornos de carro: se comparan las lineas sin ellos. */
static int dijo(const char *parte)
{
    static char texto[1 << 16];
    size_t n = 0;
    const char *p = mono_salida();
    while (*p && n < sizeof(texto) - 1)
    {
        if (*p != '\r')
        {
            texto[n++] = *p;
        }
        p++;
    }
    texto[n] = '\0';
    return strstr(texto, parte) != NULL;
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    vaciar_backups();
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_archivos_fallar(0, 0);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* ------------------------------------------------------------ nombres y rutas */

static void test_la_descripcion_solo_deja_caracteres_seguros(void)
{
    char limpio[32] = "antes";
    sanitizar_descripcion(NULL, limpio, sizeof(limpio));
    sanitizar_descripcion("x", NULL, sizeof(limpio));
    sanitizar_descripcion("x", limpio, 0);
    TEST_ASSERT_EQUAL_STRING("antes", limpio);
    /* Los extremos de cada rango y sus vecinos. */
    sanitizar_descripcion("`az{@AZ[/09:_- \\.", limpio, sizeof(limpio));
    TEST_ASSERT_EQUAL_STRING("azAZ09_-_", limpio);
    sanitizar_descripcion("abcdef", limpio, 4);
    TEST_ASSERT_EQUAL_STRING("abc", limpio);
}

static void test_ruta_de_la_base_de_cada_usuario(void)
{
    char ruta[1024];
    TEST_ASSERT_TRUE(construir_ruta_db(ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING(entorno_ruta_db(), ruta);
    g_falla = "db_get_active_user";
    g_usuario = "";
    TEST_ASSERT_TRUE(construir_ruta_db(ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("mifutbol.db", strrchr(ruta, '\\') + 1);
    g_usuario = NULL;
    ruta[0] = '\0';
    TEST_ASSERT_TRUE(construir_ruta_db(ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("mifutbol.db", strrchr(ruta, '\\') + 1);
    g_falla = "get_data_dir";
    strcpy_s(ruta, sizeof(ruta), "antes");
    TEST_ASSERT_FALSE(construir_ruta_db(ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
}

static void test_tamano_de_un_archivo(void)
{
    const char *r = en_backups("cinco.db");
    entorno_escribir(r, "12345", 5);
    TEST_ASSERT_TRUE(file_exists_regular(r));
    TEST_ASSERT_FALSE(file_exists_regular(g_dir));
    TEST_ASSERT_FALSE(file_exists_regular(en_backups("no_esta.db")));
    TEST_ASSERT_EQUAL_INT(5, obtener_tamano_archivo(r));
    TEST_ASSERT_EQUAL_INT(-1, obtener_tamano_archivo(en_backups("no_esta.db")));
    g_falla = "fopen_s";
    TEST_ASSERT_EQUAL_INT(-1, obtener_tamano_archivo(r));
    g_falla = "fseek";
    TEST_ASSERT_EQUAL_INT(-1, obtener_tamano_archivo(r));
}

/* --------------------------------------------------------------- manifiesto */

static void test_un_manifiesto_que_no_es_una_lista_se_lee_vacio(void)
{
    const char *const casos[] = {"{\"a\":1}", "no es json", ""};
    for (int i = 0; i < 3; i++)
    {
        manifiesto(casos[i]);
        cJSON *m = leer_manifest(g_dir);
        TEST_ASSERT_TRUE(cJSON_IsArray(m));
        TEST_ASSERT_EQUAL_INT(0, cJSON_GetArraySize(m));
        cJSON_Delete(m);
    }
    manifiesto("[1,2]");
    TEST_ASSERT_EQUAL_INT(2, registrados());
    g_falla = "fopen_s";
    TEST_ASSERT_EQUAL_INT(0, registrados());
}

static void test_buscar_en_el_manifiesto(void)
{
    cJSON *m = cJSON_Parse("[{}, {\"filename\":7}, {\"filename\":\"a.db\"}]");
    TEST_ASSERT_FALSE(backup_existe_en_manifest(NULL, "a.db"));
    TEST_ASSERT_FALSE(backup_existe_en_manifest(m, NULL));
    TEST_ASSERT_TRUE(backup_existe_en_manifest(m, "a.db"));
    TEST_ASSERT_FALSE(backup_existe_en_manifest(m, "b.db"));
    cJSON_Delete(m);
}

/* ------------------------------------------------------------ crear y listar */

static void test_crear_anota_descripcion_y_tamano(void)
{
    sembrar();
    TEST_ASSERT_TRUE(crear_backup(""));
    TEST_ASSERT_EQUAL_INT(1, registrados());
    TEST_ASSERT_NOT_NULL(strstr(registrado(0), "_sin_descripcion.db"));
    cJSON *m = leer_manifest(g_dir);
    const cJSON *e = cJSON_GetArrayItem(m, 0);
    TEST_ASSERT_EQUAL_STRING("sin_descripcion",
                             cJSON_GetObjectItem(e, "descripcion")->valuestring);
    TEST_ASSERT_EQUAL_INT(obtener_tamano_archivo(en_backups(registrado(0))),
                          (long long)cJSON_GetObjectItem(e, "size_bytes")->valuedouble);
    cJSON_Delete(m);
    /* Nada util en la descripcion: tampoco queda un nombre vacio. */
    TEST_ASSERT_TRUE(crear_backup("..."));
    TEST_ASSERT_EQUAL_INT(2, registrados());
    TEST_ASSERT_NOT_NULL(strstr(registrado(1), "_sin_descripcion"));
    camisetas_son("Roja");
}

static void test_crear_sin_carpeta_o_sin_ruta_de_la_base(void)
{
    sembrar();
    g_falla = "get_export_dir";
    TEST_ASSERT_FALSE(crear_backup("x"));
    g_falla = "get_data_dir";
    TEST_ASSERT_FALSE(crear_backup("x"));
    g_falla = NULL;
    TEST_ASSERT_EQUAL_INT(0, registrados());
    camisetas_son("Roja");
}

static void listar(void)
{
    g_res = listar_backups();
}

static void test_listar_sin_carpeta_o_sin_archivos(void)
{
    g_falla = "get_export_dir";
    g_res = 1;
    mono_guion(listar, "\n");
    TEST_ASSERT_FALSE(g_res);
    g_falla = NULL;
    manifiesto("[{\"filename\":\"perdido.db\"}]");
    g_res = 1;
    mono_guion(listar, "\n");
    TEST_ASSERT_FALSE(g_res);
    TEST_ASSERT_FALSE(dijo("perdido.db"));
    TEST_ASSERT_FALSE(dijo("Total:"));
}

static void test_listar_entradas_incompletas(void)
{
    entorno_escribir(en_backups("a.db"), "x", 1);
    /* Sin nombre o con un nombre que no es texto se busca "?", que no existe. */
    manifiesto("[{}, {\"filename\":1}, {\"filename\":\"a.db\"},"
               "{\"filename\":\"a.db\",\"descripcion\":1,\"fecha\":2,\"size_bytes\":\"3\"},"
               "{\"filename\":\"a.db\",\"descripcion\":\"d\",\"fecha\":\"f\",\"size_bytes\":9}]");
    g_res = 0;
    mono_guion(listar, "\n");
    TEST_ASSERT_TRUE(g_res);
    TEST_ASSERT_TRUE(dijo("Total: 3 backup(s)"));
    TEST_ASSERT_TRUE(dijo("1. a.db\n     Descripcion: ?\n     Fecha: ?\n     Tamano: 0 bytes"));
    TEST_ASSERT_TRUE(dijo("2. a.db\n     Descripcion: ?\n     Fecha: ?\n     Tamano: 0 bytes"));
    TEST_ASSERT_TRUE(dijo("3. a.db\n     Descripcion: d\n     Fecha: f\n     Tamano: 9 bytes"));
}

static cJSON *g_lista;
static const char *g_nombres[4];

static void elegibles(void)
{
    g_res = listar_backups_validos(g_lista, g_dir, g_nombres, 1);
}

static void test_no_se_ofrecen_mas_backups_que_lugares(void)
{
    entorno_escribir(en_backups("a.db"), "x", 1);
    entorno_escribir(en_backups("b.db"), "x", 1);
    g_lista = cJSON_Parse("[{}, {\"filename\":1}, {\"filename\":\"no.db\"},"
                          "{\"filename\":\"a.db\",\"descripcion\":1,\"fecha\":1},"
                          "{\"filename\":\"b.db\"}]");
    g_nombres[1] = NULL;
    mono_guion(elegibles, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("a.db", g_nombres[0]);
    TEST_ASSERT_NULL(g_nombres[1]);
    TEST_ASSERT_TRUE(dijo("1. a.db\n     Descripcion: ?\n     Fecha: ?"));
    TEST_ASSERT_FALSE(dijo("b.db"));
    cJSON_Delete(g_lista);
}

static void test_elegir_sin_carpeta_sin_validos_o_cancelando(void)
{
    g_falla = "get_export_dir";
    mono_guion(pedir_y_restaurar_backup, "\n");
    TEST_ASSERT_FALSE(dijo("SELECCIONAR"));
    TEST_ASSERT_TRUE(dijo("backups"));
    g_falla = NULL;
    manifiesto("[{\"filename\":\"perdido.db\"}]");
    mono_guion(pedir_y_eliminar_backup, "\n");
    TEST_ASSERT_TRUE(dijo("backups"));
    TEST_ASSERT_FALSE(dijo("Seleccione"));
    entorno_escribir(en_backups("a.db"), "x", 1);
    manifiesto("[{\"filename\":\"a.db\"}]");
    mono_guion(pedir_y_eliminar_backup, "0\n\n");
    TEST_ASSERT_TRUE(dijo("Eliminacion cancelada."));
    TEST_ASSERT_TRUE(existe(en_backups("a.db")));
    manifiesto_es("[{\"filename\":\"a.db\"}]");
}

/* ---------------------------------------------------------------- restaurar */

static char g_nombre[300];

static void restaurar(void)
{
    g_res = restaurar_backup(g_nombre[0] ? g_nombre : NULL);
}

static void test_restaurar_sin_nombre_sin_carpeta_o_sin_ruta(void)
{
    sembrar();
    respaldo_azul("a.db");
    TEST_ASSERT_FALSE(restaurar_backup(NULL));
    TEST_ASSERT_FALSE(restaurar_backup(""));
    g_falla = "get_export_dir";
    TEST_ASSERT_FALSE(restaurar_backup("a.db"));
    g_falla = "get_data_dir";
    strcpy_s(g_nombre, sizeof(g_nombre), "a.db");
    g_res = 1;
    mono_guion(restaurar, "s\n\n");
    TEST_ASSERT_FALSE(g_res);
    TEST_ASSERT_TRUE(dijo("No se pudo determinar la ruta de la base de datos"));
    camisetas_son("Roja");
}

static void test_restaurar_un_archivo_que_no_es_una_base(void)
{
    sembrar();
    entorno_escribir(en_backups("malo.db"), "esto no es una base de datos, ni se parece", 42);
    manifiesto("[{\"filename\":\"malo.db\"}]");
    strcpy_s(g_nombre, sizeof(g_nombre), "malo.db");
    g_res = 1;
    mono_guion(restaurar, "s\n\n");
    TEST_ASSERT_FALSE(g_res);
    TEST_ASSERT_TRUE(dijo("La base de datos actual no fue modificada."));
    TEST_ASSERT_FALSE(dijo("restaurada exitosamente"));
    camisetas_son("Roja");
}

static void test_restaurar_sin_conexion_copia_el_archivo(void)
{
    char origen[1200];
    char destino[1200];
    char wal[1300];
    char shm[1300];
    snprintf(origen, sizeof(origen), "%s", en_backups("origen.db"));
    snprintf(destino, sizeof(destino), "%s", en_backups("destino.db"));
    snprintf(wal, sizeof(wal), "%s-wal", destino);
    snprintf(shm, sizeof(shm), "%s-shm", destino);
    entorno_escribir(destino, "viejo", 5);
    entorno_escribir(wal, "w", 1);
    entorno_escribir(shm, "s", 1);
    sqlite3 *real = db;
    db = NULL;
    int sin_origen = restaurar_base_desde(origen, destino);
    char *intacto = entorno_leer(destino, NULL);
    int habia_wal = existe(wal);
    entorno_escribir(origen, "nuevo", 5);
    int copiado = restaurar_base_desde(origen, destino);
    db = real;
    TEST_ASSERT_FALSE(sin_origen);
    TEST_ASSERT_EQUAL_STRING("viejo", intacto);
    free(intacto);
    TEST_ASSERT_TRUE(habia_wal);
    TEST_ASSERT_TRUE(copiado);
    char *nuevo = entorno_leer(destino, NULL);
    TEST_ASSERT_EQUAL_STRING("nuevo", nuevo);
    free(nuevo);
    TEST_ASSERT_FALSE(existe(wal));
    TEST_ASSERT_FALSE(existe(shm));
}

/* ----------------------------------------------------------------- eliminar */

static void eliminar(void)
{
    g_res = eliminar_backup(g_nombre);
}

static void test_eliminar_sin_nombre_sin_carpeta_o_sin_registro(void)
{
    entorno_escribir(en_backups("a.db"), "x", 1);
    TEST_ASSERT_FALSE(eliminar_backup(NULL));
    TEST_ASSERT_FALSE(eliminar_backup(""));
    g_falla = "get_export_dir";
    TEST_ASSERT_FALSE(eliminar_backup("a.db"));
    g_falla = NULL;
    manifiesto("[{\"filename\":\"b.db\"}]");
    strcpy_s(g_nombre, sizeof(g_nombre), "a.db");
    g_res = 1;
    mono_guion(eliminar, "s\n");
    TEST_ASSERT_FALSE(g_res);
    TEST_ASSERT_TRUE(dijo("no esta registrado"));
    TEST_ASSERT_TRUE(existe(en_backups("a.db")));
}

static void test_eliminar_que_falla_no_pierde_el_registro(void)
{
    entorno_escribir(en_backups("a.db"), "x", 1);
    manifiesto("[{\"filename\":\"a.db\"}]");
    strcpy_s(g_nombre, sizeof(g_nombre), "a.db");
    g_falla = "remove";
    g_res = 1;
    mono_guion(eliminar, "s\n");
    TEST_ASSERT_FALSE(g_res);
    TEST_ASSERT_TRUE(dijo("No se pudo eliminar el archivo"));
    TEST_ASSERT_TRUE(existe(en_backups("a.db")));
    manifiesto_es("[{\"filename\":\"a.db\"}]");

    g_falla = "escribir";
    g_res = 1;
    mono_guion(eliminar, "s\n");
    TEST_ASSERT_FALSE(g_res);
    TEST_ASSERT_TRUE(dijo("No se pudo actualizar el manifiesto"));
    TEST_ASSERT_FALSE(dijo("eliminado exitosamente"));
    manifiesto_es("[{\"filename\":\"a.db\"}]");
}

static void test_eliminar_quita_solo_su_entrada(void)
{
    entorno_escribir(en_backups("a.db"), "x", 1);
    manifiesto("[{\"filename\":\"b.db\"},{\"filename\":\"a.db\"},{},{\"filename\":4},"
               "{\"filename\":\"c.db\"}]");
    strcpy_s(g_nombre, sizeof(g_nombre), "a.db");
    g_res = 0;
    mono_guion(eliminar, "s\n");
    TEST_ASSERT_TRUE(g_res);
    TEST_ASSERT_FALSE(existe(en_backups("a.db")));
    TEST_ASSERT_EQUAL_INT(4, registrados());
    TEST_ASSERT_EQUAL_STRING("b.db", registrado(0));
    TEST_ASSERT_EQUAL_STRING("c.db", registrado(3));
}

/* ------------------------------------------------------- copia programada */

static void programar(const char *proximo, int activo)
{
    entorno_sql("DELETE FROM backup_config");
    char sql[200];
    snprintf(sql, sizeof(sql),
             "INSERT INTO backup_config(id, intervalo_horas, proximo_backup, activo) "
             "VALUES(1, 24, %s, %d)", proximo, activo);
    entorno_sql(sql);
}

static void proximo_es(const char *esperado)
{
    TEST_ASSERT_EQUAL_STRING(esperado, entorno_texto("SELECT proximo_backup FROM backup_config"));
}

static void verificar(void)
{
    g_res = verificar_backup_programado();
}

static void no_corre(void)
{
    g_res = 1;
    mono_guion(verificar, "");
    TEST_ASSERT_FALSE(g_res);
    TEST_ASSERT_EQUAL_INT(0, registrados());
}

static void test_cuando_no_corre_la_copia_programada(void)
{
    sembrar();
    programar("'2000-01-01 00:00'", 1);
    mock_base_fallar_sql("FROM backup_config");
    no_corre();
    mock_base_fallar_sql(NULL);
    programar("'2000-01-01 00:00'", 0);
    no_corre();
    programar("''", 1);
    no_corre();
    programar("NULL", 1);
    no_corre();
    programar("'2999-01-01 00:00'", 1);
    no_corre();
    programar("'2000-01-01 00:00'", 1);
    g_falla = "mktime";
    no_corre();
    g_falla = "get_export_dir";
    no_corre();
    proximo_es("2000-01-01 00:00");
}

static void test_la_copia_programada_vencida(void)
{
    sembrar();
    programar("'2000-01-01 00:00'", 1);
    g_res = 0;
    mono_guion(verificar, "");
    TEST_ASSERT_TRUE(g_res);
    TEST_ASSERT_EQUAL_INT(1, registrados());
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT proximo_backup > datetime('now','localtime',"
                                            "'+23 hours') FROM backup_config"));
    /* Sin poder correr la fecha, la copia queda hecha igual. */
    vaciar_backups();
    programar("'2000-01-01 00:00'", 1);
    mock_base_fallar_sql("UPDATE backup_config SET proximo_backup");
    g_res = 0;
    mono_guion(verificar, "");
    TEST_ASSERT_TRUE(g_res);
    TEST_ASSERT_EQUAL_INT(1, registrados());
    mock_base_fallar_sql(NULL);
    proximo_es("2000-01-01 00:00");
}

static void test_estado_de_la_copia_programada(void)
{
    programar("NULL", 0);
    mono_guion(mostrar_estado_auto_backup, "\n");
    TEST_ASSERT_TRUE(dijo("Proximo backup: N/A"));
    TEST_ASSERT_TRUE(dijo("Activo: NO"));
    programar("'2030-05-06 07:08'", 1);
    mono_guion(mostrar_estado_auto_backup, "\n");
    TEST_ASSERT_TRUE(dijo("Proximo backup: 2030-05-06 07:08"));
    TEST_ASSERT_TRUE(dijo("Activo: SI"));
}

/* ------------------------------------------------------------- base externa */

static void pedir_externa(const char *respuesta)
{
    char guion[1500];
    snprintf(guion, sizeof(guion), "%s\n%s\n\n", en_backups("externa.db"), respuesta);
    mono_guion(importar_db_externa, guion);
}

static void test_importar_sin_ruta_o_sin_copia_de_seguridad_no_toca_nada(void)
{
    sembrar();
    respaldo_azul("externa.db");
    g_falla = "get_data_dir";
    pedir_externa("s");
    TEST_ASSERT_TRUE(dijo("no se pudo determinar la ruta"));
    camisetas_son("Roja");
    g_falla = "get_export_dir";
    /* Sin carpeta de copias no hay respaldo previo: no se importa. */
    char guion[1500];
    snprintf(guion, sizeof(guion), "%s\ns\n\n", en_backups("externa.db"));
    mono_guion(importar_db_externa, guion);
    TEST_ASSERT_TRUE(dijo("no se pudo crear el backup de seguridad"));
    TEST_ASSERT_FALSE(dijo("importada correctamente"));
    camisetas_son("Roja");
}

static void test_dos_copias_en_el_mismo_segundo_no_se_pisan(void)
{
    sembrar();
    for (int i = 0; i < 3; i++)
    {
        TEST_ASSERT_TRUE(crear_backup("igual"));
    }
    TEST_ASSERT_EQUAL_INT(3, registrados());
    for (int i = 0; i < 3; i++)
    {
        char nombre[MAX_BUFFER];
        strcpy_s(nombre, sizeof(nombre), registrado(i));
        TEST_ASSERT_TRUE(existe(en_backups(nombre)));
        TEST_ASSERT_TRUE(strcmp(nombre, registrado((i + 1) % 3)) != 0);
    }
}

static void test_configurar_la_copia_que_falla_avisa(void)
{
    sembrar();
    mock_base_fallar_sql("INSERT OR REPLACE INTO backup_config");
    mono_guion(configurar_auto_backup, "12\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE(dijo("Error al configurar auto-backup"));
    TEST_ASSERT_FALSE(dijo("Auto-backup configurado"));
    mono_guion(configurar_auto_backup, "12\n\n");
    TEST_ASSERT_TRUE(dijo("Auto-backup configurado (cada 12 horas)"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_backup"))
    {
        return 1;
    }
    if (!get_backup_dir(g_dir, sizeof(g_dir)) || !asegurar_backup_dir(g_dir))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_la_descripcion_solo_deja_caracteres_seguros);
    RUN_TEST(test_ruta_de_la_base_de_cada_usuario);
    RUN_TEST(test_tamano_de_un_archivo);
    RUN_TEST(test_un_manifiesto_que_no_es_una_lista_se_lee_vacio);
    RUN_TEST(test_buscar_en_el_manifiesto);
    RUN_TEST(test_crear_anota_descripcion_y_tamano);
    RUN_TEST(test_crear_sin_carpeta_o_sin_ruta_de_la_base);
    RUN_TEST(test_listar_sin_carpeta_o_sin_archivos);
    RUN_TEST(test_listar_entradas_incompletas);
    RUN_TEST(test_no_se_ofrecen_mas_backups_que_lugares);
    RUN_TEST(test_elegir_sin_carpeta_sin_validos_o_cancelando);
    RUN_TEST(test_restaurar_sin_nombre_sin_carpeta_o_sin_ruta);
    RUN_TEST(test_restaurar_un_archivo_que_no_es_una_base);
    RUN_TEST(test_restaurar_sin_conexion_copia_el_archivo);
    RUN_TEST(test_eliminar_sin_nombre_sin_carpeta_o_sin_registro);
    RUN_TEST(test_eliminar_que_falla_no_pierde_el_registro);
    RUN_TEST(test_eliminar_quita_solo_su_entrada);
    RUN_TEST(test_cuando_no_corre_la_copia_programada);
    RUN_TEST(test_la_copia_programada_vencida);
    RUN_TEST(test_estado_de_la_copia_programada);
    RUN_TEST(test_importar_sin_ruta_o_sin_copia_de_seguridad_no_toca_nada);
    RUN_TEST(test_dos_copias_en_el_mismo_segundo_no_se_pisan);
    RUN_TEST(test_configurar_la_copia_que_falla_avisa);
    entorno_cerrar();
    return UNITY_END();
}
