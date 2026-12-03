#ifndef UNIT_TEST
#define UNIT_TEST 1
#endif

/*
 * Integridad de la base: backup con WAL, restauracion sobre la conexion
 * abierta y avance de user_version. Usa un perfil propio
 * (mifutbol_test_integridad.db en el directorio de datos), asi que no toca
 * los perfiles reales.
 */

#include "unity/unity.h"
#include "db.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <direct.h>
#include <Windows.h>
#include <share.h>
#include <sys/utime.h>
#define test_utime _utime
#define test_utimbuf _utimbuf
#define test_mkdir(p) _mkdir(p)
#define test_rmdir(p) RemoveDirectoryA(p)
#define TEST_SEP "\\"
#else
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>
#define test_utime utime
#define test_utimbuf utimbuf
#define test_mkdir(p) mkdir(p, 0755)
#define test_rmdir(p) rmdir(p)
#define TEST_SEP "/"
#endif

#define PERFIL_TEST "test_integridad"
#define VERSION_ESPERADA 17
#define FILAS_BACKUP 50
#define FILAS_EXTRA 25

static char g_db_path[1024];
#ifdef _WIN32
#include <windows.h>
#define MKDIR_TEST(p) (CreateDirectoryA((p), NULL) ? 0 : -1)
#define RMDIR_TEST(p) RemoveDirectoryA(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define MKDIR_TEST(p) mkdir((p), 0755)
#define RMDIR_TEST(p) rmdir(p)
#endif

static char g_backup_path[1024];
static char g_inicio_path[1100]; /* backup de inicio de db_init en Backups */
static char g_historial_base[1100]; /* Backups/Historial/mifutbol_<perfil> */
static char g_invalido_path[1024];
static char g_wal_path[1100];
static char g_log_path[1024];

static long tamano_archivo(const char *path)
{
    FILE *f = NULL;
#ifdef _WIN32
    /* fopen_s abre sin compartir y SQLite tiene abierto el -wal: se pide
     * acceso compartido como hacia fopen. */
    f = _fsopen(path, "rb", _SH_DENYNO);
#else
    if (fopen_s(&f, path, "rb") != 0)
    {
        f = NULL;
    }
#endif
    if (!f)
    {
        return -1;
    }
    fseek(f, 0, SEEK_END);
    long tam = ftell(f);
    fclose(f);
    return tam;
}

static void borrar_base(const char *path)
{
    char aux[1100];
    remove(path);
    snprintf(aux, sizeof(aux), "%s-wal", path);
    remove(aux);
    snprintf(aux, sizeof(aux), "%s-shm", path);
    remove(aux);
}

static int consultar_int(sqlite3 *conn, const char *sql)
{
    sqlite3_stmt *stmt = NULL;
    int valor = -1;
    if (sqlite3_prepare_v2(conn, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return -1;
    }
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        valor = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return valor;
}

static int integridad_ok(sqlite3 *conn)
{
    sqlite3_stmt *stmt = NULL;
    int ok = 0;
    if (sqlite3_prepare_v2(conn, "PRAGMA integrity_check;", -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *r = (const char *)sqlite3_column_text(stmt, 0);
        ok = r && strcmp(r, "ok") == 0;
    }
    sqlite3_finalize(stmt);
    return ok;
}

static void insertar_filas(int desde, int cantidad)
{
    char sql[128];
    for (int i = desde; i < desde + cantidad; i++)
    {
        snprintf(sql, sizeof(sql), "INSERT INTO integ_t(valor) VALUES(%d);", i);
        TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(db, sql, NULL, NULL, NULL));
    }
}

static void exec_ok_integ(const char *sql)
{
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(db, sql, NULL, NULL, NULL));
}

static void reabrir(void)
{
    db_close();
    TEST_ASSERT_TRUE(db_init());
    TEST_ASSERT_NOT_NULL(db);
}

void setUp(void)
{
    borrar_base(g_db_path);
    borrar_base(g_backup_path);
    remove(g_invalido_path);
    TEST_ASSERT_TRUE(db_init());
    TEST_ASSERT_NOT_NULL(db);
}

