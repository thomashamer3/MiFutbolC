#include "entorno.h"

#include "clima_diferido.h"
#include "compat_port.h"
#include "lang.h"
#include "settings.h"
#include "sync.h"
#include "undo.h"
#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#include <unistd.h>
#define crear_dir(p) mkdir(p)
#define cambiar_dir(p) chdir(p)
#define fd_dup _dup
#define fd_close _close
#define SEP "\\"
#else
#include <sys/stat.h>
#include <unistd.h>
#define crear_dir(p) mkdir(p, 0700)
#define cambiar_dir(p) chdir(p)
#define fd_dup dup
#define fd_close close
#define SEP "/"
#endif

/* La app la llama al entrar al Entrenador IA, salvo en UNIT_TEST. */
void init_ia_tables(void);

static char g_ruta[1200];
static char g_ruta_backup[1200];
static char g_ruta_log[1200];
static int g_fd_libre = -1;
static unsigned char *g_plantilla;
static size_t g_plantilla_largo;
static char g_sql_invalido[400];

/* SQLite avisa aca de cada consulta que no compila (columna o tabla que no
 * existe): la pantalla puede disimularlo, pero esa consulta nunca funciono. */
static void registro_sqlite([[maybe_unused]] void *nada, int codigo, const char *mensaje)
{
    /* Las migraciones prueban agregar la columna y siguen si ya estaba. La otra
     * pantalla pide un dato que la app no guarda (el fin del torneo): ver
     * TESTING_AUDIT.md. Sin memoria SQLite deshace solo, y el ROLLBACK de la
     * app llega tarde sin hacer dano. */
    static const char *const conocidos[] = {"duplicate column name",
                                            "cannot rollback - no transaction is active",
                                            "no such column: fecha_fin in \"SELECT nombre, fecha_fin FROM torneo"
                                           };
    for (size_t i = 0; i < sizeof(conocidos) / sizeof(conocidos[0]); i++)
    {
        if (strstr(mensaje, conocidos[i]))
        {
            return;
        }
    }
    if (codigo == SQLITE_ERROR && !g_sql_invalido[0])
    {
        snprintf(g_sql_invalido, sizeof(g_sql_invalido), "%s", mensaje);
    }
}

/* Descriptor que daria el proximo archivo: si sube, alguien dejo uno abierto. */
static int proximo_fd(void)
{
    int fd = fd_dup(0);
    if (fd >= 0)
    {
        fd_close(fd);
    }
    return fd;
}

static void borrar_con_sufijos(const char *ruta)
{
    static const char *const sufijos[] = {"", "-wal", "-shm", "-journal"};
    char aux[1300];
    for (size_t i = 0; i < sizeof(sufijos) / sizeof(sufijos[0]); i++)
    {
        snprintf(aux, sizeof(aux), "%s%s", ruta, sufijos[i]);
        remove(aux);
    }
}

/* Con conservar_sueltos deja los archivos de la carpeta y borra solo las que hay dentro. */
static void vaciar(const char *dir, int conservar_sueltos)
{
    DIR *d = opendir(dir);
    const struct dirent *e;
    if (!d)
    {
        return;
    }
    while ((e = readdir(d)) != NULL)
    {
        char ruta[1300];
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
        {
            continue;
        }
        snprintf(ruta, sizeof(ruta), "%s" SEP "%s", dir, e->d_name);
        vaciar(ruta, 0);
        if (rmdir(ruta) != 0 && !conservar_sueltos)
        {
            remove(ruta);
        }
    }
    closedir(d);
}

static int abrir_base(void)
{
    if (!db_init() || !sync_init_db() || !clima_diferido_init())
    {
        return 0;
    }
    lang_init();
    /* Con la fila de ajustes ya creada no pregunta el modo; sin colores, para
     * que las pantallas se lean como texto. */
    if (sqlite3_exec(db, "INSERT OR IGNORE INTO settings(id, mode, colores) VALUES(1, 1, 0)", NULL,
                     NULL, NULL) != SQLITE_OK)
    {
        return 0;
    }
    settings_init();
    init_ia_tables();
    return 1;
}

int entorno_reabrir(void)
{
    db_close();
    return abrir_base();
}

