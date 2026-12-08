/* Menu "Ultimo": ultimo partido, victoria, derrota, gol... y el tiempo
 * transcurrido desde entonces. */

#include "partido.h"
#include "partido_internal.h"
#include "db.h"
#include "menu.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>
#include <time.h>


static void dias_del_mes_anio(int anio, int mes, int *dias)
{
    static const int tabla[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (!dias)
    {
        return;
    }

    if (mes < 1 || mes > 12)
    {
        *dias = 30;
        return;
    }

    if (mes == 2 && ((anio % 4 == 0 && anio % 100 != 0) || (anio % 400 == 0)))
    {
        *dias = 29;
        return;
    }

    *dias = tabla[mes - 1];
}

/*
 * Escribe en "buffer" el tiempo transcurrido desde el partido con el formato
 * "X anios, Y meses, Z dias, H horas y M minutos".
 * Devuelve 0 si la fecha es invalida o si el partido todavia no se jugo.
 */
typedef struct
{
    int anios;
    int meses;
    int dias;
    int horas;
    int minutos;
} TiempoTranscurrido;

/* Descompone la diferencia entre dos fechas en anios, meses, dias, horas y minutos. */
static TiempoTranscurrido calcular_tiempo_transcurrido(const struct tm *desde,
        const struct tm *hasta)
{
    TiempoTranscurrido t;
    t.anios = hasta->tm_year - desde->tm_year;
    t.meses = hasta->tm_mon - desde->tm_mon;
    t.dias = hasta->tm_mday - desde->tm_mday;
    t.horas = hasta->tm_hour - desde->tm_hour;
    t.minutos = hasta->tm_min - desde->tm_min;

    if (t.minutos < 0)
    {
        t.minutos += 60;
        t.horas--;
    }

    if (t.horas < 0)
    {
        t.horas += 24;
        t.dias--;
    }

    if (t.dias < 0)
    {
        int mes_anterior = hasta->tm_mon; /* 0..11, equivale al mes anterior en base 1 */
        int anio_anterior = hasta->tm_year + 1900;
        int dias_mes = 30;

        if (mes_anterior == 0)
        {
            mes_anterior = 12;
            anio_anterior--;
        }

        dias_del_mes_anio(anio_anterior, mes_anterior, &dias_mes);
        t.dias += dias_mes;
        t.meses--;
    }

    if (t.meses < 0)
    {
        t.meses += 12;
        t.anios--;
    }

    return t;
}

static int formatear_tiempo_transcurrido(int anio, int mes, int dia, int hora, int minuto,
        char *buffer, size_t tam)
{
    struct tm tm_partido = {0};
    struct tm tm_ahora;
    time_t t_ahora;

    if (!buffer || tam == 0)
    {
        return 0;
    }
    buffer[0] = '\0';

    tm_partido.tm_year = anio - 1900;
    tm_partido.tm_mon = mes - 1;
    tm_partido.tm_mday = dia;
    tm_partido.tm_hour = hora;
    tm_partido.tm_min = minuto;
    tm_partido.tm_sec = 0;
    tm_partido.tm_isdst = -1;

    time_t t_partido = mktime(&tm_partido);
    if (t_partido == (time_t)-1)
    {
        return 0;
    }

    t_ahora = time(NULL);
    if (difftime(t_ahora, t_partido) < 0)
    {
        return 0; /* El partido esta programado en el futuro */
    }

#ifdef _WIN32
    localtime_s(&tm_ahora, &t_ahora);
#else
    localtime_r(&t_ahora, &tm_ahora);
#endif

    TiempoTranscurrido t = calcular_tiempo_transcurrido(&tm_partido, &tm_ahora);
    if (t.anios < 0)
    {
        return 0;
    }

    snprintf(buffer, tam, "%d %s, %d %s, %d %s, %d %s y %d %s",
             t.anios, t.anios == 1 ? "anio" : "anios",
             t.meses, t.meses == 1 ? "mes" : "meses",
             t.dias, t.dias == 1 ? "dia" : "dias",
             t.horas, t.horas == 1 ? "hora" : "horas",
             t.minutos, t.minutos == 1 ? "minuto" : "minutos");
    return 1;
}

static void mostrar_tiempo_desde_partido(int anio, int mes, int dia, int hora, int minuto)
{
    struct tm tm_partido = {0};
    tm_partido.tm_year = anio - 1900;
    tm_partido.tm_mon = mes - 1;
    tm_partido.tm_mday = dia;
    tm_partido.tm_hour = hora;
    tm_partido.tm_min = minuto;
    tm_partido.tm_sec = 0;
    tm_partido.tm_isdst = -1;

    clear_screen();
    print_header("Ultimo Partido");
    printf("  Fecha: %02d/%02d/%02d %02d:%02d\n\n", dia, mes, anio, hora, minuto);

    time_t t_partido = mktime(&tm_partido);
    time_t t_ahora = time(NULL);

    if (t_partido == (time_t)-1)
    {
        ui_error("\nError procesando la fecha del partido.\n");
        pause_console();
        return;
    }

    double segundos = difftime(t_ahora, t_partido);
    if (segundos < 0)
    {
        printf("\nEl partido es en el futuro.\n");
        pause_console();
        return;
    }

    long total_minutos = (long)(segundos / 60.0);

    char tiempo_transcurrido[160] = "";
    if (formatear_tiempo_transcurrido(anio, mes, dia, hora, minuto, tiempo_transcurrido,
                                      sizeof(tiempo_transcurrido)))
    {
        printf("  %s\n", tiempo_transcurrido);
    }

    printf("\n  Tiempo total: %ld minutos\n", total_minutos);

    pause_console();
}

static void mostrar_detalle_partido_reciente(const char *titulo, const char *where_extra)
{
    char sql[2048];
    sqlite3_stmt *stmt;

    snprintf(sql, sizeof(sql),
             "SELECT p.id, can.nombre, p.fecha_hora, p.goles, p.asistencias, "
             "IFNULL(c.nombre, 'N/A'), p.resultado "
             "FROM partido p "
             "JOIN cancha can ON p.cancha_id = can.id "
             "JOIN camiseta c ON p.camiseta_id = c.id "
             "%s "
             "ORDER BY p.fecha_hora DESC, p.id DESC LIMIT 1",
             where_extra);

    if (!preparar_stmt(sql, &stmt))
    {
        ui_error("Error consultando partidos.\n");
        pause_console();
        return;
    }

    if (sqlite3_step(stmt) != SQLITE_ROW)
    {
        printf("\nNo hay partidos registrados con ese criterio.\n");
        sqlite3_finalize(stmt);
        pause_console();
        return;
    }

    {
        int id = sqlite3_column_int(stmt, 0);
        const char *cancha = stmt_text_or_default(stmt, 1, "N/A");
        const char *fecha = stmt_text_or_default(stmt, 2, "N/A");
        int goles = sqlite3_column_int(stmt, 3);
        int asistencias = sqlite3_column_int(stmt, 4);
        const char *camiseta = stmt_text_or_default(stmt, 5, "N/A");
        int resultado = sqlite3_column_int(stmt, 6);
        char fecha_con_dia[48];

        clear_screen();
        print_header(titulo);
        format_date_with_weekday_for_display(fecha, fecha_con_dia, sizeof(fecha_con_dia));
        printf("  Partido ID: %d\n\n", id);
        ui_printf_centered_line("Fecha: %s", fecha_con_dia);
        ui_printf_centered_line("Cancha: %s", cancha);
        ui_printf_centered_line("Camiseta: %s", camiseta);
        ui_printf_centered_line("Goles: %d", goles);
        ui_printf_centered_line("Asistencias: %d", asistencias);
        ui_printf_centered_line("Resultado: %s", resultado_con_color(resultado));

        int anio_partido = 0;
        int mes_partido = 0;
        int dia_partido = 0;
        int hora_partido = 0;
        int minuto_partido = 0;
        char tiempo_transcurrido[160] = "";

        int fecha_ok = partido_parsear_fecha_hora(fecha, &anio_partido, &mes_partido, &dia_partido,
                       &hora_partido, &minuto_partido);

        if (fecha_ok && formatear_tiempo_transcurrido(anio_partido, mes_partido, dia_partido,
                hora_partido, minuto_partido, tiempo_transcurrido,
                sizeof(tiempo_transcurrido)))
        {
            ui_printf_centered_line("Tiempo transcurrido: %s", tiempo_transcurrido);
        }
        else if (fecha_ok)
        {
            ui_printf_centered_line("Tiempo transcurrido: el partido aun no se jugo");
        }
    }

    sqlite3_finalize(stmt);
    pause_console();
}

static void ultimo_partido(void)
{
    mostrar_detalle_partido_reciente("ULTIMO PARTIDO", "");
}

static void ultima_victoria(void)
{
    mostrar_detalle_partido_reciente("ULTIMA VICTORIA", "WHERE p.resultado = 1");
}

static void ultima_derrota(void)
{
    mostrar_detalle_partido_reciente("ULTIMA DERROTA", "WHERE p.resultado = 3");
}

static void ultimo_empate(void)
{
    mostrar_detalle_partido_reciente("ULTIMO EMPATE", "WHERE p.resultado = 2");
}

static void ultimo_gol(void)
{
    mostrar_detalle_partido_reciente("ULTIMO GOL", "WHERE p.goles > 0");
}

static void ultima_asistencia(void)
{
    mostrar_detalle_partido_reciente("ULTIMA ASISTENCIA", "WHERE p.asistencias > 0");
}

void menu_ultimo(void)
{
    MenuItem items[] = {{1, "Ultimo Partido", &ultimo_partido},
        {2, "Ultima Victoria", &ultima_victoria},
        {3, "Ultima Derrota", &ultima_derrota},
        {4, "Ultimo Empate", &ultimo_empate},
        {5, "Ultimo Gol", &ultimo_gol},
        {6, "Ultima Asistencia", &ultima_asistencia},
        {0, "Volver", NULL}
    };

    ejecutar_menu("ULTIMOS", items, 7);
}

void mostrar_ultimo_partido(void)
{
    sqlite3_stmt *stmt;

    if (!preparar_stmt("SELECT fecha_hora FROM partido ORDER BY fecha_hora DESC, id DESC LIMIT 1",
                       &stmt))
    {
        ui_error("Error consultando partidos.\n");
        pause_console();
        return;
    }

    if (sqlite3_step(stmt) != SQLITE_ROW)
    {
        printf("\nNo hay partidos registrados.\n");
        sqlite3_finalize(stmt);
        pause_console();
        return;
    }

    const char *fecha = (const char *)sqlite3_column_text(stmt, 0);
    if (!fecha || strlen(fecha) < 16)
    {
        ui_error("\nFecha del ultimo partido invalida.\n");
        sqlite3_finalize(stmt);
        pause_console();
        return;
    }

    int anio = 0;
    int mes = 0;
    int dia = 0;
    int hora = 0;
    int minuto = 0;
#ifdef _WIN32
    if (sscanf_s(fecha, "%d-%d-%d %d:%d", &anio, &mes, &dia, &hora, &minuto) != 5)
#else
    if (sscanf(fecha, "%d-%d-%d %d:%d", &anio, &mes, &dia, &hora, &minuto) != 5)
#endif
    {
        ui_error("\nError parseando fecha: %s\n", fecha);
        sqlite3_finalize(stmt);
        pause_console();
        return;
    }
    sqlite3_finalize(stmt);

    mostrar_tiempo_desde_partido(anio, mes, dia, hora, minuto);
}
