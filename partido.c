#include "partido.h"
#include "partido_internal.h"
#include "ascii_art.h"
#include "botin.h"
#include "camiseta.h"
#include "clima_diferido.h"
#include "db.h"
#include "entrenador_ia.h"
#include "equipo.h"
#include "financiamiento.h"
#include "menu.h"
#include "openmeteo_client.h"
#include "random_utils.h"
#include "settings.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include "compat_windows.h"
#endif
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <time.h>

// Prototipos de funciones estaticas usadas antes de su definicion
static int crear_cancha_inline(void);
static int crear_camiseta_inline(void);
static int crear_botin_inline(void);
static const char *dolor_fisico_to_text(int dolor_fisico);
static const char *tarjeta_to_text(int tarjeta);

// Declaracion externa para funcion de financiamiento
extern void obtener_fecha_actual(char *fecha);

static const char *tipo_partido_to_text(int tipo_partido)
{
    switch (tipo_partido)
    {
    case 1:
        return "Amistoso";
    case 2:
        return "Torneo";
    case 3:
        return "Entrenamiento";
    default:
        return "Amistoso o Torneo";
    }
}

static int obtener_hora_desde_fecha_hora(const char *fecha_hora, int *hora_out)
{
    int hora = -1;
    int minuto = -1;
    const char *inicio_hora;
    const char *separador;

    if (!fecha_hora || !hora_out)
    {
        return 0;
    }

    separador = strrchr(fecha_hora, ' ');
    if (!separador)
    {
        separador = strrchr(fecha_hora, 'T');
    }
    inicio_hora = separador ? (separador + 1) : fecha_hora;

#if defined(_WIN32) && defined(_MSC_VER)
    if (sscanf_s(inicio_hora, "%d:%d", &hora, &minuto) != 2)
#else
    if (sscanf(inicio_hora, "%d:%d", &hora, &minuto) != 2)
#endif
    {
        return 0;
    }

    if (hora < 0 || hora > 23 || minuto < 0 || minuto > 59)
    {
        return 0;
    }

    *hora_out = hora;
    return 1;
}

static int obtener_mes_desde_fecha(const char *fecha_hora)
{
    if (!fecha_hora || !*fecha_hora)
        return 0;

    size_t len = strnlen_s(fecha_hora, 64);

    /* Storage format: yyyy-mm-dd HH:MM */
    if (len >= 7 && fecha_hora[4] == '-')
    {
        char buf[3] = {fecha_hora[5], fecha_hora[6], '\0'};
        return texto_a_int(buf, 0);
    }
    /* Display format: dd/mm/yyyy HH:MM */
    if (len >= 10 && fecha_hora[2] == '/')
    {
        char buf[3] = {fecha_hora[3], fecha_hora[4], '\0'};
        return texto_a_int(buf, 0);
    }
    return 0;
}

static void obtener_limites_tarde_atardecer(int mes, int *tarde_fin, int *atardecer_fin)
{
    /* Fallback para Buenos Aires (~34.6°S) sin conexion a internet:
     * Verano (Nov-Feb):  atardecer ~19:50-20:10 → Atardecer 19-21
     * Otono  (Mar, Sep-Oct): atardecer ~19:10-19:30 → Atardecer 18-20
     * Invierno (Abr-Ago): atardecer ~17:40-18:20 → Atardecer 17-19 */
    if (mes >= 4 && mes <= 8)
    {
        *tarde_fin = 17;
        *atardecer_fin = 19;
    }
    else if (mes == 3 || mes == 9 || mes == 10)
    {
        *tarde_fin = 18;
        *atardecer_fin = 20;
    }
    else
    {
        *tarde_fin = 19;
        *atardecer_fin = 21;
    }
}

int calcular_dia_desde_fecha_hora(const char *fecha_hora, int *dia_out)
{
    int hora = 0;

    if (!dia_out || !obtener_hora_desde_fecha_hora(fecha_hora, &hora))
    {
        return 0;
    }

    int mes = obtener_mes_desde_fecha(fecha_hora);
    int tarde_fin;
    int atardecer_fin;
    obtener_limites_tarde_atardecer(mes, &tarde_fin, &atardecer_fin);

    if (hora < 6)
    {
        *dia_out = 1;
    }
    else if (hora < 12)
    {
        *dia_out = 2;
    }
    else if (hora < 15)
    {
        *dia_out = 3;
    }
    else if (hora < tarde_fin)
    {
        *dia_out = 4;
    }
    else if (hora < atardecer_fin)
    {
        *dia_out = 5;
    }
    else
    {
        *dia_out = 6;
    }
    return 1;
}

/* Deja la fecha en formato de almacenamiento. Devuelve 0 en EOF (fecha vacia). */
int solicitar_fecha_hora_partido(char *fecha, size_t fecha_size)
{
    while (1)
    {
        int hora_ingresada = 0;

        printf("\nFecha y Hora del partido (dd/mm/yyyy hh:mm):\n");
        printf("(Presione Enter para usar fecha/hora actual): ");
        if (!app_leer_linea(fecha, (int)fecha_size))
        {
            fecha[0] = '\0';
            return 0;
        }
        fecha[strcspn(fecha, "\n")] = 0;

        if (fecha[0] == '\0' || (fecha[0] == ' ' && fecha[1] == '\0'))
        {
            get_datetime(fecha, (int)fecha_size);
            {
                char iso[64];
                convert_display_date_to_storage(fecha, iso, sizeof(iso));
                strncpy_s(fecha, fecha_size, iso, fecha_size - 1);
            }
            printf("Usando fecha/hora actual: %s\n", fecha);
            return 1;
        }

        trim_whitespace(fecha);
        if (obtener_hora_desde_fecha_hora(fecha, &hora_ingresada))
        {
            char iso[64];
            convert_display_date_to_storage(fecha, iso, sizeof(iso));
            strncpy_s(fecha, fecha_size, iso, fecha_size - 1);
            printf("Fecha/hora ingresada: %s\n", fecha);
            return 1;
        }

        ui_error("Formato invalido. Debe incluir hora (ejemplo: 25/05/2026 22:20).\n");
    }
}

static const char *dia_partido_para_listado(const char *fecha_hora, int dia_codigo)
{
    /* Preferir valor almacenado en BD (puede venir de Open-Meteo o ajuste manual) */
    if (dia_codigo >= 1 && dia_codigo <= 6)
    {
        return dia_to_text(dia_codigo);
    }

    /* Fallback: calcular desde la hora si el almacenado no es valido */
    int hora = 0;
    if (obtener_hora_desde_fecha_hora(fecha_hora, &hora))
    {
        int mes = obtener_mes_desde_fecha(fecha_hora);
        int tarde_fin;
        int atardecer_fin;
        obtener_limites_tarde_atardecer(mes, &tarde_fin, &atardecer_fin);

        if (hora < 6)
            return "Madrugada";
        if (hora < 12)
            return "Manana";
        if (hora < 15)
            return "Mediodia";
        if (hora < tarde_fin)
            return "Tarde";
        if (hora < atardecer_fin)
            return "Atardecer";
        return "Noche";
    }

    return "Desconocido";
}

static void imprimir_marcador_global_si_disponible(sqlite3_stmt *stmt)
{
    int goles_equipo = sqlite3_column_int(stmt, 28);
    int goles_rival = sqlite3_column_int(stmt, 29);
    if (goles_equipo >= 0 && goles_rival >= 0)
    {
        ui_printf_centered_line("Marcador global: %d-%d", goles_equipo, goles_rival);
    }
}

static void imprimir_diferencia_gol(sqlite3_stmt *stmt)
{
    int dif = 0;

    if (sqlite3_column_count(stmt) > 49 && sqlite3_column_type(stmt, 49) != SQLITE_NULL)
    {
        dif = sqlite3_column_int(stmt, 49);
    }

    if (dif > 0)
    {
        ui_printf_centered_line("Diferencia de Gol: +%d", dif);
    }
    else if (dif < 0)
    {
        ui_printf_centered_line("Diferencia de Gol: %d", dif);
    }
    else
    {
        ui_printf_centered_line("Diferencia de Gol: 0");
    }
}

const char *wmo_code_to_text(int code)
{
    static const struct
    {
        int code;
        const char *text;
    } wmo_map[] =
    {
        {0, "Despejado"},
        {1, "Mayormente despejado"},
        {2, "Parcialmente nublado"},
        {3, "Nublado"},
        {45, "Niebla"},
        {48, "Niebla"},
        {51, "Llovizna"},
        {53, "Llovizna"},
        {55, "Llovizna"},
        {56, "Llovizna helada"},
        {57, "Llovizna helada"},
        {61, "Lluvia ligera"},
        {63, "Lluvia moderada"},
        {65, "Lluvia fuerte"},
        {66, "Lluvia helada"},
        {67, "Lluvia helada"},
        {71, "Nieve ligera"},
        {73, "Nieve moderada"},
        {75, "Nieve fuerte"},
        {77, "Granos de nieve"},
        {80, "Chubascos ligeros"},
        {81, "Chubascos moderados"},
        {82, "Chubascos violentos"},
        {85, "Chubascos de nieve ligeros"},
        {86, "Chubascos de nieve fuertes"},
        {95, "Tormenta"},
        {96, "Tormenta con granizo leve"},
        {99, "Tormenta con granizo fuerte"},
    };
    for (size_t i = 0; i < sizeof(wmo_map) / sizeof(wmo_map[0]); i++)
    {
        if (wmo_map[i].code == code)
            return wmo_map[i].text;
    }
    return "Desconocido";
}

static void imprimir_temperatura_partido(sqlite3_stmt *stmt)
{
    if (sqlite3_column_type(stmt, 34) == SQLITE_NULL)
    {
        return;
    }

    double temp = sqlite3_column_double(stmt, 34);
    double apparent =
        (sqlite3_column_type(stmt, 46) != SQLITE_NULL) ? sqlite3_column_double(stmt, 46) : temp;
    double precip =
        (sqlite3_column_type(stmt, 42) != SQLITE_NULL) ? sqlite3_column_double(stmt, 42) : 0.0;
    double wind =
        (sqlite3_column_type(stmt, 43) != SQLITE_NULL) ? sqlite3_column_double(stmt, 43) : 0.0;
    int wcode = (sqlite3_column_type(stmt, 44) != SQLITE_NULL) ? sqlite3_column_int(stmt, 44) : -1;

    ui_printf_centered_line("Temperatura: %.1f C", temp);
    ui_printf_centered_line("Sensacion: %.1f C", apparent);
    ui_printf_centered_line("Viento: %.1f km/h   Lluvia: %.1f mm", wind, precip);
    ui_printf_centered_line("Condicion: %s", (wcode >= 0) ? wmo_code_to_text(wcode) : "N/A");
}

