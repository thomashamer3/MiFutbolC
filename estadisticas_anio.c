#include "estadisticas_anio.h"
#include "db.h"
#include "resumen_compartible.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>

/* Año del partido "p": acepta "aaaa-mm-dd" (como se guarda) y "dd/mm/aaaa". */
#define SQL_ANIO "CAST(substr(" SQL_FECHA_ORD("p.fecha_hora") ", 1, 4) AS INTEGER)"

/* Efectividad y rendimiento sin cargar: ninguno puede ser negativo. */
#define SIN_DATO (-1.0)

static const char *valor_texto(char *buffer, size_t size, double valor, int decimales,
                               const char *sufijo)
{
    if (valor < 0)
    {
        return "-";
    }
    snprintf(buffer, size, "%.*f%s", decimales, valor, sufijo);
    return buffer;
}

static double columna_o_sin_dato(sqlite3_stmt *stmt, int columna)
{
    return sqlite3_column_type(stmt, columna) == SQLITE_NULL ? SIN_DATO
           : sqlite3_column_double(stmt, columna);
}

static int preparar_o_avisar(sqlite3_stmt **stmt, const char *sql)
{
    if (preparar_stmt_export(stmt, sql))
    {
        return 1;
    }
    ui_error("Error al consultar la base de datos.\n");
    return 0;
}