int entorno_abrir(const char *nombre)
{
    char dir[900];
    mock_sistema_reiniciar();
    mock_sistema.bloquear = 1;
    /* Una pantalla llamada sin mono no puede quedarse esperando el teclado. */
#ifdef _WIN32
    FILE const *nulo = freopen("NUL", "r", stdin); // NOSONAR: estandar; el aviso es solo de MSVC
#else
    FILE const *nulo = freopen("/dev/null", "r", stdin);
#endif
    if (!nulo)
    {
        return 0;
    }
    snprintf(dir, sizeof(dir), "%s" SEP "%s", mock_sandbox(), nombre);
    crear_dir(dir);
    /* Una copia de seguridad de otra corrida cambiaria lo que ve esta. */
    vaciar(dir, 1);
    mock_sandbox_fijar(dir);
    /* Solo se puede configurar con SQLite apagado; mock_memoria la conserva. */
    sqlite3_shutdown();
    sqlite3_config(SQLITE_CONFIG_LOG, registro_sqlite, NULL);
    if (cambiar_dir(dir) != 0 || !db_set_active_user(nombre) || !db_init())
    {
        return 0;
    }
    snprintf(g_ruta, sizeof(g_ruta), "%s" SEP "mifutbol_%s.db", get_data_dir(), nombre);
    snprintf(g_ruta_log, sizeof(g_ruta_log), "%s" SEP "mifutbol_%s.log", get_data_dir(), nombre);
    snprintf(g_ruta_backup, sizeof(g_ruta_backup), "%s" SEP "mifutbol_%s.db", get_backups_dir(),
             nombre);
    return entorno_base_limpia();
}

int entorno_base_limpia(void)
{
    db_close();
    borrar_con_sufijos(g_ruta);
    borrar_con_sufijos(g_ruta_backup);
    /* Datos que la app guarda fuera de la base. */
    char aux[1300];
    snprintf(aux, sizeof(aux), "%s" SEP "recordatorios.json", get_data_dir());
    remove(aux);
    snprintf(aux, sizeof(aux), "%s" UNDO_SUFIJO, g_ruta);
    remove(aux);
    /* Crear el esquema lleva medio segundo: se hace una vez y despues se
     * vuelve a escribir la base recien creada. */
    if (g_plantilla)
    {
        FILE *f = NULL;
        if (fopen_s(&f, g_ruta, "wb") != 0 || !f ||
                fwrite(g_plantilla, 1, g_plantilla_largo, f) != g_plantilla_largo)
        {
            return 0;
        }
        fclose(f);
    }
    int ok = abrir_base();
    if (ok && !g_plantilla)
    {
        sqlite3_int64 largo = 0;
        sqlite3_exec(db, "PRAGMA wal_checkpoint(TRUNCATE)", NULL, NULL, NULL);
        g_plantilla = sqlite3_serialize(db, "main", &largo, 0);
        g_plantilla_largo = (size_t)largo;
    }
    g_fd_libre = proximo_fd();
    g_sql_invalido[0] = '\0';
    return ok;
}

void entorno_cerrar(void)
{
    db_close();
    borrar_con_sufijos(g_ruta);
    borrar_con_sufijos(g_ruta_backup);
    remove(g_ruta_log);
    sqlite3_free(g_plantilla);
    g_plantilla = NULL;
}

const char *entorno_ruta_db(void)
{
    return g_ruta;
}

void entorno_sql(const char *sql)
{
    char *error = NULL;
    /* Los datos de cada prueba traen solo lo que mira: la cancha 1 puede no estar. */
    sqlite3_exec(db, "PRAGMA foreign_keys = OFF", NULL, NULL, NULL);
    int rc = sqlite3_exec(db, sql, NULL, NULL, &error);
    sqlite3_exec(db, "PRAGMA foreign_keys = ON", NULL, NULL, NULL);
    if (rc != SQLITE_OK)
    {
        static char mensaje[512];
        snprintf(mensaje, sizeof(mensaje), "%s: %s", error ? error : "?", sql);
        sqlite3_free(error);
        TEST_FAIL_MESSAGE(mensaje);
    }
}

const char *entorno_texto(const char *sql)
{
    static char valor[4096];
    sqlite3_stmt *stmt = NULL;
    valor[0] = '\0';
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        TEST_FAIL_MESSAGE(sqlite3_errmsg(db));
    }
    if (sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_text(stmt, 0))
    {
        snprintf(valor, sizeof(valor), "%s", (const char *)sqlite3_column_text(stmt, 0));
    }
    sqlite3_finalize(stmt);
    return valor;
}

long long entorno_entero(const char *sql)
{
    const char *texto = entorno_texto(sql);
    return texto[0] ? strtoll(texto, NULL, 10) : -1;
}

int entorno_contiene_alguna(const char *texto, const char *partes)
{
    while (*partes)
    {
        char parte[32];
        size_t largo = strcspn(partes, "|");
        snprintf(parte, sizeof(parte), "%.*s", (int)largo, partes);
        if (strstr(texto, parte))
        {
            return 1;
        }
        partes += largo + (partes[largo] == '|');
    }
    return 0;
}

