/*
 * Rendimiento de SQLite y de las pantallas y archivos mas pesados, con cuatro
 * tamanos de base. Informa media, mediana, P95, P99, operaciones por segundo,
 * reservas de memoria y como crece cada operacion con los datos.
 *
 * Los tiempos de cada maquina son distintos: la linea de base guarda cuantas
 * veces tarda cada operacion lo que tarda una calibracion fija, medida en la
 * misma corrida, y falla si esa relacion crece mas que el umbral.
 *
 *   MIFUTBOLC_PERF_TAMANO   small, medium (por defecto), large o extreme: el mayor a medir
 *   MIFUTBOLC_PERF_UMBRAL   cuanto puede empeorar (3 por defecto; 0 no compara)
 *   MIFUTBOLC_PERF_GUARDAR  1: escribe la linea de base en lugar de comparar
 */
#include "helpers/entorno.h"
#include "compat_port.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"
#include "estadisticas_generales.h"
#include "export_partidos.h"
#include "import.h"
#include "partido.h"
#include "analisis.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#include <psapi.h> // NOSONAR: Windows no distingue mayusculas
#else
#include <sys/resource.h>
#endif

#define BASE TESTS_DIR "/performance/linea_base.csv"
#define MAX_MUESTRAS 500
/* Por debajo de esto manda el ruido del sistema. */
#define MINIMO_MS 0.05
#define MINIMO_DISCO_MS 20.0

typedef struct
{
    const char *nombre;
    int filas;
} Tamano;

static const Tamano g_tamanos[] = {{"small", 100}, {"medium", 1000}, {"large", 10000},
    {"extreme", 50000}
};

typedef struct
{
    const char *nombre;
    void (*una)(int i);
    int muestras;
    int disco; /* espera al disco: varia mucho entre corridas, triple margen */
    void (*antes)(void); /* preparacion que no se mide */
} Operacion;

static double g_calibracion;
static double g_medianas_previas[64];
static int g_filas;
static int g_empeoraron;
static FILE *g_informe;
static FILE *g_nueva_base;
static sqlite3_stmt *g_stmt;

static double ahora_ms(void)
{
#ifdef _WIN32
    LARGE_INTEGER f;
    LARGE_INTEGER t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000.0 / (double)f.QuadPart;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1000.0 + (double)t.tv_nsec / 1e6;
#endif
}

/* Mayor memoria que uso el proceso hasta ahora. */
static long pico_kb(void)
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS m = {.cb = sizeof(m)};
    return K32GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof(m))
           ? (long)(m.PeakWorkingSetSize / 1024) : 0;
#else
    struct rusage u;
    return getrusage(RUSAGE_SELF, &u) == 0 ? u.ru_maxrss : 0;
#endif
}

static int comparar(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;
    return (x > y) - (x < y);
}

/* ---------- operaciones ---------- */

static void sembrar(int filas)
{
    char sql[1000];
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_sql("WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 20) "
                "INSERT INTO cancha(id, nombre) SELECT i, 'Cancha ' || i FROM n");
    entorno_sql("WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 50) "
                "INSERT INTO camiseta(id, nombre) SELECT i, 'Camiseta ' || i FROM n");
    snprintf(sql, sizeof(sql),
             "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < %d) "
             "INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, mes_anio, goles, asistencias, "
             "resultado, rendimiento_general, cansancio, estado_animo, clima, dia, comentario_personal) "
             "SELECT i, 1 + i %% 20, 1 + i %% 50, date('2000-01-01', '+' || (i %% 9000) || ' days') || "
             "' 20:00', substr(date('2000-01-01', '+' || (i %% 9000) || ' days'), 1, 7), i %% 6, i %% 4, "
             "1 + i %% 3, 1 + i %% 10, 1 + i %% 10, 1 + i %% 10, 1 + i %% 6, 1 + i %% 3, 'nota ' || i FROM n",
             filas);
    entorno_sql(sql);
    entorno_sql("PRAGMA optimize");
}

static void sql_paso(const char *sql, int parametro)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(SQLITE_OK, sqlite3_prepare_v2(db, sql, -1, &g_stmt, NULL),
                                  sqlite3_errmsg(db));
    if (sqlite3_bind_parameter_count(g_stmt) > 0)
    {
        sqlite3_bind_int(g_stmt, 1, parametro);
    }
    int rc;
    do
    {
        rc = sqlite3_step(g_stmt);
    }
    while (rc == SQLITE_ROW);
    sqlite3_finalize(g_stmt);
    TEST_ASSERT_EQUAL_INT(SQLITE_DONE, rc);
}