static void imprimir_bloque_base_partido(sqlite3_stmt *stmt, const char *fecha_con_dia,
        int tipo_partido)
{
    const char *fecha_hora = stmt_text_or_default(stmt, 2, "");
    const char *formato_partido = stmt_text_or_default(stmt, 30, "");
    const char *dia_texto = dia_partido_para_listado(fecha_hora, sqlite3_column_int(stmt, 12));

    if (formato_partido[0] == '\0')
    {
        formato_partido = "No especificado";
    }

    ui_printf_centered_line("Partido: %d", sqlite3_column_int(stmt, 0));
    ui_printf_centered_line("Tipo: %s", tipo_partido_to_text(tipo_partido));
    ui_printf_centered_line("Cancha: %s", stmt_text_or_default(stmt, 1, "N/A"));
    ui_printf_centered_line("Fecha: %s", fecha_con_dia);
    ui_printf_centered_line("Goles: %d, Asistencias: %d", sqlite3_column_int(stmt, 3),
                            sqlite3_column_int(stmt, 4));
    ui_printf_centered_line("Camiseta: %s", stmt_text_or_default(stmt, 5, "N/A"));
    ui_printf_centered_line("Botin: %s", stmt_text_or_default(stmt, 47, "N/A"));

    if (tipo_partido == 3)
    {
        ui_printf_centered_line("Resultado: N/A (Entrenamiento)");
    }
    else
    {
        ui_printf_centered_line("Resultado: %s", resultado_con_color(sqlite3_column_int(stmt, 6)));
    }
    imprimir_diferencia_gol(stmt);

    ui_printf_centered_line("Rendimiento General: %d/10", sqlite3_column_int(stmt, 7));
    ui_printf_centered_line("Cansancio: %d/10", sqlite3_column_int(stmt, 8));
    ui_printf_centered_line("Estado de Animo: %d/10", sqlite3_column_int(stmt, 9));
    ui_printf_centered_line("Comentario Personal: %s", stmt_text_or_default(stmt, 10, "N/A"));
    ui_printf_centered_line("Clima Percibido: %s", clima_to_text(sqlite3_column_int(stmt, 11)));
    ui_printf_centered_line("Dia: %s", dia_texto);
    imprimir_temperatura_partido(stmt);
    ui_printf_centered_line("Precio: %d", sqlite3_column_int(stmt, 13));
    ui_printf_centered_line("Estado de cancha: %s",
                            estado_cancha_to_text(sqlite3_column_int(stmt, 27)));
    imprimir_marcador_global_si_disponible(stmt);
    ui_printf_centered_line("Formato: %s", formato_partido);
    ui_printf_centered_line("Tarjeta: %s", tarjeta_to_text(sqlite3_column_int(stmt, 31)));
    ui_printf_centered_line("Goles en contra: %d", sqlite3_column_int(stmt, 32));
    {
        int atajaste = sqlite3_column_int(stmt, 41);
        const char *atajaste_txt;
        if (sqlite3_column_type(stmt, 41) == SQLITE_NULL || atajaste == 0)
        {
            atajaste_txt = "-";
        }
        else
        {
            atajaste_txt = (atajaste == 1) ? "SI" : "NO";
        }
        ui_printf_centered_line("Atajaste todo el partido: %s", atajaste_txt);
    }
    ui_printf_centered_line("Detalle Goles: %s", stmt_text_or_default(stmt, 39, "N/A"));
    ui_printf_centered_line("Detalle Asistencias: %s", stmt_text_or_default(stmt, 40, "N/A"));
}

static void imprimir_bloque_detallado_partido(sqlite3_stmt *stmt, int tipo_partido)
{
    if (tipo_partido != 2 && tipo_partido != 3)
    {
        return;
    }

    if (tipo_partido == 2)
    {
        ui_printf_centered_line("Rival: %s (%s)", stmt_text_or_default(stmt, 15, "N/A"),
                                stmt_text_or_default(stmt, 16, "N/A"));
    }

    ui_printf_centered_line("Posicion: %s | Minutos: %d", stmt_text_or_default(stmt, 17, "N/A"),
                            sqlite3_column_int(stmt, 18));
    ui_printf_centered_line("Intensidad del partido (objetiva): %d", sqlite3_column_int(stmt, 19));
    ui_printf_centered_line("Dolor/molestia fisica: %s",
                            dolor_fisico_to_text(sqlite3_column_int(stmt, 33)));
    ui_printf_centered_line("Condicion Cancha: %s | Arbitraje: %s",
                            stmt_text_or_default(stmt, 21, "N/A"),
                            arbitraje_score_to_text(sqlite3_column_int(stmt, 35)));
    ui_printf_centered_line("Eventos Clave: %s", stmt_text_or_default(stmt, 23, "N/A"));
    ui_printf_centered_line("Lo mejor: %s", stmt_text_or_default(stmt, 36, "N/A"));
    ui_printf_centered_line("Que mejorar: %s", stmt_text_or_default(stmt, 37, "N/A"));
    ui_printf_centered_line("Tags: %s", stmt_text_or_default(stmt, 38, "N/A"));
    ui_printf_centered_line("Ratings T/F/M: %d/%d/%d", sqlite3_column_int(stmt, 24),
                            sqlite3_column_int(stmt, 25), sqlite3_column_int(stmt, 26));
}

int mostrar_partidos_desde_stmt(sqlite3_stmt *stmt)
{
    int hay = 0;
    char fecha_con_dia[48];

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        format_date_with_weekday_for_display((const char *)sqlite3_column_text(stmt, 2),
                                             fecha_con_dia, sizeof(fecha_con_dia));
        int tipo_partido = sqlite3_column_int(stmt, 14);

        imprimir_bloque_base_partido(stmt, fecha_con_dia, tipo_partido);
        imprimir_bloque_detallado_partido(stmt, tipo_partido);
        ui_printf_centered_line("----------------------------------------");
        hay = 1;
    }

    return hay;
}

int entidad_esta_activa(const char *tabla, int id)
{
    sqlite3_stmt *stmt;
    char sql[128];
    snprintf(sql, sizeof(sql), "SELECT IFNULL(activa, 1) FROM %s WHERE id = ?", tabla);
    if (!preparar_stmt(sql, &stmt))
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, id);
    int activa = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        activa = sqlite3_column_int(stmt, 0) == 1;
    }
    sqlite3_finalize(stmt);
    return activa;
}

static int verificar_prerrequisitos_partido(void)
{
    sqlite3_stmt *stmt_count_canchas;
    if (!preparar_stmt("SELECT COUNT(*) FROM cancha WHERE IFNULL(activa, 1) = 1",
                       &stmt_count_canchas))
    {
        return 0;
    }
    int count_canchas = sqlite3_step(stmt_count_canchas) == SQLITE_ROW
                        ? sqlite3_column_int(stmt_count_canchas, 0) : 0;
    sqlite3_finalize(stmt_count_canchas);

    sqlite3_stmt *stmt_count_camisetas;
    if (!preparar_stmt("SELECT COUNT(*) FROM camiseta WHERE IFNULL(activa, 1) = 1",
                       &stmt_count_camisetas))
    {
        return 0;
    }
    int count_camisetas = sqlite3_step(stmt_count_camisetas) == SQLITE_ROW
                          ? sqlite3_column_int(stmt_count_camisetas, 0) : 0;
    sqlite3_finalize(stmt_count_camisetas);

    if (count_canchas == 0 || count_camisetas == 0)
    {
        if (count_canchas == 0 && count_camisetas == 0)
        {
            printf("No se puede crear un partido porque no hay canchas ni camisetas "
                   "activas registradas.\n");
        }
        else if (count_canchas == 0)
        {
            printf("No se puede crear un partido porque no hay canchas activas "
                   "registradas.\n");
        }
        else
        {
            printf("No se puede crear un partido porque no hay camisetas activas "
                   "registradas.\n");
        }
        pause_console();
        return 0;
    }
    return 1;
}

void listar_entidades_disponibles(const char *tabla, const char *titulo)
{
    ui_printf_centered_line("%s:", titulo);
    sqlite3_stmt *stmt;
    char sql[256];
    snprintf(sql, sizeof(sql), "SELECT id, nombre FROM %s WHERE IFNULL(activa, 1) = 1 ORDER BY id",
             tabla);
    if (!preparar_stmt(sql, &stmt))
    {
        return;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        ui_printf_centered_line("%d | %s", sqlite3_column_int(stmt, 0),
                                sqlite3_column_text(stmt, 1));
    }
    sqlite3_finalize(stmt);
}

void listar_canchas_disponibles(void)
{
    listar_entidades_disponibles("cancha", "Canchas disponibles");
}

void listar_camisetas_disponibles(void)
{
    listar_entidades_disponibles("camiseta", "Camisetas disponibles");
}

static void listar_entidades_con_nueva(const char *tabla, const char *titulo,
                                       const char *etiqueta_nueva)
{
    listar_entidades_disponibles(tabla, titulo);
    ui_printf_centered_line("-1 | [+ %s]", etiqueta_nueva);
}

static int crear_entidad_inline(const char *tabla, const char *prompt_nombre, int tam_nombre,
                                const char *error_creacion, const char *error_guardado,
                                const char *etiqueta_entidad)
{
    char nombre[100];
    int tam_efectivo = tam_nombre;

    if (tam_efectivo <= 0 || tam_efectivo > (int)sizeof(nombre))
    {
        tam_efectivo = (int)sizeof(nombre);
    }

    input_string(prompt_nombre, nombre, tam_efectivo);
    trim_whitespace(nombre);
    if (nombre[0] == '\0')
    {
        printf("El nombre no puede estar vacio.\n");
        return 0;
    }

    long long id = obtener_siguiente_id(tabla);
    char sql[96];
    snprintf(sql, sizeof(sql), "INSERT INTO %s(id, nombre) VALUES(?, ?)", tabla);

    sqlite3_stmt *stmt;
    if (!preparar_stmt(sql, &stmt))
    {
        printf("%s\n", error_creacion);
        return 0;
    }

    sqlite3_bind_int64(stmt, 1, id);
    sqlite3_bind_text(stmt, 2, nombre, -1, DB_TRANSIENT);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc == SQLITE_DONE)
    {
        printf("%s \"%s\" creada con ID %lld.\n", etiqueta_entidad, nombre, id);
        return (int)id;
    }

    printf("%s\n", error_guardado);
    return 0;
}

/* Crea una cancha nueva de forma rapida durante la creacion de un partido.
   Devuelve el nuevo ID, o 0 si fallo. */
static int crear_cancha_inline(void)
{
    return crear_entidad_inline("cancha", "Nombre de la nueva cancha: ", 100,
                                "Error al crear la cancha.", "Error al guardar la cancha.",
                                "Cancha");
}

/* Crea una camiseta nueva de forma rapida durante la creacion de un partido.
   Devuelve el nuevo ID, o 0 si fallo. */
static int crear_camiseta_inline(void)
{
    return crear_entidad_inline("camiseta", "Nombre y Numero de la nueva camiseta: ", 50,
                                "Error al crear la camiseta.", "Error al guardar la camiseta.",
                                "Camiseta");
}

/* Crea un botin nuevo de forma rapida durante la creacion de un partido.
   Devuelve el nuevo ID, o 0 si fallo. */
static int crear_botin_inline(void)
{
    return crear_entidad_inline("botin", "Nombre del nuevo botin: ", 100,
                                "Error al crear el botin.", "Error al guardar el botin.", "Botin");
}

/* Pide un ID de cancha; si el usuario ingresa -1 ofrece crear una nueva.
   Devuelve 0 si el usuario cancela. */
static int pedir_cancha_o_nueva(int permite_cancelar)
{
    while (1)
    {
        int id = input_int("ID Cancha, (-1 Nueva Cancha, 0 para Cancelar): ");
        if (permite_cancelar && id == 0)
        {
            return 0;
        }
        if (id == -1)
        {
            int nuevo_id = crear_cancha_inline();
            if (nuevo_id > 0)
            {
                return nuevo_id;
            }
            /* Si fallo volver a mostrar lista */
            listar_entidades_con_nueva("cancha", "Canchas disponibles", "Nueva Cancha");
            continue;
        }
        if (existe_id("cancha", id))
        {
            if (entidad_esta_activa("cancha", id))
            {
                return id;
            }

            printf("La cancha esta inactiva. Seleccione una cancha activa o cree una "
                   "nueva.\n");
            continue;
        }
        ui_error("La cancha no existe. Intente nuevamente.\n");
    }
}

/* Pide un ID de camiseta; si el usuario ingresa -1 ofrece crear una nueva. */
static int pedir_camiseta_o_nueva(void)
{
    while (1)
    {
        int id = input_int("ID Camiseta, (-1 Nueva Camiseta): ");
        if (id == -1)
        {
            int nuevo_id = crear_camiseta_inline();
            if (nuevo_id > 0)
            {
                return nuevo_id;
            }
            listar_entidades_con_nueva("camiseta", "Camisetas disponibles", "Nueva Camiseta");
            continue;
        }
        if (existe_id("camiseta", id))
        {
            if (entidad_esta_activa("camiseta", id))
            {
                return id;
            }

            printf("La camiseta esta inactiva. Seleccione una camiseta activa o cree "
                   "una nueva.\n");
            continue;
        }
        ui_error("La camiseta no existe. Intente nuevamente.\n");
    }
}

