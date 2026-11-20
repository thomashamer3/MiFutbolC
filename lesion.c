#include "lesion.h"
#include "camiseta.h"
#include "db.h"
#include "estadisticas_lesiones.h"
#include "menu.h"
#include "partido.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int current_lesion_id;

static int preparar_stmt(const char *sql, sqlite3_stmt **stmt)
{
    return db_prepare_stmt(stmt, sql);
}

static const char *estado_por_opcion(int opcion)
{
    switch (opcion)
    {
    case 1:
        return "ACTIVA";
    case 2:
        return "EN TRATAMIENTO";
    case 3:
        return "MEJORANDO";
    case 4:
        return "RECUPERADO";
    case 5:
        return "RECAIDA";
    default:
        return NULL;
    }
}

static int preparar_o_informar(const char *sql, sqlite3_stmt **stmt)
{
    if (preparar_stmt(sql, stmt))
    {
        return 1;
    }
    printf("No se pudo guardar el cambio: %s\n", sqlite3_errmsg(db));
    pause_console();
    return 0;
}

/* Ejecuta un UPDATE/DELETE por id ya enlazado; si falla, informa el motivo y pausa. */
static int ejecutar_y_finalizar(sqlite3_stmt *stmt)
{
    int rc = sqlite3_step(stmt);
    int ok = rc == SQLITE_DONE && sqlite3_changes(db) > 0;
    if (!ok)
    {
        printf("No se pudo guardar el cambio: %s\n",
               rc == SQLITE_DONE ? "la lesion no existe" : sqlite3_errmsg(db));
        pause_console();
    }
    sqlite3_finalize(stmt);
    return ok;
}

static int ejecutar_update_texto(const char *sql, const char *valor, int id)
{
    sqlite3_stmt *stmt;
    if (!preparar_o_informar(sql, &stmt))
    {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, valor, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 2, id);
    return ejecutar_y_finalizar(stmt);
}

static int ejecutar_update_int(const char *sql, int valor, int id)
{
    sqlite3_stmt *stmt;
    if (!preparar_o_informar(sql, &stmt))
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, valor);
    sqlite3_bind_int(stmt, 2, id);
    return ejecutar_y_finalizar(stmt);
}

static void solicitar_texto_no_vacio(const char *prompt, char *buffer, int size)
{
    while (1)
    {
        input_string(prompt, buffer, size);
        if (safe_strnlen(buffer, (size_t)size) > 0 || feof(stdin))
        {
            return;
        }
        printf("El campo no puede estar vacio.\n");
    }
}

static const char *solicitar_estado_lesion(const char *prompt)
{
    while (1)
    {
        int opcion_estado = input_int(prompt);
        const char *estado_sel = estado_por_opcion(opcion_estado);
        if (estado_sel)
        {
            return estado_sel;
        }
        if (opcion_estado == -1 && feof(stdin))
        {
            return NULL;
        }
        printf("Opcion invalida. Intente nuevamente.\n");
    }
}

static int solicitar_partido_id(int permitir_omitir)
{
    listar_partidos();

    const char *mensaje = permitir_omitir ? "\nID del Partido (0 para omitir): "
                          : "\nNuevo ID del Partido (0 para quitar asociacion): ";

    int partido_id;
    int partido_valido = 0;

    while (!partido_valido)
    {
        partido_id = input_int(mensaje);

        if (partido_id == 0)
        {
            return 0;
        }
        /* -1 y no 0: 0 quitaria la asociacion que el usuario no pidio cambiar. */
        if (partido_id == -1 && feof(stdin))
        {
            return -1;
        }

        if (existe_id("partido", partido_id))
        {
            partido_valido = 1;
        }
        else
        {
            printf("El partido no existe. Intente nuevamente.\n");
        }
    }

    return partido_id;
}

