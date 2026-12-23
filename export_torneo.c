#include "export_torneo.h"
#include "cJSON.h"
#include "db.h"
#include "export.h"
#include "torneo.h"
#include "utils.h"
#include <stdio.h>

static sqlite3_stmt *obtener_datos_torneos(int *count)
{
    sqlite3_stmt *stmt;

    if (!preparar_consulta_con_verificacion(&stmt, "torneo", "torneos para exportar",
                                            "SELECT t.id, t.nombre, t.tiene_equipo_fijo, "
                                            "t.equipo_fijo_id, t.cantidad_equipos, "
                                            "t.tipo_torneo, t.formato_torneo "
                                            "FROM torneo t ORDER BY t.id",
                                            count))
    {
        return NULL;
    }

    return stmt;
}

/** @name Funciones auxiliares para exportacion */
/** @{ */

static void write_csv_header(FILE *file, [[maybe_unused]] void *context)
{
    fprintf(file, "id,nombre,tiene_equipo_fijo,cantidad_equipos,tipo,formato\n");
}

static void write_csv_row(FILE *file, sqlite3_stmt *stmt, [[maybe_unused]] void *context)
{
    int tipo = sqlite3_column_int(stmt, 5);
    int formato = sqlite3_column_int(stmt, 6);
    char nombre_limpio[256];
    sanitizar_ascii_basico((const char *)sqlite3_column_text(stmt, 1), nombre_limpio,
                           sizeof(nombre_limpio));

    fprintf(file, "%d,%s,%d,%d,%s,%s\n", sqlite3_column_int(stmt, 0), csv_texto(nombre_limpio),
            sqlite3_column_int(stmt, 2), sqlite3_column_int(stmt, 4),
            csv_texto(get_nombre_tipo_torneo((TipoTorneos)tipo)),
            csv_texto(get_nombre_formato_torneo((FormatoTorneos)formato)));
}

static void write_txt_header(FILE *file, [[maybe_unused]] void *context)
{
    fprintf(file, "LISTADO DE TORNEOS\n\n");
}

static void write_txt_row(FILE *file, sqlite3_stmt *stmt, [[maybe_unused]] void *context)
{
    int tipo = sqlite3_column_int(stmt, 5);
    int formato = sqlite3_column_int(stmt, 6);
    int tiene_fijo = sqlite3_column_int(stmt, 2);
    int equipo_fijo_id = sqlite3_column_int(stmt, 3);
    char nombre_limpio[256];
    sanitizar_ascii_basico((const char *)sqlite3_column_text(stmt, 1), nombre_limpio,
                           sizeof(nombre_limpio));

    char equipo_fijo_str[64];
    if (tiene_fijo)
    {
        snprintf(equipo_fijo_str, sizeof(equipo_fijo_str), "Si (ID: %d)", equipo_fijo_id);
    }
    else
    {
        snprintf(equipo_fijo_str, sizeof(equipo_fijo_str), "No");
    }

    fprintf(file,
            "ID: %d - Nombre: %s\n"
            "  Tiene equipo fijo: %s\n"
            "  Cantidad de equipos: %d\n"
            "  Tipo de torneo: %s\n"
            "  Formato de torneo: %s\n\n",
            sqlite3_column_int(stmt, 0), nombre_limpio, equipo_fijo_str,
            sqlite3_column_int(stmt, 4), get_nombre_tipo_torneo((TipoTorneos)tipo),
            get_nombre_formato_torneo((FormatoTorneos)formato));
}