static void ruta_historial(char *out, size_t tam, int n)
{
    snprintf(out, tam, "%s.%d.db", g_historial_base, n);
}

void tearDown(void)
{
    db_close();
    borrar_base(g_db_path);
    borrar_base(g_backup_path);
    borrar_base(g_inicio_path);
    for (int i = 1; i <= 7; i++)
    {
        char hist[1200];
        ruta_historial(hist, sizeof(hist), i);
        remove(hist);
    }
    remove(g_invalido_path);
}

/* (a) Un backup hecho con filas que todavia estan en el WAL las contiene. */
static void test_backup_incluye_filas_del_wal(void)
{
    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_exec(db, "CREATE TABLE integ_t(id INTEGER PRIMARY KEY, valor INT);",
                                       NULL, NULL, NULL));
    insertar_filas(0, FILAS_BACKUP);

    /* El escenario del bug: las filas nuevas siguen en el -wal. */
    TEST_ASSERT_TRUE(tamano_archivo(g_wal_path) > 0);

    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(g_backup_path));

    sqlite3 *copia = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_open_v2(g_backup_path, &copia, SQLITE_OPEN_READONLY, NULL));
    TEST_ASSERT_EQUAL_INT(FILAS_BACKUP, consultar_int(copia, "SELECT COUNT(*) FROM integ_t;"));
    TEST_ASSERT_TRUE(integridad_ok(copia));
    sqlite3_close(copia);
}

static int camisetas_en(const char *path)
{
    sqlite3 *copia = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open_v2(path, &copia, SQLITE_OPEN_READONLY, NULL));
    TEST_ASSERT_TRUE(integridad_ok(copia));
    int total = consultar_int(copia, "SELECT COUNT(*) FROM camiseta;");
    sqlite3_close(copia);
    return total;
}

/* (a1) Reemplaza la copia anterior y no deja el temporal. */
static void test_backup_reemplaza_el_anterior(void)
{
    char tmp[1100];
    snprintf(tmp, sizeof(tmp), "%s.tmp", g_backup_path);

    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(g_backup_path));
    TEST_ASSERT_EQUAL_INT(0, camisetas_en(g_backup_path));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(db, "INSERT INTO camiseta(nombre) VALUES('X');",
                          NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(g_backup_path));
    TEST_ASSERT_EQUAL_INT(1, camisetas_en(g_backup_path));
    TEST_ASSERT_EQUAL_INT(-1, tamano_archivo(tmp));
}

/* Si la copia nueva no se puede escribir, la anterior queda intacta. */
static void test_backup_fallido_conserva_el_anterior(void)
{
    char tmp[1100];
    snprintf(tmp, sizeof(tmp), "%s.tmp", g_backup_path);

    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(g_backup_path));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(db, "INSERT INTO camiseta(nombre) VALUES('X');",
                          NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(0, MKDIR_TEST(tmp)); /* ocupa el lugar del temporal */
    int rc = db_backup_a_archivo(g_backup_path);
    RMDIR_TEST(tmp);
    TEST_ASSERT_NOT_EQUAL(SQLITE_OK, rc);
    TEST_ASSERT_EQUAL_INT(0, camisetas_en(g_backup_path));
}

/* Con la copia anterior abierta por otro programa, Windows no deja renombrar. */
static void test_backup_con_el_anterior_abierto(void)
{
    char tmp[1100];
    snprintf(tmp, sizeof(tmp), "%s.tmp", g_backup_path);

    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(g_backup_path));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(db, "INSERT INTO camiseta(nombre) VALUES('X');",
                          NULL, NULL, NULL));
    FILE *f = fopen(g_backup_path, "rb"); // NOSONAR: fopen_s abre sin compartir
    TEST_ASSERT_NOT_NULL(f);
    int rc = db_backup_a_archivo(g_backup_path);
    fclose(f);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, rc);
    TEST_ASSERT_EQUAL_INT(1, camisetas_en(g_backup_path));
    TEST_ASSERT_EQUAL_INT(-1, tamano_archivo(tmp));
}

