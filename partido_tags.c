/* Favoritos y etiquetas (tags) de los partidos. */

#include "partido.h"
#include "partido_internal.h"
#include "db.h"
#include "menu.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>


#define RSIZE_MAX_STR 4096

static size_t tactica_strlen_secure(const char *s, size_t max)
{
    if (!s)
    {
        return 0;
    }

#if defined(__STDC_LIB_EXT1__)
    return strlen_s(s, max);
#elif defined(_MSC_VER)
    return strnlen_s(s, max);
#else
    return strnlen(s, max);
#endif
}

static void tactica_trim_newline(char *s)
{
    if (!s)
    {
        return;
    }

    size_t len = tactica_strlen_secure(s, RSIZE_MAX_STR);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r'))
    {
        s[--len] = '\0';
    }
}

/* Imprime filas (id, cancha, fecha) de un stmt ya preparado y lo finaliza; devuelve las filas. */
static int partido_imprimir_lista_id_cancha_fecha(sqlite3_stmt *stmt, const char *titulo,
        const char *mensaje_vacio)
{
    ui_printf_centered_line("%s", titulo);
    ui_printf_centered_line("ID | Cancha | Fecha");
    ui_printf_centered_line("---------------------------");

    int count = 0;
    char fecha_fmt[20];
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        format_date_for_display((const char *)sqlite3_column_text(stmt, 2), fecha_fmt,
                                sizeof(fecha_fmt));
        ui_printf_centered_line("%d | %s | %s", sqlite3_column_int(stmt, 0),
                                (const char *)sqlite3_column_text(stmt, 1), fecha_fmt);
        count++;
    }
    sqlite3_finalize(stmt);

    if (count == 0)
    {
        ui_printf_centered_line("%s", mensaje_vacio);
    }
    ui_printf("\n");
    return count;
}

static void tactica_mostrar_partidos_disponibles(void)
{
    const char *sql = "SELECT p.id, can.nombre, p.fecha_hora FROM partido p "
                      "JOIN cancha can ON p.cancha_id = can.id ORDER BY p.fecha_hora ASC";
    sqlite3_stmt *stmt;
    if (!preparar_stmt(sql, &stmt))
    {
        return;
    }

    partido_imprimir_lista_id_cancha_fecha(stmt, "--- Partidos disponibles ---",
                                           "No hay partidos registrados.");
}

/* ------------------- Favoritos y Etiquetas (Tags) para partidos
 * ------------------- */

/* Longitud maxima para una etiqueta */
#define PARTIDO_TAG_MAX_LEN 64
/* Usar `trim_whitespace` global definida en `utils.c` */

static void partido_init_meta_tables(void)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql_meta = "CREATE TABLE IF NOT EXISTS partido_meta (partido_id "
                           "INTEGER PRIMARY KEY, favorito INTEGER DEFAULT 0)";
    if (preparar_stmt(sql_meta, &stmt))
    {
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }

    const char *sql_tags = "CREATE TABLE IF NOT EXISTS partido_tag (id INTEGER "
                           "PRIMARY KEY AUTOINCREMENT, partido_id INTEGER NOT "
                           "NULL, tag TEXT NOT NULL, UNIQUE(partido_id, tag))";
    if (preparar_stmt(sql_tags, &stmt))
    {
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

static int partido_obtener_favorito(int partido_id)
{
    partido_init_meta_tables();
    sqlite3_stmt *stmt = NULL;
    const char *sql = "SELECT favorito FROM partido_meta WHERE partido_id = ?";
    if (!preparar_stmt(sql, &stmt))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, partido_id);
    int fav = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        fav = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);
    return fav;
}

static void partido_marcar_favorito(int partido_id, int favorito)
{
    partido_init_meta_tables();
    sqlite3_stmt *stmt = NULL;
    const char *sql = "INSERT OR REPLACE INTO partido_meta (partido_id, "
                      "favorito) VALUES (?, ?)";
    if (!preparar_stmt(sql, &stmt))
    {
        return;
    }

    sqlite3_bind_int(stmt, 1, partido_id);
    sqlite3_bind_int(stmt, 2, favorito ? 1 : 0);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

static int partido_agregar_tag(int partido_id, const char *tag)
{
    if (!tag || tag[0] == '\0')
    {
        return 0;
    }
    partido_init_meta_tables();
    sqlite3_stmt *stmt = NULL;
    const char *sql = "INSERT OR IGNORE INTO partido_tag (partido_id, tag) VALUES (?, ?)";
    if (!preparar_stmt(sql, &stmt))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, partido_id);
    sqlite3_bind_text(stmt, 2, tag, -1, DB_TRANSIENT);
    int res = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return res;
}

static int partido_quitar_tag(int partido_id, const char *tag)
{
    if (!tag || tag[0] == '\0')
    {
        return 0;
    }
    partido_init_meta_tables();
    sqlite3_stmt *stmt = NULL;
    const char *sql = "DELETE FROM partido_tag WHERE partido_id = ? AND tag = ?";
    if (!preparar_stmt(sql, &stmt))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, partido_id);
    sqlite3_bind_text(stmt, 2, tag, -1, DB_TRANSIENT);
    int res = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return res;
}

