#include "backup.h"
#include "cJSON.h"
#include "db.h"
#include "menu.h"
#include "utils.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#ifdef _WIN32
#define BACKUP_PATH_SEP "\\"
#define MKDIR_BACKUP(path) _mkdir(path)
#else
#define BACKUP_PATH_SEP "/"
#define MKDIR_BACKUP(path) mkdir(path, 0755)
#endif

#define BACKUP_SUBDIR "backups"
#define MANIFEST_NAME "backups.json"
#define MAX_BUFFER 1024

static int asegurar_backup_dir(const char *path)
{
    errno = 0;
    int result = MKDIR_BACKUP(path);
    if (result != 0 && errno != EEXIST)
    {
#ifdef _WIN32
        char err_buf[128];
        strerror_s(err_buf, sizeof(err_buf), errno);
        ui_error("Error creando directorio de backups: %s\n", err_buf);
#else
        ui_error("Error creando directorio de backups: %s\n", strerror(errno));
#endif
        return 0;
    }
    return 1;
}

static int get_backup_dir(char *buffer, size_t size)
{
    const char *export_dir = get_export_dir();
    if (!export_dir)
    {
        return 0;
    }
    snprintf_s(buffer, size, "%s%s%s", export_dir, BACKUP_PATH_SEP, BACKUP_SUBDIR);
    return 1;
}

static void get_timestamp_seconds(char *buffer, size_t size)
{
    time_t now = time(NULL);
    struct tm tm_struct;
#ifdef _WIN32
    localtime_s(&tm_struct, &now);
#else
    localtime_r(&now, &tm_struct);
#endif
    strftime(buffer, size, "%Y%m%d_%H%M%S", &tm_struct);
}

static void sanitizar_descripcion(const char *src, char *dst, size_t dst_size)
{
    if (!src || !dst || dst_size == 0)
    {
        return;
    }
    size_t idx = 0;
    while (*src && idx < dst_size - 1)
    {
        char cur_char = *src;
        if ((cur_char >= 'a' && cur_char <= 'z') || (cur_char >= 'A' && cur_char <= 'Z') || (cur_char >= '0' && cur_char <= '9') ||
                cur_char == '_' || cur_char == '-')
        {
            dst[idx++] = cur_char;
        }
        else if (cur_char == ' ')
        {
            dst[idx++] = '_';
        }
        src++;
    }
    dst[idx] = '\0';
}

static int construir_ruta_db(char *buffer, size_t size)
{
    const char *data_dir = get_data_dir();
    if (!data_dir)
    {
        return 0;
    }

    const char *active_user = db_get_active_user();
    char db_filename[256];

    if (active_user && active_user[0] != '\0')
    {
        snprintf_s(db_filename, sizeof(db_filename), "mifutbol_%s.db", active_user);
    }
    else
    {
        strcpy_s(db_filename, sizeof(db_filename), "mifutbol.db");
    }

    snprintf_s(buffer, size, "%s%s%s", data_dir, BACKUP_PATH_SEP, db_filename);
    return 1;
}

static int file_exists_regular(const char *path)
{
#ifdef _WIN32
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
#else
    struct stat st;
    return (stat(path, &st) == 0 && S_ISREG(st.st_mode));
#endif
}

static void build_backup_path(char *buf, size_t size, const char *dir, const char *file)
{
    snprintf_s(buf, size, "%.*s%s%.*s", (int)((size - 2) / 2), dir, BACKUP_PATH_SEP,
               (int)((size - 2) / 2), file);
}

static long long obtener_tamano_archivo(const char *path)
{
    FILE *f_archivo = NULL;
    if (fopen_s(&f_archivo, path, "rb") != 0 || !f_archivo)
    {
        return -1;
    }
    if (fseek(f_archivo, 0, SEEK_END) != 0)
    {
        fclose(f_archivo);
        return -1;
    }
    long size = ftell(f_archivo);
    fclose(f_archivo);
    return (size < 0) ? -1 : (long long)size;
}