void crear_lesion(void)
{
    clear_screen();
    char tipo[100];
    char descripcion[200];
    char fecha[20];
    char estado[50];
    int camiseta_id;
    int partido_id = 0;

    solicitar_texto_no_vacio("Tipo de lesion: ", tipo, sizeof(tipo));
    solicitar_texto_no_vacio("Descripcion: ", descripcion, sizeof(descripcion));
    while (1)
    {
        listar_camisetas();
        camiseta_id = input_int("ID de la Camiseta Asociada: ");
        if (existe_id("camiseta", camiseta_id))
        {
            break;
        }
        if (camiseta_id == -1 && feof(stdin))
        {
            return;
        }
        printf("La camiseta no existe. Intente nuevamente.\n");
    }

    // Asociar a un partido (opcional)
    printf("\nDesea asociar esta lesion a un partido? (S/N): ");
    char respuesta[10];
    input_string("", respuesta, sizeof(respuesta));
    if (respuesta[0] == 'S' || respuesta[0] == 's')
    {
        partido_id = solicitar_partido_id(1);
    }

    // Mostrar opciones de estado
    printf("\nEstados disponibles:\n");
    printf("1. ACTIVA - Lesion reciente, jugador NO apto\n");
    printf("2. EN TRATAMIENTO - Esta en rehabilitacion\n");
    printf("3. MEJORANDO - Evolucion positiva\n");
    printf("4. RECUPERADO - Alta medica\n");
    printf("5. RECAIDA - Vuelve la lesion\n");

    const char *estado_sel = solicitar_estado_lesion("Seleccione estado inicial (1-5): ");
    if (!estado_sel || feof(stdin))
    {
        return;
    }
    strcpy_s(estado, sizeof(estado), estado_sel);

    get_datetime(fecha, sizeof(fecha));

    char *jugador = get_user_name();
    if (!jugador)
    {
        jugador = "Usuario Desconocido";
    }

    long long id = obtener_siguiente_id("lesion");

    sqlite3_stmt *stmt;
    if (!preparar_stmt("INSERT INTO lesion(id, jugador, tipo, descripcion, fecha, camiseta_id, "
                       "estado, partido_id) VALUES(?,?,?,?,?,?,?,?)",
                       &stmt))
    {
        if (strcmp(jugador, "Usuario Desconocido") != 0)
        {
            free(jugador);
        }
        return;
    }
    sqlite3_bind_int64(stmt, 1, id);
    sqlite3_bind_text(stmt, 2, jugador, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 3, tipo, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 4, descripcion, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 5, fecha, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 6, camiseta_id);
    sqlite3_bind_text(stmt, 7, estado, -1, DB_TRANSIENT);
    if (partido_id > 0)
    {
        sqlite3_bind_int(stmt, 8, partido_id);
    }
    else
    {
        sqlite3_bind_null(stmt, 8);
    }
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (strcmp(jugador, "Usuario Desconocido") != 0)
    {
        free(jugador);
    }

    char info[200];
    snprintf(info, sizeof(info), "Estado: %s%s", estado,
             partido_id > 0 ? " - Asociada a partido" : "");
    mostrar_alerta_operacion("Lesión", "Creada", info);
}

static void render_lesion_fila(sqlite3_stmt *stmt, void *ctx)
{
    (void)ctx;

    const char *estado = (const char *)sqlite3_column_text(stmt, 6);
    const char *estado_display = estado ? estado : "ACTIVA";
    const char *camiseta_nombre = (const char *)sqlite3_column_text(stmt, 8);
    const char *cancha_nombre = (const char *)sqlite3_column_text(stmt, 10);
    const char *camiseta_display = camiseta_nombre ? camiseta_nombre : "Sin camiseta";
    const char *cancha_display = cancha_nombre ? cancha_nombre : "Sin cancha";
    char fecha_con_dia[48];
    format_date_with_weekday_for_display((const char *)sqlite3_column_text(stmt, 4),
                                         fecha_con_dia, sizeof(fecha_con_dia));

    ui_printf_centered_line("ID: %d", sqlite3_column_int(stmt, 0));
    ui_printf_centered_line("Jugador: %s", sqlite3_column_text(stmt, 1));
    ui_printf_centered_line("Tipo: %s", sqlite3_column_text(stmt, 2));
    ui_printf_centered_line("Descripcion: %s", sqlite3_column_text(stmt, 3));
    ui_printf_centered_line("Fecha: %s", fecha_con_dia);
    ui_printf_centered_line("Camiseta: %s", camiseta_display);
    ui_printf_centered_line("Estado: %s", estado_display);
    ui_printf_centered_line("Cancha: %s", cancha_display);
    ui_printf_centered_line("----------------------------------------");
}

