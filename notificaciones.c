#include "notificaciones.h"
#include "menu.h"
#include "db.h"
#include "utils.h"
#include <stdio.h>
#include <time.h>

static int preparar_stmt(const char *sql, sqlite3_stmt **stmt)
{
    return sqlite3_prepare_v2(db, sql, -1, stmt, NULL) == SQLITE_OK;
}

static int agregar_notificacion(const char *tipo, const char *mensaje)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("INSERT INTO notificacion (tipo, mensaje, leida) VALUES (?, ?, 0)", &stmt))
    {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, tipo, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 2, mensaje, -1, DB_TRANSIENT);
    return db_stmt_ejecutar(stmt);
}

static void crear_notificacion(void)
{
    char tipo[64];
    char mensaje[1024];
    input_string("Tipo (lesion/finanza/torneo/cumpleanos/general): ", tipo, sizeof(tipo));
    input_string("Mensaje: ", mensaje, sizeof(mensaje));
    if (agregar_notificacion(tipo, mensaje))
    {
        printf("Notificacion creada.\n");
        app_log_event("NOTIFICACIONES", "Notificacion manual creada");
    }
    pause_console();
}

static void listar_todas(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT id, tipo, mensaje, leida, fecha FROM notificacion ORDER BY id DESC LIMIT 50", &stmt))
    {
        mostrar_no_hay_registros("notificaciones");
        return;
    }

    mostrar_pantalla("TODAS LAS NOTIFICACIONES");
    int count = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        count++;
        printf("  %d. [%s] %s\n",
               sqlite3_column_int(stmt, 0),
               sqlite3_column_text(stmt, 1),
               sqlite3_column_int(stmt, 3) ? "LEIDA" : "NO LEIDA");
        printf("     %s\n", sqlite3_column_text(stmt, 2));
        printf("     Fecha: %s\n", sqlite3_column_text(stmt, 4));
        printf("     ------------------------------\n");
    }
    sqlite3_finalize(stmt);
    if (count == 0)
    {
        mostrar_no_hay_registros("notificaciones");
    }
    pause_console();
}

static void listar_no_leidas(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT id, tipo, mensaje, fecha FROM notificacion WHERE leida = 0 ORDER BY id DESC", &stmt))
    {
        mostrar_no_hay_registros("notificaciones no leidas");
        return;
    }

    mostrar_pantalla("NOTIFICACIONES NO LEIDAS");
    int count = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        count++;
        printf("  %d. [%s] %s\n",
               sqlite3_column_int(stmt, 0),
               sqlite3_column_text(stmt, 1),
               sqlite3_column_text(stmt, 2));
        printf("     Fecha: %s\n", sqlite3_column_text(stmt, 3));
        printf("     ------------------------------\n");
    }
    sqlite3_finalize(stmt);
    if (count == 0)
    {
        mostrar_no_hay_registros("notificaciones no leidas");
    }
    pause_console();
}

static int cambiar_por_id(const char *sql, int id)
{
    if (!db_ejecutar_por_id(sql, id))
    {
        return 0;
    }
    if (sqlite3_changes(db) == 0)
    {
        ui_error("No existe una notificacion con ese ID.\n");
        return 0;
    }
    return 1;
}

static void marcar_leida(void)
{
    int id = input_int("ID de la notificacion: ");
    if (cambiar_por_id("UPDATE notificacion SET leida = 1 WHERE id = ?", id))
    {
        printf("Notificacion marcada como leida.\n");
    }
}

static void marcar_todas_leidas(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("UPDATE notificacion SET leida = 1 WHERE leida = 0", &stmt))
    {
        return;
    }
    if (db_stmt_ejecutar(stmt))
    {
        printf("Todas las notificaciones marcadas como leidas.\n");
    }
}

static void eliminar_notificacion(void)
{
    int id = input_int("ID de la notificacion a eliminar: ");
    if (cambiar_por_id("DELETE FROM notificacion WHERE id = ?", id))
    {
        printf("Notificacion eliminada.\n");
    }
}

static void alertas_lesiones(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT jugador, descripcion, fecha FROM lesion "
                       "WHERE " SQL_FECHA_ORD("fecha") " >= date('now', 'localtime', '-7 days') "
                       "ORDER BY " SQL_FECHA_ORD("fecha") " DESC", &stmt))
    {
        mostrar_no_hay_registros("alertas de lesiones recientes");
        return;
    }

    mostrar_pantalla("ALERTAS DE LESIONES (ultimos 7 dias)");
    int count = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        count++;
        printf("  %s: %s (%s)\n",
               sqlite3_column_text(stmt, 0) ? (const char*)sqlite3_column_text(stmt, 0) : "?",
               sqlite3_column_text(stmt, 1),
               sqlite3_column_text(stmt, 2));
    }
    sqlite3_finalize(stmt);
    if (count == 0)
    {
        mostrar_no_hay_registros("lesiones recientes");
    }
    pause_console();
}