static cJSON *leer_manifest(const char *backup_dir)
{
    char manifest_path[MAX_BUFFER];
    build_backup_path(manifest_path, sizeof(manifest_path), backup_dir, MANIFEST_NAME);

    FILE *f_archivo = NULL;
    if (fopen_s(&f_archivo, manifest_path, "rb") != 0 || !f_archivo)
    {
        return cJSON_CreateArray();
    }

    fseek(f_archivo, 0, SEEK_END);
    long len = ftell(f_archivo);
    fseek(f_archivo, 0, SEEK_SET);

    if (len <= 0)
    {
        fclose(f_archivo);
        return cJSON_CreateArray();
    }

    char *content = (char *)malloc((size_t)len + 1);
    if (!content)
    {
        fclose(f_archivo);
        return cJSON_CreateArray();
    }

    size_t read_len = fread(content, 1, (size_t)len, f_archivo);
    fclose(f_archivo);
    content[read_len] = '\0';

    cJSON *manifest = cJSON_Parse(content);
    free(content);

    if (!manifest)
    {
        return cJSON_CreateArray();
    }

    if (!cJSON_IsArray(manifest))
    {
        cJSON_Delete(manifest);
        return cJSON_CreateArray();
    }

    return manifest;
}

static int guardar_manifest(const char *backup_dir, cJSON const *manifest)
{
    char manifest_path[MAX_BUFFER];
    build_backup_path(manifest_path, sizeof(manifest_path), backup_dir, MANIFEST_NAME);

    char *json_str = cJSON_Print(manifest);
    if (!json_str)
    {
        return 0;
    }

    /* Un manifiesto cortado se lee como vacio y se pierde el historial de backups. */
    int ok = app_escribir_archivo_atomico(manifest_path, json_str, strlen(json_str));
    cJSON_free(json_str);
    return ok;
}

static int backup_existe_en_manifest(cJSON const *manifest, const char *filename)
{
    if (!manifest || !filename)
    {
        return 0;
    }

    int count = cJSON_GetArraySize(manifest);
    for (int i = 0; i < count; i++)
    {
        cJSON const *entry = cJSON_GetArrayItem(manifest, i);
        cJSON const *fname = cJSON_GetObjectItem(entry, "filename");
        if (fname && cJSON_IsString(fname) && strcmp(fname->valuestring, filename) == 0)
        {
            return 1;
        }
    }
    return 0;
}

static char *obtener_fecha_actual(void)
{
    time_t now = time(NULL);
    struct tm tm_struct;
#ifdef _WIN32
    localtime_s(&tm_struct, &now);
#else
    localtime_r(&now, &tm_struct);
#endif
    char *buffer = (char *)malloc(32);
    if (!buffer)
    {
        return NULL;
    }
    strftime(buffer, 32, "%d/%m/%Y %H:%M", &tm_struct);
    return buffer;
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters)
static int preparar_backup_paths(const char *descripcion, char *backup_dir, char *filename,
                                 char *dest_path, char *db_path, size_t size)
// NOLINTEND(bugprone-easily-swappable-parameters)
{
    if (!get_backup_dir(backup_dir, size))
    {
        ui_error("Error: No se pudo obtener el directorio de backups.\n");
        app_log_event("BACKUP", "No se pudo obtener directorio de backups");
        return 0;
    }
    if (!asegurar_backup_dir(backup_dir))
    {
        ui_error("Error: No se pudo crear el directorio de backups.\n");
        app_log_event("BACKUP", "No se pudo crear directorio de backups");
        return 0;
    }

    char timestamp[32];
    get_timestamp_seconds(timestamp, sizeof(timestamp));

    char desc_safe[128] = {0};
    if (descripcion && descripcion[0] != '\0')
    {
        sanitizar_descripcion(descripcion, desc_safe, sizeof(desc_safe));
    }
    if (desc_safe[0] == '\0')
    {
        strcpy_s(desc_safe, sizeof(desc_safe), "sin_descripcion");
    }

    snprintf_s(filename, size, "%s_%s.db", timestamp, desc_safe);
    build_backup_path(dest_path, size, backup_dir, filename);

    if (!construir_ruta_db(db_path, size))
    {
        ui_error("Error: No se pudo determinar la ruta de la base de datos.\n");
        app_log_event("BACKUP", "No se pudo determinar ruta de DB");
        return 0;
    }
    return 1;
}

