/*
 * Tests para db.c: usuario activo local, gestion de usuario,
 * path de imagen, backup y restauracion, exportacion sin conexion (cubre
 * copiar_archivo), y consultas de directorios.
 *
 * Prioridad en las funciones SIN CUBRIR: copiar_archivo (via exportar_base_datos con db==NULL).
 *
 * directorio_existe y add_missing_columns_legacy no se pueden alcanzar sin
 * exponer estado interno; se priorizo lo observable.
 *
 * NOTA: entorno_base_limpia() no deja limpias todas las tablas entre tests
 * (se observo que filas de `cancha` y `camiseta` persisten). Por eso cada
 * test que inserta con id explicito hace primero su propio DELETE FROM.
 */
#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "db.h"
#include "sync.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

/* ------------------------------------------------------------------ */
/* Usuario activo local                                               */
/* ------------------------------------------------------------------ */

static void test_active_user_valido(void)
{
    TEST_ASSERT_EQUAL_INT(1, db_set_active_user("juanp"));
    TEST_ASSERT_EQUAL_STRING("juanp", db_get_active_user());
}

static void test_active_user_sanitizado(void)
{
    /* Los caracteres no alfanumericos se reemplazan por '_' */
    TEST_ASSERT_EQUAL_INT(1, db_set_active_user("juan perez"));
    TEST_ASSERT_EQUAL_STRING("juan_perez", db_get_active_user());
}

static void test_active_user_null_o_vacio(void)
{
    TEST_ASSERT_EQUAL_INT(0, db_set_active_user(NULL));
    TEST_ASSERT_EQUAL_INT(0, db_set_active_user(""));
}

/* ------------------------------------------------------------------ */
/* Nombre de usuario                                                  */
/* ------------------------------------------------------------------ */

static void test_get_user_name_vacio(void)
{
    entorno_sql("DELETE FROM usuario;");
    const char *n = get_user_name();
    TEST_ASSERT_NULL(n);
}

static void test_set_y_get_user_name(void)
{
    entorno_sql("DELETE FROM usuario;");

    /* Primera vez: INSERT (id=1) */
    TEST_ASSERT_EQUAL_INT(1, set_user_name("Carlos"));
    TEST_ASSERT_EQUAL_STRING("Carlos", entorno_texto("SELECT nombre FROM usuario WHERE id=1"));
    char *n = get_user_name();
    TEST_ASSERT_NOT_NULL(n);
    if (n)
    {
        TEST_ASSERT_EQUAL_STRING("Carlos", n);
        free(n);
    }

    /* Segunda vez: UPDATE sobre la misma fila */
    TEST_ASSERT_EQUAL_INT(1, set_user_name("Ana"));
    TEST_ASSERT_EQUAL_STRING("Ana", entorno_texto("SELECT nombre FROM usuario WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM usuario WHERE id=1"));
}

/* ------------------------------------------------------------------ */
/* Contrasena: has / set / verify / clear                             */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* imagen_ruta por entidad                                            */
/* ------------------------------------------------------------------ */