static int contar_botines_activos(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT COUNT(*) FROM botin WHERE IFNULL(activa, 1) = 1", &stmt))
    {
        return 0;
    }
    int count = sqlite3_step(stmt) == SQLITE_ROW ? sqlite3_column_int(stmt, 0) : 0;
    sqlite3_finalize(stmt);
    return count;
}

/* Pide un ID de botin; si el usuario ingresa -1 ofrece crear uno nuevo.
   Auto-selecciona si solo hay un botin activo o hay uno predeterminado. */
static int pedir_botin_o_nueva(void)
{
    int predeterminado = botin_obtener_predeterminado();
    if (predeterminado > 0 && existe_id("botin", predeterminado) &&
            entidad_esta_activa("botin", predeterminado))
    {
        printf("Usando botin predeterminado (ID %d).\n", predeterminado);
        return predeterminado;
    }

    int total = contar_botines_activos();
    if (total == 1)
    {
        sqlite3_stmt *stmt;
        if (preparar_stmt("SELECT id FROM botin WHERE IFNULL(activa, 1) = 1 LIMIT 1", &stmt))
        {
            if (sqlite3_step(stmt) == SQLITE_ROW)
            {
                int id = sqlite3_column_int(stmt, 0);
                sqlite3_finalize(stmt);
                printf("Auto-seleccionando unico botin disponible (ID %d).\n", id);
                return id;
            }
            sqlite3_finalize(stmt);
        }
    }

    while (1)
    {
        int id = input_int("ID Botin, (-1 Nuevo Botin): ");
        /* input_int tambien devuelve -1 en EOF: no confundirlo con "Nuevo Botin". */
        if (id == -1 && feof(stdin))
        {
            return 0;
        }
        if (id == -1)
        {
            int nuevo_id = crear_botin_inline();
            if (nuevo_id > 0)
            {
                return nuevo_id;
            }
            listar_entidades_con_nueva("botin", "Botines disponibles", "Nuevo Botin");
            continue;
        }
        if (existe_id("botin", id))
        {
            if (entidad_esta_activa("botin", id))
            {
                return id;
            }
            printf("El botin esta inactivo. Seleccione un botin activo o cree uno nuevo.\n");
            continue;
        }
        ui_error("El botin no existe. Intente nuevamente.\n");
    }
}

static void inicializar_datos_partido(DatosPartido *datos)
{
    memset(datos, 0, sizeof(*datos));
    strcpy_s(datos->comentario_personal, sizeof(datos->comentario_personal), "");
    datos->tipo_partido = 1;
    strcpy_s(datos->goles_detalle, sizeof(datos->goles_detalle), "");
    strcpy_s(datos->asistencias_detalle, sizeof(datos->asistencias_detalle), "");
    datos->atajaste_todo_el_partido = 0;
    strcpy_s(datos->formal.rival_nombre, sizeof(datos->formal.rival_nombre), "");
    strcpy_s(datos->formal.tipo_rival, sizeof(datos->formal.tipo_rival), "");
    strcpy_s(datos->formal.formato_partido, sizeof(datos->formal.formato_partido), "");
    strcpy_s(datos->formal.posicion_jugada, sizeof(datos->formal.posicion_jugada), "");
    datos->formal.minutos_jugados = 0;
    datos->formal.intensidad = 0;
    datos->formal.contexto.dolor_fisico = 0;
    datos->formal.contexto.arbitraje_score = 0;
    datos->formal.contexto.estado_cancha = 0;
    datos->formal.marcador.goles_equipo = -1;
    datos->formal.marcador.goles_rival = -1;
    datos->formal.marcador.tarjeta = 1;
    datos->formal.marcador.goles_en_contra = 0;
    datos->formal.contexto.temperatura_registrada = 0;
    datos->formal.contexto.temperatura_c = 0.0;
    strcpy_s(datos->formal.contexto.condicion_cancha,
             sizeof(datos->formal.contexto.condicion_cancha), "");
    strcpy_s(datos->formal.contexto.arbitraje, sizeof(datos->formal.contexto.arbitraje), "");
    strcpy_s(datos->formal.notas.lo_mejor, sizeof(datos->formal.notas.lo_mejor), "");
    strcpy_s(datos->formal.notas.que_mejorar, sizeof(datos->formal.notas.que_mejorar), "");
    strcpy_s(datos->formal.notas.tags, sizeof(datos->formal.notas.tags), "");
    strcpy_s(datos->formal.notas.eventos_clave, sizeof(datos->formal.notas.eventos_clave), "");
    datos->formal.rating.tecnico = 0;
    datos->formal.rating.fisico = 0;
    datos->formal.rating.mental = 0;
}

[[maybe_unused]] static int pedir_id_existente(const char *prompt, const char *tabla,
        const char *mensaje_error, int permite_cancelar)
{
    while (1)
    {
        int id = input_int(prompt);
        if (permite_cancelar && id == 0)
        {
            return 0;
        }

        if (existe_id(tabla, id))
        {
            return id;
        }

        printf("%s\n", mensaje_error);
    }
}

static int pedir_entero_minimo(const char *prompt_inicial, int minimo, const char *prompt_error)
{
    int valor = input_int(prompt_inicial);
    while (valor < minimo)
    {
        /* shortcut: con stdin cerrado se usa el minimo en vez de cancelar la carga;
         * cambiar a cancelable si estos flujos de crear pasan a poder abortar. */
        if (feof(stdin))
        {
            return minimo;
        }
        valor = input_int(prompt_error);
    }
    return valor;
}

static int pedir_entero_en_rango(const char *prompt_inicial, int min, int max,
                                 const char *prompt_error)
{
    int valor = input_int(prompt_inicial);
    while (valor < min || valor > max)
    {
        /* shortcut: igual que pedir_entero_minimo, en EOF devuelve min. */
        if (feof(stdin))
        {
            return min;
        }
        valor = input_int(prompt_error);
    }
    return valor;
}

static const char *const TIPOS_GOL[] = {"Derecha", "Izquierda",    "Cabeza",   "Pecho",
                                        "Rodilla", "Rebote raro",  "Vaselina", "Tiro libre",
                                        "Penal",   "Gol olimpico", "Jugada"
                                       };

/* El detalle se persiste como texto separado por comas, no como indice:
   se pueden agregar o reordenar tipos sin migrar datos existentes. */
static const char *const TIPOS_ASISTENCIA[] =
{
    "Pase corto",              "Pase filtrado",   "Centro",
    "Pase largo",              "Pase bombeado",   "Pase de primera",
    "Pase de cabeza",          "Pase de pecho",   "Pase de volea o chilena",
    "Taco",                    "Pase de rabona",  "Pase de exterior",
    "Pase atras",              "Pase horizontal", "Pared (1-2)",
    "Pelota parada",           "Asistencia de tiro libre", "Asistencia de corner",
    "Pase de penal",           "Rebote"
};

static const char *detalle_tipo_to_text(int indice, int es_asistencia)
{
    const char *const *lista = es_asistencia ? TIPOS_ASISTENCIA : TIPOS_GOL;
    int cantidad = es_asistencia ? (int)(sizeof(TIPOS_ASISTENCIA) / sizeof(TIPOS_ASISTENCIA[0]))
                   : (int)(sizeof(TIPOS_GOL) / sizeof(TIPOS_GOL[0]));

    if (indice < 0 || indice >= cantidad)
    {
        return "N/A";
    }
    return lista[indice];
}

static int detalle_tipo_cantidad(int es_asistencia)
{
    return es_asistencia ? (int)(sizeof(TIPOS_ASISTENCIA) / sizeof(TIPOS_ASISTENCIA[0]))
           : (int)(sizeof(TIPOS_GOL) / sizeof(TIPOS_GOL[0]));
}

static void detalle_tipo_imprimir_lista(int es_asistencia, const char *etiqueta_tipo)
{
    int cantidad = detalle_tipo_cantidad(es_asistencia);
    const char *const *lista = es_asistencia ? TIPOS_ASISTENCIA : TIPOS_GOL;

    printf("\nTipos de %s disponibles:\n", etiqueta_tipo);
    for (int i = 0; i < cantidad; i++)
    {
        printf("  %2d) %s\n", i + 1, lista[i]);
    }
    printf("   0) Finalizar (dejar lo cargado hasta ahora)\n");
}

static void detalle_tipo_mostrar_cargados(const char *etiqueta_tipo, const char *buffer)
{
    if (!buffer || buffer[0] == '\0')
    {
        printf("%s cargados: (ninguno)\n", etiqueta_tipo);
        return;
    }
    printf("%s cargados: %s\n", etiqueta_tipo, buffer);
}

/**
 * @brief Pide al usuario el detalle de varios eventos (goles o asistencias).
 *
 * Muestra una lista numerada de tipos. El usuario elige uno y se agrega
 * al buffer. Se repite hasta que el usuario haya alcanzado la cantidad
 * objetivo de eventos o elija "Finalizar".
 *
 * @param cantidad_objetivo Cantidad de eventos que pidio el usuario
 * (goles/asistencias)
 * @param es_asistencia 0 = goles, !=0 = asistencias
 * @param buffer Buffer destino donde se concatenan los tipos separados por coma
 * @param buffer_size Tamano del buffer
 */
void pedir_detalle_evento(int cantidad_objetivo, int es_asistencia, char *buffer,
                          size_t buffer_size)
{
    if (!buffer || buffer_size == 0 || cantidad_objetivo <= 0)
    {
        return;
    }

    buffer[0] = '\0';
    const char *etiqueta_tipo = es_asistencia ? "asistencia" : "gol";
    int cantidad_tipos = detalle_tipo_cantidad(es_asistencia);
    int cargados = 0;
    int cancelado = 0;

    while (cargados < cantidad_objetivo && !cancelado)
    {
        printf("\n--- Detalle de %s (%d de %d) ---\n", etiqueta_tipo, cargados, cantidad_objetivo);
        detalle_tipo_mostrar_cargados(es_asistencia ? "Asistencias" : "Goles", buffer);
        detalle_tipo_imprimir_lista(es_asistencia, etiqueta_tipo);

        char prompt[64];
        snprintf(prompt, sizeof(prompt), "Tipo de %s #%d (0 para finalizar): ", etiqueta_tipo,
                 cargados + 1);
        int opcion = input_int(prompt);

        if (opcion == 0)
        {
            cancelado = 1;
            continue;
        }

        if (opcion < 1 || opcion > cantidad_tipos)
        {
            ui_error("Opcion invalida. Ingrese un numero entre 1 y %d, o 0 para "
                     "finalizar.\n",
                     cantidad_tipos);
            pause_console();
            continue;
        }

        const char *tipo = detalle_tipo_to_text(opcion - 1, es_asistencia);

        if (buffer[0] == '\0')
        {
            snprintf(buffer, buffer_size, "%s", tipo);
        }
        else
        {
            size_t usados = strnlen_s(buffer, buffer_size);
            if (usados + 1 + strnlen_s(tipo, 32) + 1 < buffer_size)
            {
                snprintf(buffer + usados, buffer_size - usados, ",%s", tipo);
            }
            else
            {
                printf("No hay mas espacio para agregar tipos. Se finaliza el detalle.\n");
                pause_console();
                cancelado = 1;
                continue;
            }
        }
        cargados++;
    }
}

const char *estado_cancha_to_text(int estado_cancha)
{
    switch (estado_cancha)
    {
    case 1:
        return "Excelente";
    case 2:
        return "Buena";
    case 3:
        return "Regular";
    case 4:
        return "Mala";
    case 5:
        return "Pesima";
    default:
        return "No definido";
    }
}

static const char *dolor_fisico_to_text(int dolor_fisico)
{
    switch (dolor_fisico)
    {
    case 1:
        return "Leve";
    case 2:
        return "Moderada";
    case 3:
        return "Fuerte";
    case 0:
    default:
        return "Ninguna";
    }
}

