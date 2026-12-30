/**
 * @file export_common.c
 * @brief Implementacion compartida del flujo de exportacion con ExportConfig
 *
 * Centraliza la apertura del archivo, la escritura de cabecera/fila/pie y la
 * finalizacion del stmt, evitando duplicacion en los modulos de exportacion
 * que siguen el patron camiseta/temporada/dashboard/equipo/bienestar/torneo.
 */

#include "cJSON.h"
#include "db.h"
#include "export.h"
#include "utils.h"

#include <stdio.h>

static FILE *open_export_file(const char *filename, sqlite3_stmt *stmt)
{
    FILE *file = abrir_archivo_exportacion(filename, "Error al crear el archivo de exportacion");
    if (!file)
    {
        sqlite3_finalize(stmt);
    }
    return file;
}

cJSON *export_json_item_id_nombre(sqlite3_stmt *stmt, const char *const claves[], int cantidad)
{
    cJSON *item = cJSON_CreateObject();
    cJSON_AddNumberToObject(item, "id", sqlite3_column_int(stmt, 0));
    cJSON_AddStringToObject(item, "nombre", (const char *)sqlite3_column_text(stmt, 1));
    for (int i = 0; i < cantidad; i++)
    {
        cJSON_AddNumberToObject(item, claves[i], sqlite3_column_int(stmt, 2 + i));
    }
    return item;
}

/* El pie de JSON es quien libera el root cJSON del contexto: si no se llega a
 * escribir, se libera aca. */
static void liberar_contexto(const ExportConfig *config)
{
    if (config->write_footer == &export_write_json_footer)
    {
        cJSON_Delete((cJSON *)config->context);
    }
}

void export_generic_rows(ExportConfig *config, sqlite3_stmt *stmt)
{
    if (!stmt)
    {
        liberar_contexto(config);
        return;
    }

    /* open_export_file ya finaliza el stmt cuando no puede abrir el archivo;
     * volver a finalizarlo aqui seria un doble free sobre el mismo puntero. */
    FILE *file = open_export_file(config->filename, stmt);
    if (!file)
    {
        liberar_contexto(config);
        return;
    }

    if (config->write_header)
    {
        config->write_header(file, config->context);
    }

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        config->write_row(file, stmt, config->context);
    }

    if (config->write_footer)
    {
        config->write_footer(file, config->context);
    }

    sqlite3_finalize(stmt);
    app_cerrar_exportacion(file, get_export_path(config->filename), "Archivo exportado a: ");
}

void export_all_formats(ExportDataFn data_fn, ExportConfig configs[], int num_formats)
{
    int count;
    sqlite3_stmt *stmt = data_fn(&count);
    if (!stmt)
    {
        for (int i = 0; i < num_formats; i++)
        {
            liberar_contexto(&configs[i]);
        }
        return;
    }

    for (int i = 0; i < num_formats; i++)
    {
        char error_msg[300];
        snprintf(error_msg, sizeof(error_msg), "Error: No se pudo crear %s", configs[i].filename);
        FILE *file = abrir_archivo_exportacion(configs[i].filename, error_msg);
        if (!file)
        {
            liberar_contexto(&configs[i]);
            continue;
        }

        if (i > 0)
        {
            sqlite3_reset(stmt);
        }

        if (configs[i].write_header)
        {
            configs[i].write_header(file, configs[i].context);
        }

        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            configs[i].write_row(file, stmt, configs[i].context);
        }

        if (configs[i].write_footer)
        {
            configs[i].write_footer(file, configs[i].context);
        }

        app_cerrar_exportacion(file, get_export_path(configs[i].filename), "Archivo exportado a: ");
    }

    sqlite3_finalize(stmt);
}