static int ejecutar_backup_db(const char *dest_path, const char *db_path)
{
    if (db)
    {
        // Ya usaba la API de backup; ahora comparte el helper de db.c.
        if (db_backup_a_archivo(dest_path) != SQLITE_OK)
        {
            ui_error("Error: Fallo la copia de seguridad SQLite.\n");
            app_log_event("BACKUP", "Fallo backup via SQLite backup API");
            return 0;
        }
    }
    else if (!app_copy_binary_file(db_path, dest_path))
    {
        ui_error("Error: No se pudo copiar la base de datos.\n");
        app_log_event("BACKUP", "Fallo copia directa del archivo DB");
        return 0;
    }
    return 1;
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters)
static int agregar_entrada_manifest(const char *backup_dir, const char *filename,
                                    const char *descripcion, long long file_size)
// NOLINTEND(bugprone-easily-swappable-parameters)
{
    cJSON *manifest = leer_manifest(backup_dir);
    if (!manifest)
    {
        ui_error("Error: No se pudo leer el manifiesto de backups.\n");
        return 0;
    }

    char *fecha_str = obtener_fecha_actual();
    if (!fecha_str)
    {
        cJSON_Delete(manifest);
        return 0;
    }

    cJSON *entry = cJSON_CreateObject();
    cJSON_AddStringToObject(entry, "filename", filename);
    cJSON_AddStringToObject(entry, "descripcion",
                            (descripcion && descripcion[0] != '\0') ? descripcion
                            : "sin_descripcion");
    cJSON_AddStringToObject(entry, "fecha", fecha_str);
    cJSON_AddNumberToObject(entry, "size_bytes", (double)file_size);
    cJSON_AddItemToArray(manifest, entry);

    int success = guardar_manifest(backup_dir, manifest);
    cJSON_Delete(manifest);
    free(fecha_str);

    if (!success)
    {
        ui_error("Error: No se pudo actualizar el manifiesto de backups.\n");
        app_log_event("BACKUP", "No se pudo guardar el manifiesto");
        return 0;
    }
    return 1;
}

int crear_backup(const char *descripcion)
{
    app_log_event("BACKUP", "Inicio de creacion de backup manual");

    char backup_dir[MAX_BUFFER];
    char filename[MAX_BUFFER];
    char dest_path[MAX_BUFFER];
    char db_path[MAX_BUFFER];

    if (!preparar_backup_paths(descripcion, backup_dir, filename, dest_path, db_path,
                               sizeof(backup_dir)))
    {
        return 0;
    }

    if (!ejecutar_backup_db(dest_path, db_path))
    {
        return 0;
    }

    long long file_size = obtener_tamano_archivo(dest_path);
    if (file_size < 0)
    {
        file_size = 0;
    }

    if (!agregar_entrada_manifest(backup_dir, filename, descripcion, file_size))
    {
        return 0;
    }

    ui_exito("Backup creado exitosamente:\n");
    printf("  Archivo: %s\n", filename);
    printf("  Ruta: %s\n", dest_path);
    printf("  Tamano: %lld bytes\n", file_size);

    char msg[MAX_BUFFER];
    snprintf_s(msg, sizeof(msg), "Backup manual completado: %.990s", dest_path);
    app_log_event("BACKUP", msg);
    return 1;
}