static int partido_listar_tags_print(int partido_id)
{
    partido_init_meta_tables();
    sqlite3_stmt *stmt = NULL;
    const char *sql = "SELECT tag FROM partido_tag WHERE partido_id = ? ORDER BY tag ASC";
    if (!preparar_stmt(sql, &stmt))
    {
        ui_error("Error consultando etiquetas.\n");
        return 0;
    }

    sqlite3_bind_int(stmt, 1, partido_id);
    int count = 0;
    ui_printf("Etiquetas: ");
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *t = (const char *)sqlite3_column_text(stmt, 0);
        if (count)
        {
            ui_printf(", ");
        }
        ui_printf("%s", t ? t : "");
        count++;
    }
    ui_printf("\n");
    sqlite3_finalize(stmt);
    return count;
}

static int partido_prompt_tag_input(const char *prompt, char *out, size_t size)
{
    if (!prompt || !out || size == 0)
    {
        return 0;
    }
    ui_printf("%s", prompt);
    /* fgets expects an int for size; cast explicitly to avoid implicit
       conversion warnings when passing size_t (e.g. sizeof buffers). */
    if (!fgets(out, (int)size, stdin))
    {
        return 0;
    }
    tactica_trim_newline(out);
    trim_whitespace(out);
    return out[0] != '\0';
}

static void partido_ui_agregar_tag(int partido_id)
{
    char tag[PARTIDO_TAG_MAX_LEN] = {0};
    if (!partido_prompt_tag_input("Etiqueta (ej: Final, Amistoso, Importante): ", tag, sizeof(tag)))
    {
        ui_printf("Etiqueta vacia.\n");
        pause_console();
        return;
    }
    if (partido_agregar_tag(partido_id, tag))
    {
        ui_printf("Etiqueta añadida.\n");
    }
    else
    {
        ui_error("No se pudo agregar etiqueta o ya existe.\n");
    }
    pause_console();
}

static void partido_ui_quitar_tag(int partido_id)
{
    char tag[PARTIDO_TAG_MAX_LEN] = {0};
    if (!partido_prompt_tag_input("Etiqueta a quitar: ", tag, sizeof(tag)))
    {
        ui_printf("Etiqueta vacía.\n");
        pause_console();
        return;
    }
    if (partido_quitar_tag(partido_id, tag))
    {
        ui_printf("Etiqueta eliminada.\n");
    }
    else
    {
        ui_error("Etiqueta no encontrada.\n");
    }
    pause_console();
}

/* Helper: UI loop to manage tags for a specific partido ID. Extracted to
   reduce cognitive complexity of the parent menu function. */
static void partido_manage_tags_for_id(int id)
{
    for (;;)
    {
        clear_screen();
        print_header("ETIQUETAS DEL PARTIDO");
        ui_printf("Partido ID: %d\n\n", id);
        partido_listar_tags_print(id);

        ui_printf("1) Agregar etiqueta\n");
        ui_printf("2) Quitar etiqueta\n");
        ui_printf("0) Volver\n");
        int opt2 = input_int("Opcion: ");
        if (opt2 == 0)
        {
            break;
        }

        switch (opt2)
        {
        case 1:
            partido_ui_agregar_tag(id);
            break;
        case 2:
            partido_ui_quitar_tag(id);
            break;
        default:
            ui_error("Opcion invalida.\n");
            pause_console();
            break;
        }
    }
}

/* Helper: UI to input an optional tag and list partidos with that tag (or
   all partidos that have tags). Extracted to simplify the parent menu. */
static int partido_mostrar_partidos_con_tag(const char *tag);
static void partido_list_tags_ui(void)
{
    char tag[PARTIDO_TAG_MAX_LEN] = {0};
    ui_printf("Etiqueta (dejar vacia para listar todos con tags): ");
    if (!fgets(tag, (int)sizeof(tag), stdin))
    {
        tag[0] = '\0';
    }
    tactica_trim_newline(tag);
    trim_whitespace(tag);

    int res = partido_mostrar_partidos_con_tag(tag[0] ? tag : NULL);
    if (res == 0)
    {
        if (tag[0])
        {
            ui_printf("No hay partidos con la etiqueta '%s'.\n", tag);
        }
        else
        {
            ui_printf("No hay partidos con etiquetas.\n");
        }
    }
    pause_console();
}

static int partido_mostrar_favoritos(void)
{
    partido_init_meta_tables();
    const char *sql = "SELECT p.id, can.nombre, p.fecha_hora FROM partido p "
                      "JOIN cancha can ON p.cancha_id = can.id "
                      "JOIN partido_meta m ON p.id = m.partido_id "
                      "WHERE m.favorito = 1 ORDER BY p.fecha_hora ASC";
    sqlite3_stmt *stmt;
    if (!preparar_stmt(sql, &stmt))
    {
        ui_error("Error consultando partidos favoritos.\n");
        return 0;
    }

    return partido_imprimir_lista_id_cancha_fecha(stmt, "--- Partidos favoritos ---",
            "No hay partidos favoritos.");
}