/* Un journal viejo no debe aplicarse sobre la copia nueva. */
static void test_backup_borra_los_auxiliares_viejos(void)
{
    const char *sufijos[] = {"-journal", "-wal"};
    for (int i = 0; i < 2; i++)
    {
        char aux[1100];
        FILE *f = NULL;
        snprintf(aux, sizeof(aux), "%s%s", g_backup_path, sufijos[i]);
        TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, aux, "wb"));
        fputs("viejo", f);
        fclose(f);
    }
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(g_backup_path));
    for (int i = 0; i < 2; i++)
    {
        char aux[1100];
        snprintf(aux, sizeof(aux), "%s%s", g_backup_path, sufijos[i]);
        TEST_ASSERT_EQUAL_INT(-1, tamano_archivo(aux));
    }
}

/* (a2) db_init copia la base a Backups al arrancar, pero solo si tiene datos:
 * una base recien creada (app reinstalada) no debe pisar el backup bueno. */
static void test_backup_de_inicio_solo_con_datos(void)
{
    const char *inicio_path = g_inicio_path;
    borrar_base(inicio_path);

    reabrir(); /* base vacia */
    TEST_ASSERT_EQUAL_INT(-1, tamano_archivo(inicio_path));

    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(db, "INSERT INTO camiseta(nombre) VALUES('X');",
                          NULL, NULL, NULL));
    reabrir(); /* ahora hay datos: se escribe el backup */

    sqlite3 *copia = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_open_v2(inicio_path, &copia, SQLITE_OPEN_READONLY, NULL));
    TEST_ASSERT_EQUAL_INT(1, consultar_int(copia, "SELECT COUNT(*) FROM camiseta;"));
    sqlite3_close(copia);
}

/* (a3) Tras reinstalar (base vacia) se ofrece el backup de inicio si tiene
 * datos; con datos en la base, o sin backup, no se ofrece. */
static void test_ofrece_restaurar_backup_de_inicio(void)
{
    char ruta[1200];
    int partidos = -1;
    TEST_ASSERT_EQUAL_INT(0, db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos));

    exec_ok_integ("INSERT INTO camiseta(id, nombre) VALUES(1, 'X');");
    exec_ok_integ("INSERT INTO cancha(id, nombre) VALUES(1, 'C');");
    exec_ok_integ("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id)"
                  " VALUES(1, 1, '2026-01-01 10:00', 0, 0, 1);");
    reabrir(); /* escribe el backup de inicio */
    TEST_ASSERT_EQUAL_INT(0, db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos));

    db_close();
    borrar_base(g_db_path); /* la "reinstalacion": base nueva y vacia */
    TEST_ASSERT_TRUE(db_init());
    TEST_ASSERT_EQUAL_INT(1, db_backup_inicio_para_restaurar(ruta, sizeof(ruta), &partidos));
    TEST_ASSERT_EQUAL_INT(1, partidos);
    TEST_ASSERT_EQUAL_STRING(g_inicio_path, ruta);
}

/* (a4) La copia de un dia anterior pasa a Historial\<base>.1.db; reabrir el
 * mismo dia no rota de nuevo. */
static void test_historial_rota_una_vez_por_dia(void)
{
    char hist1[1200];
    char hist2[1200];
    ruta_historial(hist1, sizeof(hist1), 1);
    ruta_historial(hist2, sizeof(hist2), 2);

    exec_ok_integ("INSERT INTO camiseta(nombre) VALUES('X');");
    reabrir();
    TEST_ASSERT_TRUE(tamano_archivo(g_inicio_path) > 0);
    TEST_ASSERT_EQUAL_INT(-1, tamano_archivo(hist1)); /* mismo dia: sin rotar */

    struct test_utimbuf ayer;
    ayer.modtime = time(NULL) - 26 * 60 * 60;
    ayer.actime = ayer.modtime;
    TEST_ASSERT_EQUAL_INT(0, test_utime(g_inicio_path, &ayer));
    reabrir();
    TEST_ASSERT_TRUE(tamano_archivo(hist1) > 0);
    TEST_ASSERT_TRUE(tamano_archivo(g_inicio_path) > 0);

    reabrir();
    TEST_ASSERT_EQUAL_INT(-1, tamano_archivo(hist2));
}