int listar_backups(void)
{
    char backup_dir[MAX_BUFFER];
    if (!get_backup_dir(backup_dir, sizeof(backup_dir)))
    {
        mostrar_no_hay_registros("backups");
        return 0;
    }

    cJSON *manifest = leer_manifest(backup_dir);
    if (!manifest)
    {
        mostrar_no_hay_registros("backups");
        return 0;
    }

    int count = cJSON_GetArraySize(manifest);
    if (count == 0)
    {
        cJSON_Delete(manifest);
        mostrar_no_hay_registros("backups");
        return 0;
    }

    mostrar_pantalla("BACKUPS DISPONIBLES");

    int validos = 0;
    for (int i = 0; i < count; i++)
    {
        cJSON const *entry = cJSON_GetArrayItem(manifest, i);
        cJSON const *fname = cJSON_GetObjectItem(entry, "filename");
        cJSON const *desc = cJSON_GetObjectItem(entry, "descripcion");
        cJSON const *fecha = cJSON_GetObjectItem(entry, "fecha");
        cJSON const *size = cJSON_GetObjectItem(entry, "size_bytes");

        const char *name = (fname && cJSON_IsString(fname)) ? fname->valuestring : "?";
        const char *desc_str = (desc && cJSON_IsString(desc)) ? desc->valuestring : "?";
        const char *fecha_str = (fecha && cJSON_IsString(fecha)) ? fecha->valuestring : "?";
        long long size_val = (size && cJSON_IsNumber(size)) ? (long long)size->valuedouble : 0;

        char filepath[MAX_BUFFER];
        build_backup_path(filepath, sizeof(filepath), backup_dir, name);

        if (!file_exists_regular(filepath))
        {
            continue;
        }

        validos++;
        printf("  %d. %s\n", validos, name);
        printf("     Descripcion: %s\n", desc_str);
        printf("     Fecha: %s\n", fecha_str);
        printf("     Tamano: %lld bytes\n", size_val);
        printf("     ----------------------------------------\n");
    }

    cJSON_Delete(manifest);

    if (validos == 0)
    {
        mostrar_no_hay_registros("backups");
        return 0;
    }

    printf("\nTotal: %d backup(s) disponible(s)\n", validos);
    printf("\nNota: Para restaurar, anote el nombre exacto del archivo.\n");
    pause_console();
    return 1;
}

/* Con la conexion abierta no se pisa el archivo: al cerrar, SQLite
 * volcaria el WAL viejo encima y corromperia la base. Se restaura con la
 * API de backup sobre la conexion, que valida el origen primero. */
static int restaurar_base_desde(const char *source_path, const char *db_path)
{
    if (!db)
    {
        if (!app_copy_binary_file(source_path, db_path))
        {
            return 0;
        }
        /* Un WAL que quedo de la base anterior se aplicaria sobre la copia. */
        char sidecar[MAX_BUFFER];
        snprintf_s(sidecar, sizeof(sidecar), "%s-wal", db_path);
        remove(sidecar);
        snprintf_s(sidecar, sizeof(sidecar), "%s-shm", db_path);
        remove(sidecar);
        return 1;
    }

    char detalle[256];
    DbRestaurarResultado res = db_restaurar_desde_archivo(source_path, detalle, sizeof(detalle));
    if (res == DB_RESTAURAR_FALLO_MIGRACION)
    {
        app_log_event("BACKUP", "Restauracion con migraciones pendientes");
    }
    else if (res != DB_RESTAURAR_OK)
    {
        printf("Motivo: %s\n", detalle);
        printf("La base de datos actual no fue modificada.\n");
        return 0;
    }
    return 1;
}

