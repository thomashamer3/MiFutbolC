#include "lesion.h"
#include "camiseta.h"
#include "db.h"
#include "estadisticas_lesiones.h"
#include "menu.h"
#include "partido.h"
#include "utils.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int current_lesion_id;

static int preparar_stmt(const char *sql, sqlite3_stmt **stmt)
{
    return db_prepare_stmt(stmt, sql);
}

/* "guardado" es el valor de la base y no se cambia: lo leen otros modulos. */
static const struct
{
    const char *guardado;
    const char *texto;
    const char *detalle;
} ESTADOS_LESION[] = {{"ACTIVA", "Activa", "Lesion reciente, jugador NO apto"},
    {"EN TRATAMIENTO", "En tratamiento", "Esta en rehabilitacion"},
    {"MEJORANDO", "Mejorando", "Evolucion positiva"},
    {"RECUPERADO", "Recuperado", "Alta medica"},
    {"RECAIDA", "Recaida", "Vuelve la lesion"}
};

#define CANTIDAD_ESTADOS_LESION ((int)(sizeof(ESTADOS_LESION) / sizeof(ESTADOS_LESION[0])))

static const char *estado_por_opcion(int opcion)
{
    if (opcion < 1 || opcion > CANTIDAD_ESTADOS_LESION)
    {
        return NULL;
    }
    return ESTADOS_LESION[opcion - 1].guardado;
}

/* Texto para mostrar; un valor desconocido (importado) se muestra tal cual. */
static const char *texto_estado_lesion(const char *guardado)
{
    if (!guardado || guardado[0] == '\0')
    {
        return ESTADOS_LESION[0].texto;
    }
    for (int i = 0; i < CANTIDAD_ESTADOS_LESION; i++)
    {
        if (strcmp(guardado, ESTADOS_LESION[i].guardado) == 0)
        {
            return ESTADOS_LESION[i].texto;
        }
    }
    return guardado;
}

static void mostrar_estados_lesion(void)
{
    printf("\nEstados disponibles:\n");
    for (int i = 0; i < CANTIDAD_ESTADOS_LESION; i++)
    {
        printf("%d. %s - %s\n", i + 1, ESTADOS_LESION[i].texto, ESTADOS_LESION[i].detalle);
    }
}

static int es_cancelar(const char *texto)
{
    return strcmp(texto, "0") == 0;
}

typedef struct
{
    char jugador[100];
    char tipo[100];
    char descripcion[200];
    char fecha[32];
    char estado[50];
    char camiseta[100];
    char partido[80];
} LesionFicha;

static void copiar_columna(sqlite3_stmt *stmt, int col, char *destino, size_t size,
                           const char *defecto)
{
    const unsigned char *texto = sqlite3_column_text(stmt, col);
    snprintf(destino, size, "%s", texto && texto[0] ? (const char *)texto : defecto);
}

static int cargar_ficha_lesion(int id, LesionFicha *ficha)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT l.jugador, l.tipo, l.descripcion, l.fecha, l.estado, c.nombre, "
                       "IFNULL(l.partido_id, 0), p.fecha_hora FROM lesion l "
                       "LEFT JOIN camiseta c ON c.id = l.camiseta_id "
                       "LEFT JOIN partido p ON p.id = l.partido_id WHERE l.id = ?",
                       &stmt))
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, id);
    int ok = sqlite3_step(stmt) == SQLITE_ROW;
    if (ok)
    {
        copiar_columna(stmt, 0, ficha->jugador, sizeof(ficha->jugador), "(vacio)");
        copiar_columna(stmt, 1, ficha->tipo, sizeof(ficha->tipo), "(vacio)");
        copiar_columna(stmt, 2, ficha->descripcion, sizeof(ficha->descripcion), "(vacio)");
        copiar_columna(stmt, 3, ficha->fecha, sizeof(ficha->fecha), "(vacio)");
        format_date_for_display((const char *)sqlite3_column_text(stmt, 3), ficha->fecha,
                                (int)sizeof(ficha->fecha));
        snprintf(ficha->estado, sizeof(ficha->estado), "%s",
                 texto_estado_lesion((const char *)sqlite3_column_text(stmt, 4)));
        copiar_columna(stmt, 5, ficha->camiseta, sizeof(ficha->camiseta), "Sin camiseta");

        /* 0 tambien es "sin partido": asi lo guardaban versiones anteriores. */
        int partido_id = sqlite3_column_int(stmt, 6);
        if (partido_id > 0)
        {
            char fecha_partido[32];
            copiar_columna(stmt, 7, fecha_partido, sizeof(fecha_partido), "sin fecha");
            format_date_for_display((const char *)sqlite3_column_text(stmt, 7), fecha_partido,
                                    (int)sizeof(fecha_partido));
            snprintf(ficha->partido, sizeof(ficha->partido), "ID %d (%s)", partido_id,
                     fecha_partido);
        }
        else
        {
            snprintf(ficha->partido, sizeof(ficha->partido), "Sin partido");
        }
    }
    sqlite3_finalize(stmt);
    return ok;
}