void listar_lesiones(void)
{
    int filas = listado_paginado(
                    "LISTADO DE LESIONES",
                    "SELECT COUNT(*) FROM lesion;",
                    "SELECT l.id, l.jugador, l.tipo, l.descripcion, l.fecha, l.camiseta_id, "
                    "l.estado, l.partido_id, "
                    "c.nombre, p.fecha_hora, can.nombre "
                    "FROM lesion l "
                    "LEFT JOIN camiseta c ON l.camiseta_id = c.id "
                    "LEFT JOIN partido p ON l.partido_id = p.id "
                    "LEFT JOIN cancha can ON p.cancha_id = can.id "
                    "ORDER BY l.id ASC LIMIT ? OFFSET ?",
                    render_lesion_fila, NULL);

    if (filas == 0)
    {
        mostrar_no_hay_registros("lesiones");
    }

    pause_console();
}

static void modificar_tipo_lesion(void)
{
    char tipo[100];
    solicitar_texto_no_vacio("Nuevo tipo de lesion: ", tipo, sizeof(tipo));
    if (tipo[0] == '\0')
    {
        return;
    }
    if (!ejecutar_update_texto("UPDATE lesion SET tipo=? WHERE id=?", tipo, current_lesion_id))
    {
        return;
    }
    mostrar_alerta_operacion("Lesión", "Tipo Modificado", NULL);
}

static void modificar_descripcion_lesion(void)
{
    char descripcion[200];
    solicitar_texto_no_vacio("Nueva descripcion: ", descripcion, sizeof(descripcion));
    if (descripcion[0] == '\0')
    {
        return;
    }
    if (!ejecutar_update_texto("UPDATE lesion SET descripcion=? WHERE id=?", descripcion,
                               current_lesion_id))
    {
        return;
    }
    mostrar_alerta_operacion("Lesión", "Descripción Modificada", NULL);
}

static void modificar_fecha_lesion(void)
{
    char fecha[20];
    input_date("Nueva fecha (DD/MM/AAAA HH:MM, Enter=ahora): ", fecha, sizeof(fecha));
    if (fecha[0] == '\0')
    {
        return;
    }
    if (!ejecutar_update_texto("UPDATE lesion SET fecha=? WHERE id=?", fecha, current_lesion_id))
    {
        return;
    }
    mostrar_alerta_operacion("Lesión", "Fecha Modificada", NULL);
}

static void modificar_camiseta_lesion(void)
{
    listar_camisetas();
    int camiseta_id = 0;
    while (1)
    {
        camiseta_id = input_int("Nuevo ID de la Camiseta Asociada (0 para cancelar): ");
        if (camiseta_id == 0 || (camiseta_id == -1 && feof(stdin)))
        {
            return;
        }
        if (existe_id("camiseta", camiseta_id))
        {
            break;
        }
        printf("La camiseta no existe. Intente nuevamente.\n");
    }
    if (!ejecutar_update_int("UPDATE lesion SET camiseta_id=? WHERE id=?", camiseta_id,
                             current_lesion_id))
    {
        return;
    }
    mostrar_alerta_operacion("Lesión", "Camiseta Modificada", NULL);
}