int restaurar_backup(const char *filename)
{
    if (!filename || filename[0] == '\0')
    {
        ui_error("Error: Nombre de archivo invalido.\n");
        return 0;
    }

    app_log_event("BACKUP", "Inicio de restauracion de backup");

    char backup_dir[MAX_BUFFER];
    if (!get_backup_dir(backup_dir, sizeof(backup_dir)))
    {
        ui_error("Error: No se pudo obtener el directorio de backups.\n");
        return 0;
    }

    char source_path[MAX_BUFFER];
    build_backup_path(source_path, sizeof(source_path), backup_dir, filename);

    if (!file_exists_regular(source_path))
    {
        ui_error("Error: El archivo de backup no existe:\n%s\n", source_path);
        app_log_event("BACKUP", "Archivo de backup no encontrado para restaurar");
        return 0;
    }

    cJSON *manifest = leer_manifest(backup_dir);
    int encontrado = backup_existe_en_manifest(manifest, filename);
    cJSON_Delete(manifest);

    if (!encontrado)
    {
        ui_error("Error: El backup no esta registrado en el manifiesto.\n");
        return 0;
    }

    ui_aviso("ADVERTENCIA: Restaurar este backup reemplazara la base de datos actual.\n");
    printf("  Backup: %s\n", filename);
    printf("  Esta accion no se puede deshacer.\n");

    if (!confirmar("  Desea continuar"))
    {
        ui_aviso("Restauracion cancelada.\n");
        app_log_event("BACKUP", "Restauracion cancelada por el usuario");
        return 0;
    }

    char db_path[MAX_BUFFER];
    if (!construir_ruta_db(db_path, sizeof(db_path)))
    {
        ui_error("Error: No se pudo determinar la ruta de la base de datos.\n");
        return 0;
    }

    if (!restaurar_base_desde(source_path, db_path))
    {
        ui_error("Error: No se pudo restaurar la base de datos desde el backup.\n");
        snprintf_s(backup_dir, sizeof(backup_dir), "Fallo restauracion desde: %.970s", source_path);
        app_log_event("BACKUP", backup_dir);
        return 0;
    }

    ui_exito("Base de datos restaurada exitosamente desde:\n");
    printf("  %s\n", source_path);
    printf("  -> %s\n", db_path);
    printf("\nIMPORTANTE: Reinicie la aplicacion para usar la base de datos restaurada.\n");

    snprintf_s(backup_dir, sizeof(backup_dir), "Restauracion completada desde: %.970s", source_path);
    app_log_event("BACKUP", backup_dir);
    pause_console();
    return 1;
}

int eliminar_backup(const char *filename)
{
    if (!filename || filename[0] == '\0')
    {
        ui_error("Error: Nombre de archivo invalido.\n");
        return 0;
    }

    app_log_event("BACKUP", "Inicio de eliminacion de backup");

    char backup_dir[MAX_BUFFER];
    if (!get_backup_dir(backup_dir, sizeof(backup_dir)))
    {
        ui_error("Error: No se pudo obtener el directorio de backups.\n");
        return 0;
    }

    char filepath[MAX_BUFFER];
    build_backup_path(filepath, sizeof(filepath), backup_dir, filename);

    if (!file_exists_regular(filepath))
    {
        ui_error("Error: El archivo de backup no existe:\n%s\n", filepath);
        app_log_event("BACKUP", "Archivo de backup no encontrado para eliminar");
        return 0;
    }

    cJSON *manifest = leer_manifest(backup_dir);
    int encontrado = backup_existe_en_manifest(manifest, filename);

    if (!encontrado)
    {
        cJSON_Delete(manifest);
        ui_error("Error: El backup no esta registrado en el manifiesto.\n");
        return 0;
    }

    printf("Desea eliminar el siguiente backup?\n");
    printf("  Archivo: %s\n", filename);

    if (!confirmar("  Esta accion es irreversible"))
    {
        cJSON_Delete(manifest);
        ui_aviso("Eliminacion cancelada.\n");
        app_log_event("BACKUP", "Eliminacion cancelada por el usuario");
        return 0;
    }

    if (remove(filepath) != 0)
    {
        cJSON_Delete(manifest);
        ui_error("Error: No se pudo eliminar el archivo de backup.\n");
        app_log_event("BACKUP", "Fallo eliminacion de archivo de backup");
        return 0;
    }

    int old_count = cJSON_GetArraySize(manifest);
    for (int i = old_count - 1; i >= 0; i--)
    {
        cJSON const *entry = cJSON_GetArrayItem(manifest, i);
        cJSON const *fname = cJSON_GetObjectItem(entry, "filename");
        if (fname && cJSON_IsString(fname) && strcmp(fname->valuestring, filename) == 0)
        {
            cJSON_DeleteItemFromArray(manifest, i);
            break;
        }
    }

    int success = guardar_manifest(backup_dir, manifest);
    cJSON_Delete(manifest);

    if (!success)
    {
        ui_error("Error: No se pudo actualizar el manifiesto de backups.\n");
        app_log_event("BACKUP", "No se pudo guardar el manifiesto tras eliminacion");
        return 0;
    }

    ui_exito("Backup eliminado exitosamente:\n");
    printf("  %s\n", filename);

    snprintf_s(backup_dir, sizeof(backup_dir), "Backup eliminado: %.970s", filename);
    app_log_event("BACKUP", backup_dir);
    return 1;
}

