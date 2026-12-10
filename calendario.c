#include "calendario.h"
#include "db.h"
#include "settings.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

static int preparar_stmt(const char *sql, sqlite3_stmt **stmt)
{
    return sqlite3_prepare_v2(db, sql, -1, stmt, 0) == SQLITE_OK;
}

static int obtener_tiempo_local(time_t instante, struct tm *out_tm)
{
#ifdef _WIN32
    return localtime_s(out_tm, &instante) == 0;
#else
    return localtime_r(&instante, out_tm) != NULL;
#endif
}

static const char *linea_division_eventos(void)
{
    if (consola_soporta_unicode())
    {
        return "────────────────────────────────────────────────────────";
    }
    return "--------------------------------------------------------";
}

static int dias_en_mes(int mes, int anio)
{
    int dias[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    // Año bisiesto
    if (mes == 2 && ((anio % 4 == 0 && anio % 100 != 0) || (anio % 400 == 0)))
    {
        return 29;
    }

    return dias[mes - 1];
}

static int primer_dia_semana(int mes, int anio) // NOLINT(bugprone-easily-swappable-parameters)
{
    struct tm fecha = {0};
    fecha.tm_mday = 1;
    fecha.tm_mon = mes - 1;
    fecha.tm_year = anio - 1900;

    mktime(&fecha);

    return fecha.tm_wday;
}

typedef struct
{
    unsigned dias_partido;
    unsigned dias_finanza;
} EventosMes;

#define SQL_PARTIDOS_MES \
    "SELECT CAST(substr(fecha_hora, 9, 2) AS INTEGER) FROM partido " \
    "WHERE fecha_hora >= ?1 AND fecha_hora < ?2;"

/* "fecha_hora empieza con prefijo" como rango (prefijo <= x < prefijo con el
 * ultimo caracter siguiente): substr() en el WHERE obliga a recorrer la tabla.
 * shortcut: supone un prefijo de fecha ASCII (YYYY-MM o YYYY-MM-DD); con un
 * ultimo byte 0x7f o 0xff habria que propagar el acarreo. */
static void enlazar_prefijo(sqlite3_stmt *stmt, const char *prefijo)
{
    char hasta[32];
    snprintf(hasta, sizeof(hasta), "%s", prefijo);
    size_t largo = strlen(hasta);
    if (largo > 0)
    {
        hasta[largo - 1]++;
    }
    sqlite3_bind_text(stmt, 1, prefijo, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 2, hasta, -1, DB_TRANSIENT);
}

static EventosMes cargar_eventos_mes(int mes, int anio)
{
    EventosMes eventos = {0, 0};
    char mes_str[8];
    snprintf(mes_str, sizeof(mes_str), "%04d-%02d", anio, mes);

    sqlite3_stmt *stmt;

    if (preparar_stmt(SQL_PARTIDOS_MES, &stmt))
    {
        enlazar_prefijo(stmt, mes_str);
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            int dia = sqlite3_column_int(stmt, 0);
            if (dia >= 1 && dia <= 31)
            {
                eventos.dias_partido |= (1U << (dia - 1));
            }
        }
        sqlite3_finalize(stmt);
    }

    const char *sql_finanza = "SELECT CAST(substr(fecha, 9, 2) AS INTEGER) FROM financiamiento "
                              "WHERE substr(fecha, 1, 7) = ?;";
    if (preparar_stmt(sql_finanza, &stmt))
    {
        sqlite3_bind_text(stmt, 1, mes_str, -1, SQLITE_STATIC);
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            int dia = sqlite3_column_int(stmt, 0);
            if (dia >= 1 && dia <= 31)
            {
                eventos.dias_finanza |= (1U << (dia - 1));
            }
        }
        sqlite3_finalize(stmt);
    }

    return eventos;
}

/* Una letra y no un emoji: los emojis ocupan dos columnas y corren la grilla. */
static char obtener_icono_dia(int dia, const EventosMes *eventos)
{
    unsigned mask = 1U << (dia - 1);
    if (eventos->dias_partido & mask)
    {
        return 'P';
    }
    return eventos->dias_finanza & mask ? '$' : ' ';
}