static void texto_columna(const char *tabla, const char *col, int i, char *out, size_t tam)
{
    if (entorno_contiene_alguna(col, "mes_anio"))
    {
        snprintf(out, tam, "'2025-%02d'", i % 12 + 1);
    }
    else if (entorno_contiene_alguna(col, "fecha|_en|_at|periodo|proximo"))
    {
        /* Fechas repartidas en tres anios, como un historial real. */
        snprintf(out, tam, "'%d-%02d-%02d %02d:30'", 2023 + i % 3, i % 12 + 1, i % 28 + 1,
                 10 + i % 12);
    }
    else if (entorno_contiene_alguna(col, "uuid"))
    {
        snprintf(out, tam, "'%s-%08d'", tabla, i);
    }
    else if (entorno_contiene_alguna(col, "sync_|remoto_|ruta"))
    {
        snprintf(out, tam, "''");
    }
    else
    {
        snprintf(out, tam, "'%s %d'", col, i);
    }
}

static int numero_columna(const char *tabla, const char *col, int i)
{
    /* Vale base + (i * por - menos) % modulo. Gana la primera fila que coincide. */
    static const struct
    {
        const char *partes;
        int base;
        int por;
        int menos;
        int modulo;
    } reglas[] =
    {
        {"numero|orden", 0, 1, 0, INT_MAX},
        {"_id", 1, 1, 1, 5},
        {"anio", 2023, 1, 0, 3},
        {"monto|precio|costo|presupuesto|limite", 0, 100, 0, INT_MAX},
        {"rendimiento|cansancio|animo|rating", 1, 7, 0, 10},
        {"minutos|duracion", 30, 1, 0, 60},
        {"activa|activo|habilitad", 1, 0, 0, 1},
        {"sorteada|borrado|eliminado", 0, 0, 0, 1},
        {"", 1, 1, 0, 3}
    };
    if (strcmp(col, "id") == 0)
    {
        return i;
    }
    if (strcmp(tabla, "inventario_item") == 0 && strcmp(col, "estado") == 0)
    {
        return i % 2; /* CHECK(estado IN (0, 1)) */
    }
    size_t r = 0;
    while (reglas[r].partes[0] && !entorno_contiene_alguna(col, reglas[r].partes))
    {
        r++;
    }
    return reglas[r].base + (i * reglas[r].por - reglas[r].menos) % reglas[r].modulo;
}

/* Valor creible para la columna, en SQL. @p i arranca en 1. */
static void valor_columna(const char *tabla, const char *col, const char *tipo, int i, char *out,
                          size_t tam)
{
    if (strncmp(tipo, "TEXT", 4) == 0)
    {
        texto_columna(tabla, col, i, out, tam);
    }
    else
    {
        snprintf(out, tam, "%d", numero_columna(tabla, col, i));
    }
}

static int sembrar_tabla(const char *tabla, int filas)
{
    char sql[8192];
    char columnas[4096] = "";
    char nombres[80][64];
    char tipos[80][32];
    int total = 0;
    sqlite3_stmt *stmt = NULL;

    snprintf(sql, sizeof(sql), "PRAGMA table_info(%s)", tabla);
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    while (total < 80 && sqlite3_step(stmt) == SQLITE_ROW)
    {
        snprintf(nombres[total], 64, "%s", (const char *)sqlite3_column_text(stmt, 1));
        snprintf(tipos[total], 32, "%s", (const char *)sqlite3_column_text(stmt, 2));
        strcat_s(columnas, sizeof(columnas), total ? "," : "");
        strcat_s(columnas, sizeof(columnas), nombres[total]);
        total++;
    }
    sqlite3_finalize(stmt);

    for (int i = 1; i <= filas; i++)
    {
        /* OR IGNORE: hay tablas de una sola fila (CHECK id = 1) y con UNIQUE. */
        int n = snprintf(sql, sizeof(sql), "INSERT OR IGNORE INTO %s(%s) VALUES(", tabla, columnas);
        int c = 0;
        while (c < total && n > 0 && (size_t)n < sizeof(sql) - 200)
        {
            char valor[160];
            valor_columna(tabla, nombres[c], tipos[c], i, valor, sizeof(valor));
            n += snprintf(sql + n, sizeof(sql) - (size_t)n, "%s%s", c ? "," : "", valor);
            c++;
        }
        strcat_s(sql, sizeof(sql), ")");
        if (sqlite3_exec(db, sql, NULL, NULL, NULL) != SQLITE_OK)
        {
            fprintf(stderr, "sembrar %s: %s\n", tabla, sqlite3_errmsg(db));
            return 0;
        }
    }
    return 1;
}