const char *arbitraje_score_to_text(int arbitraje_score)
{
    switch (arbitraje_score)
    {
    case 1:
        return "Muy malo";
    case 2:
        return "Regular";
    case 3:
        return "Normal";
    case 4:
        return "Bueno";
    case 5:
        return "Excelente";
    default:
        return "N/A";
    }
}

static const char *tarjeta_to_text(int tarjeta)
{
    static const char *lookup[] = {[1] = "No", [2] = "Amarilla", [3] = "Roja"};
    if (tarjeta >= 1 && tarjeta <= 3)
    {
        return lookup[tarjeta];
    }
    return "No";
}

void mostrar_opciones_clima_partido(void)
{
    ui_printf_centered_line("Opciones de clima:");
    ui_printf_centered_line("1=Despejado, 2=Nublado, 3=Lluvia, 4=Ventoso, "
                            "5=Mucho Calor, 6=Mucho Frio");
    ui_printf_centered_line("7=Frio, 8=Calor, 9=Llovizna leve, 10=Lluvia "
                            "Moderada, 11=Lluvia fuerte, 12=Cancha inundada");
}

void mostrar_opciones_estado_cancha_partido(void)
{
    ui_printf_centered_line("Estado de cancha:");
    ui_printf_centered_line("1=Excelente, 2=Buena, 3=Regular, 4=Mala, 5=Pesima");
}

void mostrar_opciones_tarjeta_partido(void)
{
    ui_printf_centered_line("Tarjeta:");
    ui_printf_centered_line("1=No, 2=Amarilla, 3=Roja");
}

void mostrar_opciones_dolor_fisico_partido(void)
{
    ui_printf_centered_line("Dolor / molestia fisica:");
    ui_printf_centered_line("0=Ninguna, 1=Leve, 2=Moderada, 3=Fuerte");
}

void mostrar_opciones_arbitraje_partido(void)
{
    ui_printf_centered_line("Arbitraje:");
    ui_printf_centered_line("1=Muy malo, 2=Regular, 3=Normal, 4=Bueno, 5=Excelente");
}

void mostrar_opciones_dia_partido(void)
{
    ui_printf_centered_line("Franja horaria del partido:");
    ui_printf_centered_line("1=Madrugada (00:00-06:00)");
    ui_printf_centered_line("2=Manana (06:00-12:00)");
    ui_printf_centered_line("3=Mediodia (12:00-15:00)");
    ui_printf_centered_line("4=Tarde (15:00-19:00)");
    ui_printf_centered_line("5=Atardecer (19:00-21:00)");
    ui_printf_centered_line("6=Noche (21:00-00:00)");
}

static void solicitar_texto_no_vacio(const char *prompt, char *buffer, int size)
{
    while (1)
    {
        input_string_extended(prompt, buffer, size);
        trim_whitespace(buffer);
        if (buffer[0] != '\0')
        {
            return;
        }
        printf("El campo no puede estar vacio.\n");
    }
}

static int seleccionar_modalidad_partido(void)
{
    while (1)
    {
        clear_screen();
        print_header("TIPO DE PARTIDO");
        printf("1) Amistoso\n");
        printf("2) Torneo\n");
        printf("3) Modo entrenamiento (sin rival ni resultado)\n");
        printf("0) Cancelar\n");

        int opcion = input_int("Opcion: ");
        if (opcion == 0 || opcion == 1 || opcion == 2 || opcion == 3)
        {
            return opcion;
        }
        ui_error("Opcion invalida.\n");
    }
}

int solicitar_futbol_partido(char *buffer, int size, int permitir_cancelar)
{
    while (1)
    {
        printf("Futbol:\n");
        printf("1) Futbol 5\n");
        printf("2) Futbol 7\n");
        printf("3) Futbol 8\n");
        printf("4) Futbol 11\n");
        if (permitir_cancelar)
        {
            printf("5) Cancelar\n");
        }

        switch (input_int("Opcion: "))
        {
        case 1:
            snprintf(buffer, size, "Futbol 5");
            return 1;
        case 2:
            snprintf(buffer, size, "Futbol 7");
            return 1;
        case 3:
            snprintf(buffer, size, "Futbol 8");
            return 1;
        case 4:
            snprintf(buffer, size, "Futbol 11");
            return 1;
        case 5:
            if (permitir_cancelar)
            {
                return 0;
            }
            ui_error("Opcion invalida.\n");
            break;
        default:
            ui_error("Opcion invalida.\n");
            break;
        }
    }
}

static void solicitar_tipo_rival(char *buffer, int size)
{
    while (1)
    {
        printf("Tipo de rival:\n");
        printf("1) Amistoso\n");
        printf("2) Torneo\n");
        printf("3) Entrenamiento\n");
        printf("4) Otro\n");

        int opcion = input_int("Opcion: ");
        switch (opcion)
        {
        case 1:
            snprintf(buffer, size, "Amistoso");
            return;
        case 2:
            snprintf(buffer, size, "Torneo");
            return;
        case 3:
            snprintf(buffer, size, "Entrenamiento");
            return;
        case 4:
            solicitar_texto_no_vacio("Tipo de rival (texto): ", buffer, size);
            return;
        default:
            ui_error("Opcion invalida.\n");
            break;
        }
    }
}

static void recopilar_notas_y_ratings_formales(DatosPartido *datos, const char *prompt_lo_mejor)
{
    if (!datos || !prompt_lo_mejor)
    {
        return;
    }

    input_string_extended(prompt_lo_mejor, datos->formal.notas.lo_mejor,
                          sizeof(datos->formal.notas.lo_mejor));
    trim_whitespace(datos->formal.notas.lo_mejor);
    if (datos->formal.notas.lo_mejor[0] == '\0')
    {
        snprintf(datos->formal.notas.lo_mejor, sizeof(datos->formal.notas.lo_mejor),
                 "(sin registro)");
    }

    input_string_extended("Que mejorar: ", datos->formal.notas.que_mejorar,
                          sizeof(datos->formal.notas.que_mejorar));
    trim_whitespace(datos->formal.notas.que_mejorar);
    if (datos->formal.notas.que_mejorar[0] == '\0')
    {
        snprintf(datos->formal.notas.que_mejorar, sizeof(datos->formal.notas.que_mejorar),
                 "(sin registro)");
    }

    input_string_extended("Tags (separados por coma, opcional): ", datos->formal.notas.tags,
                          sizeof(datos->formal.notas.tags));
    trim_whitespace(datos->formal.notas.tags);

    input_string_extended("Eventos clave: ", datos->formal.notas.eventos_clave,
                          sizeof(datos->formal.notas.eventos_clave));
    trim_whitespace(datos->formal.notas.eventos_clave);
    if (datos->formal.notas.eventos_clave[0] == '\0')
    {
        snprintf(datos->formal.notas.eventos_clave, sizeof(datos->formal.notas.eventos_clave),
                 "(sin eventos)");
    }

    datos->formal.rating.tecnico = pedir_entero_en_rango("Rating tecnico (1-10): ", 1, 10,
                                   "Valor invalido. Ingrese entre 1 y 10: ");
    datos->formal.rating.fisico = pedir_entero_en_rango("Rating fisico (1-10): ", 1, 10,
                                  "Valor invalido. Ingrese entre 1 y 10: ");
    datos->formal.rating.mental = pedir_entero_en_rango("Rating mental (1-10): ", 1, 10,
                                  "Valor invalido. Ingrese entre 1 y 10: ");
}

static void recopilar_datos_formales(DatosPartido *datos)
{
    solicitar_texto_no_vacio("Rival: ", datos->formal.rival_nombre,
                             sizeof(datos->formal.rival_nombre));
    solicitar_tipo_rival(datos->formal.tipo_rival, sizeof(datos->formal.tipo_rival));
    datos->formal.marcador.goles_equipo = pedir_entero_minimo(
            "Marcador global - goles de tu equipo: ", 0, "Valor invalido. Ingrese 0 o mas: ");
    datos->formal.marcador.goles_rival = pedir_entero_minimo("Marcador global - goles rival: ", 0,
                                         "Valor invalido. Ingrese 0 o mas: ");
    solicitar_texto_no_vacio("Posicion jugada: ", datos->formal.posicion_jugada,
                             sizeof(datos->formal.posicion_jugada));
    datos->formal.minutos_jugados = pedir_entero_en_rango(
                                        "Minutos jugados (0-180): ", 0, 180, "Valor invalido. Ingrese entre 0 y 180: ");
    datos->formal.intensidad = pedir_entero_en_rango("Intensidad del partido (1-10): ", 1, 10,
                               "Valor invalido. Ingrese entre 1 y 10: ");
    mostrar_opciones_dolor_fisico_partido();
    datos->formal.contexto.dolor_fisico = pedir_entero_en_rango(
            "Dolor/molestia fisica (0-3): ", 0, 3, "Valor invalido. Ingrese entre 0 y 3: ");
    snprintf(datos->formal.contexto.condicion_cancha,
             sizeof(datos->formal.contexto.condicion_cancha), "%s",
             estado_cancha_to_text(datos->formal.contexto.estado_cancha));
    mostrar_opciones_tarjeta_partido();
    datos->formal.marcador.tarjeta =
        pedir_entero_en_rango("Tarjeta (1-3): ", 1, 3, "Valor invalido. Ingrese 1, 2 o 3: ");
    datos->formal.marcador.goles_en_contra =
        pedir_entero_minimo("Goles en contra: ", 0, "Valor invalido. Ingrese 0 o mas: ");
    mostrar_opciones_arbitraje_partido();
    datos->formal.contexto.arbitraje_score =
        pedir_entero_en_rango("Arbitraje (1-5): ", 1, 5, "Valor invalido. Ingrese entre 1 y 5: ");
    snprintf(datos->formal.contexto.arbitraje, sizeof(datos->formal.contexto.arbitraje), "%s",
             arbitraje_score_to_text(datos->formal.contexto.arbitraje_score));

    recopilar_notas_y_ratings_formales(datos, "Lo mejor del partido: ");
}

static void recopilar_datos_entrenamiento(DatosPartido *datos)
{
    strcpy_s(datos->formal.rival_nombre, sizeof(datos->formal.rival_nombre), "");
    strcpy_s(datos->formal.tipo_rival, sizeof(datos->formal.tipo_rival), "Entrenamiento");
    solicitar_texto_no_vacio("Posicion jugada: ", datos->formal.posicion_jugada,
                             sizeof(datos->formal.posicion_jugada));
    datos->formal.minutos_jugados = pedir_entero_en_rango(
                                        "Minutos entrenados (0-180): ", 0, 180, "Valor invalido. Ingrese entre 0 y 180: ");
    datos->formal.intensidad = pedir_entero_en_rango("Intensidad del entrenamiento (1-10): ", 1, 10,
                               "Valor invalido. Ingrese entre 1 y 10: ");
    mostrar_opciones_dolor_fisico_partido();
    datos->formal.contexto.dolor_fisico = pedir_entero_en_rango(
            "Dolor/molestia fisica (0-3): ", 0, 3, "Valor invalido. Ingrese entre 0 y 3: ");
    mostrar_opciones_tarjeta_partido();
    datos->formal.marcador.tarjeta =
        pedir_entero_en_rango("Tarjeta (1-3): ", 1, 3, "Valor invalido. Ingrese 1, 2 o 3: ");
    datos->formal.marcador.goles_en_contra =
        pedir_entero_minimo("Goles en contra: ", 0, "Valor invalido. Ingrese 0 o mas: ");
    snprintf(datos->formal.contexto.condicion_cancha,
             sizeof(datos->formal.contexto.condicion_cancha), "%s",
             estado_cancha_to_text(datos->formal.contexto.estado_cancha));
    datos->formal.contexto.arbitraje_score = 0;
    snprintf(datos->formal.contexto.arbitraje, sizeof(datos->formal.contexto.arbitraje),
             "Sin arbitro");

    recopilar_notas_y_ratings_formales(datos, "Lo mejor del entrenamiento: ");
}