static void op_insert(int i)
{
    sql_paso("INSERT INTO partido(cancha_id, camiseta_id, fecha_hora, goles, asistencias) "
             "VALUES(1, 1, '2025-01-01 20:00', ?, 0)", i);
}

static void op_insert_lote(int i)
{
    entorno_sql("BEGIN IMMEDIATE");
    for (int k = 0; k < 500; k++)
    {
        op_insert(i);
    }
    entorno_sql("COMMIT");
    entorno_sql("DELETE FROM partido WHERE fecha_hora = '2025-01-01 20:00'");
}

static void op_select_id(int i)
{
    sql_paso("SELECT * FROM partido WHERE id = ?", 1 + i % g_filas);
}

static void op_select_indice(int i)
{
    sql_paso("SELECT COUNT(*) FROM partido WHERE cancha_id = ?", 1 + i % 20);
}

static void op_select_sin_indice(int i)
{
    sql_paso("SELECT COUNT(*) FROM partido WHERE comentario_personal LIKE '%' || ? || '%'", i);
}

static void op_consulta_compleja([[maybe_unused]] int i)
{
    sql_paso("SELECT c.nombre, m.nombre, COUNT(*), AVG(p.rendimiento_general), SUM(p.goles) "
             "FROM partido p JOIN cancha c ON c.id = p.cancha_id JOIN camiseta m ON m.id = p.camiseta_id "
             "GROUP BY 1, 2 HAVING COUNT(*) > 0 ORDER BY 4 DESC, 5 DESC", 0);
}

static void op_update(int i)
{
    sql_paso("UPDATE partido SET goles = goles + 1 WHERE id = ?", 1 + i % g_filas);
}

static void op_update_todo([[maybe_unused]] int i)
{
    sql_paso("UPDATE partido SET goles = goles + 1", 0);
}

static void op_delete(int i)
{
    entorno_sql("SAVEPOINT s");
    sql_paso("DELETE FROM partido WHERE id = ?", 1 + i % g_filas);
    entorno_sql("ROLLBACK TO s");
    entorno_sql("RELEASE s");
}

static void op_listar([[maybe_unused]] int i)
{
    mono_guion(listar_partidos, "0\n0\n\n");
}

static void op_estadisticas([[maybe_unused]] int i)
{
    mono_guion(mostrar_estadisticas_generales, "\n\n");
}

static void op_analisis([[maybe_unused]] int i)
{
    mono_guion(mostrar_analisis, "0\n\n");
}

static void op_exportar_csv([[maybe_unused]] int i)
{
    exportar_partidos_csv();
}

static void op_exportar_json([[maybe_unused]] int i)
{
    exportar_partidos_json();
}

static void op_exportar_html([[maybe_unused]] int i)
{
    exportar_partidos_all();
}

/* Los partidos ya existen: mide leer, separar y buscar repetidos. */
static void op_importar_csv([[maybe_unused]] int i)
{
    mono_guion(importar_partidos_csv, "\n");
}

/* Todos nuevos: lo que pasa al traer un historial a una base vacia. */
static void sin_partidos(void)
{
    entorno_sql("DELETE FROM partido");
}

static void op_importar_csv_nuevos([[maybe_unused]] int i)
{
    mono_guion(importar_partidos_csv, "\n");
    /* sembrar() repite cancha, camiseta y fecha cada 9000, y los repetidos no se importan. */
    TEST_ASSERT_EQUAL_INT(g_filas < 9000 ? g_filas : 9000, entorno_entero("SELECT COUNT(*) FROM partido"));
}

static void op_copia([[maybe_unused]] int i)
{
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo("copia_rendimiento.db"));
}

static void op_abrir([[maybe_unused]] int i)
{
    db_close();
    TEST_ASSERT_TRUE(db_init());
}