static void mostrar_lista_backups(void)
{
    listar_backups();
}

static void pedir_y_crear_backup(void)
{
    char descripcion[256];
    input_string("Ingrese una descripcion para el backup (opcional): ", descripcion,
                 (int)sizeof(descripcion));

    if (descripcion[0] == '\0')
    {
        crear_backup(NULL);
    }
    else
    {
        crear_backup(descripcion);
    }
    pause_console();
}

typedef int (*AccionBackupFn)(const char *filename);

static int listar_backups_validos(cJSON const *manifest, const char *backup_dir,
                                  const char **nombres, int max_nombres)
{
    int count = cJSON_GetArraySize(manifest);
    int validos = 0;

    for (int i = 0; i < count; i++)
    {
        if (validos >= max_nombres)
        {
            break;
        }

        cJSON const *entry = cJSON_GetArrayItem(manifest, i);
        cJSON const *fname = cJSON_GetObjectItem(entry, "filename");
        cJSON const *desc = cJSON_GetObjectItem(entry, "descripcion");
        cJSON const *fecha = cJSON_GetObjectItem(entry, "fecha");

        if (!fname || !cJSON_IsString(fname))
        {
            continue;
        }

        char filepath[MAX_BUFFER];
        build_backup_path(filepath, sizeof(filepath), backup_dir, fname->valuestring);

        if (!file_exists_regular(filepath))
        {
            continue;
        }

        nombres[validos] = fname->valuestring;
        const char *desc_str = (desc && cJSON_IsString(desc)) ? desc->valuestring : "?";
        const char *fecha_str = (fecha && cJSON_IsString(fecha)) ? fecha->valuestring : "?";

        printf("  %d. %s\n", validos + 1, fname->valuestring);
        printf("     Descripcion: %s\n", desc_str);
        printf("     Fecha: %s\n", fecha_str);
        printf("     ----------------------------------------\n");
        validos++;
    }
    return validos;
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters)
static void seleccionar_backup(const char *titulo, const char *prompt, const char *cancel_msg,
                               int needs_pause, AccionBackupFn accion)
// NOLINTEND(bugprone-easily-swappable-parameters)
{
    char backup_dir[MAX_BUFFER];
    if (!get_backup_dir(backup_dir, sizeof(backup_dir)))
    {
        mostrar_no_hay_registros("backups");
        pause_console();
        return;
    }

    cJSON *manifest = leer_manifest(backup_dir);
    if (!manifest || cJSON_GetArraySize(manifest) == 0)
    {
        if (manifest)
        {
            cJSON_Delete(manifest);
        }
        mostrar_no_hay_registros("backups");
        pause_console();
        return;
    }

    mostrar_pantalla(titulo);

    const char *nombres[MAX_BUFFER];
    int validos = listar_backups_validos(manifest, backup_dir, nombres, MAX_BUFFER);

    if (validos == 0)
    {
        cJSON_Delete(manifest);
        mostrar_no_hay_registros("backups");
        pause_console();
        return;
    }

    int seleccion = input_int_rango(prompt, 0, validos);
    if (seleccion <= 0)
    {
        cJSON_Delete(manifest);
        printf("%s\n", cancel_msg);
        pause_console();
        return;
    }

    const char *filename = nombres[seleccion - 1];
    accion(filename);
    cJSON_Delete(manifest);
    if (needs_pause)
    {
        pause_console();
    }
}