static void modificar_estado_lesion(void)
{
    printf("\nEstados disponibles:\n");
    printf("1. ACTIVA - Lesion reciente, jugador NO apto\n");
    printf("2. EN TRATAMIENTO - Esta en Rehabilitacion\n");
    printf("3. MEJORANDO - Evolucion Positiva\n");
    printf("4. RECUPERADO - Alta Medica\n");
    printf("5. RECAIDA - Vuelve la Lesion\n");

    const char *estado = solicitar_estado_lesion("Seleccione nuevo estado (1-5): ");
    if (!estado)
    {
        return;
    }

    if (!ejecutar_update_texto("UPDATE lesion SET estado=? WHERE id=?", estado, current_lesion_id))
    {
        return;
    }
    char info[100];
    snprintf(info, sizeof(info), "%s", estado);
    mostrar_alerta_operacion("Lesión", "Estado Modificado", info);
}

static void modificar_partido_lesion(void)
{
    printf("\nDesea asociar esta lesion a un partido? (S/N): ");
    char respuesta[10];
    input_string("", respuesta, sizeof(respuesta));
    if (respuesta[0] == '\0' && feof(stdin))
    {
        return;
    }

    int partido_id = 0;

    if (respuesta[0] == 'S' || respuesta[0] == 's')
    {
        partido_id = solicitar_partido_id(0);
    }
    if (partido_id < 0)
    {
        return;
    }

    sqlite3_stmt *stmt;
    if (!preparar_o_informar("UPDATE lesion SET partido_id=? WHERE id=?", &stmt))
    {
        return;
    }

    if (partido_id > 0)
    {
        sqlite3_bind_int(stmt, 1, partido_id);
    }
    else
    {
        sqlite3_bind_null(stmt, 1);
    }
    sqlite3_bind_int(stmt, 2, current_lesion_id);
    if (!ejecutar_y_finalizar(stmt))
    {
        return;
    }

    if (partido_id > 0)
    {
        char info[100];
        snprintf(info, sizeof(info), "Asociada a partido ID: %d", partido_id);
        mostrar_alerta_operacion("Lesión", "Partido Modificado", info);
    }
    else
    {
        mostrar_alerta_operacion("Lesión", "Asociación con Partido Eliminada", NULL);
    }
}

static void modificar_todo_lesion(void)
{
    char tipo[100];
    char descripcion[200];
    char fecha[20];
    char estado[50];
    int camiseta_id;

    solicitar_texto_no_vacio("Nuevo tipo de lesion: ", tipo, sizeof(tipo));
    solicitar_texto_no_vacio("Nueva descripcion: ", descripcion, sizeof(descripcion));
    input_date("Nueva fecha (DD/MM/AAAA HH:MM, Enter=ahora): ", fecha, sizeof(fecha));
    while (1)
    {
        camiseta_id = input_int("Nuevo ID de la Camiseta Asociada: ");
        if (existe_id("camiseta", camiseta_id))
        {
            break;
        }
        if (camiseta_id == -1 && feof(stdin))
        {
            return;
        }
        printf("La camiseta no existe. Intente nuevamente.\n");
    }

    // Mostrar opciones de estado
    printf("\nEstados disponibles:\n");
    printf("1. ACTIVA - Lesion reciente, jugador NO apto\n");
    printf("2. EN_TRATAMIENTO - Esta en rehabilitacion\n");
    printf("3. MEJORANDO - Evolucion positiva\n");
    printf("4. RECUPERADO - Alta medica\n");
    printf("5. RECAiDA - Vuelve la lesion\n");

    const char *estado_sel = solicitar_estado_lesion("Seleccione estado (1-5): ");
    if (!estado_sel || feof(stdin))
    {
        return;
    }
    strcpy_s(estado, sizeof(estado), estado_sel);

    sqlite3_stmt *stmt;
    if (!preparar_o_informar(
                "UPDATE lesion SET tipo=?, descripcion=?, fecha=?, camiseta_id=?, estado=? WHERE id=?",
                &stmt))
    {
        return;
    }
    sqlite3_bind_text(stmt, 1, tipo, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 2, descripcion, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 3, fecha, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 4, camiseta_id);
    sqlite3_bind_text(stmt, 5, estado, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 6, current_lesion_id);
    if (!ejecutar_y_finalizar(stmt))
    {
        return;
    }
    mostrar_alerta_operacion("Lesión", "Modificada", NULL);
}

