#include "estadisticas_lesiones.h"
#include "db.h"
#include "utils.h"
#include "sqlite3.h"
#include <stdio.h>
#include <stdlib.h>

static const char *NOMBRES_MESES[] =
{
    "", "Enero", "Febrero", "Marzo", "Abril", "Mayo", "Junio",
    "Julio", "Agosto", "Septiembre", "Octubre", "Noviembre", "Diciembre"
};

static const char *mes_a_nombre(const char *mes_str)
{
    int mes = mes_str ? texto_a_int(mes_str, 0) : 0;
    if (mes >= 1 && mes <= 12)
    {
        return NOMBRES_MESES[mes];
    }
    return "Desconocido";
}

static double calcular_promedio_rendimiento(const char *sql)
{
    sqlite3_stmt *stmt;
    double avg = 0;

    if (!preparar_stmt_export(&stmt, sql))
    {
        return 0;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        avg = sqlite3_column_double(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return avg;
}

static void mostrar_total_lesiones(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt_export(&stmt, "SELECT COUNT(*) FROM lesion"))
    {
        return;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        printf("Total de lesiones: %d\n", sqlite3_column_int(stmt, 0));
    }
    sqlite3_finalize(stmt);
}

static void mostrar_lesiones_por_tipo(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt_export(&stmt, "SELECT tipo, COUNT(*) FROM lesion GROUP BY tipo ORDER BY COUNT(*) DESC"))
    {
        return;
    }
    printf("Lesiones por tipo:\n");
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        printf("  %s: %d\n", sqlite3_column_text(stmt, 0), sqlite3_column_int(stmt, 1));
    }
    sqlite3_finalize(stmt);
}

static void mostrar_lesiones_por_camiseta(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt_export(&stmt,
                              "SELECT c.numero, c.nombre, COUNT(l.id) FROM camiseta c LEFT JOIN lesion l ON c.id = l.camiseta_id GROUP BY c.id ORDER BY COUNT(l.id) DESC"))
    {
        return;
    }
    printf("Lesiones por camiseta:\n");
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        printf("  Camiseta %d (%s): %d\n", sqlite3_column_int(stmt, 0), sqlite3_column_text(stmt, 1), sqlite3_column_int(stmt, 2));
    }
    sqlite3_finalize(stmt);
}

static void mostrar_lesiones_por_mes(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt_export(&stmt, "SELECT strftime('%m', " SQL_FECHA_ORD("fecha") ") as mes, COUNT(*) FROM lesion GROUP BY mes ORDER BY COUNT(*) DESC"))
    {
        return;
    }
    printf("Lesiones por mes:\n");
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *mes_str = (const char *)sqlite3_column_text(stmt, 0);
        printf("%s (%d)\n", mes_a_nombre(mes_str), sqlite3_column_int(stmt, 1));
    }
    sqlite3_finalize(stmt);
}

static void mostrar_mes_con_mas_lesiones(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt_export(&stmt, "SELECT strftime('%m', " SQL_FECHA_ORD("fecha") ") as mes, COUNT(*) FROM lesion GROUP BY mes ORDER BY COUNT(*) DESC LIMIT 1"))
    {
        return;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *mes_str = (const char *)sqlite3_column_text(stmt, 0);
        printf("Mes Con mas Lesiones:%s\n", mes_a_nombre(mes_str));
    }
    else
    {
        printf("Ninguno\n");
    }
    sqlite3_finalize(stmt);
}

static void mostrar_tiempo_promedio_entre_lesiones(void)
{
    // Obtener todas las fechas de lesiones ordenadas por camiseta y fecha
    sqlite3_stmt *stmt;
    if (!preparar_stmt_export(&stmt, "SELECT camiseta_id, julianday(" SQL_FECHA_HORA_ORD("fecha") ") FROM lesion ORDER BY 1, 2"))
    {
        return;
    }

    double total_dias = 0;
    int count = 0;
    int prev_camiseta = -1;
    double prev_jd = 0;

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int camiseta = sqlite3_column_int(stmt, 0);
        double jd = sqlite3_column_double(stmt, 1);

        if (camiseta == prev_camiseta && prev_jd > 0)
        {
            total_dias += jd - prev_jd;
            count++;
        }
        prev_camiseta = camiseta;
        prev_jd = jd;
    }
    sqlite3_finalize(stmt);

    if (count > 0)
    {
        printf("Tiempo promedio entre lesiones: %.1f dias\n", total_dias / count);
    }
    else
    {
        printf("Tiempo promedio entre lesiones: N/A (menos de 2 lesiones)\n");
    }
}

static double calcular_rendimiento_promedio_antes(void)
{
    return calcular_promedio_rendimiento(
               "SELECT AVG(p.goles + p.asistencias) FROM partido p JOIN lesion l ON p.camiseta_id = l.camiseta_id WHERE " SQL_FECHA_HORA_ORD("p.fecha_hora") " < " SQL_FECHA_HORA_ORD("l.fecha"));
}

static double calcular_rendimiento_promedio_despues(void)
{
    return calcular_promedio_rendimiento(
               "SELECT AVG(p.goles + p.asistencias) FROM partido p JOIN lesion l ON p.camiseta_id = l.camiseta_id WHERE " SQL_FECHA_HORA_ORD("p.fecha_hora") " > " SQL_FECHA_HORA_ORD("l.fecha"));
}

static void mostrar_rendimiento_promedio(void)
{
    double antes = calcular_rendimiento_promedio_antes();
    double despues = calcular_rendimiento_promedio_despues();
    printf("Rendimiento promedio antes de una lesion: %.2f\n", antes);
    printf("Rendimiento promedio despues de una lesion: %.2f\n", despues);
    printf("Baja el rendimiento previo a una lesion? %s\n", (antes < despues) ? "Si" : "No");
}

void mostrar_estadisticas_lesiones(void)
{
    clear_screen();
    print_header("ESTADISTICAS DE LESIONES");

    mostrar_total_lesiones();
    printf("\n");
    mostrar_lesiones_por_tipo();
    printf("\n");
    mostrar_lesiones_por_camiseta();
    printf("\n");
    mostrar_lesiones_por_mes();
    printf("\n");
    mostrar_mes_con_mas_lesiones();
    printf("\n");
    mostrar_tiempo_promedio_entre_lesiones();
    printf("\n");
    mostrar_rendimiento_promedio();

    pause_console();
}