static void pedir_y_restaurar_backup(void)
{
    seleccionar_backup("SELECCIONAR BACKUP A RESTAURAR",
                       "Seleccione el numero de backup a restaurar (0 para cancelar): ",
                       "Restauracion cancelada.", 0, restaurar_backup);
}

static void pedir_y_eliminar_backup(void)
{
    seleccionar_backup("SELECCIONAR BACKUP A ELIMINAR",
                       "Seleccione el numero de backup a eliminar (0 para cancelar): ",
                       "Eliminacion cancelada.", 1, eliminar_backup);
}

static void configurar_auto_backup(void)
{
    int intervalo = input_int("Intervalo en horas entre backups (ej: 24): ");
    if (intervalo < 1)
    {
        intervalo = 24;
    }

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(
                db,
                "INSERT OR REPLACE INTO backup_config (id, intervalo_horas, proximo_backup, activo) "
                "VALUES (1, ?, datetime('now','localtime'), 1)",
                -1, &stmt, NULL) == SQLITE_OK)
    {
        sqlite3_bind_int(stmt, 1, intervalo);
        if (sqlite3_step(stmt) == SQLITE_DONE)
        {
            printf("Auto-backup configurado (cada %d horas).\n", intervalo);
        }
        else
        {
            ui_error("Error al configurar auto-backup: %s\n", sqlite3_errmsg(db));
        }
        sqlite3_finalize(stmt);
    }
    app_log_event("BACKUP", "Auto-backup configurado");
    pause_console();
}

static void mostrar_estado_auto_backup(void)
{
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(
                db, "SELECT intervalo_horas, proximo_backup, activo FROM backup_config WHERE id = 1",
                -1, &stmt, NULL) == SQLITE_OK)
    {
        mostrar_pantalla("ESTADO AUTO-BACKUP");
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            printf("  Intervalo: %d horas\n", sqlite3_column_int(stmt, 0));
            printf("  Proximo backup: %s\n", sqlite3_column_text(stmt, 1)
                   ? (const char *)sqlite3_column_text(stmt, 1)
                   : "N/A");
            printf("  Activo: %s\n", sqlite3_column_int(stmt, 2) ? "SI" : "NO");
        }
        else
        {
            printf("  No configurado.\n");
        }
        sqlite3_finalize(stmt);
    }
    pause_console();
}

static void desactivar_auto_backup(void)
{
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, "UPDATE backup_config SET activo = 0 WHERE id = 1", -1, &stmt,
                           NULL) == SQLITE_OK)
    {
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        printf("Auto-backup desactivado.\n");
    }
    app_log_event("BACKUP", "Auto-backup desactivado");
    pause_console();
}

static void menu_auto_backup(void)
{
    MenuItem items[] = {{1, "Configurar Auto-Backup", &configurar_auto_backup},
        {2, "Estado Auto-Backup", &mostrar_estado_auto_backup},
        {3, "Desactivar Auto-Backup", &desactivar_auto_backup},
        {0, "Volver", NULL}
    };
    ejecutar_menu("AUTO-BACKUP", items, 4);
}