void modificar_lesion(void)
{
    mostrar_pantalla("MODIFICAR LESION");

    if (!hay_registros("lesion"))
    {
        mostrar_no_hay_registros("lesion");
        pause_console();
        return;
    }

    printf("Lesiones disponibles:\n\n");
    listar_lesiones();

    int id = input_int("\nID Lesion a Modificar (0 para cancelar): ");

    if (id == 0)
    {
        return;
    }

    if (!existe_id("lesion", id))
    {
        mostrar_no_existe("lesion");
        pause_console();
        return;
    }

    current_lesion_id = id;

    MenuItem items[] = {{1, "Tipo", &modificar_tipo_lesion},
        {2, "Descripcion", &modificar_descripcion_lesion},
        {3, "Fecha", &modificar_fecha_lesion},
        {4, "Camiseta", &modificar_camiseta_lesion},
        {5, "Estado", &modificar_estado_lesion},
        {6, "Partido", &modificar_partido_lesion},
        {7, "Modificar Todo", &modificar_todo_lesion},
        {0, "Volver", NULL}
    };

    ejecutar_menu("MODIFICAR LESION", items, 8);
}

void eliminar_lesion(void)
{
    mostrar_pantalla("ELIMINAR LESION");

    if (!hay_registros("lesion"))
    {
        mostrar_no_hay_registros("lesiones");
        pause_console();
        return;
    }

    printf("Lesiones disponibles:\n\n");
    listar_lesiones();

    int id = input_int("\nID a eliminar (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }

    if (!existe_id("lesion", id))
    {
        mostrar_no_existe("lesion");
        pause_console();
        return;
    }

    if (!confirmar("Seguro que desea eliminar esta lesion?"))
    {
        return;
    }

    sqlite3_stmt *stmt;
    if (!preparar_o_informar("DELETE FROM lesion WHERE id=?", &stmt))
    {
        return;
    }

    sqlite3_bind_int(stmt, 1, id);
    if (!ejecutar_y_finalizar(stmt))
    {
        return;
    }

    mostrar_alerta_operacion("Lesión", "Eliminada", NULL);
}

static int calcular_diferencia_dias(const char *fecha1, const char *fecha2)
{
    // Para simplificar, usaremos una conversion basica
    // En un sistema real, se deberia usar una libreria de fechas mas robusta

    int dia1;
    int mes1;
    int ano1;
    int hora1;
    int min1;
    int dia2;
    int mes2;
    int ano2;
    int hora2;
    int min2;

    // Parsear fecha1 (formato esperado: "DD/MM/YYYY HH:MM" o similar)
#if defined(_WIN32) && defined(_MSC_VER)
    sscanf_s(fecha1, "%d/%d/%d %d:%d", &dia1, &mes1, &ano1, &hora1, &min1);
#else
    sscanf(fecha1, "%d/%d/%d %d:%d", &dia1, &mes1, &ano1, &hora1, &min1);
#endif

    // Parsear fecha2
#if defined(_WIN32) && defined(_MSC_VER)
    sscanf_s(fecha2, "%d/%d/%d %d:%d", &dia2, &mes2, &ano2, &hora2, &min2);
#else
    sscanf(fecha2, "%d/%d/%d %d:%d", &dia2, &mes2, &ano2, &hora2, &min2);
#endif

    // Convertir a dias desde una fecha base (simplificacion)
    int dias1 = (ano1 * 365) + (mes1 * 30) + dia1;
    int dias2 = (ano2 * 365) + (mes2 * 30) + dia2;

    return dias2 - dias1;
}

void mostrar_diferencias_lesiones(void)
{
    clear_screen();
    print_header("DIFERENCIAS ENTRE LESIONES");

    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT id, fecha, tipo FROM lesion ORDER BY fecha ASC", &stmt))
    {
        pause_console();
        return;
    }

    char fecha_anterior[50] = "";
    int primera_lesion = 1;

    printf("Diferencias de dias entre lesiones consecutivas:\n\n");

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int id = sqlite3_column_int(stmt, 0);
        const char *fecha_actual = (const char *)sqlite3_column_text(stmt, 1);
        const char *tipo = (const char *)sqlite3_column_text(stmt, 2);

        if (!primera_lesion)
        {
            int dias_diferencia = calcular_diferencia_dias(fecha_anterior, fecha_actual);
            printf("Lesion ID %d (%s) - %d dias despues\n", id, tipo, dias_diferencia);
        }
        else
        {
            printf("Lesion ID %d (%s) - Primera lesion\n", id, tipo);
            primera_lesion = 0;
        }

        strcpy_s(fecha_anterior, sizeof(fecha_anterior), fecha_actual);
    }

    sqlite3_finalize(stmt);

    if (primera_lesion)
    {
        printf("No hay lesiones registradas.\n");
    }

    pause_console();
}