static int mostrar_eventos_partidos(const char *fecha)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql_partidos =
        "SELECT IFNULL(c.nombre, 'N/A'), substr(p.fecha_hora, 12, 5), p.goles, p.asistencias "
        "FROM partido p LEFT JOIN cancha c ON c.id = p.cancha_id "
        "WHERE p.fecha_hora >= ?1 AND p.fecha_hora < ?2 ORDER BY p.fecha_hora;";
    int eventos = 0;

    if (!preparar_stmt(sql_partidos, &stmt))
    {
        return 0;
    }

    enlazar_prefijo(stmt, fecha);

    int tiene_partidos = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        if (!tiene_partidos)
        {
            printf("%s %s:\n", consola_soporta_emoji() ? "⚽" : "P", get_text("entity_partidos"));
            printf("%s\n", linea_division_eventos());
            tiene_partidos = 1;
        }

        const unsigned char *cancha = sqlite3_column_text(stmt, 0);
        const unsigned char *hora = sqlite3_column_text(stmt, 1);
        int goles = sqlite3_column_int(stmt, 2);
        int asistencias = sqlite3_column_int(stmt, 3);

        printf("  %s - %s | Goles: %d, Asistencias: %d\n", hora, cancha, goles, asistencias);
        eventos++;
    }

    if (tiene_partidos)
    {
        printf("\n");
    }

    sqlite3_finalize(stmt);
    return eventos;
}

static int mostrar_eventos_finanzas(const char *fecha)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql_finanzas =
        "SELECT tipo, monto, descripcion FROM financiamiento WHERE fecha = ?;";
    int eventos = 0;

    if (!preparar_stmt(sql_finanzas, &stmt))
    {
        return 0;
    }

    sqlite3_bind_text(stmt, 1, fecha, -1, SQLITE_STATIC);

    int tiene_finanzas = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        if (!tiene_finanzas)
        {
            printf("%s %s:\n", consola_soporta_emoji() ? "💰" : "$",
                   get_text("calendario_finanzas"));
            printf("%s\n", linea_division_eventos());
            tiene_finanzas = 1;
        }

        int tipo = sqlite3_column_int(stmt, 0);
        int monto = sqlite3_column_int(stmt, 1);
        const unsigned char *desc = sqlite3_column_text(stmt, 2);

        printf("  %s%s $%d%s - %s\n", estilo(tipo == 0 ? ESTILO_EXITO : ESTILO_ERROR),
               tipo == 0 ? get_text("calendario_ingreso") : get_text("calendario_gasto"), monto,
               estilo_fin(), desc);
        eventos++;
    }

    if (tiene_finanzas)
    {
        printf("\n");
    }

    sqlite3_finalize(stmt);
    return eventos;
}

#define CALENDARIO_ANCHO 62

static void imprimir_linea_recuadro(const char *izquierda, const char *linea, const char *derecha)
{
    fputs(izquierda, stdout);
    for (int i = 0; i < CALENDARIO_ANCHO; i++)
    {
        fputs(linea, stdout);
    }
    printf("%s\n", derecha);
}

static void imprimir_titulo_recuadro(const char *titulo)
{
    int usar_unicode = consola_soporta_unicode();
    const char *borde = usar_unicode ? "║" : "|";
    int relleno = CALENDARIO_ANCHO - 14 - texto_columnas(titulo);

    imprimir_linea_recuadro(usar_unicode ? "╔" : "+", usar_unicode ? "═" : "-",
                            usar_unicode ? "╗" : "+");
    printf("%s%14s%s%s%s%*s%s\n", borde, "", estilo(ESTILO_TITULO), titulo, estilo_fin(),
           relleno > 0 ? relleno : 0, "", borde);
}

static void imprimir_encabezado_calendario_mes(int usar_unicode, const char *nombre_mes, int anio)
{
    const char *borde = usar_unicode ? "║" : "|";
    char titulo[64];

    snprintf(titulo, sizeof(titulo), "%s %d", nombre_mes, anio);
    imprimir_titulo_recuadro(titulo);
    imprimir_linea_recuadro(usar_unicode ? "╠" : "+", usar_unicode ? "═" : "-",
                            usar_unicode ? "╣" : "+");
    printf("%s%-*.*s%s\n", borde, CALENDARIO_ANCHO, CALENDARIO_ANCHO,
           get_text("calendario_dias_semana"), borde);
    imprimir_linea_recuadro(usar_unicode ? "╟" : "|", usar_unicode ? "─" : "-",
                            usar_unicode ? "╢" : "|");
}

static int es_dia_hoy(int dia, int mes, int anio, int hay_hoy, const struct tm *tm_hoy)
{
    return (hay_hoy && dia == tm_hoy->tm_mday && mes == tm_hoy->tm_mon + 1 &&
            anio == tm_hoy->tm_year + 1900);
}