static const Operacion g_operaciones[] =
{
    {"select_por_id", op_select_id, 500, 0},
    {"select_por_indice", op_select_indice, 200, 0},
    {"select_sin_indice", op_select_sin_indice, 60, 0},
    {"consulta_compleja", op_consulta_compleja, 40, 0},
    {"insert", op_insert, 200, 1},
    {"insert_lote_500", op_insert_lote, 20, 1},
    {"update_por_id", op_update, 200, 1},
    {"update_todas", op_update_todo, 10, 1},
    {"delete_por_id", op_delete, 200, 1},
    {"abrir_base", op_abrir, 20, 1},
    {"copia_de_seguridad", op_copia, 10, 1},
    {"exportar_csv", op_exportar_csv, 10, 1},
    {"exportar_json", op_exportar_json, 10, 1},
    {"exportar_html", op_exportar_html, 10, 1},
    {"importar_csv", op_importar_csv, 3, 0},
    {"pantalla_listar", op_listar, 10, 0},
    {"pantalla_estadisticas", op_estadisticas, 10, 0},
    {"pantalla_analisis", op_analisis, 10, 0},
    /* Al final: reemplaza los partidos sembrados. */
    {"importar_csv_nuevos", op_importar_csv_nuevos, 3, 1, sin_partidos},
};
#define OPERACIONES ((int)(sizeof(g_operaciones) / sizeof(g_operaciones[0])))

/* ---------- medicion ---------- */

/* Trabajo fijo de CPU y SQLite en memoria, sin disco. */
static double calibrar(void)
{
    double muestras[15];
    sqlite3 *memoria = NULL;
    sqlite3_open(":memory:", &memoria);
    for (int i = 0; i < 15; i++)
    {
        double t = ahora_ms();
        sqlite3_exec(memoria, "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE "
                     "i < 20000) SELECT SUM(length(printf('%d-%d', i, i * 7))) FROM n", NULL, NULL, NULL);
        muestras[i] = ahora_ms() - t;
    }
    sqlite3_close(memoria);
    qsort(muestras, 15, sizeof(double), comparar);
    return muestras[7];
}

/* Relacion guardada para tamano,operacion; 0 si no hay. */
static double relacion_guardada(const char *tamano, const char *operacion)
{
    char clave[100];
    double valor = 0;
    char *texto = entorno_leer(BASE, NULL);
    snprintf(clave, sizeof(clave), "\n%s,%s,", tamano, operacion);
    const char *linea = texto ? strstr(texto, clave) : NULL;
    if (linea)
    {
        valor = strtod(linea + strlen(clave), NULL);
    }
    free(texto);
    return valor;
}

/* Llena @p ms y devuelve cuantas muestras tomo. */
static int tomar_muestras(const Operacion *op, double *ms, double *total, long *reservas)
{
    int cuantas = op->muestras;
    int i = -1; /* la primera calienta la cache y no cuenta */
    while (i < cuantas)
    {
        if (op->antes)
        {
            op->antes();
        }
        mock_memoria_fallar(0, 0);
        double t0 = ahora_ms();
        op->una(i + 1);
        double tardo = ahora_ms() - t0;
        if (i >= 0)
        {
            ms[i] = tardo;
            *total += tardo;
            *reservas = mock_memoria_reservas();
        }
        i++;
        /* En los tamanos grandes, menos muestras si ya junto bastante tiempo. */
        if (*total > 5000 && i >= 3)
        {
            cuantas = i;
        }
    }
    return cuantas;
}

/* P95 y P99 solo con muestras suficientes para que digan algo. */
static void percentil(char *out, size_t tam, const double *ms, int cuantas, int cual, int minimo)
{
    out[0] = '\0';
    if (cuantas >= minimo)
    {
        snprintf(out, tam, "%.3f", ms[(cuantas * cual) / 100]);
    }
}

static void medir(const Tamano *t, int n, double umbral)
{
    static double ms[MAX_MUESTRAS];
    const Operacion *op = &g_operaciones[n];
    double total = 0;
    long reservas = 0;
    int cuantas = tomar_muestras(op, ms, &total, &reservas);
    qsort(ms, (size_t)cuantas, sizeof(double), comparar);
    double mediana = ms[cuantas / 2];
    double relacion = mediana / g_calibracion;
    double crece = g_medianas_previas[n] > 0 ? mediana / g_medianas_previas[n] : 0;
    g_medianas_previas[n] = mediana;

    char s95[24];
    char s99[24];
    percentil(s95, sizeof(s95), ms, cuantas, 95, 20);
    percentil(s99, sizeof(s99), ms, cuantas, 99, 100);
    fprintf(g_informe, "%s,%d,%s,%d,%.3f,%.3f,%s,%s,%.1f,%ld,%ld,%.1f,%.3f\n", t->nombre, t->filas,
            op->nombre, cuantas, total / cuantas, mediana, s95, s99, 1000.0 * cuantas / total, reservas,
            pico_kb(), crece, relacion);
    if (g_nueva_base)
    {
        fprintf(g_nueva_base, "%s,%s,%.4f\n", t->nombre, op->nombre, relacion);
        return;
    }
    double guardada = relacion_guardada(t->nombre, op->nombre);
    if (umbral > 0 && guardada > 0 && mediana > (op->disco ? MINIMO_DISCO_MS : MINIMO_MS) &&
            relacion > guardada * umbral * (op->disco ? 3 : 1))
    {
        g_empeoraron++;
        fprintf(stderr, "%s con %d partidos: %.1f veces lo guardado (mediana %.3f ms)\n", op->nombre,
                t->filas, relacion / guardada, mediana);
    }
}