static void write_json_row([[maybe_unused]] FILE *file, sqlite3_stmt *stmt, /* NOSONAR */
                           void *context)
{
    cJSON *root = (cJSON *)context;
    cJSON *item = cJSON_CreateObject();
    int tipo = sqlite3_column_int(stmt, 5);
    int formato = sqlite3_column_int(stmt, 6);
    char nombre_limpio[256];
    sanitizar_ascii_basico((const char *)sqlite3_column_text(stmt, 1), nombre_limpio,
                           sizeof(nombre_limpio));

    cJSON_AddNumberToObject(item, "id", sqlite3_column_int(stmt, 0));
    cJSON_AddStringToObject(item, "nombre", nombre_limpio);
    cJSON_AddNumberToObject(item, "tiene_equipo_fijo", sqlite3_column_int(stmt, 2));
    cJSON_AddNumberToObject(item, "equipo_fijo_id", sqlite3_column_int(stmt, 3));
    cJSON_AddNumberToObject(item, "cantidad_equipos", sqlite3_column_int(stmt, 4));
    cJSON_AddStringToObject(item, "tipo_torneo", get_nombre_tipo_torneo((TipoTorneos)tipo));
    cJSON_AddStringToObject(item, "formato_torneo",
                            get_nombre_formato_torneo((FormatoTorneos)formato));
    cJSON_AddItemToArray(root, item);
}

static void write_html_header(FILE *file, [[maybe_unused]] void *context)
{
    export_write_html_begin(file, "Torneos");
    fprintf(file, "<table>\n<tr><th>ID</th><th>Nombre</th><th>Equipo Fijo</th><th>Cantidad "
            "Equipos</th><th>Tipo</th><th>Formato</th></tr>");
}

static void write_html_row(FILE *file, sqlite3_stmt *stmt, [[maybe_unused]] void *context)
{
    int tipo = sqlite3_column_int(stmt, 5);
    int formato = sqlite3_column_int(stmt, 6);
    int tiene_fijo = sqlite3_column_int(stmt, 2);
    int equipo_fijo_id = sqlite3_column_int(stmt, 3);
    char nombre_limpio[256];
    char equipo_fijo_str[64];
    sanitizar_ascii_basico((const char *)sqlite3_column_text(stmt, 1), nombre_limpio,
                           sizeof(nombre_limpio));

    if (tiene_fijo)
    {
        snprintf(equipo_fijo_str, sizeof(equipo_fijo_str), "Si (ID: %d)", equipo_fijo_id);
    }
    else
    {
        snprintf(equipo_fijo_str, sizeof(equipo_fijo_str), "No");
    }
    fprintf(file, "<tr><td>%d</td><td>%s</td><td>%s</td><td>%d</td><td>%s</td><td>%s</td></tr>",
            sqlite3_column_int(stmt, 0), html_texto(nombre_limpio), equipo_fijo_str,
            sqlite3_column_int(stmt, 4), get_nombre_tipo_torneo((TipoTorneos)tipo),
            get_nombre_formato_torneo((FormatoTorneos)formato));
}

/** @} */

/** @name Funciones de exportacion de torneos */
/** @{ */

EXPORT_FORMAT_ROWS(exportar_torneos_csv, obtener_datos_torneos, "torneos.csv", NULL,
                   write_csv_header, write_csv_row, NULL)
EXPORT_FORMAT_ROWS(exportar_torneos_txt, obtener_datos_torneos, "torneos.txt", NULL,
                   write_txt_header, write_txt_row, NULL)
EXPORT_FORMAT_ROWS(exportar_torneos_json, obtener_datos_torneos, "torneos.json",
                   cJSON_CreateArray(), NULL, write_json_row, export_write_json_footer)
EXPORT_FORMAT_ROWS(exportar_torneos_html, obtener_datos_torneos, "torneos.html", NULL,
                   write_html_header, write_html_row, export_write_html_table_footer)

void exportar_torneos_all(void)
{
    ExportConfig configs[] =
    {
        {"torneos.csv", NULL, write_csv_header, write_csv_row, NULL},
        {"torneos.txt", NULL, write_txt_header, write_txt_row, NULL},
        {"torneos.json", cJSON_CreateArray(), NULL, write_json_row, export_write_json_footer},
        {"torneos.html", NULL, write_html_header, write_html_row, export_write_html_table_footer}
    };
    export_all_formats(obtener_datos_torneos, configs, 4);
}

/** @} */