static void finalizar_lectura(sqlite3_stmt *stmt, int rc)
{
    if (rc != SQLITE_DONE)
    {
        ui_error("Error al leer los partidos: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
}

/* Una fila por año, el mas nuevo primero. Devuelve el total de partidos. */
static int mostrar_tabla_anios(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_o_avisar(&stmt,
                           "SELECT " SQL_ANIO " AS anio, COUNT(*), IFNULL(SUM(p.goles), 0), "
                           "IFNULL(SUM(p.asistencias), 0), "
                           "SUM(CASE p.resultado WHEN 1 THEN 3 WHEN 2 THEN 1 ELSE 0 END) * 100.0 / "
                           "NULLIF(3 * SUM(CASE WHEN p.resultado IN (1, 2, 3) THEN 1 ELSE 0 END), 0), "
                           "AVG(CASE WHEN p.rendimiento_general > 0 THEN p.rendimiento_general END) "
                           "FROM partido p GROUP BY anio ORDER BY anio DESC"))
    {
        return 0;
    }

    int actual = resumen_anio_anio_actual();
    int hay_actual = 0;
    int total = 0;
    int rc;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
    {
        int anio = sqlite3_column_int(stmt, 0);
        int partidos = sqlite3_column_int(stmt, 1);
        int goles = sqlite3_column_int(stmt, 2);
        char efectividad[16];
        char rendimiento[16];

        if (total == 0)
        {
            printf("  Año     Partidos  Goles  Asist.    G/P  Efectividad  Rend.\n");
            printf("  ----------------------------------------------------------\n");
        }
        printf("  %-4d %-2s %8d %6d %7d %6.2f %12s %6s\n", anio, anio == actual ? "*" : "", partidos,
               goles, sqlite3_column_int(stmt, 3), (double)goles / partidos,
               valor_texto(efectividad, sizeof(efectividad), columna_o_sin_dato(stmt, 4), 1, "%"),
               valor_texto(rendimiento, sizeof(rendimiento), columna_o_sin_dato(stmt, 5), 1, ""));
        hay_actual |= anio == actual;
        total += partidos;
    }
    finalizar_lectura(stmt, rc);

    if (total == 0)
    {
        printf("No hay estadisticas registradas.\n");
        return 0;
    }
    printf("\n  Total: %d partidos\n", total);
    if (hay_actual)
    {
        printf("  * año en curso\n");
    }
    return total;
}

static void ver_anio(int total)
{
    int anio = resumen_anio_pedir_anio("Año", resumen_anio_anio_actual());

    sqlite3_stmt *stmt;
    if (!preparar_o_avisar(&stmt, "SELECT ?1, COALESCE(c.nombre, 'Sin Camiseta'), COUNT(*), "
                           "SUM(p.goles), SUM(p.asistencias), AVG(p.goles), AVG(p.asistencias) "
                           "FROM partido p LEFT JOIN camiseta c ON c.id = p.camiseta_id "
                           "WHERE " SQL_ANIO " = ?1 GROUP BY p.camiseta_id "
                           "ORDER BY COUNT(*) DESC, SUM(p.goles) DESC, 2"))
    {
        return;
    }
    sqlite3_bind_int(stmt, 1, anio);

    int partidos = 0;
    int rc;
    printf("\n");
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
    {
        EstadisticaAnio stats;
        extraer_estadistica_anio(stmt, &stats);
        int relleno = 30 - texto_columnas(stats.camiseta);
        printf("%s%*s | PJ: %d | G: %d | A: %d | G/P: %.2f | A/P: %.2f\n", stats.camiseta,
               relleno > 0 ? relleno : 0, "", stats.partidos, stats.total_goles,
               stats.total_asistencias, stats.avg_goles, stats.avg_asistencias);
        partidos += stats.partidos;
    }
    finalizar_lectura(stmt, rc);

    if (partidos == 0)
    {
        printf("No hay partidos en %d.\n", anio);
        return;
    }
    printf("\n%d: %d de %d partidos (%.1f%%)\n", anio, partidos, total, partidos * 100.0 / total);
}

static void fila_comparacion(const char *nombre, double a, double b, int decimales,
                             const char *sufijo)
{
    char texto_a[32];
    char texto_b[32];
    char diferencia[32] = "-";
    int relleno = 26 - texto_columnas(nombre);

    if (a >= 0 && b >= 0)
    {
        snprintf(diferencia, sizeof(diferencia), "%+.*f", decimales, b - a);
    }
    printf("  %s%*s %10s %10s %11s\n", nombre, relleno > 0 ? relleno : 0, "",
           valor_texto(texto_a, sizeof(texto_a), a, decimales, sufijo),
           valor_texto(texto_b, sizeof(texto_b), b, decimales, sufijo), diferencia);
}

static void comparar_camisetas_de_anios(int anio_a, int anio_b)
{
    sqlite3_stmt *stmt;
    if (!preparar_o_avisar(&stmt, "SELECT COALESCE(c.nombre, 'Sin Camiseta'), "
                           "SUM(" SQL_ANIO " = ?1), SUM(" SQL_ANIO " = ?2) "
                           "FROM partido p LEFT JOIN camiseta c ON c.id = p.camiseta_id "
                           "WHERE " SQL_ANIO " IN (?1, ?2) GROUP BY p.camiseta_id "
                           "ORDER BY COUNT(*) DESC, 1"))
    {
        return;
    }
    sqlite3_bind_int(stmt, 1, anio_a);
    sqlite3_bind_int(stmt, 2, anio_b);

    int rc;
    printf("\n  Partidos por camiseta\n");
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
    {
        fila_comparacion((const char *)sqlite3_column_text(stmt, 0), sqlite3_column_int(stmt, 1),
                         sqlite3_column_int(stmt, 2), 0, "");
    }
    finalizar_lectura(stmt, rc);
}

static void mostrar_comparacion(int anio_a, const ResumenGeneral *a, int anio_b,
                                const ResumenGeneral *b)
{
    const ResumenGeneralTotales *ta = &a->totales;
    const ResumenGeneralTotales *tb = &b->totales;

    printf("\n  %-26s %10d %10d %11s\n", "", anio_a, anio_b, "Diferencia");
    printf("  ------------------------------------------------------------\n");
    fila_comparacion("Partidos", ta->partidos, tb->partidos, 0, "");
    fila_comparacion("Goles", ta->goles, tb->goles, 0, "");
    fila_comparacion("Goles por partido", ta->goles_pp, tb->goles_pp, 2, "");
    fila_comparacion("Asistencias", ta->asistencias, tb->asistencias, 0, "");
    fila_comparacion("Asistencias por partido", ta->asistencias_pp, tb->asistencias_pp, 2, "");
    fila_comparacion("Victorias", ta->victorias, tb->victorias, 0, "");
    fila_comparacion("Empates", ta->empates, tb->empates, 0, "");
    fila_comparacion("Derrotas", ta->derrotas, tb->derrotas, 0, "");
    fila_comparacion("Efectividad", ta->con_resultado ? ta->efectividad_pct : SIN_DATO,
                     tb->con_resultado ? tb->efectividad_pct : SIN_DATO, 1, "%");
    fila_comparacion("Rendimiento",
                     a->promedios.con_rendimiento ? a->promedios.rendimiento_prom : SIN_DATO,
                     b->promedios.con_rendimiento ? b->promedios.rendimiento_prom : SIN_DATO, 1, "");
    comparar_camisetas_de_anios(anio_a, anio_b);

    int actual = resumen_anio_anio_actual();
    if (anio_a == actual || anio_b == actual)
    {
        ui_aviso("\n%d todavia esta en curso: para comparar, mira los promedios por partido.\n",
                 actual);
    }
}

static void comparar_anios(void)
{
    int anio_a = resumen_anio_pedir_anio("Año", resumen_anio_anio_actual());
    int anio_b = resumen_anio_pedir_anio("Comparar con", anio_a - 1);
    if (anio_a == anio_b)
    {
        ui_error("Elige dos años distintos.\n");
        return;
    }
    if (anio_a > anio_b)
    {
        int aux = anio_a;
        anio_a = anio_b;
        anio_b = aux;
    }

    /* Cada struct pesa varios KB: van al heap. */
    ResumenGeneral *r = malloc(2 * sizeof(*r));
    if (!r || !resumen_general_calcular_anio(&r[0], anio_a) ||
            !resumen_general_calcular_anio(&r[1], anio_b))
    {
        ui_error("No se pudieron calcular los datos de los años.\n");
    }
    else if (r[0].totales.partidos == 0 || r[1].totales.partidos == 0)
    {
        printf("No hay partidos en %d.\n", r[0].totales.partidos == 0 ? anio_a : anio_b);
    }
    else
    {
        mostrar_comparacion(anio_a, &r[0], anio_b, &r[1]);
    }
    free(r);
}

void mostrar_estadisticas_por_anio(void)
{
    while (1)
    {
        clear_screen();
        print_header("ESTADISTICAS POR ANIO");

        int total = mostrar_tabla_anios();
        if (total == 0)
        {
            pause_console();
            return;
        }

        printf("\n1. Ver un año (partidos por camiseta)\n2. Comparar dos años\n0. Volver\n");
        int opcion = input_int(">");
        if (opcion == 1)
        {
            ver_anio(total);
        }
        else if (opcion == 2)
        {
            comparar_anios();
        }
        else if (opcion <= 0) /* 0 vuelve; -1 es EOF o demasiados intentos */
        {
            return;
        }
        else
        {
            continue;
        }
        pause_console();
    }
}