void actualizar_estados_lesiones(void)
{
    mostrar_pantalla("ACTUALIZAR ESTADOS DE LESIONES");

    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT id, tipo, descripcion, fecha, estado FROM lesion WHERE estado != "
                       "'RECUPERADO' ORDER BY fecha DESC",
                       &stmt))
    {
        pause_console();
        return;
    }

    int lesiones_activas = 0;

    printf("Lesiones que pueden requerir Actualizacion de estado:\n\n");

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int id = sqlite3_column_int(stmt, 0);
        const char *tipo = (const char *)sqlite3_column_text(stmt, 1);
        const char *descripcion = (const char *)sqlite3_column_text(stmt, 2);
        const char *fecha = (const char *)sqlite3_column_text(stmt, 3);
        const char *estado = (const char *)sqlite3_column_text(stmt, 4);

        printf("ID: %d | Tipo: %s | Estado actual: %s | Fecha: %s\n", id, tipo, estado, fecha);
        printf("  Descripcion: %s\n\n", descripcion);
        lesiones_activas++;
    }

    sqlite3_finalize(stmt);

    if (lesiones_activas == 0)
    {
        mostrar_no_hay_registros("lesiones activas");
        pause_console();
        return;
    }

    if (confirmar("Desea actualizar el estado de alguna Lesion?"))
    {
        listar_lesiones();
        int id_lesion = input_int("Ingrese el ID de la lesion a actualizar (0 para cancelar): ");

        if (id_lesion == 0)
        {
            return;
        }

        if (!existe_id("lesion", id_lesion))
        {
            mostrar_no_existe("lesion");
            pause_console();
            return;
        }

        current_lesion_id = id_lesion;
        modificar_estado_lesion();
    }

    pause_console();
}

void menu_lesiones(void)
{
    MenuItem items[] = {{1, "Crear", &crear_lesion},
        {2, "Listar", &listar_lesiones},
        {3, "Modificar", &modificar_lesion},
        {4, "Eliminar", &eliminar_lesion},
        {5, "Estadisticas", &mostrar_estadisticas_lesiones},
        {6, "Diferencias entre Lesiones", &mostrar_diferencias_lesiones},
        {7, "Actualizar Estados", &actualizar_estados_lesiones},
        {0, "Volver", NULL}
    };
    ejecutar_menu("LESIONES", items, 8);
}