static void imprimir_celda_dia(int dia, char icono, int es_hoy)
{
    Estilo color = ESTILO_NORMAL;
    if (icono == 'P')
    {
        color = ESTILO_EXITO;
    }
    else if (icono == '$')
    {
        color = ESTILO_AVISO;
    }

    if (es_hoy)
    {
        printf("%s[%2d%c]%s", estilo(ESTILO_TITULO), dia, icono, estilo_fin());
    }
    else
    {
        printf("%s %2d%c %s", estilo(color), dia, icono, estilo_fin());
    }
}

static void imprimir_fin_de_semana(int usar_unicode)
{
    printf("%*s%s\n", CALENDARIO_ANCHO - 35, "", usar_unicode ? "║" : "|");
}

static void
imprimir_salto_semana_si_corresponde(int pos, int dia_actual,
                                     int dias, // NOLINT(bugprone-easily-swappable-parameters)
                                     int usar_unicode)
{
    if (pos % 7 == 0 && dia_actual <= dias)
    {
        imprimir_fin_de_semana(usar_unicode);
        printf("%s", usar_unicode ? "║" : "|");
    }
}

static void completar_ultima_semana(int *pos)
{
    while (*pos % 7 != 0)
    {
        printf("     ");
        (*pos)++;
    }
}

static void imprimir_pie_calendario_mes(int usar_unicode)
{
    imprimir_linea_recuadro(usar_unicode ? "╚" : "+", usar_unicode ? "═" : "-",
                            usar_unicode ? "╝" : "+");
}

void mostrar_calendario_mes(int mes, int anio)
{
    clear_screen();
    print_header(get_text("header_calendario"));
    int usar_unicode = consola_soporta_unicode();

    const char *nombres_meses[] =
    {
        get_text("mes_enero"),   get_text("mes_febrero"),   get_text("mes_marzo"),
        get_text("mes_abril"),   get_text("mes_mayo"),      get_text("mes_junio"),
        get_text("mes_julio"),   get_text("mes_agosto"),    get_text("mes_septiembre"),
        get_text("mes_octubre"), get_text("mes_noviembre"), get_text("mes_diciembre")
    };

    printf("\n");
    imprimir_encabezado_calendario_mes(usar_unicode, nombres_meses[mes - 1], anio);

    int dias = dias_en_mes(mes, anio);
    int primer_dia = primer_dia_semana(mes, anio);

    // Ajustar para que Lunes sea primer día (en lugar de Domingo)
    int dia_inicio = (primer_dia == 0) ? 6 : primer_dia - 1;

    EventosMes eventos = cargar_eventos_mes(mes, anio);

    int dia_actual = 1;
    int pos = 0;
    time_t ahora = time(NULL);
    struct tm tm_hoy = {0};
    int hay_hoy = obtener_tiempo_local(ahora, &tm_hoy);

    printf("%s", usar_unicode ? "║" : "|");

    // Espacios iniciales
    for (int i = 0; i < dia_inicio; i++)
    {
        printf("     ");
        pos++;
    }

    // Días del mes
    while (dia_actual <= dias)
    {
        char icono = obtener_icono_dia(dia_actual, &eventos);

        int hoy = es_dia_hoy(dia_actual, mes, anio, hay_hoy, &tm_hoy);
        imprimir_celda_dia(dia_actual, icono, hoy);

        pos++;
        dia_actual++;

        // Nueva linea cada 7 dias
        imprimir_salto_semana_si_corresponde(pos, dia_actual, dias, usar_unicode);
    }

    // Completar ultima linea
    completar_ultima_semana(&pos);

    imprimir_fin_de_semana(usar_unicode);
    imprimir_pie_calendario_mes(usar_unicode);
    printf("%s\n", get_text("calendario_leyenda"));
}

void mostrar_eventos_dia(int dia, int mes, int anio)
{
    clear_screen();
    int usar_unicode = consola_soporta_unicode();

    char fecha[11];
    snprintf(fecha, sizeof(fecha), "%04d-%02d-%02d", anio, mes, dia);

    char titulo[64];
    snprintf(titulo, sizeof(titulo), "%s %02d/%02d/%04d", get_text("calendario_eventos_dia"), dia,
             mes, anio);

    printf("\n");
    imprimir_titulo_recuadro(titulo);
    imprimir_pie_calendario_mes(usar_unicode);
    printf("\n");

    int eventos_totales = 0;
    eventos_totales += mostrar_eventos_partidos(fecha);
    eventos_totales += mostrar_eventos_finanzas(fecha);

    if (eventos_totales == 0)
    {
        printf("  %s\n\n", get_text("calendario_sin_eventos"));
    }

    pause_console();
}