/* Cabecera comun de los submenus de favoritos y etiquetas; devuelve la opcion leida. */
static int partido_submenu_leer_opcion(const char *titulo, const char *opcion1,
                                       const char *opcion2)
{
    clear_screen();
    print_header(titulo);

    ui_printf("%s", opcion1);
    ui_printf("%s", opcion2);
    ui_printf("0) Volver\n");
    return input_int("Opcion: ");
}

/* Lista los partidos y pide un ID; 0 si se cancela o no existe (ya avisado). */
static int partido_pedir_id_listado(void)
{
    tactica_mostrar_partidos_disponibles();
    int id = input_int("ID de partido (0 para cancelar): ");
    if (id == 0)
    {
        return 0;
    }
    if (!existe_id("partido", id))
    {
        ui_error("Partido no encontrado.\n");
        pause_console();
        return 0;
    }
    return id;
}

void menu_marcar_favorito_partido(void)
{
    for (;;)
    {
        int opt = partido_submenu_leer_opcion("FAVORITOS", "1) Marcar/Desmarcar favorito\n",
                                              "2) Listar solo favoritos\n");
        if (opt == 0)
        {
            return;
        }

        switch (opt)
        {
        case 1:
        {
            int id = partido_pedir_id_listado();
            if (id == 0)
            {
                break;
            }
            int fav = partido_obtener_favorito(id);
            partido_marcar_favorito(id, !fav);
            ui_printf("Partido %s favorito.\n", !fav ? "marcado como" : "desmarcado como");
            pause_console();
            break;
        }
        case 2:
        {
            clear_screen();
            print_header("PARTIDOS FAVORITOS");
            partido_mostrar_favoritos();
            pause_console();
            break;
        }
        default:
            ui_printf("Opcion no reconocida.\n");
            pause_console();
            break;
        }
    }
}

static int partido_mostrar_partidos_con_tag(const char *tag)
{
    partido_init_meta_tables();
    sqlite3_stmt *stmt = NULL;
    const char *sql = NULL;

    if (tag && tag[0] != '\0')
    {
        sql = "SELECT p.id, can.nombre, p.fecha_hora FROM partido p "
              "JOIN cancha can ON p.cancha_id = can.id "
              "JOIN partido_tag pt ON p.id = pt.partido_id "
              "WHERE pt.tag = ? ORDER BY p.fecha_hora ASC";
        if (!preparar_stmt(sql, &stmt))
        {
            ui_error("Error consultando partidos con etiquetas.\n");
            return 0;
        }
        sqlite3_bind_text(stmt, 1, tag, -1, DB_TRANSIENT);
    }
    else
    {
        sql = "SELECT p.id, can.nombre, p.fecha_hora, GROUP_CONCAT(pt.tag, ', ') "
              "as tags FROM partido p "
              "JOIN cancha can ON p.cancha_id = can.id "
              "JOIN partido_tag pt ON p.id = pt.partido_id "
              "GROUP BY p.id ORDER BY p.fecha_hora ASC";
        if (!preparar_stmt(sql, &stmt))
        {
            ui_error("Error consultando partidos con etiquetas.\n");
            return 0;
        }
    }

    ui_printf_centered_line("--- Partidos con etiquetas ---");
    ui_printf_centered_line("ID | Cancha | Fecha | Etiquetas");
    ui_printf_centered_line("-------------------------------------------");

    int count = 0;
    char fecha_fmt[20];
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int id = sqlite3_column_int(stmt, 0);
        const char *cancha = (const char *)sqlite3_column_text(stmt, 1);
        const char *fecha = (const char *)sqlite3_column_text(stmt, 2);
        format_date_for_display(fecha, fecha_fmt, sizeof(fecha_fmt));

        if (tag && tag[0] != '\0')
        {
            ui_printf_centered_line("%d | %s | %s | %s", id, cancha ? cancha : "", fecha_fmt, tag);
        }
        else
        {
            const char *tags = (const char *)sqlite3_column_text(stmt, 3);
            ui_printf_centered_line("%d | %s | %s | %s", id, cancha ? cancha : "", fecha_fmt,
                                    tags ? tags : "");
        }
        count++;
    }
    sqlite3_finalize(stmt);

    if (count == 0)
    {
        return 0;
    }

    ui_printf("\n");
    return count;
}

void menu_gestion_tags_partido(void)
{
    for (;;)
    {
        int opt = partido_submenu_leer_opcion("GESTIONAR ETIQUETAS (TAGS)",
                                              "1) Gestionar etiquetas de un partido\n",
                                              "2) Listar partidos con etiquetas\n");
        if (opt == 0)
        {
            return;
        }

        switch (opt)
        {
        case 1:
        {
            int id = partido_pedir_id_listado();
            if (id != 0)
            {
                partido_manage_tags_for_id(id);
            }
            break;
        }
        case 2:
            partido_list_tags_ui();
            break;
        default:
            ui_error("Opcion invalida.\n");
            pause_console();
            break;
        }
    }
}