static void test_image_path_por_id(void)
{
    entorno_sql("DELETE FROM cancha;");
    entorno_sql("INSERT INTO cancha (id, nombre, imagen_ruta) VALUES (1, 'C1', 'fotos/a.jpg');");
    char ruta[256] = {0};
    TEST_ASSERT_EQUAL_INT(1, db_get_image_path_by_id("cancha", 1, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("fotos/a.jpg", ruta);
}

static void test_image_path_parametros_invalidos(void)
{
    entorno_sql("DELETE FROM cancha;");
    entorno_sql("INSERT INTO cancha (id, nombre, imagen_ruta) VALUES (1, 'C1', 'fotos/a.jpg');");
    char ruta[256] = {0};
    TEST_ASSERT_EQUAL_INT(0, db_get_image_path_by_id(NULL, 1, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, db_get_image_path_by_id("", 1, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, db_get_image_path_by_id("cancha", 0, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, db_get_image_path_by_id("cancha", -1, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, db_get_image_path_by_id("cancha", 999, ruta, sizeof(ruta)));
    /* Nombre de tabla con caracteres fuera de [A-Za-z0-9_] se rechaza */
    TEST_ASSERT_EQUAL_INT(0, db_get_image_path_by_id("cancha;DROP", 1, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, db_get_image_path_by_id("cancha", 1, NULL, 0));
}

static void test_image_path_ruta_vacia(void)
{
    entorno_sql("DELETE FROM cancha;");
    entorno_sql("INSERT INTO cancha (id, nombre, imagen_ruta) VALUES (1, 'C1', '');");
    char ruta[256];
    TEST_ASSERT_EQUAL_INT(0, db_get_image_path_by_id("cancha", 1, ruta, sizeof(ruta)));
}

/* ------------------------------------------------------------------ */
/* Backup a archivo                                                   */
/* ------------------------------------------------------------------ */

static void test_backup_a_archivo_crea(void)
{
    entorno_sql("DELETE FROM camiseta;");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Roja');");
    const char *ruta = "backup_test.db";
    remove(ruta);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(ruta));

    size_t largo = 0;
    char *datos = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(datos);
    TEST_ASSERT_TRUE(largo > 100);
    free(datos);
    remove(ruta);
}

static void test_backup_a_archivo_parametros(void)
{
    TEST_ASSERT_EQUAL_INT(SQLITE_MISUSE, db_backup_a_archivo(NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_MISUSE, db_backup_a_archivo(""));
}

/* ------------------------------------------------------------------ */
/* Restauracion                                                       */
/* ------------------------------------------------------------------ */

static void test_restaurar_desde_archivo_ok(void)
{
    entorno_sql("DELETE FROM camiseta;");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Original');");
    const char *ruta = "restore_test.db";
    remove(ruta);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(ruta));

    /* Ensuciamos la base actual */
    entorno_sql("DELETE FROM camiseta WHERE id=1;");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id=1"));

    DbRestaurarResultado res = db_restaurar_desde_archivo(ruta, NULL, 0);
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_OK, res);
    TEST_ASSERT_EQUAL_STRING("Original", entorno_texto("SELECT nombre FROM camiseta WHERE id=1"));
    remove(ruta);
}

static void test_restaurar_origen_no_existe(void)
{
    char detalle[256] = {0};
    DbRestaurarResultado res =
        db_restaurar_desde_archivo("no_existe_zzz.db", detalle, sizeof(detalle));
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_ORIGEN_NO_ABRE, res);
}

static void test_restaurar_origen_vacio_o_null(void)
{
    char detalle[256] = {0};
    DbRestaurarResultado res = db_restaurar_desde_archivo("", detalle, sizeof(detalle));
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_ORIGEN_NO_ABRE, res);

    res = db_restaurar_desde_archivo(NULL, detalle, sizeof(detalle));
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_ORIGEN_NO_ABRE, res);
}

/* ------------------------------------------------------------------ */
/* Resolucion de imagen (solo caminos de fallo)                       */
/* ------------------------------------------------------------------ */

static void test_resolve_image_parametros(void)
{
    char ruta[256];
    TEST_ASSERT_EQUAL_INT(0, db_resolve_image_absolute_path(NULL, ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, db_resolve_image_absolute_path("", ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, db_resolve_image_absolute_path("algo.jpg", NULL, 0));
    TEST_ASSERT_EQUAL_INT(
        0, db_resolve_image_absolute_path("inexistente_zzz.jpg", ruta, sizeof(ruta)));
}

/* ------------------------------------------------------------------ */
/* Directorios publicos                                               */
/* ------------------------------------------------------------------ */

static void test_directorios_no_nulos(void)
{
    TEST_ASSERT_NOT_NULL(get_export_dir());
    TEST_ASSERT_NOT_NULL(get_import_dir());
    TEST_ASSERT_NOT_NULL(get_images_dir());
}

/* ------------------------------------------------------------------ */
/* Exportacion sin conexion: cubre copiar_archivo                     */
/* ------------------------------------------------------------------ */

static void envoltura_exportar(void)
{
    exportar_base_datos();
}

static void test_exportar_sin_conexion_copia_archivo(void)
{
    /* SIN CUBRIR: copiar_archivo (ruta de exportacion sin conexion). */
    entorno_sql("DELETE FROM camiseta;");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'X');");
    db_close(); /* db == NULL -> exportar_base_datos usa copiar_archivo */
    mono_guion(envoltura_exportar, "\n"); /* enter para pause_console */

    /* Solo se muestra "exportada" si copiar_archivo pudo leer el origen y
     * escribir el archivo de destino en la carpeta de exportacion. */
    TEST_ASSERT_TRUE(strstr(mono_salida(), "exportada") != NULL);

    /* Verificamos tambien que el archivo copiado es un SQLite valido. */
    char ruta[512];
    snprintf(ruta, sizeof(ruta), "%s/%s", get_export_dir(), "mifutbol.db");
    size_t largo = 0;
    char *datos = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(datos);
    TEST_ASSERT_TRUE(largo > 100);
    TEST_ASSERT_EQUAL_INT(0, memcmp(datos, "SQLite format 3", 15));
    free(datos);
    remove(ruta);
}

/* ------------------------------------------------------------------ */
/* La sesion de sincronizacion no viaja en las copias                 */
/* ------------------------------------------------------------------ */

/* Dos tokens seguidos: del primero queda el resto en el hueco de la pagina. */
static void iniciar_sesion(const char *usuario)
{
    TEST_ASSERT_TRUE(sync_init_db());
    TEST_ASSERT_TRUE(sync_config_set("user_id", usuario));
    TEST_ASSERT_TRUE(sync_config_set("url_remota", "https://ejemplo.test"));
    TEST_ASSERT_TRUE(sync_config_set("token", "SESION-VIEJA-larga-para-dejar-un-hueco-en-la-pagina"));
    TEST_ASSERT_TRUE(sync_config_set("token", "SESION-ACTUAL"));
}

static int archivo_contiene(const char *ruta, const char *texto)
{
    size_t largo = 0;
    size_t n = strlen(texto);
    char *datos = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL_MESSAGE(datos, ruta);
    int esta = 0;
    size_t i = 0;
    while (!esta && i + n <= largo)
    {
        esta = memcmp(datos + i, texto, n) == 0;
        i++;
    }
    free(datos);
    return esta;
}

static void comprobar_copia_sin_sesion(const char *ruta)
{
    TEST_ASSERT_FALSE(archivo_contiene(ruta, "SESION-"));
    TEST_ASSERT_TRUE(archivo_contiene(ruta, "https://ejemplo.test"));
}

static void test_las_copias_no_llevan_la_sesion(void)
{
    char ruta[1100];
    iniciar_sesion("yo");
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo("copia_sesion.db"));
    comprobar_copia_sin_sesion("copia_sesion.db");
    remove("copia_sesion.db");

    snprintf(ruta, sizeof(ruta), "%s/mifutbol.db", get_export_dir());
    mono_guion(envoltura_exportar, "\n");
    comprobar_copia_sin_sesion(ruta);
    remove(ruta);

    /* La base en uso conserva la suya. */
    TEST_ASSERT_EQUAL_STRING("SESION-ACTUAL",
                             entorno_texto("SELECT valor FROM sync_config WHERE clave = 'token'"));

    db_close();
    mono_guion(envoltura_exportar, "\n");
    comprobar_copia_sin_sesion(ruta);
    remove(ruta);
}

/* Un archivo de una version anterior todavia trae el token de su dueno. */
static void test_restaurar_no_toma_la_sesion_del_archivo(void)
{
    sqlite3 *vieja = NULL;
    iniciar_sesion("otra-persona");
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo("vieja.db"));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open("vieja.db", &vieja));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(vieja, "INSERT OR REPLACE INTO sync_config(clave, valor) "
                          "VALUES('token', 'SESION-AJENA')", NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_close(vieja));

    TEST_ASSERT_TRUE(sync_config_set("user_id", "yo"));
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_OK, db_restaurar_desde_archivo("vieja.db", NULL, 0));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM sync_config WHERE clave = 'token'"));

    /* Si la copia es de la misma cuenta, la sesion abierta sigue. */
    iniciar_sesion("otra-persona");
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_OK, db_restaurar_desde_archivo("vieja.db", NULL, 0));
    TEST_ASSERT_EQUAL_STRING("SESION-ACTUAL",
                             entorno_texto("SELECT valor FROM sync_config WHERE clave = 'token'"));

    /* Con otro servidor no: el token se enviaria a la direccion que trae el archivo. */
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open("vieja.db", &vieja));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(vieja, "UPDATE sync_config SET valor = 'https://otro.test' "
                          "WHERE clave = 'url_remota'", NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_close(vieja));
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_OK, db_restaurar_desde_archivo("vieja.db", NULL, 0));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM sync_config WHERE clave = 'token'"));
    remove("vieja.db");
}