void mostrar_calendario(void)
{
    time_t ahora = time(NULL);
    struct tm tm_info = {0};
    if (!obtener_tiempo_local(ahora, &tm_info))
    {
        return;
    }

    mostrar_calendario_mes(tm_info.tm_mon + 1, tm_info.tm_year + 1900);
    pause_console();
}

static void avanzar_mes(int *mes_actual, // NOLINT(bugprone-easily-swappable-parameters)
                        int *anio_actual)
{
    (*mes_actual)++;
    if (*mes_actual > 12)
    {
        *mes_actual = 1;
        (*anio_actual)++;
    }
}

static void retroceder_mes(int *mes_actual, // NOLINT(bugprone-easily-swappable-parameters)
                           int *anio_actual)
{
    (*mes_actual)--;
    if (*mes_actual < 1)
    {
        *mes_actual = 12;
        (*anio_actual)--;
    }
}

static void volver_a_hoy(int *mes_actual, // NOLINT(bugprone-easily-swappable-parameters)
                         int *anio_actual)
{
    time_t hoy = time(NULL);
    struct tm tm_hoy_buf;
    if (obtener_tiempo_local(hoy, &tm_hoy_buf))
    {
        *mes_actual = tm_hoy_buf.tm_mon + 1;
        *anio_actual = tm_hoy_buf.tm_year + 1900;
    }
}

static void ver_eventos_mes_actual(int mes_actual, int anio_actual)
{
    {
        const char *cfmt = get_text("calendario_ingrese_dia");
        char cbuf[64];
        snprintf(cbuf, sizeof(cbuf), cfmt, dias_en_mes(mes_actual, anio_actual));
        printf("%s", cbuf);
    }
    int dia = input_int("");

    if (dia >= 1 && dia <= dias_en_mes(mes_actual, anio_actual))
    {
        mostrar_eventos_dia(dia, mes_actual, anio_actual);
    }
    else
    {
        printf("\n%s\n", get_text("calendario_dia_invalido"));
        pause_console();
    }
}

void menu_calendario(void)
{
    time_t ahora = time(NULL);
    struct tm tm_info = {0};
    if (!obtener_tiempo_local(ahora, &tm_info))
    {
        return;
    }

    int mes_actual = tm_info.tm_mon + 1;
    int anio_actual = tm_info.tm_year + 1900;
    int salir = 0;

    while (!salir)
    {
        mostrar_calendario_mes(mes_actual, anio_actual);

        printf("%s\n", get_text("calendario_opciones"));
        printf("  [N] %s\n", get_text("calendario_mes_siguiente"));
        printf("  [P] %s\n", get_text("calendario_mes_anterior"));
        printf("  [V] %s\n", get_text("calendario_ver_eventos"));
        printf("  [H] %s\n", get_text("calendario_volver_hoy"));
        printf("  [0] %s\n\n", get_text("action_volver"));
        printf("%s ", get_text("prompt_seleccione"));

        char opcion[10];
        if (!fgets(opcion, sizeof(opcion), stdin))
        {
            salir = 1;
            continue;
        }

        opcion[strcspn(opcion, "\n")] = '\0';

        switch (opcion[0])
        {
        case '0':
            salir = 1;
            break;
        case 'N':
        case 'n':
            avanzar_mes(&mes_actual, &anio_actual);
            break;
        case 'P':
        case 'p':
            retroceder_mes(&mes_actual, &anio_actual);
            break;
        case 'H':
        case 'h':
            volver_a_hoy(&mes_actual, &anio_actual);
            break;
        case 'V':
        case 'v':
            ver_eventos_mes_actual(mes_actual, anio_actual);
            break;
        default:
            break;
        }
    }
}

#ifdef UNIT_TEST
unsigned calendario_test_dias_partido(int mes, int anio)
{
    return cargar_eventos_mes(mes, anio).dias_partido;
}

int calendario_test_partidos_del_dia(const char *fecha)
{
    return mostrar_eventos_partidos(fecha);
}

const char *calendario_test_sql_mes(void)
{
    return "EXPLAIN QUERY PLAN " SQL_PARTIDOS_MES;
}
#endif