static int recopilar_entorno_partido(DatosPartido *datos)
{
    listar_entidades_con_nueva("cancha", "Canchas disponibles", "Nueva Cancha");
    datos->cancha_id = pedir_cancha_o_nueva(1);
    if (datos->cancha_id == 0)
    {
        return 0;
    }

    mostrar_opciones_estado_cancha_partido();
    datos->formal.contexto.estado_cancha = pedir_entero_en_rango(
            "Estado de cancha (1-5): ", 1, 5, "Valor invalido. Ingrese entre 1 y 5: ");
    snprintf(datos->formal.contexto.condicion_cancha,
             sizeof(datos->formal.contexto.condicion_cancha), "%s",
             estado_cancha_to_text(datos->formal.contexto.estado_cancha));

    return solicitar_futbol_partido(datos->formal.formato_partido,
                                    (int)sizeof(datos->formal.formato_partido), 1);
}

static void recopilar_eventos_partido(DatosPartido *datos)
{
    datos->goles = pedir_entero_minimo("Goles: ", 0, "Goles invalidos. Ingrese 0 o mas: ");
    if (datos->goles > 0 && confirmar("Desea agregar el detalle de los goles?"))
    {
        pedir_detalle_evento(datos->goles, 0, datos->goles_detalle, sizeof(datos->goles_detalle));
    }

    datos->asistencias =
        pedir_entero_minimo("Asistencias: ", 0, "Asistencias invalidas. Ingrese 0 o mas: ");
    if (datos->asistencias > 0 && confirmar("Desea agregar el detalle de las asistencias?"))
    {
        pedir_detalle_evento(datos->asistencias, 1, datos->asistencias_detalle,
                             sizeof(datos->asistencias_detalle));
    }
}

static void recopilar_marcador_partido(DatosPartido *datos, int solicita_resultado)
{
    int diferencia;

    if (solicita_resultado)
    {
        datos->resultado =
            pedir_entero_en_rango("Resultado (1=VICTORIA, 2=EMPATE, 3=DERROTA): ", 1, 3,
                                  "Resultado invalido. (1=VICTORIA, 2=EMPATE, 3=DERROTA):");
    }
    else
    {
        datos->resultado = 0;
    }

    diferencia = pedir_entero_minimo("Diferencia de Gol: ", 0,
                                     "Diferencia invalida. Ingrese 0 o mas: ");
    if (diferencia < 0)
    {
        diferencia = 0;
    }

    if (datos->resultado == 1)
    {
        datos->formal.marcador.diferencia_gol = diferencia;
    }
    else if (datos->resultado == 3)
    {
        datos->formal.marcador.diferencia_gol = -diferencia;
    }
    else
    {
        datos->formal.marcador.diferencia_gol = 0;
    }
}

static void recopilar_equipamiento_partido(DatosPartido *datos)
{
    listar_entidades_con_nueva("camiseta", "Camisetas disponibles", "Nueva Camiseta");
    datos->camiseta = pedir_camiseta_o_nueva();

    listar_entidades_con_nueva("botin", "Botines disponibles", "Nuevo Botin");
    datos->botin = pedir_botin_o_nueva();
}

static void recopilar_valoracion_partido(DatosPartido *datos)
{
    datos->rendimiento_general = pedir_entero_en_rango(
                                     "Rendimiento general (1-10): ", 1, 10, "Rendimiento invalido. Ingrese entre 1 y 10: ");
    datos->cansancio = pedir_entero_en_rango("Cansancio (1-10): ", 1, 10,
                       "Cansancio invalido. Ingrese entre 1 y 10:  ");
    datos->estado_animo = pedir_entero_en_rango("Estado de Animo (1-10): ", 1, 10,
                          "Estado de Animo invalido. Ingrese entre 1 y 10: ");
    input_string_extended("Comentario personal: ", datos->comentario_personal, 256);
    mostrar_opciones_clima_partido();
    datos->clima =
        pedir_entero_en_rango("Clima (1-12): ", 1, 12, "Clima invalido. Ingrese entre 1 y 12: ");
    datos->dia = 0;
    datos->precio =
        pedir_entero_minimo("Precio del partido: ", 0, "Precio invalido. Ingrese 0 o mas: ");
    printf("Atajaste Todo el Partido:\n");
    printf("  0) No especificado\n");
    printf("  1) SI\n");
    printf("  2) NO\n");
    datos->atajaste_todo_el_partido = pedir_entero_en_rango(
                                          "Opcion (0-2): ", 0, 2, "Opcion invalida. Ingrese 0 (No esp.), 1 (SI) o 2 (NO): ");
}

static int recopilar_datos_partido_base(DatosPartido *datos, int solicita_resultado,
                                        int tipo_partido)
{
    if (!datos)
    {
        return 0;
    }

    inicializar_datos_partido(datos);

    if (!recopilar_entorno_partido(datos))
    {
        return 0;
    }

    recopilar_eventos_partido(datos);
    if (tipo_partido == 1)
    {
        datos->formal.marcador.goles_en_contra =
            pedir_entero_minimo("Goles en contra: ", 0, "Valor invalido. Ingrese 0 o mas: ");
    }
    recopilar_marcador_partido(datos, solicita_resultado);
    recopilar_equipamiento_partido(datos);
    recopilar_valoracion_partido(datos);
    datos->tipo_partido = tipo_partido;

    return 1;
}

static int recopilar_datos_partido(DatosPartido *datos)
{
    return recopilar_datos_partido_base(datos, 1, 1);
}

static int recopilar_datos_partido_formal(DatosPartido *datos)
{
    if (!recopilar_datos_partido_base(datos, 1, 2))
    {
        return 0;
    }

    recopilar_datos_formales(datos);
    return 1;
}

static int recopilar_datos_partido_entrenamiento(DatosPartido *datos)
{
    if (!recopilar_datos_partido_base(datos, 0, 3))
    {
        return 0;
    }

    recopilar_datos_entrenamiento(datos);
    return 1;
}

static void insertar_partido(long long id, DatosPartido const *datos, char const *fecha)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("INSERT INTO partido(id, "
                       "cancha_id,fecha_hora,mes_anio,goles,asistencias,camiseta_id,"
                       "resultado,rendimiento_general,cansancio,estado_animo,comentario_"
                       "personal,clima,dia,precio,"
                       "tipo_partido,rival_nombre,tipo_rival,posicion_jugada,minutos_"
                       "jugados,intensidad,esfuerzo_percibido,condicion_cancha,arbitraje,"
                       "eventos_clave,rating_tecnico,rating_fisico,rating_mental,"
                       "estado_cancha,goles_equipo,goles_rival,formato_partido,tarjeta,"
                       "goles_en_contra,dolor_fisico,temperatura_c,arbitraje_score,lo_mejor,"
                       "que_mejorar,tags,goles_detalle,asistencias_detalle,"
                       "atajaste_todo_el_partido,botin_id,diferencia_gol)"
                       "VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?"
                       ",?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                       &stmt))
    {
        ui_error("Error al preparar insercion de partido: %s\n", sqlite3_errmsg(db));
        pause_console();
        return;
    }
    sqlite3_bind_int64(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, datos->cancha_id);
    /* Convertir fecha a formato de almacenamiento (YYYY-MM-DD HH:MM) */
    char fecha_storage[64] = {0};
    convert_display_date_to_storage(fecha, fecha_storage, sizeof(fecha_storage));
    sqlite3_bind_text(stmt, 3, fecha_storage, -1, DB_TRANSIENT);
    char mes_anio[8] = {0};
    if (strnlen_s(fecha_storage, sizeof(fecha_storage)) >= 7 && fecha_storage[4] == '-')
    {
        snprintf(mes_anio, sizeof(mes_anio), "%.7s", fecha_storage);
    }
    sqlite3_bind_text(stmt, 4, mes_anio, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 5, datos->goles);
    sqlite3_bind_int(stmt, 6, datos->asistencias);
    sqlite3_bind_int(stmt, 7, datos->camiseta);
    sqlite3_bind_int(stmt, 8, datos->resultado);
    sqlite3_bind_int(stmt, 9, datos->rendimiento_general);
    sqlite3_bind_int(stmt, 10, datos->cansancio);
    sqlite3_bind_int(stmt, 11, datos->estado_animo);
    sqlite3_bind_text(stmt, 12, datos->comentario_personal, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 13, datos->clima);
    sqlite3_bind_int(stmt, 14, datos->dia);
    sqlite3_bind_int(stmt, 15, datos->precio);
    sqlite3_bind_int(stmt, 16, datos->tipo_partido);
    sqlite3_bind_text(stmt, 17, datos->formal.rival_nombre, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 18, datos->formal.tipo_rival, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 19, datos->formal.posicion_jugada, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 20, datos->formal.minutos_jugados);
    sqlite3_bind_int(stmt, 21, datos->formal.intensidad);
    sqlite3_bind_int(stmt, 22, 0);
    sqlite3_bind_text(stmt, 23, datos->formal.contexto.condicion_cancha, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 24, datos->formal.contexto.arbitraje, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 25, datos->formal.notas.eventos_clave, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 26, datos->formal.rating.tecnico);
    sqlite3_bind_int(stmt, 27, datos->formal.rating.fisico);
    sqlite3_bind_int(stmt, 28, datos->formal.rating.mental);
    sqlite3_bind_int(stmt, 29, datos->formal.contexto.estado_cancha);
    sqlite3_bind_int(stmt, 30, datos->formal.marcador.goles_equipo);
    sqlite3_bind_int(stmt, 31, datos->formal.marcador.goles_rival);
    sqlite3_bind_text(stmt, 32, datos->formal.formato_partido, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 33, datos->formal.marcador.tarjeta);
    sqlite3_bind_int(stmt, 34, datos->formal.marcador.goles_en_contra);
    sqlite3_bind_int(stmt, 35, datos->formal.contexto.dolor_fisico);
    if (datos->formal.contexto.temperatura_registrada)
    {
        sqlite3_bind_double(stmt, 36, datos->formal.contexto.temperatura_c);
    }
    else
    {
        sqlite3_bind_null(stmt, 36);
    }
    sqlite3_bind_int(stmt, 37, datos->formal.contexto.arbitraje_score);
    sqlite3_bind_text(stmt, 38, datos->formal.notas.lo_mejor, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 39, datos->formal.notas.que_mejorar, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 40, datos->formal.notas.tags, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 41, datos->goles_detalle, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 42, datos->asistencias_detalle, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 43, datos->atajaste_todo_el_partido);
    if (datos->botin > 0)
    {
        sqlite3_bind_int(stmt, 44, datos->botin);
    }
    else
    {
        sqlite3_bind_null(stmt, 44);
    }
    sqlite3_bind_int(stmt, 45, datos->formal.marcador.diferencia_gol);
    int result = sqlite3_step(stmt);
    if (result == SQLITE_DONE)
    {
        char descripcion[100];
        snprintf(descripcion, sizeof(descripcion), "ID: %lld", id);
        mostrar_alerta_operacion("Partido", "Creado", descripcion);
    }
    else
    {
        ui_error("Error al crear el partido: %s\n", sqlite3_errmsg(db));
        pause_console();
    }
    sqlite3_finalize(stmt);
}

/*
 * Id de la transaccion (GASTO, CANCHAS) del partido: 0 si no tiene, -1 ante
 * error. Reconoce el texto normal "(N |Cancha:..." y los de respaldo
 * "Partido ID: N" y "Partido ID: N (...)"; los delimitadores evitan que el
 * partido 1 coincida con el 10.
 */