/* (a5) Una imagen guardada antes en ./Imagenes se sigue encontrando aunque la
 * carpeta de imagenes ahora sea otra. */
static void test_imagen_vieja_se_resuelve_en_carpeta_local(void)
{
    int creo_dir = test_mkdir("." TEST_SEP "Imagenes") == 0;
    const char *archivo = "." TEST_SEP "Imagenes" TEST_SEP "test_integ_img_vieja.png";
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, archivo, "wb"));
    fputs("x", f);
    fclose(f);

    char ruta[1200];
    int ok = db_resolve_image_absolute_path("Imagenes/test_integ_img_vieja.png", ruta,
                                            sizeof(ruta));
    remove(archivo);
    if (creo_dir)
    {
        test_rmdir("." TEST_SEP "Imagenes");
    }
    TEST_ASSERT_EQUAL_INT(1, ok);
    TEST_ASSERT_EQUAL_STRING(archivo, ruta);
}

/* (b) Restaurar sobre la conexion abierta deja los datos del backup y la base
 * sana, tambien despues de cerrar (cuando SQLite vuelca el WAL) y reabrir. */
static void test_restaurar_deja_datos_del_backup(void)
{
    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_exec(db, "CREATE TABLE integ_t(id INTEGER PRIMARY KEY, valor INT);",
                                       NULL, NULL, NULL));
    insertar_filas(0, FILAS_BACKUP);
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(g_backup_path));

    insertar_filas(FILAS_BACKUP, FILAS_EXTRA);
    TEST_ASSERT_EQUAL_INT(FILAS_BACKUP + FILAS_EXTRA,
                          consultar_int(db, "SELECT COUNT(*) FROM integ_t;"));

    char detalle[256];
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_OK,
                          db_restaurar_desde_archivo(g_backup_path, detalle, sizeof(detalle)));
    TEST_ASSERT_EQUAL_INT(FILAS_BACKUP, consultar_int(db, "SELECT COUNT(*) FROM integ_t;"));
    TEST_ASSERT_TRUE(integridad_ok(db));

    reabrir();
    TEST_ASSERT_EQUAL_INT(FILAS_BACKUP, consultar_int(db, "SELECT COUNT(*) FROM integ_t;"));
    TEST_ASSERT_TRUE(integridad_ok(db));
}

/* (b) Un origen que no es una base valida se rechaza sin tocar la actual. */
static void test_restaurar_rechaza_origen_invalido(void)
{
    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_exec(db, "CREATE TABLE integ_t(id INTEGER PRIMARY KEY, valor INT);",
                                       NULL, NULL, NULL));
    insertar_filas(0, FILAS_EXTRA);

    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, g_invalido_path, "wb"));
    TEST_ASSERT_NOT_NULL(f);
    fputs("esto no es una base SQLite, solo texto de relleno para el encabezado...\n", f);
    fclose(f);

    char detalle[256];
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_ORIGEN_INVALIDO,
                          db_restaurar_desde_archivo(g_invalido_path, detalle, sizeof(detalle)));
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_ORIGEN_NO_ABRE,
                          db_restaurar_desde_archivo(g_backup_path, detalle, sizeof(detalle)));
    TEST_ASSERT_EQUAL_INT(FILAS_EXTRA, consultar_int(db, "SELECT COUNT(*) FROM integ_t;"));
    TEST_ASSERT_TRUE(integridad_ok(db));
}

/* (c) Tras iniciar, user_version es DB_VERSION_CURRENT, tambien partiendo de
 * una base vieja; y los backfills "once" no se repiten en el segundo arranque. */