static void alertas_financieras(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT id, monto, tipo, descripcion, fecha "
                       "FROM financiamiento ORDER BY id DESC LIMIT 10", &stmt))
    {
        mostrar_no_hay_registros("movimientos financieros");
        return;
    }

    mostrar_pantalla("ALERTAS FINANCIERAS (ultimos movimientos)");
    int count = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        count++;
        printf("  %d. %s $%.2f - %s (%s)\n",
               sqlite3_column_int(stmt, 0),
               sqlite3_column_text(stmt, 2),
               sqlite3_column_double(stmt, 1),
               sqlite3_column_text(stmt, 3),
               sqlite3_column_text(stmt, 4));
    }
    sqlite3_finalize(stmt);
    if (count == 0)
    {
        mostrar_no_hay_registros("movimientos financieros");
    }
    pause_console();
}

static void torneos_por_vencer(void)
{
    sqlite3_stmt *stmt;
    /* El torneo no guarda fecha de fin: vence con la temporada a la que esta asociado. */
    if (!preparar_stmt("SELECT t.nombre, MAX(substr(s.fecha_fin, 1, 10)) AS fin FROM torneo t "
                       "JOIN torneo_temporada tt ON tt.torneo_id = t.id "
                       "JOIN temporada s ON s.id = tt.temporada_id GROUP BY t.id "
                       "HAVING fin BETWEEN date('now', 'localtime') "
                       "AND date('now', 'localtime', '+30 days') ORDER BY fin", &stmt))
    {
        mostrar_no_hay_registros("torneos por vencer");
        return;
    }

    mostrar_pantalla("TORNEOS POR VENCER (proximos 30 dias)");
    int count = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        count++;
        printf("  %s - Vence: %s\n",
               sqlite3_column_text(stmt, 0),
               sqlite3_column_text(stmt, 1));
    }
    sqlite3_finalize(stmt);
    if (count == 0)
    {
        mostrar_no_hay_registros("torneos por vencer");
    }
    pause_console();
}

int notificaciones_estado_cumpleanos(const char *fecha, int mes_actual, int dia_actual,
                                     char *estado, size_t tam)
{
    int anio;
    int mes;
    int dia;
#ifdef _WIN32
    if (sscanf_s(fecha, "%d-%d-%d", &anio, &mes, &dia) != 3 || mes != mes_actual)
#else
    if (sscanf(fecha, "%d-%d-%d", &anio, &mes, &dia) != 3 || mes != mes_actual)
#endif
    {
        return 0;
    }
    int dias = dia - dia_actual;
    if (dias == 0)
    {
        snprintf(estado, tam, "HOY!");
    }
    else if (dias > 0)
    {
        snprintf(estado, tam, "En %d dia%s", dias, dias == 1 ? "" : "s");
    }
    else
    {
        snprintf(estado, tam, "Pasado");
    }
    return 1;
}

static void cumpleanos_jugadores(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT nombre, fecha_nacimiento FROM jugador "
                       "WHERE fecha_nacimiento IS NOT NULL AND fecha_nacimiento != ''", &stmt))
    {
        mostrar_no_hay_registros("jugadores con fecha de nacimiento");
        return;
    }

    mostrar_pantalla("CUMPLEANOS DE JUGADORES");

    time_t t = time(NULL);
    struct tm tm_struct;
    localtime_s(&tm_struct, &t);
    int mes_actual = tm_struct.tm_mon + 1;
    int dia_actual = tm_struct.tm_mday;

    int count = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *fnac = (const char*)sqlite3_column_text(stmt, 1);
        if (!fnac)
        {
            continue;
        }
        char estado[32];
        if (notificaciones_estado_cumpleanos(fnac, mes_actual, dia_actual, estado, sizeof(estado)))
        {
            count++;
            printf("  %s: %s (%s)\n",
                   sqlite3_column_text(stmt, 0), fnac, estado);
        }
    }
    sqlite3_finalize(stmt);
    if (count == 0)
    {
        printf("  No hay cumpleanos este mes.\n");
    }
    pause_console();
}

void menu_notificaciones(void)
{
    MenuItem items[] =
    {
        {1, "Todas las Notificaciones", &listar_todas},
        {2, "No Leidas", &listar_no_leidas},
        {3, "Crear Notificacion", &crear_notificacion},
        {4, "Marcar como Leida", &marcar_leida},
        {5, "Marcar Todas como Leidas", &marcar_todas_leidas},
        {6, "Eliminar Notificacion", &eliminar_notificacion},
        {7, "Alertas de Lesiones", &alertas_lesiones},
        {8, "Alertas Financieras", &alertas_financieras},
        {9, "Torneos por Vencer", &torneos_por_vencer},
        {10, "Cumpleanos de Jugadores", &cumpleanos_jugadores},
        {0, "Volver", NULL}
    };
    ejecutar_menu("NOTIFICACIONES", items, 11);
}