long long partido_buscar_transaccion(long long partido_id)
{
    char normal[48];
    char respaldo[48];
    char respaldo_extendido[48];
    snprintf(normal, sizeof(normal), "(%lld |%%", partido_id);
    snprintf(respaldo, sizeof(respaldo), "Partido ID: %lld", partido_id);
    snprintf(respaldo_extendido, sizeof(respaldo_extendido), "Partido ID: %lld (%%", partido_id);

    /* Los mismos valores de enum que inserta crear_transaccion_partido (CANCHAS es 5, no 6). */
    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT id FROM financiamiento WHERE tipo = ?4 AND categoria = ?5 "
                       "AND (item_especifico LIKE ?1 OR item_especifico = ?2 "
                       "OR item_especifico LIKE ?3) ORDER BY id LIMIT 1",
                       &stmt))
    {
        ui_error("No se pudo buscar la transaccion del partido: %s\n", sqlite3_errmsg(db));
        return -1;
    }
    sqlite3_bind_text(stmt, 1, normal, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 2, respaldo, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 3, respaldo_extendido, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 4, GASTO);
    sqlite3_bind_int(stmt, 5, CANCHAS);
    int rc = sqlite3_step(stmt);
    long long id = rc == SQLITE_ROW ? sqlite3_column_int64(stmt, 0) : 0;
    if (rc != SQLITE_ROW && rc != SQLITE_DONE)
    {
        ui_error("No se pudo buscar la transaccion del partido: %s\n", sqlite3_errmsg(db));
        id = -1;
    }
    sqlite3_finalize(stmt);
    return id;
}

/* Devuelve 1 si creo la transaccion. */
static int crear_transaccion_partido(long long partido_id, int precio)
{
    long long existente = partido_buscar_transaccion(partido_id);
    if (existente != 0)
    {
        if (existente > 0)
        {
            printf("El partido ya tiene una transaccion financiera asociada.\n");
        }
        return 0;
    }

    // Crear la transaccion financiera
    TransaccionFinanciera transaccion;
    transaccion.id = (int)obtener_siguiente_id("financiamiento");
    obtener_fecha_actual(transaccion.fecha);
    transaccion.tipo = GASTO;
    transaccion.categoria = CANCHAS;
    transaccion.monto = precio;
    strcpy_s(transaccion.descripcion, sizeof(transaccion.descripcion),
             "Pago por alquiler de cancha");

    // Obtener detalles del partido para el item_especifico
    sqlite3_stmt *stmt_partido;
    const char *sql_partido = "SELECT p.id, can.nombre, fecha_hora, goles, asistencias, c.nombre, "
                              "resultado, clima, dia "
                              "FROM partido p JOIN camiseta c ON p.camiseta_id = c.id "
                              "JOIN cancha can ON p.cancha_id = can.id WHERE p.id = ?";

    if (preparar_stmt(sql_partido, &stmt_partido))
    {
        sqlite3_bind_int64(stmt_partido, 1, partido_id);

        if (sqlite3_step(stmt_partido) == SQLITE_ROW)
        {
            // Formatear la fecha para visualizacion
            char fecha_formateada[20];
            format_date_for_display((const char *)sqlite3_column_text(stmt_partido, 2),
                                    fecha_formateada, sizeof(fecha_formateada));

            // Crear el string con los detalles del partido
            snprintf(transaccion.item_especifico, sizeof(transaccion.item_especifico),
                     "(%lld |Cancha:%s |Fecha:%s | G:%d A:%d |Camiseta:%s | %s)",
                     sqlite3_column_int64(stmt_partido, 0), sqlite3_column_text(stmt_partido, 1),
                     fecha_formateada, sqlite3_column_int(stmt_partido, 3),
                     sqlite3_column_int(stmt_partido, 4), sqlite3_column_text(stmt_partido, 5),
                     resultado_to_text(sqlite3_column_int(stmt_partido, 6)));
        }
        else
        {
            snprintf(transaccion.item_especifico, sizeof(transaccion.item_especifico),
                     "Partido ID: %lld (no encontrado)", partido_id);
        }
        sqlite3_finalize(stmt_partido);
    }
    else
    {
        snprintf(transaccion.item_especifico, sizeof(transaccion.item_especifico),
                 "Partido ID: %lld", partido_id);
    }

    // Insertar la transaccion en la base de datos
    sqlite3_stmt *stmt;
    const char *sql = "INSERT INTO financiamiento (id, fecha, tipo, categoria, descripcion, "
                      "monto, item_especifico) VALUES (?, ?, ?, ?, ?, ?, ?);";
    int creada = 0;

    if (preparar_stmt(sql, &stmt))
    {
        sqlite3_bind_int(stmt, 1, transaccion.id);
        sqlite3_bind_text(stmt, 2, transaccion.fecha, -1, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 3, transaccion.tipo);
        sqlite3_bind_int(stmt, 4, transaccion.categoria);
        sqlite3_bind_text(stmt, 5, transaccion.descripcion, -1, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 6, transaccion.monto);
        sqlite3_bind_text(stmt, 7, transaccion.item_especifico, -1, SQLITE_STATIC);

        if (sqlite3_step(stmt) == SQLITE_DONE)
        {
            printf("Transaccion financiera creada para el partido con ID %lld\n", partido_id);
            creada = 1;
        }
        else
        {
            ui_error("Error al crear la transaccion financiera: %s\n", sqlite3_errmsg(db));
        }
        sqlite3_finalize(stmt);
    }
    else
    {
        ui_error("Error al preparar la consulta de transaccion: %s\n", sqlite3_errmsg(db));
    }
    return creada;
}

int partido_sincronizar_transaccion(long long partido_id, int precio)
{
    long long transaccion_id = partido_buscar_transaccion(partido_id);
    if (transaccion_id < 0)
    {
        return 0;
    }
    if (transaccion_id == 0)
    {
        return precio <= 0 || crear_transaccion_partido(partido_id, precio);
    }

    sqlite3_stmt *stmt;
    if (!preparar_stmt(precio > 0 ? "UPDATE financiamiento SET monto=?1 WHERE id=?2"
                       : "DELETE FROM financiamiento WHERE id=?2",
                       &stmt))
    {
        ui_error("No se pudo actualizar la transaccion del partido: %s\n", sqlite3_errmsg(db));
        return 0;
    }
    if (precio > 0)
    {
        sqlite3_bind_int(stmt, 1, precio);
    }
    sqlite3_bind_int64(stmt, 2, transaccion_id);
    int ok = sqlite3_step(stmt) == SQLITE_DONE;
    if (!ok)
    {
        ui_error("No se pudo actualizar la transaccion del partido: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
    return ok;
}

/* Con %d, sscanf y sscanf_s leen igual. */
#if defined(_WIN32) && defined(_MSC_VER)
#define LEER_ENTEROS sscanf_s
#else
#define LEER_ENTEROS sscanf
#endif

/* AAAA-MM-DD o DD/MM/AAAA. */
static int parsear_solo_fecha(const char *fecha, int *anio, int *mes, int *dia)
{
    /*
     * La fecha puede llegar vacia o con rellenos cortos como "N/A", asi que se
     * comprueba la longitud antes de indexar (S3519: acceso fuera del literal).
     */
    if (!fecha || strnlen_s(fecha, 16) < 8)
    {
        return 0;
    }
    if (fecha[4] == '-' && fecha[7] == '-')
    {
        return LEER_ENTEROS(fecha, "%d-%d-%d", anio, mes, dia) >= 3;
    }
    if (fecha[2] == '/' && fecha[5] == '/')
    {
        return LEER_ENTEROS(fecha, "%d/%d/%d", dia, mes, anio) >= 3;
    }
    return 0;
}

static int parsear_fecha_hora_partido(const char *fecha, int *anio, int *mes, int *dia, int *hora,
                                      int *minuto)
{
    *anio = 0;
    *mes = 0;
    *dia = 0;
    *hora = 12;
    *minuto = 0;
    if (!parsear_solo_fecha(fecha, anio, mes, dia))
    {
        return 0;
    }
    if (strlen(fecha) >= 16 && fecha[4] == '-' && fecha[10] == ' ')
    {
        LEER_ENTEROS(fecha + 11, "%d:%d", hora, minuto);
    }
    return 1;
}

int partido_parsear_fecha_hora(const char *fecha, int *anio, int *mes, int *dia, int *hora,
                               int *minuto)
{
    if (!anio || !mes || !dia || !hora || !minuto)
        return 0;
    return parsear_fecha_hora_partido(fecha, anio, mes, dia, hora, minuto);
}

/*
 * Deja el clima del partido recien creado pendiente para el sondeo en segundo
 * plano. Los IDs de partido son estables, asi que se encola directamente por
 * el id insertado.
 */
static void encolar_clima_partido_creado(long long id)
{
    if (id > 0 && clima_diferido_encolar(id))
    {
        printf("El clima se completara en segundo plano.\n");
        clima_diferido_procesar();
    }
}

static int recopilar_datos_modalidad(int modalidad, DatosPartido *datos)
{
    if (modalidad == 1)
    {
        return recopilar_datos_partido(datos);
    }
    if (modalidad == 2)
    {
        return recopilar_datos_partido_formal(datos);
    }
    return recopilar_datos_partido_entrenamiento(datos);
}

static void completar_dia_partido(DatosPartido *datos, char *fecha, size_t tam)
{
    if (calcular_dia_desde_fecha_hora(fecha, &datos->dia))
    {
        return;
    }
    char fecha_actual[64];
    get_datetime(fecha_actual, sizeof(fecha_actual));
    convert_display_date_to_storage(fecha_actual, fecha, (int)tam);
    if (!calcular_dia_desde_fecha_hora(fecha, &datos->dia))
    {
        datos->dia = 6;
    }
    ui_error("No se pudo interpretar la hora ingresada. Se uso fecha/hora "
             "actual: %s\n",
             fecha);
}

/* Guarda el partido y su pago juntos. Devuelve el id, o 0 si no se guardo. */
static long long guardar_partido_nuevo(const DatosPartido *datos, const char *fecha)
{
    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK)
    {
        ui_error("No se pudo guardar el partido: %s\n", sqlite3_errmsg(db));
        return 0;
    }
    /* El id se calcula dentro de la transaccion para que nadie mas tome el
     * mismo valor entre la consulta y el INSERT. */
    long long id = partido_siguiente_id();
    insertar_partido(id, datos, fecha);

    /* Con el disco lleno o sin memoria SQLite deshace la transaccion sola: el pago
     * no puede quedar guardado sin su partido. */
    if (datos->precio > 0 && !sqlite3_get_autocommit(db) && existe_id("partido", (int)id))
    {
        crear_transaccion_partido(id, datos->precio);
    }
    if (sqlite3_get_autocommit(db) ||
            sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK)
    {
        ui_error("No se pudo guardar el partido.\n");
        if (!sqlite3_get_autocommit(db))
        {
            sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
        }
        return 0;
    }
    return id;
}

void crear_partido(void)
{
    // Activar IA antes de crear partido
    activar_ia_antes_partido();

    if (!verificar_prerrequisitos_partido())
    {
        return;
    }

    int modalidad = seleccionar_modalidad_partido();
    if (modalidad == 0)
    {
        return;
    }

    DatosPartido datos;
    if (!recopilar_datos_modalidad(modalidad, &datos))
    {
        return;
    }

    char fecha[32];
    solicitar_fecha_hora_partido(fecha, sizeof(fecha));
    completar_dia_partido(&datos, fecha, sizeof(fecha));

    printf("Franja horaria calculada automaticamente: %s\n", dia_to_text(datos.dia));

    long long id = guardar_partido_nuevo(&datos, fecha);
    if (id == 0)
    {
        return;
    }

    /* existe_id confirma que el INSERT se guardo antes de encolar el clima. */
    if (settings_get()->mode != MODE_SIMPLE &&
            clima_diferido_cancha_tiene_coordenadas(datos.cancha_id) &&
            existe_id("partido", (int)id))
    {
        encolar_clima_partido_creado(id);
    }
}

/* Motivo del ultimo borrado fallido: se guarda antes del ROLLBACK, que pisa
 * el mensaje de sqlite3_errmsg con "not an error". */
static char g_error_eliminar[256];

static void anotar_error_eliminar(const char *motivo)
{
    if (!g_error_eliminar[0])
    {
        snprintf(g_error_eliminar, sizeof(g_error_eliminar), "%s", motivo);
    }
}

static int monto_transaccion_partido(long long transaccion_id)
{
    sqlite3_stmt *stmt;
    int monto = 0;
    if (preparar_stmt("SELECT monto FROM financiamiento WHERE id = ?", &stmt))
    {
        sqlite3_bind_int64(stmt, 1, transaccion_id);
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            monto = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    return monto;
}

void eliminar_partido(void)
{
    print_header("ELIMINAR PARTIDO");

    if (!hay_registros("partido"))
    {
        mostrar_no_hay_registros("partidos");
        pause_console();
        return;
    }

    listar_partidos();
    printf("\n");

    int id = input_int("ID Partido a Eliminar (0 para cancelar): ");

    if (id == 0)
    {
        return;
    }

    if (!existe_id("partido", id))
    {
        printf("El Partido no Existe\n");
        pause_console();
        return;
    }

    if (!confirmar("Seguro que desea eliminar este partido?"))
    {
        return;
    }

    /* El gasto de la cancha queda en Finanzas salvo que el usuario diga que no. */
    int borrar_gasto = 0;
    long long transaccion_id = partido_buscar_transaccion(id);
    if (transaccion_id > 0)
    {
        char pregunta[128];
        snprintf(pregunta, sizeof(pregunta),
                 "Tambien desea borrar el gasto de $%s asociado en Finanzas?",
                 formato_monto(monto_transaccion_partido(transaccion_id)));
        borrar_gasto = confirmar(pregunta);
    }

    /* Borra el partido y limpia sus filas dependientes en una transaccion.
     * Los IDs de los demas partidos no cambian. */
    if (!partido_eliminar_con_transaccion(id, borrar_gasto))
    {
        ui_error("No se pudo eliminar el partido: %s\n",
                 g_error_eliminar[0] ? g_error_eliminar : "error desconocido");
        pause_console();
        return;
    }

    mostrar_alerta_operacion("Partido", "Eliminado", NULL);
}

/* @p tabla: a la que apunta el campo, para validar el ID; NULL si es un numero suelto. */
static void buscar_partidos_generico(const char *header, const char *campo, const char *prompt,
                                     void (*mostrar_lista)(void), const char *tabla)
{
    print_header(header);

    if (mostrar_lista)
    {
        mostrar_lista();
    }

    int valor = input_int(prompt);

    if (tabla && !existe_id(tabla, valor))
    {
        ui_error("El ID de %s no existe.\n", tabla);
        pause_console();
        return;
    }

    char sql[1900];
    snprintf(sql, sizeof(sql), PARTIDO_SELECT_COLUMNS " WHERE p.%s = ?", campo);

    sqlite3_stmt *stmt;
    if (!preparar_stmt(sql, &stmt))
    {
        pause_console();
        return;
    }
    sqlite3_bind_int(stmt, 1, valor);

    int hay = mostrar_partidos_desde_stmt(stmt);

    if (!hay)
    {
        printf("No se encontraron partidos con ese criterio.\n");
    }

    sqlite3_finalize(stmt);
    pause_console();
}

static void buscar_por_camiseta(void)
{
    buscar_partidos_generico("BUSCAR PARTIDOS POR CAMISETA", "camiseta_id",
                             "ID de la camiseta: ", &listar_camisetas, "camiseta");
}

static void buscar_por_goles(void)
{
    buscar_partidos_generico("BUSCAR PARTIDOS POR GOLES", "goles", "Numero de goles: ", NULL, NULL);
}

static void buscar_por_asistencias(void)
{
    buscar_partidos_generico("BUSCAR PARTIDOS POR ASISTENCIAS", "asistencias",
                             "Numero de asistencias: ", NULL, NULL);
}

static void buscar_por_cancha(void)
{
    buscar_partidos_generico("BUSCAR PARTIDOS POR CANCHA", "cancha_id",
                             "ID de la cancha: ", &listar_canchas_disponibles, "cancha");
}

static void buscar_por_tag(void)
{
    print_header("BUSCAR PARTIDOS POR TAG");

    char tag[128];
    input_string_extended("Tag a buscar: ", tag, (int)sizeof(tag));
    trim_whitespace(tag);
    if (tag[0] == '\0')
    {
        printf("Debe ingresar un tag.\n");
        pause_console();
        return;
    }

    char patron[160];
    snprintf(patron, sizeof(patron), "%%%s%%", tag);

    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT p.id, can.nombre, fecha_hora, goles, asistencias, c.nombre, "
                       "resultado, rendimiento_general, cansancio, estado_animo, "
                       "comentario_personal, clima, dia, precio, "
                       "IFNULL(p.tipo_partido, 1), IFNULL(p.rival_nombre, ''), "
                       "IFNULL(p.tipo_rival, ''), IFNULL(p.posicion_jugada, ''), "
                       "IFNULL(p.minutos_jugados, 0), IFNULL(p.intensidad, 0), "
                       "IFNULL(p.esfuerzo_percibido, 0), IFNULL(p.condicion_cancha, ''), "
                       "IFNULL(p.arbitraje, ''), IFNULL(p.eventos_clave, ''), "
                       "IFNULL(p.rating_tecnico, 0), IFNULL(p.rating_fisico, 0), "
                       "IFNULL(p.rating_mental, 0), "
                       "IFNULL(p.estado_cancha, 0), IFNULL(p.goles_equipo, -1), "
                       "IFNULL(p.goles_rival, -1), IFNULL(p.formato_partido, ''), "
                       "IFNULL(p.tarjeta, 1), IFNULL(p.goles_en_contra, 0), "
                       "IFNULL(p.dolor_fisico, 0), p.temperatura_c, "
                       "IFNULL(p.arbitraje_score, 0), IFNULL(p.lo_mejor, ''), "
                       "IFNULL(p.que_mejorar, ''), IFNULL(p.tags, ''), "
                       "IFNULL(p.goles_detalle, ''), IFNULL(p.asistencias_detalle, ''), "
                       "p.atajaste_todo_el_partido "
                       "FROM partido p JOIN camiseta c ON p.camiseta_id = c.id "
                       "JOIN cancha can ON p.cancha_id = can.id "
                       "WHERE LOWER(IFNULL(p.tags, '')) LIKE LOWER(?) "
                       "ORDER BY p.fecha_hora ASC",
                       &stmt))
    {
        pause_console();
        return;
    }

    sqlite3_bind_text(stmt, 1, patron, -1, DB_TRANSIENT);
    int hay = mostrar_partidos_desde_stmt(stmt);
    if (!hay)
    {
        printf("No se encontraron partidos para ese tag.\n");
    }

    sqlite3_finalize(stmt);
    pause_console();
}