void setUp(void)
{
    /* Unity exige que exista. */
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

static void test_rendimiento_contra_la_linea_de_base(void)
{
    const char *hasta = getenv("MIFUTBOLC_PERF_TAMANO"); // NOSONAR: estandar; el aviso es solo de MSVC
    const char *umbral = getenv("MIFUTBOLC_PERF_UMBRAL"); // NOSONAR: estandar; el aviso es solo de MSVC
    g_calibracion = calibrar();
    TEST_ASSERT_TRUE(g_calibracion > 0);
    fprintf(g_informe, "tamano,partidos,operacion,muestras,media_ms,mediana_ms,p95_ms,p99_ms,"
            "por_segundo,reservas,pico_proceso_kb,crecimiento,relacion_calibracion\n");
    if (g_nueva_base)
    {
        fprintf(g_nueva_base, "tamano,operacion,relacion_calibracion\n");
    }
    for (int t = 0; t < 4; t++)
    {
        g_filas = g_tamanos[t].filas;
        sembrar(g_filas);
        exportar_partidos_csv();
        char origen[1200];
        char destino[1200];
        snprintf(origen, sizeof(origen), "%s/partidos.csv", get_export_dir());
        snprintf(destino, sizeof(destino), "%s/partidos.csv", get_import_dir());
        size_t largo = 0;
        char *texto = entorno_leer(origen, &largo);
        TEST_ASSERT_NOT_NULL(texto);
        entorno_escribir(destino, texto, largo);
        free(texto);
        for (int n = 0; n < OPERACIONES; n++)
        {
            medir(&g_tamanos[t], n, umbral ? strtod(umbral, NULL) : 3.0);
        }
        if (strcmp(g_tamanos[t].nombre, hasta ? hasta : "medium") == 0)
        {
            break;
        }
    }
    remove("copia_rendimiento.db");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_empeoraron, "ver el detalle arriba");
}

/* Las consultas de todos los dias tienen que usar un indice, sin importar la maquina. */
static void test_las_consultas_frecuentes_usan_indice(void)
{
    static const char *const consultas[] =
    {
        "SELECT * FROM partido WHERE id = 5",
        "SELECT COUNT(*) FROM partido WHERE cancha_id = 3",
        "SELECT COUNT(*) FROM partido WHERE camiseta_id = 3",
        "SELECT * FROM partido WHERE fecha_hora >= '2024-01-01' AND fecha_hora < '2024-02-01'",
        "SELECT * FROM lesion WHERE partido_id = 3",
        "SELECT * FROM jugador WHERE equipo_id = 3",
        "SELECT * FROM partido_torneo WHERE torneo_id = 3",
    };
    sembrar(1000);
    for (size_t i = 0; i < sizeof(consultas) / sizeof(consultas[0]); i++)
    {
        char sql[300];
        snprintf(sql, sizeof(sql), "EXPLAIN QUERY PLAN %s", consultas[i]);
        sqlite3_stmt *stmt = NULL;
        TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, sql, -1, &stmt, NULL));
        TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
        char plan[300];
        snprintf(plan, sizeof(plan), "%s", (const char *)sqlite3_column_text(stmt, 3));
        sqlite3_finalize(stmt);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(plan, "SEARCH"), plan);
    }
}

int main(void)
{
    if (!entorno_abrir("rendimiento"))
    {
        return 1;
    }
    const char *guardar = getenv("MIFUTBOLC_PERF_GUARDAR"); // NOSONAR: estandar; el aviso es solo de MSVC
    if (guardar && guardar[0] == '1')
    {
        g_nueva_base = fopen(BASE, "w");
    }
    if (fopen_s(&g_informe, "rendimiento.csv", "w") != 0 || !g_informe || (guardar && guardar[0] == '1' && !g_nueva_base))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_las_consultas_frecuentes_usan_indice);
    RUN_TEST(test_rendimiento_contra_la_linea_de_base);
    fclose(g_informe);
    if (g_nueva_base)
    {
        fclose(g_nueva_base);
    }
    entorno_cerrar();
    return UNITY_END();
}