int verificar_backup_programado(void)
{
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(
                db, "SELECT activo, proximo_backup, intervalo_horas FROM backup_config WHERE id = 1",
                -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    if (sqlite3_step(stmt) != SQLITE_ROW)
    {
        sqlite3_finalize(stmt);
        return 0;
    }
    int activo = sqlite3_column_int(stmt, 0);
    const char *texto = (const char *)sqlite3_column_text(stmt, 1);
    char proximo[32] = "";
    /* Copia: el texto de la columna deja de valer al finalizar. */
    snprintf(proximo, sizeof(proximo), "%s", texto ? texto : "");
    int intervalo = sqlite3_column_int(stmt, 2);
    sqlite3_finalize(stmt);

    if (!activo || !proximo[0])
    {
        return 0;
    }

    time_t ahora = time(NULL);
    struct tm tm_prox = {0};

#ifdef _WIN32
    sscanf_s(proximo, "%d-%d-%d %d:%d",
#else
    sscanf(proximo, "%d-%d-%d %d:%d",
#endif
             &tm_prox.tm_year, &tm_prox.tm_mon, &tm_prox.tm_mday, &tm_prox.tm_hour,
             &tm_prox.tm_min);
    tm_prox.tm_year -= 1900;
    tm_prox.tm_mon -= 1;
    tm_prox.tm_isdst = -1;

    time_t t_prox = mktime(&tm_prox);
    if (t_prox == -1)
    {
        return 0;
    }

    if (difftime(ahora, t_prox) >= 0 && crear_backup("Auto-backup programado"))
    {
        /* Actualizar proximo backup usando el intervalo */
        sqlite3_stmt *upd;
        char sql_upd[256];
        snprintf_s(sql_upd, sizeof(sql_upd),
                   "UPDATE backup_config SET proximo_backup = datetime('now','localtime','+%d "
                   "hours') WHERE id = 1",
                   intervalo);
        if (sqlite3_prepare_v2(db, sql_upd, -1, &upd, NULL) == SQLITE_OK)
        {
            sqlite3_step(upd);
            sqlite3_finalize(upd);
        }
        app_log_event("BACKUP", "Auto-backup ejecutado");
        printf("[Auto-Backup] Backup creado automaticamente.\n");
        return 1;
    }
    return 0;
}

static void importar_db_externa(void)
{
    mostrar_pantalla("IMPORTAR DB EXTERNA");
    printf("  Permite restaurar una base .db exportada por MiFutbolMobile\n");
    printf("  (o cualquier backup SQLite compatible) en este perfil.\n\n");

    char ruta[MAX_BUFFER];
    input_texto_libre("Ruta completa del archivo .db: ", ruta, sizeof(ruta));
    if (ruta[0] == '\0')
    {
        ui_aviso("Importacion cancelada.\n");
        pause_console();
        return;
    }
    if (!file_exists_regular(ruta))
    {
        ui_error("Error: el archivo no existe:\n  %s\n", ruta);
        pause_console();
        return;
    }

    char db_path[MAX_BUFFER];
    if (!construir_ruta_db(db_path, sizeof(db_path)))
    {
        ui_error("Error: no se pudo determinar la ruta de la base de datos.\n");
        pause_console();
        return;
    }

    ui_aviso("\nADVERTENCIA: se reemplazara la base actual:\n  %s\n", db_path);
    printf("  por el archivo:\n  %s\n", ruta);
    printf("  Se creara un backup de seguridad antes de continuar.\n");
    if (!confirmar("  Desea continuar"))
    {
        ui_aviso("Importacion cancelada.\n");
        app_log_event("BACKUP", "Importacion de DB externa cancelada");
        pause_console();
        return;
    }

    if (!crear_backup("Antes de importar DB externa"))
    {
        ui_error("Error: no se pudo crear el backup de seguridad.\n");
        pause_console();
        return;
    }
    if (!restaurar_base_desde(ruta, db_path))
    {
        ui_error("Error: no se pudo copiar la base externa.\n");
        app_log_event("BACKUP", "Fallo importacion de DB externa");
        pause_console();
        return;
    }

    ui_exito("\nBase de datos importada correctamente.\n");
    printf("IMPORTANTE: reinicie MiFutbolC para usar los datos importados.\n");
    app_log_event("BACKUP", "DB externa importada correctamente");
    pause_console();
}

void menu_backup_restore(void)
{
    MenuItem items[] = {{1, "Crear backup", &pedir_y_crear_backup},
        {2, "Listar backups", &mostrar_lista_backups},
        {3, "Restaurar backup", &pedir_y_restaurar_backup},
        {4, "Eliminar backup", &pedir_y_eliminar_backup},
        {5, "Auto-Backup", &menu_auto_backup},
        {6, "Importar DB externa (PC/Movil)", &importar_db_externa},
        {0, "Volver", NULL}
    };
    ejecutar_menu("BACKUP Y RESTAURACION", items, 7);
}

#ifdef UNIT_TEST
int backup_test_restaurar_base_desde(const char *source_path, const char *db_path)
{
    return restaurar_base_desde(source_path, db_path);
}
#endif