void buscar_partidos(void)
{
    MenuItem items[] = {{1, "Por Camiseta", &buscar_por_camiseta},
        {2, "Por Goles", &buscar_por_goles},
        {3, "Por Asistencias", &buscar_por_asistencias},
        {4, "Por Cancha", &buscar_por_cancha},
        {5, "Por Tag", &buscar_por_tag},
        {0, "Volver", NULL}
    };

    ejecutar_menu("BUSQUEDA DE PARTIDOS", items, 6);
}

static int procesar_clima_partido_historico(long long partido_id, int cancha_id,
        const char *fecha_hora)
{
    double lat = 0.0;
    double lon = 0.0;
    sqlite3_stmt *s_cancha = NULL;
    if (db_prepare_stmt(&s_cancha, "SELECT latitud, longitud FROM cancha WHERE id = ?"))
    {
        sqlite3_bind_int(s_cancha, 1, cancha_id);
        if (sqlite3_step(s_cancha) == SQLITE_ROW)
        {
            lat = sqlite3_column_double(s_cancha, 0);
            lon = sqlite3_column_double(s_cancha, 1);
        }
        db_stmt_release(s_cancha);
    }
    if (lat == 0.0 && lon == 0.0)
    {
        ui_error("Partido ID %lld: la cancha no tiene coordenadas.\n", partido_id);
        return 0;
    }

    int anio = 0;
    int mes = 0;
    int dia = 0;
    if (!parsear_solo_fecha(fecha_hora, &anio, &mes, &dia))
    {
        ui_error("Partido ID %lld: la fecha no es valida.\n", partido_id);
        return 0;
    }

    OpenMeteoParams omp;
    omp.latitud = lat;
    omp.longitud = lon;
    omp.anio = anio;
    omp.mes = mes;
    omp.dia = dia;
    omp.hora = 12;
    omp.minuto = 0;

    printf("Consultando clima para partido ID %lld (%04d-%02d-%02d)... ", partido_id, anio, mes,
           dia);

    OpenMeteoResult res;
    memset(&res, 0, sizeof(res));
    if (!openmeteo_fetch(&omp, &res))
    {
        ui_error("ERROR: sin conexion a Internet o el servicio Open-Meteo no esta disponible.\n");
        return 0;
    }

    sqlite3_stmt *u = NULL;
    if (!db_prepare_stmt(&u, "UPDATE partido SET temperatura_c=?, "
                         "apparent_temp_c=?, precip_mm=?, wind_kmh=?, "
                         "weather_code=?, clima_json=? WHERE id=?"))
    {
        ui_error("ERROR: no se pudo guardar: %s\n", sqlite3_errmsg(db));
        openmeteo_result_free(&res);
        return 0;
    }

    sqlite3_bind_double(u, 1, res.temp_c);
    sqlite3_bind_double(u, 2, res.apparent_temp_c);
    sqlite3_bind_double(u, 3, res.precip_mm);
    sqlite3_bind_double(u, 4, res.wind_kmh);
    sqlite3_bind_int(u, 5, res.weather_code);
    sqlite3_bind_text(u, 6, res.clima_json, -1, DB_TRANSIENT);
    sqlite3_bind_int64(u, 7, partido_id);
    int ok = sqlite3_step(u) == SQLITE_DONE;
    if (ok)
    {
        printf("OK (%.1f C)\n", res.temp_c);
    }
    else
    {
        ui_error("ERROR: no se pudo guardar: %s\n", sqlite3_errmsg(db));
    }
    db_stmt_release(u);
    openmeteo_result_free(&res);
    return ok;
}

static void mostrar_ids_partidos_sin_clima(void)
{
    sqlite3_stmt *stmt = NULL;
    if (!db_prepare_stmt(&stmt, "SELECT id FROM partido WHERE temperatura_c IS NULL ORDER BY id"))
    {
        ui_error("Error al buscar partidos sin clima: %s\n", sqlite3_errmsg(db));
        return;
    }

    const char *separador = "Partidos sin clima (ID): ";
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        printf("%s%lld", separador, (long long)sqlite3_column_int64(stmt, 0));
        separador = ", ";
    }
    printf("\n");
    db_stmt_release(stmt);
}

void obtener_clima_partidos_historicos(void)
{
    if (settings_get()->mode == MODE_SIMPLE)
    {
        printf("El clima no esta disponible en modo SIMPLE.\n");
        pause_console();
        return;
    }

    sqlite3_stmt *stmt = NULL;
    if (!db_prepare_stmt(&stmt, "SELECT p.id, p.cancha_id, p.fecha_hora "
                         "FROM partido p WHERE p.temperatura_c IS NULL"))
    {
        ui_error("Error al buscar partidos sin clima: %s\n", sqlite3_errmsg(db));
        pause_console();
        return;
    }

    int total = 0;
    int exitoso = 0;

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        long long partido_id = sqlite3_column_int64(stmt, 0);
        int cancha_id = sqlite3_column_int(stmt, 1);
        const char *fecha_hora = (const char *)sqlite3_column_text(stmt, 2);
        total++;
        exitoso += procesar_clima_partido_historico(partido_id, cancha_id, fecha_hora);
    }
    db_stmt_release(stmt);

    if (total == 0)
    {
        printf("No hay partidos historicos sin datos climaticos.\n");
    }
    else
    {
        printf("\nProceso completado: %d/%d partidos actualizados con clima.\n", exitoso, total);
        if (exitoso < total)
        {
            mostrar_ids_partidos_sin_clima();
        }
    }
    pause_console();
}