#ifndef _WIN32
/* Las versiones anteriores creaban las carpetas legibles para cualquiera. */
static void test_carpetas_solo_para_el_usuario(void)
{
    struct stat info;
    db_close();
    TEST_ASSERT_EQUAL_INT(0, chmod("data", 0755)); /* Flawfinder: ignore */
    TEST_ASSERT_TRUE(db_init());
    TEST_ASSERT_EQUAL_INT(0, stat("data", &info));
    TEST_ASSERT_EQUAL_INT(0, (int)(info.st_mode & 077));
    TEST_ASSERT_EQUAL_INT(0, stat(get_export_dir(), &info));
    TEST_ASSERT_EQUAL_INT(0, (int)(info.st_mode & 077));
}
#endif

int main(void)
{
    if (!entorno_abrir("db_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_active_user_valido);
    RUN_TEST(test_active_user_sanitizado);
    RUN_TEST(test_active_user_null_o_vacio);
    RUN_TEST(test_get_user_name_vacio);
    RUN_TEST(test_set_y_get_user_name);
    RUN_TEST(test_image_path_por_id);
    RUN_TEST(test_image_path_parametros_invalidos);
    RUN_TEST(test_image_path_ruta_vacia);
    RUN_TEST(test_backup_a_archivo_crea);
    RUN_TEST(test_backup_a_archivo_parametros);
    RUN_TEST(test_restaurar_desde_archivo_ok);
    RUN_TEST(test_restaurar_origen_no_existe);
    RUN_TEST(test_restaurar_origen_vacio_o_null);
    RUN_TEST(test_resolve_image_parametros);
    RUN_TEST(test_directorios_no_nulos);
    RUN_TEST(test_exportar_sin_conexion_copia_archivo);
    RUN_TEST(test_las_copias_no_llevan_la_sesion);
    RUN_TEST(test_restaurar_no_toma_la_sesion_del_archivo);
#ifndef _WIN32
    RUN_TEST(test_carpetas_solo_para_el_usuario);
#endif
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