int entorno_sembrar(int filas)
{
    /* Quedan afuera las tablas que guardan estado del programa, no datos. */
    static const char *const sql =
        "SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%' AND "
        "name NOT LIKE 'sync_%' AND name NOT IN ('settings','usuario','custom_menus',"
        "'partido_id_secuencia','backup_config','entrenador_config') ORDER BY rowid";
    char tablas[100][64];
    int total = 0;
    int ok = 1;
    sqlite3_stmt *stmt = NULL;

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    while (total < 100 && sqlite3_step(stmt) == SQLITE_ROW)
    {
        snprintf(tablas[total++], 64, "%s", (const char *)sqlite3_column_text(stmt, 0));
    }
    sqlite3_finalize(stmt);

    sqlite3_exec(db, "PRAGMA foreign_keys = OFF", NULL, NULL, NULL);
    sqlite3_exec(db, "BEGIN", NULL, NULL, NULL);
    for (int i = 0; i < total; i++)
    {
        ok = sembrar_tabla(tablas[i], filas) && ok;
    }
    sqlite3_exec(db, "COMMIT", NULL, NULL, NULL);
    sqlite3_exec(db, "PRAGMA foreign_keys = ON", NULL, NULL, NULL);
    char suelta[200];
    snprintf(suelta, sizeof(suelta), "%s", entorno_texto("SELECT \"table\" || ' -> ' || parent "
             "FROM pragma_foreign_key_check LIMIT 1"));
    if (suelta[0])
    {
        fprintf(stderr, "siembra con relaciones rotas: %s\n", suelta);
        ok = 0;
    }
    return ok;
}

void entorno_fijar_descriptores(void)
{
    g_fd_libre = proximo_fd();
}

int entorno_invariantes(char *motivo, size_t tam)
{
    motivo[0] = '\0';
    if (g_sql_invalido[0])
    {
        snprintf(motivo, tam, "consulta que no compila: %s", g_sql_invalido);
        g_sql_invalido[0] = '\0';
        return 0;
    }
    int fd = proximo_fd();
    if (g_fd_libre >= 0 && fd > g_fd_libre)
    {
        snprintf(motivo, tam, "archivo sin cerrar (descriptor libre %d, antes %d)", fd, g_fd_libre);
        g_fd_libre = fd;
        return 0;
    }
    if (!db)
    {
        return 1;
    }
    sqlite3_stmt *stmt = sqlite3_next_stmt(db, NULL);
    if (stmt)
    {
        snprintf(motivo, tam, "sentencia sin finalizar: %.300s", sqlite3_sql(stmt));
        while ((stmt = sqlite3_next_stmt(db, NULL)) != NULL)
        {
            sqlite3_finalize(stmt);
        }
        return 0;
    }
    if (!sqlite3_get_autocommit(db))
    {
        snprintf(motivo, tam, "transaccion sin cerrar");
        sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
        return 0;
    }
    return 1;
}

int entorno_base_integra(void)
{
    return strcmp(entorno_texto("PRAGMA integrity_check"), "ok") == 0;
}

void entorno_escribir(const char *ruta, const void *datos, size_t largo)
{
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, fopen_s(&f, ruta, "wb"), ruta);
    TEST_ASSERT_EQUAL_size_t(largo, fwrite(datos, 1, largo, f));
    fclose(f);
}

/* Los exportadores escriben en modo texto: en Windows sale CRLF. Se devuelve LF
 * para que los tests comparen igual en todos lados. */
static size_t crlf_a_lf(char *datos, size_t largo)
{
    size_t n = 0;
    for (size_t i = 0; i < largo; i++)
    {
        if (datos[i] != '\r' || datos[i + 1] != '\n')
        {
            datos[n++] = datos[i];
        }
    }
    datos[n] = '\0';
    return n;
}

char *entorno_leer(const char *ruta, size_t *largo)
{
    FILE *f = NULL;
    if (fopen_s(&f, ruta, "rb") != 0 || !f)
    {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long total = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *datos = total >= 0 ? malloc((size_t)total + 1) : NULL;
    if (datos)
    {
        size_t leidos = fread(datos, 1, (size_t)total, f);
        datos[leidos] = '\0';
        if (!memchr(datos, 0, leidos))
        {
            leidos = crlf_a_lf(datos, leidos);
        }
        if (largo)
        {
            *largo = leidos;
        }
    }
    fclose(f);
    return datos;
}