/* Tabla que guarda partido.id y que hay que limpiar al borrar un partido.
 * "valor_sin_partido" NULL significa que la fila es del partido y se borra;
 * si no, la fila es propia y solo se desvincula escribiendo ese valor, que es
 * el que cada modulo interpreta como "sin partido". */
typedef struct
{
    const char *tabla;
    const char *valor_sin_partido;
} PartidoDependencia;

int partido_tabla_existe(const char *tabla)
{
    sqlite3_stmt *stmt = NULL;
    int existe = 0;
    if (!db_prepare_stmt(&stmt, "SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = ?"))
    {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, tabla, -1, DB_TRANSIENT);
    existe = (sqlite3_step(stmt) == SQLITE_ROW);
    db_stmt_release(stmt);
    return existe;
}

/* Solo se aceptan estas columnas de partido como filtro: se concatenan en el
 * SQL, asi que no puede venir cualquier texto. */
static int partido_columna_filtro_valida(const char *columna)
{
    return columna &&
           (strcmp(columna, "id") == 0 || strcmp(columna, "cancha_id") == 0 ||
            strcmp(columna, "camiseta_id") == 0);
}

int partido_borrar_dependencias_por(const char *columna, long long valor)
{
    /* lesion y bienestar_sesion_mental guardan NULL cuando no hay partido
     * (bind_null al editar, "Partido: N/A" al leer); media usa 0 ("0=ninguno")
     * y equipo usa -1 (DEFAULT -1 del esquema). */
    static const PartidoDependencia dependencias[] =
    {
        {"partido_meta", NULL},
        {"partido_tag", NULL},
        {"carrera_partido_hito", NULL},
        {"quimica_jugador_estadistica", NULL},
        {"lesion", "NULL"},
        {"bienestar_sesion_mental", "NULL"},
        {"media", "0"},
        {"equipo", "-1"}
    };
    const int total = (int)(sizeof(dependencias) / sizeof(dependencias[0]));

    if (!partido_columna_filtro_valida(columna))
    {
        return 0;
    }

    for (int i = 0; i < total; i++)
    {
        const PartidoDependencia *dep = &dependencias[i];
        char sql[384];
        sqlite3_stmt *stmt = NULL;

        /* Favoritos, etiquetas y quimica crean su tabla recien al usarse. */
        if (!partido_tabla_existe(dep->tabla))
        {
            continue;
        }

        if (dep->valor_sin_partido)
        {
            snprintf(sql, sizeof(sql),
                     "UPDATE %s SET partido_id = %s WHERE partido_id IN "
                     "(SELECT id FROM partido WHERE %s = ?)",
                     dep->tabla, dep->valor_sin_partido, columna);
        }
        else
        {
            snprintf(sql, sizeof(sql),
                     "DELETE FROM %s WHERE partido_id IN (SELECT id FROM partido WHERE %s = ?)",
                     dep->tabla, columna);
        }

        if (!db_prepare_stmt(&stmt, sql))
        {
            return 0;
        }
        sqlite3_bind_int64(stmt, 1, valor);
        int ok = sqlite3_step(stmt) == SQLITE_DONE;
        db_stmt_release(stmt);
        if (!ok)
        {
            return 0;
        }
    }
    return 1;
}

int partido_borrar_dependencias(long long partido_id)
{
    return partido_borrar_dependencias_por("id", partido_id);
}

int partido_eliminar_por_id(long long partido_id)
{
    sqlite3_stmt *stmt = NULL;
    int ok = 0;
    int rc = SQLITE_ERROR;

    g_error_eliminar[0] = '\0';
    /* SAVEPOINT en lugar de BEGIN: tambien funciona dentro de una transaccion
     * del llamador. */
    if (sqlite3_exec(db, "SAVEPOINT partido_eliminar", NULL, NULL, NULL) != SQLITE_OK)
    {
        anotar_error_eliminar(sqlite3_errmsg(db));
        return 0;
    }

    if (partido_borrar_dependencias(partido_id) &&
            db_prepare_stmt(&stmt, "DELETE FROM partido WHERE id = ?"))
    {
        sqlite3_bind_int64(stmt, 1, partido_id);
        rc = sqlite3_step(stmt);
        ok = rc == SQLITE_DONE && sqlite3_changes(db) > 0;
        db_stmt_release(stmt);
    }

    if (!ok)
    {
        anotar_error_eliminar(rc == SQLITE_DONE ? "el partido no existe" : sqlite3_errmsg(db));
        sqlite3_exec(db, "ROLLBACK TO partido_eliminar", NULL, NULL, NULL);
    }
    sqlite3_exec(db, "RELEASE partido_eliminar", NULL, NULL, NULL);
    return ok;
}

int partido_eliminar_con_transaccion(long long partido_id, int borrar_gasto)
{
    g_error_eliminar[0] = '\0';
    long long transaccion_id = borrar_gasto ? partido_buscar_transaccion(partido_id) : 0;
    if (transaccion_id < 0 ||
            sqlite3_exec(db, "SAVEPOINT partido_eliminar_gasto", NULL, NULL, NULL) != SQLITE_OK)
    {
        anotar_error_eliminar(transaccion_id < 0 ? "no se pudo buscar el gasto en Finanzas"
                              : sqlite3_errmsg(db));
        return 0;
    }

    int ok = 1;
    if (transaccion_id > 0)
    {
        sqlite3_stmt *stmt = NULL;
        ok = db_prepare_stmt(&stmt, "DELETE FROM financiamiento WHERE id = ?");
        if (ok)
        {
            sqlite3_bind_int64(stmt, 1, transaccion_id);
            ok = sqlite3_step(stmt) == SQLITE_DONE;
            db_stmt_release(stmt);
        }
        if (!ok)
        {
            anotar_error_eliminar(sqlite3_errmsg(db));
        }
    }
    /* Si el partido no se borra, el gasto vuelve con el ROLLBACK. */
    ok = ok && partido_eliminar_por_id(partido_id);

    if (!ok)
    {
        sqlite3_exec(db, "ROLLBACK TO partido_eliminar_gasto", NULL, NULL, NULL);
    }
    sqlite3_exec(db, "RELEASE partido_eliminar_gasto", NULL, NULL, NULL);
    return ok;
}

const char *partido_error_eliminar(void)
{
    return g_error_eliminar[0] ? g_error_eliminar : "error desconocido";
}

/* Cantidad de partidos con @p columna = @p valor que tienen gasto de cancha; -1 ante error. */
static int partido_contar_gastos_por(const char *columna, long long valor)
{
    char sql[96];
    sqlite3_stmt *stmt = NULL;
    if (!partido_columna_filtro_valida(columna))
    {
        return -1;
    }
    snprintf(sql, sizeof(sql), "SELECT id FROM partido WHERE %s = ?", columna);
    if (!db_prepare_stmt(&stmt, sql))
    {
        return -1;
    }
    sqlite3_bind_int64(stmt, 1, valor);

    int total = 0;
    int rc = SQLITE_DONE;
    while (total >= 0)
    {
        rc = sqlite3_step(stmt);
        if (rc != SQLITE_ROW)
        {
            break;
        }
        long long transaccion_id = partido_buscar_transaccion(sqlite3_column_int64(stmt, 0));
        total = transaccion_id < 0 ? -1 : total + (transaccion_id > 0);
    }
    if (total >= 0 && rc != SQLITE_DONE)
    {
        total = -1;
    }
    db_stmt_release(stmt);
    return total;
}

int partido_preguntar_borrar_gastos_por(const char *columna, long long valor)
{
    int con_gasto = partido_contar_gastos_por(columna, valor);
    if (con_gasto <= 0)
    {
        return con_gasto;
    }
    char pregunta[128];
    snprintf(pregunta, sizeof(pregunta),
             "Borrar tambien los gastos de cancha de esos %d partido(s) en Finanzas?", con_gasto);
    return confirmar(pregunta);
}

int partido_eliminar_todos_por(const char *columna, long long valor, int borrar_gasto)
{
    char sql[96];
    g_error_eliminar[0] = '\0';
    if (!partido_columna_filtro_valida(columna))
    {
        anotar_error_eliminar("columna de filtro invalida");
        return 0;
    }

    /* Uno por vuelta: borrar filas mientras se recorre el mismo SELECT no es seguro. */
    snprintf(sql, sizeof(sql), "SELECT id FROM partido WHERE %s = ? LIMIT 1", columna);
    while (1)
    {
        sqlite3_stmt *stmt = NULL;
        if (!db_prepare_stmt(&stmt, sql))
        {
            anotar_error_eliminar(sqlite3_errmsg(db));
            return 0;
        }
        sqlite3_bind_int64(stmt, 1, valor);
        int rc = sqlite3_step(stmt);
        long long partido_id = rc == SQLITE_ROW ? sqlite3_column_int64(stmt, 0) : 0;
        if (rc != SQLITE_ROW && rc != SQLITE_DONE)
        {
            anotar_error_eliminar(sqlite3_errmsg(db));
        }
        db_stmt_release(stmt);
        if (rc != SQLITE_ROW)
        {
            return rc == SQLITE_DONE;
        }
        if (!partido_eliminar_con_transaccion(partido_id, borrar_gasto))
        {
            return 0;
        }
    }
}

long long partido_siguiente_id(void)
{
    sqlite3_stmt *stmt = NULL;
    long long siguiente = 1;

    /* partido_id_secuencia guarda el mayor id que llego a existir (lo actualiza
     * un trigger al borrar), asi que borrar el ultimo partido tampoco libera
     * su id. Si la tabla no existe se usa solo MAX(id). */
    if (db_prepare_stmt(&stmt, "SELECT MAX(COALESCE((SELECT MAX(id) FROM partido), 0),"
                        " COALESCE((SELECT ultimo FROM partido_id_secuencia WHERE id = 1), 0))"
                        " + 1"))
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            siguiente = sqlite3_column_int64(stmt, 0);
        }
        db_stmt_release(stmt);
        return siguiente;
    }

    if (db_prepare_stmt(&stmt, "SELECT COALESCE(MAX(id), 0) + 1 FROM partido"))
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            siguiente = sqlite3_column_int64(stmt, 0);
        }
        db_stmt_release(stmt);
    }
    return siguiente;
}


void menu_partidos(void)
{
    MenuItem items[] = {{1, "Crear", &crear_partido},
        {2, "Listar", &listar_partidos},
        {3, "Modificar", &modificar_partido},
        {4, "Eliminar", &eliminar_partido},
        {5, "Simular con Equipos Guardados", &simular_partido_guardados},
        {6, "Favoritos", &menu_marcar_favorito_partido},
        {7, "Etiquetas (Tags)", &menu_gestion_tags_partido},
        {8, "Obtener Clima Historico", &obtener_clima_partidos_historicos},
        {9, "Ultimo", &menu_ultimo},
        {10, "Buscar", &buscar_partidos},
        {0, "Volver", NULL}
    };

    ejecutar_menu("PARTIDOS", items, 11);
}

int partido_racha_reciente(int *resultados, int maximo)
{
    sqlite3_stmt *stmt;
    int total = 0;

    if (!resultados || maximo <= 0 ||
            !preparar_stmt("SELECT resultado FROM partido WHERE IFNULL(tipo_partido, 0) <> 3 "
                           "AND resultado BETWEEN 1 AND 3 "
                           "ORDER BY fecha_hora DESC, id DESC LIMIT ?",
                           &stmt))
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, maximo);
    while (total < maximo && sqlite3_step(stmt) == SQLITE_ROW)
    {
        resultados[total++] = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return total;
}

#ifdef UNIT_TEST
int partido_test_crear_transaccion(long long partido_id, int precio)
{
    return crear_transaccion_partido(partido_id, precio);
}

int partido_test_pedir_entero_en_rango(int min, int max)
{
    return pedir_entero_en_rango("Valor: ", min, max, "Valor invalido: ");
}

int partido_test_pedir_entero_minimo(int minimo)
{
    return pedir_entero_minimo("Valor: ", minimo, "Valor invalido: ");
}
#endif