static void test_user_version_avanza_y_backfill_no_se_repite(void)
{
    TEST_ASSERT_EQUAL_INT(VERSION_ESPERADA, consultar_int(db, "PRAGMA user_version;"));

    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_exec(db, "PRAGMA user_version = 15;", NULL, NULL, NULL));
    reabrir();
    TEST_ASSERT_EQUAL_INT(VERSION_ESPERADA, consultar_int(db, "PRAGMA user_version;"));

    /* Un partido con mes_anio vacio: si el backfill de mes_anio corriera otra
     * vez, lo completaria. */
    TEST_ASSERT_EQUAL_INT(
        SQLITE_OK,
        sqlite3_exec(db,
                     "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, "
                     "camiseta_id, mes_anio) VALUES(1, 1, '2026-01-05 10:00', 0, 0, 1, '');",
                     NULL, NULL, NULL));
    reabrir();
    TEST_ASSERT_EQUAL_INT(VERSION_ESPERADA, consultar_int(db, "PRAGMA user_version;"));
    TEST_ASSERT_EQUAL_INT(1, consultar_int(db, "SELECT COUNT(*) FROM partido "
                                           "WHERE id = 1 AND mes_anio = '';"));
}

/* Restaurar un backup de esquema viejo lo migra y deja la version actual. */
static void test_restaurar_backup_viejo_migra_version(void)
{
    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_exec(db, "PRAGMA user_version = 15;", NULL, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(g_backup_path));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK,
                          sqlite3_exec(db, "PRAGMA user_version = 17;", NULL, NULL, NULL));

    char detalle[256];
    TEST_ASSERT_EQUAL_INT(DB_RESTAURAR_OK,
                          db_restaurar_desde_archivo(g_backup_path, detalle, sizeof(detalle)));
    TEST_ASSERT_EQUAL_INT(VERSION_ESPERADA, consultar_int(db, "PRAGMA user_version;"));
    TEST_ASSERT_TRUE(integridad_ok(db));
}

int main(void)
{
    if (!db_set_active_user(PERFIL_TEST))
    {
        fprintf(stderr, "No se pudo seleccionar el perfil de prueba\n");
        return 1;
    }
    /* Resolver rutas: db_init crea el directorio de datos. */
    if (!db_init())
    {
        fprintf(stderr, "db_init fallo\n");
        return 1;
    }
    const char *data_dir = get_data_dir();
    if (!data_dir)
    {
        fprintf(stderr, "Sin directorio de datos\n");
        return 1;
    }
    snprintf(g_db_path, sizeof(g_db_path), "%s" TEST_SEP "mifutbol_%s.db", data_dir, PERFIL_TEST);
    snprintf(g_backup_path, sizeof(g_backup_path), "%s" TEST_SEP "%s_backup.db", data_dir,
             PERFIL_TEST);
    snprintf(g_invalido_path, sizeof(g_invalido_path), "%s" TEST_SEP "%s_invalido.db", data_dir,
             PERFIL_TEST);
    snprintf(g_wal_path, sizeof(g_wal_path), "%s-wal", g_db_path);
    snprintf(g_inicio_path, sizeof(g_inicio_path), "%s" TEST_SEP "mifutbol_%s.db",
             get_backups_dir(), PERFIL_TEST);
    snprintf(g_historial_base, sizeof(g_historial_base),
             "%s" TEST_SEP "Historial" TEST_SEP "mifutbol_%s", get_backups_dir(),
             PERFIL_TEST);
    snprintf(g_log_path, sizeof(g_log_path), "%s" TEST_SEP "mifutbol_%s.log", data_dir,
             PERFIL_TEST);
    db_close();

    UNITY_BEGIN();

    RUN_TEST(test_backup_incluye_filas_del_wal);
    RUN_TEST(test_backup_reemplaza_el_anterior);
    RUN_TEST(test_backup_fallido_conserva_el_anterior);
    RUN_TEST(test_backup_con_el_anterior_abierto);
    RUN_TEST(test_backup_borra_los_auxiliares_viejos);
    RUN_TEST(test_backup_de_inicio_solo_con_datos);
    RUN_TEST(test_ofrece_restaurar_backup_de_inicio);
    RUN_TEST(test_historial_rota_una_vez_por_dia);
    RUN_TEST(test_imagen_vieja_se_resuelve_en_carpeta_local);
    RUN_TEST(test_restaurar_deja_datos_del_backup);
    RUN_TEST(test_restaurar_rechaza_origen_invalido);
    RUN_TEST(test_user_version_avanza_y_backfill_no_se_repite);
    RUN_TEST(test_restaurar_backup_viejo_migra_version);

    int fallos = UNITY_END();
    remove(g_log_path);
    return fallos;
}