static void mostrar_ficha_lesion(int id)
{
    LesionFicha ficha;
    if (!cargar_ficha_lesion(id, &ficha))
    {
        return;
    }
    printf("\n--- Lesion %d (valores actuales) ---\n", id);
    printf("Jugador: %s\n", ficha.jugador);
    printf("Tipo: %s\n", ficha.tipo);
    printf("Descripcion: %s\n", ficha.descripcion);
    printf("Fecha: %s\n", ficha.fecha);
    printf("Estado: %s\n", ficha.estado);
    printf("Camiseta: %s\n", ficha.camiseta);
    printf("Partido: %s\n", ficha.partido);
}

/* @p campo es offsetof(LesionFicha, ...) del dato a mostrar. */
static void mostrar_actual_lesion(size_t campo)
{
    LesionFicha ficha;
    if (cargar_ficha_lesion(current_lesion_id, &ficha))
    {
        printf("Actual: %s\n", (const char *)&ficha + campo);
    }
}

static int preparar_o_informar(const char *sql, sqlite3_stmt **stmt)
{
    if (preparar_stmt(sql, stmt))
    {
        return 1;
    }
    ui_error("No se pudo guardar el cambio: %s\n", sqlite3_errmsg(db));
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
        ui_error("No se pudo guardar el cambio: %s\n",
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

/* 0 si se cancelo (0) o se cerro la entrada; 1 con un texto valido en @p buffer. */
static int solicitar_texto_no_vacio(const char *prompt, char *buffer, int size)
{
    while (1)
    {
        input_string(prompt, buffer, size);
        if (es_cancelar(buffer))
        {
            return 0;
        }
        if (safe_strnlen(buffer, (size_t)size) > 0)
        {
            return 1;
        }
        if (feof(stdin))
        {
            return 0;
        }
        printf("El campo no puede estar vacio.\n");
    }
}

/* Con @p cancelable, 0 devuelve NULL igual que el EOF. */
static const char *solicitar_estado_lesion(const char *prompt, int cancelable)
{
    while (1)
    {
        int opcion_estado = input_int(prompt);
        const char *estado_sel = estado_por_opcion(opcion_estado);
        if (estado_sel)
        {
            return estado_sel;
        }
        if ((opcion_estado == 0 && cancelable) || (opcion_estado == -1 && feof(stdin)))
        {
            return NULL;
        }
        ui_error("Opcion invalida. Intente nuevamente.\n");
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
            ui_error("El partido no existe. Intente nuevamente.\n");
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
        ui_error("La camiseta no existe. Intente nuevamente.\n");
    }

    // Asociar a un partido (opcional)
    printf("\nDesea asociar esta lesion a un partido? (S/N): ");
    char respuesta[10];
    input_string("", respuesta, sizeof(respuesta));
    if (respuesta[0] == 'S' || respuesta[0] == 's')
    {
        partido_id = solicitar_partido_id(1);
    }

    mostrar_estados_lesion();
    const char *estado_sel = solicitar_estado_lesion("Seleccione estado inicial (1-5): ", 0);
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
    snprintf(info, sizeof(info), "Estado: %s%s", texto_estado_lesion(estado),
             partido_id > 0 ? " - Asociada a partido" : "");
    mostrar_alerta_operacion("Lesión", "Creada", info);
}

static Estilo estilo_de_lesion(const char *guardado)
{
    if (!guardado || strcmp(guardado, "ACTIVA") == 0 || strcmp(guardado, "RECAIDA") == 0)
    {
        return ESTILO_ERROR;
    }
    return strcmp(guardado, "RECUPERADO") == 0 ? ESTILO_EXITO : ESTILO_AVISO;
}

static void render_lesion_fila(sqlite3_stmt *stmt, [[maybe_unused]] void *ctx)
{

    const char *estado = (const char *)sqlite3_column_text(stmt, 6);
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
    ui_printf_centered_line("Estado: %s%s%s", estilo(estilo_de_lesion(estado)),
                            texto_estado_lesion(estado), estilo_fin());
    ui_printf_centered_line("Cancha: %s", cancha_display);
    ui_printf_centered_line("----------------------------------------");
}

/* Sin pausa: en modificar y eliminar el pedido del ID va justo debajo del listado. */
static void listar_lesiones_sin_pausa(void)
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
}

void listar_lesiones(void)
{
    listar_lesiones_sin_pausa();
    pause_console();
}

static int solicitar_fecha_lesion(char *fecha, int size)
{
    input_date("Nueva fecha (DD/MM/AAAA HH:MM, Enter=ahora, 0 para cancelar): ", fecha, size);
    return fecha[0] != '\0' && !es_cancelar(fecha);
}

/* 0 si se cancelo o se cerro la entrada; si no, el ID de una camiseta existente. */
static int solicitar_camiseta_lesion(void)
{
    while (1)
    {
        int camiseta_id = input_int("Nuevo ID de la Camiseta Asociada (0 para cancelar): ");
        if (camiseta_id == 0 || (camiseta_id == -1 && feof(stdin)))
        {
            return 0;
        }
        if (existe_id("camiseta", camiseta_id))
        {
            return camiseta_id;
        }
        ui_error("La camiseta no existe. Intente nuevamente.\n");
    }
}

static void modificar_tipo_lesion(void)
{
    char tipo[100];
    mostrar_actual_lesion(offsetof(LesionFicha, tipo));
    if (!solicitar_texto_no_vacio("Nuevo tipo de lesion (0 para cancelar): ", tipo, sizeof(tipo)))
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
    mostrar_actual_lesion(offsetof(LesionFicha, descripcion));
    if (!solicitar_texto_no_vacio("Nueva descripcion (0 para cancelar): ", descripcion,
                                  sizeof(descripcion)))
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
    mostrar_actual_lesion(offsetof(LesionFicha, fecha));
    if (!solicitar_fecha_lesion(fecha, sizeof(fecha)))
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
    mostrar_actual_lesion(offsetof(LesionFicha, camiseta));
    int camiseta_id = solicitar_camiseta_lesion();
    if (camiseta_id == 0)
    {
        return;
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
    mostrar_estados_lesion();
    mostrar_actual_lesion(offsetof(LesionFicha, estado));

    const char *estado =
        solicitar_estado_lesion("Seleccione nuevo estado (1-5, 0 para cancelar): ", 1);
    if (!estado)
    {
        return;
    }

    if (!ejecutar_update_texto("UPDATE lesion SET estado=? WHERE id=?", estado, current_lesion_id))
    {
        return;
    }
    mostrar_alerta_operacion("Lesión", "Estado Modificado", texto_estado_lesion(estado));
}

static void modificar_partido_lesion(void)
{
    mostrar_actual_lesion(offsetof(LesionFicha, partido));
    printf("\nDesea asociar esta lesion a un partido? (S/N, 0 para cancelar): ");
    char respuesta[10];
    input_string("", respuesta, sizeof(respuesta));
    if ((respuesta[0] == '\0' && feof(stdin)) || es_cancelar(respuesta))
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

    mostrar_actual_lesion(offsetof(LesionFicha, tipo));
    if (!solicitar_texto_no_vacio("Nuevo tipo de lesion (0 para cancelar): ", tipo, sizeof(tipo)))
    {
        return;
    }
    mostrar_actual_lesion(offsetof(LesionFicha, descripcion));
    if (!solicitar_texto_no_vacio("Nueva descripcion (0 para cancelar): ", descripcion,
                                  sizeof(descripcion)))
    {
        return;
    }
    mostrar_actual_lesion(offsetof(LesionFicha, fecha));
    if (!solicitar_fecha_lesion(fecha, sizeof(fecha)))
    {
        return;
    }
    mostrar_actual_lesion(offsetof(LesionFicha, camiseta));
    camiseta_id = solicitar_camiseta_lesion();
    if (camiseta_id == 0)
    {
        return;
    }

    mostrar_estados_lesion();
    mostrar_actual_lesion(offsetof(LesionFicha, estado));
    const char *estado_sel =
        solicitar_estado_lesion("Seleccione estado (1-5, 0 para cancelar): ", 1);
    if (!estado_sel)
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
    listar_lesiones_sin_pausa();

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
    /* Pausa para leer la ficha: el menu limpia la pantalla. */
    mostrar_ficha_lesion(id);
    pause_console();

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
    listar_lesiones_sin_pausa();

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

    mostrar_ficha_lesion(id);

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

        printf("ID: %d | Tipo: %s | Estado actual: %s%s%s | Fecha: %s\n", id, tipo,
               estilo(estilo_de_lesion(estado)), texto_estado_lesion(estado), estilo_fin(), fecha);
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
        listar_lesiones_sin_pausa();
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
