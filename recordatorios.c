#include "recordatorios.h"
#include "utils.h"
#include "menu.h"
#include "db.h"
#include "cJSON.h"
#include "export_partidos_helpers.h"
#include "backup.h"
#include <stdckdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

/* Ubicacion anterior, relativa a la carpeta desde donde se abre la app: solo
 * funcionaba si "Importaciones" ya existia ahi. Quien la tenga la sigue usando. */
#define RUTA_ANTERIOR "Importaciones/recordatorios.json"
#define MAX_NOTA 512
#define MAX_TEMATICA 64
#define MAX_FECHA 64

#define PERIODICIDAD_UNA_VEZ   0
#define PERIODICIDAD_DIARIO    1
#define PERIODICIDAD_SEMANAL   2
#define PERIODICIDAD_MENSUAL   3

typedef struct
{
    long long id;
    char fecha[MAX_FECHA];
    char nota[MAX_NOTA];
    char tematica[MAX_TEMATICA];
    int periodicidad;
    char fecha_fin[MAX_FECHA];
} Reminder;

const char *recordatorios_ruta(void)
{
    static char ruta[1200];
    if (app_validate_file_exists(RUTA_ANTERIOR))
    {
        return RUTA_ANTERIOR;
    }
    app_build_path(ruta, sizeof(ruta), get_data_dir(), "recordatorios.json");
    return ruta;
}

static const char *periodicidad_str(int p)
{
    switch (p)
    {
    case PERIODICIDAD_DIARIO:
        return "Diario";
    case PERIODICIDAD_SEMANAL:
        return "Semanal";
    case PERIODICIDAD_MENSUAL:
        return "Mensual";
    default:
        return "Una vez";
    }
}

static FILE *open_file_portable(const char *path, const char *mode)
{
#if defined(_WIN32) && defined(_MSC_VER)
    FILE *f = NULL;
    if (fopen_s(&f, path, mode) != 0)
    {
        return NULL;
    }
    return f;
#else
    return fopen(path, mode);
#endif
}

static size_t safe_strlen_s(const char *s, size_t max_len)
{
    size_t i = 0;
    if (!s)
    {
        return 0;
    }
    while (i < max_len && s[i])
    {
        ++i;
    }
    return i;
}

static char *read_text_file(const char *path)
{
    FILE *f = open_file_portable(path, "rb");
    if (!f)
    {
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len <= 0)
    {
        fclose(f);
        return NULL;
    }

    char *buf = (char*)malloc((size_t)len + 1);
    if (!buf)
    {
        fclose(f);
        return NULL;
    }

    size_t read = fread(buf, 1, (size_t)len, f);
    fclose(f);

    buf[read] = '\0';

    return buf;
}

static void reminder_from_json(Reminder *dst, cJSON const *it, int fallback_id)
{
    cJSON const *jid = cJSON_GetObjectItemCaseSensitive(it, "id");
    cJSON const *jfecha = cJSON_GetObjectItemCaseSensitive(it, "fecha");
    cJSON const *jnota = cJSON_GetObjectItemCaseSensitive(it, "nota");
    cJSON const *jtema = cJSON_GetObjectItemCaseSensitive(it, "tematica");
    cJSON const *jper = cJSON_GetObjectItemCaseSensitive(it, "periodicidad");
    cJSON const *jfin = cJSON_GetObjectItemCaseSensitive(it, "fecha_fin");

    dst->id = jid && cJSON_IsNumber(jid) ? (long long)jid->valuedouble : fallback_id;
    strncpy_s(dst->fecha, MAX_FECHA, jfecha && cJSON_IsString(jfecha) ? jfecha->valuestring : "", MAX_FECHA - 1);
    dst->fecha[MAX_FECHA - 1] = '\0';
    strncpy_s(dst->nota, MAX_NOTA, jnota && cJSON_IsString(jnota) ? jnota->valuestring : "", MAX_NOTA - 1);
    dst->nota[MAX_NOTA - 1] = '\0';
    strncpy_s(dst->tematica, MAX_TEMATICA, jtema && cJSON_IsString(jtema) ? jtema->valuestring : "", MAX_TEMATICA - 1);
    dst->tematica[MAX_TEMATICA - 1] = '\0';
    dst->periodicidad = jper && cJSON_IsNumber(jper) ? (int)jper->valuedouble : PERIODICIDAD_UNA_VEZ;
    strncpy_s(dst->fecha_fin, MAX_FECHA, jfin && cJSON_IsString(jfin) ? jfin->valuestring : "", MAX_FECHA - 1);
    dst->fecha_fin[MAX_FECHA - 1] = '\0';
}

static Reminder *parse_reminders_array(const cJSON *root, int *out_count)
{
    int count = cJSON_GetArraySize(root);
    Reminder *arr = (Reminder*)calloc((size_t)count, sizeof(Reminder));
    if (!arr)
    {
        return NULL;
    }

    for (int i = 0; i < count; i++)
    {
        cJSON const *it = cJSON_GetArrayItem(root, i);
        if (cJSON_IsObject(it))
        {
            reminder_from_json(&arr[i], it, i + 1);
        }
        else
        {
            arr[i].id = i + 1;
            arr[i].fecha[0] = '\0';
            arr[i].nota[0] = '\0';
            arr[i].tematica[0] = '\0';
            arr[i].periodicidad = PERIODICIDAD_UNA_VEZ;
            arr[i].fecha_fin[0] = '\0';
        }
    }

    *out_count = count;
    return arr;
}

/* Definida en la seccion AGENDA. */
static int parse_storage_datetime_to_tm(const char *s, struct tm *out_tm);

static Reminder *load_reminders_from_path(const char *path, int *out_count)
{
    if (!out_count || !path)
    {
        return NULL;
    }

    *out_count = 0;
    char *buf = read_text_file(path);
    if (!buf)
    {
        return NULL;
    }

    cJSON *root = cJSON_Parse(buf);
    free(buf);
    if (!root || !cJSON_IsArray(root))
    {
        if (root)
        {
            cJSON_Delete(root);
        }
        return NULL;
    }

    Reminder *arr = parse_reminders_array(root, out_count);

    cJSON_Delete(root);
    return arr;
}

/* out_count queda en -1 si hay un archivo con datos que no se pudo leer: guardar
 * encima los perderia. */
static Reminder *load_reminders(int *out_count)
{
    const char *ruta = recordatorios_ruta();
    Reminder *arr = load_reminders_from_path(ruta, out_count);
    struct stat info;
    if (!arr && stat(ruta, &info) == 0 && info.st_size > 0)
    {
        *out_count = -1;
    }
    return arr;
}

static int write_reminders_to_file(const Reminder *arr, int count, const char *path)
{
    if (count > 0 && !arr)
    {
        return 0;
    }
    cJSON *root = cJSON_CreateArray();
    if (!root)
    {
        return 0;
    }

    for (int i = 0; i < count; i++)
    {
        /* count > 0 garantiza arr != NULL (ver guarda al inicio). */
        const Reminder *r = &arr[i];
        long long id_value = r->id;
        const char *fecha = r->fecha;
        const char *nota = r->nota;
        const char *tematica = r->tematica;
        int periodicidad = r->periodicidad;
        const char *fecha_fin = r->fecha_fin;

        /* Sin memoria se cancela el guardado: seguir reescribiria el archivo
         * sin este recordatorio y lo perderia. */
        cJSON *obj = cJSON_CreateObject();
        if (!obj || !cJSON_AddItemToArray(root, obj))
        {
            cJSON_Delete(obj);
            cJSON_Delete(root);
            return 0;
        }
        /* obj ya cuelga de root: borrar root lo libera. */
        if (!cJSON_AddNumberToObject(obj, "id", (double)id_value) ||
                !cJSON_AddStringToObject(obj, "fecha", fecha) ||
                !cJSON_AddStringToObject(obj, "nota", nota) ||
                !cJSON_AddStringToObject(obj, "tematica", tematica) ||
                !cJSON_AddNumberToObject(obj, "periodicidad", (double)periodicidad) ||
                !cJSON_AddStringToObject(obj, "fecha_fin", fecha_fin))
        {
            cJSON_Delete(root);
            return 0;
        }
    }

    char *out = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!out)
    {
        return 0;
    }

    /* Use bounded length to avoid unbounded reads (c:S3519). Cap at 10 MiB. */
    size_t out_len = safe_strlen_s(out, (size_t)10 * 1024 * 1024);
    int ok = app_escribir_archivo_atomico(path, out, out_len);
    free(out);
    return ok;
}

static int save_reminders(const Reminder *arr, int count)
{
    return write_reminders_to_file(arr, count, recordatorios_ruta());
}

static Reminder *load_reminders_from_file(const char *path, int *out_count)
{
    return load_reminders_from_path(path, out_count);
}

static long long obtener_siguiente_id_local(const Reminder *arr, int count)
{
    long long max = 0;
    for (int i = 0; i < count; i++)
    {
        if (arr[i].id > max)
        {
            max = arr[i].id;
        }
    }
    return max + 1;
}

static void listar_recordatorios(const Reminder *arr, int count)
{
    if (count <= 0)
    {
        mostrar_no_hay_registros("recordatorios");
        return;
    }

    for (int i = 0; i < count; i++)
    {
        char tematica_mostrar[MAX_TEMATICA + 32];
        const char *sufijo = periodicidad_str(arr[i].periodicidad);
        if (arr[i].periodicidad == PERIODICIDAD_UNA_VEZ)
        {
            strncpy_s(tematica_mostrar, sizeof(tematica_mostrar), arr[i].tematica, sizeof(tematica_mostrar) - 1);
        }
        else
        {
            snprintf(tematica_mostrar, sizeof(tematica_mostrar), "%s (%s)", arr[i].tematica, sufijo);
        }
        tematica_mostrar[sizeof(tematica_mostrar) - 1] = '\0';

        printf("[%lld] %s - %s\n", arr[i].id, tematica_mostrar, arr[i].fecha);
        if (arr[i].fecha_fin[0] != '\0')
        {
            printf("    Hasta: %s\n", arr[i].fecha_fin);
        }
        printf("    %s\n", arr[i].nota);
        printf("----------------------------------------\n");
    }
}

static void elegir_tematica(char *out, int size)
{
    const char *opciones[] = {"Partidos", "Canchas", "Equipos", "Financiamiento", "Torneos", "Bienestar", "Otra"};
    int n = (int)(sizeof(opciones) / sizeof(opciones[0]));
    printf("Elija temática:\n");
    for (int i = 0; i < n; i++)
    {
        printf("%d. %s\n", i + 1, opciones[i]);
    }
    int sel = input_int_rango(">", 1, n);
    if (sel >= 1 && sel <= n - 1)
    {
        strncpy_s(out, size, opciones[sel - 1], size - 1);
        out[size - 1] = '\0';
    }
    else if (sel == n)
    {
        input_string("Ingrese temática personalizada:", out, size);
    }
    else
    {
        strncpy_s(out, size, "General", size - 1);
        out[size - 1] = '\0';
    }
}

static void elegir_periodicidad(char *out, int size)
{
    printf("Elija periodicidad:\n");
    printf("0. Una vez\n");
    printf("1. Diario\n");
    printf("2. Semanal\n");
    printf("3. Mensual\n");
    int sel = input_int_rango(">", 0, 3);
    snprintf(out, (size_t)size, "%d", sel);
    out[size - 1] = '\0';
}

/* input_date completa lo vacio con la fecha de hoy, y aca vacio es "sin fin". */
static void pedir_fecha_fin(char fecha_fin[MAX_FECHA])
{
    for (;;)
    {
        char texto[MAX_FECHA] = "";
        struct tm tm;
        input_texto_libre("Fecha fin (dd/mm/yyyy hh:mm) - opcional, dejar vacío si no aplica:", texto,
                          sizeof(texto));
        if (texto[0] == '\0')
        {
            fecha_fin[0] = '\0';
            return;
        }
        if (parse_storage_datetime_to_tm(texto, &tm))
        {
            convert_display_date_to_storage(texto, fecha_fin, MAX_FECHA);
            return;
        }
        ui_error("Fecha invalida.\n");
    }
}

static void agregar_recordatorio(void)
{
    int count = 0;
    Reminder *arr = load_reminders(&count);

    if (count < 0)
    {
        ui_error("No se pudo leer el archivo de recordatorios: no se agrega para no perder "
                 "los que tiene.\n");
        return;
    }

    Reminder nuevo;
    memset(&nuevo, 0, sizeof(nuevo));
    nuevo.id = obtener_siguiente_id_local(arr, count);
    input_date("Fecha (dd/mm/yyyy hh:mm):", nuevo.fecha, MAX_FECHA);
    input_string_extended("Nota:", nuevo.nota, MAX_NOTA);
    elegir_tematica(nuevo.tematica, MAX_TEMATICA);

    char per_buf[16];
    elegir_periodicidad(per_buf, sizeof(per_buf));
    nuevo.periodicidad = texto_a_int(per_buf, 0);
    if (nuevo.periodicidad != PERIODICIDAD_UNA_VEZ)
    {
        pedir_fecha_fin(nuevo.fecha_fin);
    }

    size_t new_count = (size_t)count + 1;
    Reminder *newarr = (Reminder*)realloc(arr, sizeof(Reminder) * new_count);
    if (!newarr)
    {
        mostrar_error_operacion("recordatorio", "agregar");
        free(arr);
        return;
    }
    newarr[(size_t)count] = nuevo;
    if (!save_reminders(newarr, (int)new_count))
    {
        mostrar_error_operacion("recordatorio", "guardar");
    }
    else
    {
        ui_puts("Recordatorio agregado.");
    }
    free(newarr);
}

static int find_index_by_id(const Reminder *arr, int count, long long id)
{
    for (int i = 0; i < count; i++)
    {
        if (arr[i].id == id)
        {
            return i;
        }
    }
    return -1;
}

static void editar_fecha_recordatorio(Reminder *r)
{
    if (!r)
    {
        return;
    }
    printf("Valor actual fecha: %s\n", r->fecha);
    input_date("Nueva fecha (dd/mm/yyyy hh:mm):", r->fecha, MAX_FECHA);
}

static void editar_nota_recordatorio(Reminder *r)
{
    char buf[MAX_NOTA];
    if (!r)
    {
        return;
    }

    printf("Valor actual nota:\n%s\n", r->nota);
    input_string_extended("Nueva nota:", buf, MAX_NOTA);
    if (buf[0] != '\0')
    {
        strncpy_s(r->nota, MAX_NOTA, buf, MAX_NOTA - 1);
        r->nota[MAX_NOTA - 1] = '\0';
    }
}

static void editar_tematica_recordatorio(Reminder *r)
{
    char tema[MAX_TEMATICA];
    if (!r)
    {
        return;
    }

    printf("Valor actual temática: %s\n", r->tematica);
    elegir_tematica(tema, MAX_TEMATICA);
    if (tema[0] != '\0')
    {
        strncpy_s(r->tematica, MAX_TEMATICA, tema, MAX_TEMATICA - 1);
        r->tematica[MAX_TEMATICA - 1] = '\0';
    }
}

static void editar_recordatorio(void)
{
    int count = 0;
    Reminder *arr = load_reminders(&count);
    if (!arr || count == 0)
    {
        mostrar_no_hay_registros("recordatorios");
        free(arr);
        return;
    }

    listar_recordatorios(arr, count);
    long long id = input_int("Ingrese ID a editar:");
    int idx = find_index_by_id(arr, count, id);
    if (idx < 0)
    {
        mostrar_no_existe("recordatorio");
        free(arr);
        return;
    }

    printf("\n¿Que desea modificar?\n");
    printf("1) Todos los atributos\n");
    printf("2) Solo fecha\n");
    printf("3) Solo nota\n");
    printf("4) Solo temática\n");
    printf("5) Cancelar\n");
    int opcion = input_int_rango(">", 1, 5);

    if (opcion == 5)
    {
        ui_puts("Edicion cancelada.");
        free(arr);
        return;
    }

    if (opcion == 1 || opcion == 2)
    {
        editar_fecha_recordatorio(&arr[idx]);
    }
    if (opcion == 1 || opcion == 3)
    {
        editar_nota_recordatorio(&arr[idx]);
    }
    if (opcion == 1 || opcion == 4)
    {
        editar_tematica_recordatorio(&arr[idx]);
    }

    if (!save_reminders(arr, count))
    {
        mostrar_error_operacion("recordatorio", "actualizar");
    }
    else
    {
        ui_puts("Recordatorio actualizado.");
    }
    free(arr);
}

static void eliminar_recordatorio(void)
{
    int count = 0;
    Reminder *arr = load_reminders(&count);
    if (!arr || count == 0)
    {
        mostrar_no_hay_registros("recordatorios");
        free(arr);
        return;
    }

    listar_recordatorios(arr, count);
    long long id = input_int("Ingrese ID a eliminar:");
    int idx = find_index_by_id(arr, count, id);
    if (idx < 0)
    {
        mostrar_no_existe("recordatorio");
        free(arr);
        return;
    }

    if (!confirmar("Confirma eliminar este recordatorio?"))
    {
        free(arr);
        return;
    }

    for (int i = idx; i < count - 1; i++)
    {
        arr[i] = arr[i + 1];
    }
    if (!save_reminders(arr, count - 1))
    {
        mostrar_error_operacion("recordatorio", "eliminar");
    }
    else
    {
        ui_puts("Recordatorio eliminado.");
    }
    free(arr);
}

static void filtrar_por_tematica(void)
{
    int count = 0;
    Reminder *arr = load_reminders(&count);
    if (!arr || count == 0)
    {
        mostrar_no_hay_registros("recordatorios");
        free(arr);
        return;
    }

    char tema[MAX_TEMATICA];
    input_string("Ingrese temática a filtrar:", tema, MAX_TEMATICA);
    int found = 0;
    for (int i = 0; i < count; i++)
    {
        if (strcasecmp(arr[i].tematica, tema) == 0)
        {
            if (!found)
            {
                ui_printf("Recordatorios con temática: %s\n", tema);
            }
            char tematica_mostrar[MAX_TEMATICA + 32];
            const char *sufijo = periodicidad_str(arr[i].periodicidad);
            if (arr[i].periodicidad == PERIODICIDAD_UNA_VEZ)
            {
                strncpy_s(tematica_mostrar, sizeof(tematica_mostrar), arr[i].tematica, sizeof(tematica_mostrar) - 1);
            }
            else
            {
                snprintf(tematica_mostrar, sizeof(tematica_mostrar), "%s (%s)", arr[i].tematica, sufijo);
            }
            tematica_mostrar[sizeof(tematica_mostrar) - 1] = '\0';
            ui_printf("[%lld] %s - %s\n    %s\n", arr[i].id, tematica_mostrar, arr[i].fecha, arr[i].nota);
            found = 1;
        }
    }

    if (!found)
    {
        ui_puts("No se encontraron recordatorios con esa temática.");
    }
    free(arr);
}

static void export_recordatorios(void)
{
    int count = 0;
    Reminder *arr = load_reminders(&count);
    if (!arr || count == 0)
    {
        mostrar_no_hay_registros("recordatorios");
        free(arr);
        return;
    }

    char path[1200];
    input_texto_libre("Archivo de destino (Enter: recordatorios.json en Exportaciones): ", path, sizeof(path));
    if (path[0] == '\0')
    {
        app_build_path(path, sizeof(path), get_export_dir(), "recordatorios.json");
    }

    if (write_reminders_to_file(arr, count, path))
    {
        ui_printf("Recordatorios exportados a %s\n", path);
    }
    else
    {
        mostrar_error_operacion("recordatorios", "exportar");
    }
    free(arr);
}

static int merge_and_save_reminders(Reminder *newarr, int new_count)
{
    int exist_count = 0;
    Reminder *exist = load_reminders(&exist_count);
    if (exist_count < 0)
    {
        free(exist);
        return 0;
    }

    size_t merged_count = (size_t)exist_count + (size_t)new_count;

    /* Comprobar overflow en la multiplicación */
    if (merged_count > SIZE_MAX / sizeof(Reminder))
    {
        free(exist);
        return 0;
    }

    /* calloc: deja los elementos a cero antes de rellenarlos (c:S836). */
    Reminder *merged = (Reminder*)calloc(merged_count, sizeof(Reminder));
    if (!merged)
    {
        free(exist);
        return 0;
    }

    /* Copiar existentes (si los hay) */
    if (exist_count > 0)
    {
        memcpy(merged, exist, sizeof(Reminder) * (size_t)exist_count);
    }

    long long maxid = 0;
    for (int i = 0; i < exist_count; i++)
    {
        if (merged[i].id > maxid)
        {
            maxid = merged[i].id;
        }
    }

    for (int i = 0; i < new_count; i++)
    {
        size_t idx = (size_t)exist_count + (size_t)i;
        newarr[i].id = ++maxid;
        merged[idx] = newarr[i];
    }

    int saved = save_reminders(merged, (int)merged_count);

    free(merged);
    free(exist);
    return saved;
}

static void import_recordatorios(void)
{
    char path[1200];
    input_texto_libre("Archivo a importar (Enter: recordatorios.json en Importaciones): ", path, sizeof(path));
    if (path[0] == '\0')
    {
        app_build_path(path, sizeof(path), get_import_dir(), "recordatorios.json");
    }

    int new_count = 0;
    Reminder *newarr = load_reminders_from_file(path, &new_count);
    if (!newarr || new_count == 0)
    {
        mostrar_error_operacion("recordatorios", "importar");
        free(newarr);
        return;
    }

    printf("1) Reemplazar todos los recordatorios\n2) Unir (fusionar) con los existentes\n");
    int op = input_int_rango(">", 1, 2);
    if (op == 1)
    {
        if (!save_reminders(newarr, new_count))
        {
            mostrar_error_operacion("recordatorios", "guardar");
        }
        else
        {
            ui_puts("Importación completada (reemplazado).");
        }
        free(newarr);
        return;
    }

    if (!merge_and_save_reminders(newarr, new_count))
    {
        mostrar_error_operacion("recordatorios", "importar");
    }
    else
    {
        ui_puts("Importación completada (fusionado).");
    }
    free(newarr);
}

static int fecha_coincide_con_hoy(struct tm const *tm_fecha)
{
    time_t now = time(NULL);
    struct tm tm_hoy;
    if (localtime_s(&tm_hoy, &now) != 0)
    {
        return 0;
    }
    return (tm_fecha->tm_year == tm_hoy.tm_year &&
            tm_fecha->tm_mon == tm_hoy.tm_mon &&
            tm_fecha->tm_mday == tm_hoy.tm_mday);
}


static int fecha_previo_o_hoy(struct tm *tm_fecha)
{
    time_t now = time(NULL);
    struct tm tm_hoy;
    if (localtime_s(&tm_hoy, &now) != 0)
    {
        return 0;
    }
    time_t t_fecha = mktime(tm_fecha);
    time_t t_hoy = mktime(&tm_hoy);
    return (t_fecha <= t_hoy);
}

static int agregar_dias_a_fecha(const char *fecha_orig, int dias, char *out, int size)
{
    struct tm tm;
    if (!parse_storage_datetime_to_tm(fecha_orig, &tm))
    {
        return 0;
    }
    time_t t = mktime(&tm);
    if (t == (time_t)-1)
    {
        return 0;
    }
    t += (time_t)dias * 86400;
    if (localtime_s(&tm, &t) != 0)
    {
        return 0;
    }
    snprintf(out, (size_t)size, "%04d-%02d-%02d %02d:%02d",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
             tm.tm_hour, tm.tm_min);
    out[size - 1] = '\0';
    return 1;
}

/* Del 31 pasa al ultimo dia si el mes siguiente es mas corto. */
static int agregar_meses_a_fecha(const char *fecha_orig, int meses, char *out, int size)
{
    struct tm tm;
    if (!parse_storage_datetime_to_tm(fecha_orig, &tm))
    {
        return 0;
    }
    int dia = tm.tm_mday;
    tm.tm_mday = 1;
    tm.tm_mon += meses;
    if (mktime(&tm) == (time_t)-1)
    {
        return 0;
    }
    int mes = tm.tm_mon;
    tm.tm_mday = dia;
    if (mktime(&tm) == (time_t)-1)
    {
        return 0;
    }
    if (tm.tm_mon != mes)
    {
        tm.tm_mday = 0; /* mktime lo lleva al ultimo dia del mes anterior */
        (void)mktime(&tm);
    }
    snprintf(out, (size_t)size, "%04d-%02d-%02d %02d:%02d",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
             tm.tm_hour, tm.tm_min);
    out[size - 1] = '\0';
    return 1;
}

static int fecha_str_vacia_o_nula(const char *s)
{
    return !s || s[0] == '\0';
}

static int fecha_pasada_o_hoy(const char *fecha_str)
{
    struct tm tm;
    if (!parse_storage_datetime_to_tm(fecha_str, &tm))
    {
        return 0;
    }
    return fecha_previo_o_hoy(&tm);
}

static int periodicidad_a_dias(int periodicidad)
{
    switch (periodicidad)
    {
    case PERIODICIDAD_DIARIO:
        return 1;
    case PERIODICIDAD_SEMANAL:
        return 7;
    case PERIODICIDAD_MENSUAL:
        return 30;
    default:
        return 0;
    }
}

static int fecha_str_es_hoy(const char *fecha_str)
{
    struct tm tm;
    if (!parse_storage_datetime_to_tm(fecha_str, &tm))
    {
        return 0;
    }
    return fecha_coincide_con_hoy(&tm);
}

static int reminder_expirado(const Reminder *r)
{
    if (fecha_str_vacia_o_nula(r->fecha_fin))
    {
        return 0;
    }
    struct tm tm_fin;
    struct tm tm_fecha;
    if (!parse_storage_datetime_to_tm(r->fecha_fin, &tm_fin))
    {
        return 0;
    }
    if (!parse_storage_datetime_to_tm(r->fecha, &tm_fecha))
    {
        return 0;
    }
    return mktime(&tm_fecha) > mktime(&tm_fin);
}

/* Busca si alguna repeticion de @p r cae hoy. Siempre cuenta desde la fecha
 * original, que no se toca. */
static int repeticion_de_hoy(const Reminder *r, int cada_dias, char *nueva_fecha, int size)
{
    for (int n = 1;; n++)
    {
        int ok = r->periodicidad == PERIODICIDAD_MENSUAL
                 ? agregar_meses_a_fecha(r->fecha, n, nueva_fecha, size)
                 : agregar_dias_a_fecha(r->fecha, n * cada_dias, nueva_fecha, size);
        struct tm tm;
        if (!ok || !parse_storage_datetime_to_tm(nueva_fecha, &tm))
        {
            return 0;
        }
        if (fecha_coincide_con_hoy(&tm))
        {
            return 1;
        }
        if (!fecha_previo_o_hoy(&tm))
        {
            return 0;
        }
    }
}

static Reminder crear_dup_reminder(const Reminder *r, const char *nueva_fecha, long long id)
{
    Reminder dup;
    memset(&dup, 0, sizeof(dup));
    dup.id = id;
    strncpy_s(dup.fecha, MAX_FECHA, nueva_fecha, MAX_FECHA - 1);
    dup.fecha[MAX_FECHA - 1] = '\0';
    strncpy_s(dup.nota, MAX_NOTA, r->nota, MAX_NOTA - 1);
    dup.nota[MAX_NOTA - 1] = '\0';
    strncpy_s(dup.tematica, MAX_TEMATICA, r->tematica, MAX_TEMATICA - 1);
    dup.tematica[MAX_TEMATICA - 1] = '\0';
    dup.periodicidad = r->periodicidad;
    strncpy_s(dup.fecha_fin, MAX_FECHA, r->fecha_fin, MAX_FECHA - 1);
    dup.fecha_fin[MAX_FECHA - 1] = '\0';
    return dup;
}

static int reminder_needs_recurrence(const Reminder *r)
{
    if (r->periodicidad == PERIODICIDAD_UNA_VEZ)
    {
        return 0;
    }
    if (!fecha_pasada_o_hoy(r->fecha))
    {
        return 0;
    }
    if (reminder_expirado(r))
    {
        return 0;
    }
    if (fecha_str_es_hoy(r->fecha))
    {
        return 0;
    }
    return 1;
}

static int expand_array_if_full(Reminder **arr, int actual, int *capacidad)
{
    if (actual < *capacidad)
    {
        return 1;
    }
    int nueva;
    size_t bytes;
    if (ckd_mul(&nueva, *capacidad, 2) || ckd_mul(&bytes, (size_t)nueva, sizeof(Reminder)))
    {
        return 0;
    }
    Reminder *tmp = (Reminder*)realloc(*arr, bytes);
    if (!tmp)
    {
        return 0;
    }
    *arr = tmp;
    *capacidad = nueva; /* solo si realloc funciono: si no, el arreglo sigue del tamano viejo */
    return 1;
}

static void verificar_recordatorios_recurrentes(void)
{
    int count = 0;
    Reminder *arr = load_reminders(&count);
    if (!arr || count == 0)
    {
        mostrar_no_hay_registros("recordatorios");
        free(arr);
        return;
    }

    int nuevos = 0;
    int capacidad = count + 16;
    Reminder *expandido =
        (Reminder*)calloc((size_t)capacidad, sizeof(Reminder));
    if (!expandido)
    {
        mostrar_error_operacion("recordatorios", "memoria");
        free(arr);
        return;
    }
    memcpy(expandido, arr, sizeof(Reminder) * (size_t)count);
    free(arr);
    int actual = count;
    int initial = actual;

    for (int i = 0; i < initial; i++)
    {
        const Reminder *r = &expandido[i];
        if (!reminder_needs_recurrence(r))
        {
            continue;
        }

        int avanzar = periodicidad_a_dias(r->periodicidad);
        if (avanzar == 0)
        {
            continue;
        }

        char nueva_fecha[MAX_FECHA];
        if (!repeticion_de_hoy(r, avanzar, nueva_fecha, MAX_FECHA))
        {
            continue;
        }

        if (!expand_array_if_full(&expandido, actual, &capacidad))
        {
            break;
        }

        Reminder dup = crear_dup_reminder(&expandido[i], nueva_fecha, obtener_siguiente_id_local(expandido, actual));
        expandido[actual++] = dup;
        /* La repeticion sigue en el nuevo; si no, los dos la generarian. expandido
         * pudo moverse: no usar r. */
        expandido[i].periodicidad = PERIODICIDAD_UNA_VEZ;
        nuevos++;
    }

    if (nuevos > 0)
    {
        ui_printf("Se generaron %d recordatorio(s) recurrente(s) para hoy.\n", nuevos);
        if (!save_reminders(expandido, actual))
        {
            mostrar_error_operacion("recordatorios", "guardar");
        }
    }
    else
    {
        ui_puts("No hay recordatorios recurrentes pendientes para hoy.");
    }

    free(expandido);

    verificar_backup_programado();
}

/* ===================== AGENDA (Partidos + Recordatorios) ===================== */
typedef struct
{
    time_t ts;
    char tipo[32];
    char fechastr[64];
    char titulo[128];
    char detalle[512];
} AgendaItem;

static int parse_storage_datetime_to_tm(const char *s, struct tm *out_tm)
{
    if (!s || !out_tm)
    {
        return 0;
    }
    int y=0;
    int m=0;
    int d=0;
    int H=0;
    int M=0;
    /* Intentar formato de almacenamiento: YYYY-MM-DD HH:MM */
    int parts;
#if defined(_WIN32) && defined(_MSC_VER)
    parts = sscanf_s(s, "%4d-%2d-%2d %2d:%2d", &y, &m, &d, &H, &M);
#else
    parts = sscanf(s, "%4d-%2d-%2d %2d:%2d", &y, &m, &d, &H, &M);
#endif
    if (parts >= 3)
    {
        memset(out_tm, 0, sizeof(*out_tm));
        out_tm->tm_year = y - 1900;
        out_tm->tm_mon = m - 1;
        out_tm->tm_mday = d;
        out_tm->tm_hour = (parts >= 4) ? H : 0;
        out_tm->tm_min = (parts >= 5) ? M : 0;
        out_tm->tm_sec = 0;
        out_tm->tm_isdst = -1;
        return 1;
    }

    /* Fallback: aceptar formato dd/mm/YYYY HH:MM (por compatibilidad con JSON viejo) */
#if defined(_WIN32) && defined(_MSC_VER)
    parts = sscanf_s(s, "%2d/%2d/%4d %2d:%2d", &d, &m, &y, &H, &M);
#else
    parts = sscanf(s, "%2d/%2d/%4d %2d:%2d", &d, &m, &y, &H, &M);
#endif
    if (parts >= 3)
    {
        memset(out_tm, 0, sizeof(*out_tm));
        out_tm->tm_year = y - 1900;
        out_tm->tm_mon = m - 1;
        out_tm->tm_mday = d;
        out_tm->tm_hour = (parts >= 4) ? H : 0;
        out_tm->tm_min = (parts >= 5) ? M : 0;
        out_tm->tm_sec = 0;
        out_tm->tm_isdst = -1;
        return 1;
    }

    return 0;
}

static time_t parse_datetime_ts(const char *s)
{
    struct tm tm_struct;
    if (!parse_storage_datetime_to_tm(s, &tm_struct))
    {
        return (time_t)0;
    }
    return mktime(&tm_struct);
}

static int agenda_item_cmp(const void *a, const void *b)
{
    const AgendaItem *x = a;
    const AgendaItem *y = b;
    if (x->ts < y->ts)
    {
        return -1;
    }
    if (x->ts > y->ts)
    {
        return 1;
    }
    return 0;
}
/* Helpers para manejo seguro del array dinámico de AgendaItem */
static int append_agenda_item(AgendaItem **items, size_t *cap, size_t *nitems, const AgendaItem *src)
{
    if (*nitems >= *cap)
    {
        size_t newcap = 16;
        size_t bytes;
        if ((*cap != 0 && ckd_mul(&newcap, *cap, 2)) ||
                ckd_mul(&bytes, newcap, sizeof(AgendaItem)))
        {
            return 0;
        }
        AgendaItem *tmp = (AgendaItem*)realloc(*items, bytes);
        if (!tmp)
        {
            return 0;
        }
        *items = tmp;
        *cap = newcap;
    }
    (*items)[(*nitems)++] = *src;
    return 1;
}

static int add_reminders_to_items(AgendaItem **items, size_t *cap, size_t *nitems)
{
    int rcount = 0;
    Reminder *rarr = load_reminders(&rcount);
    if (!rarr || rcount == 0)
    {
        free(rarr);
        return 1; /* no hay recordatorios, no es error */
    }

    for (int i = 0; i < rcount; i++)
    {
        AgendaItem it;
        memset(&it, 0, sizeof(it));
        it.ts = parse_datetime_ts(rarr[i].fecha);
        strncpy_s(it.tipo, sizeof(it.tipo), "Recordatorio", sizeof(it.tipo)-1);
        strncpy_s(it.fechastr, sizeof(it.fechastr), rarr[i].fecha, sizeof(it.fechastr)-1);

        char titulo_tmp[128];
        const char *sufijo = periodicidad_str(rarr[i].periodicidad);
        if (rarr[i].periodicidad == PERIODICIDAD_UNA_VEZ)
        {
            strncpy_s(titulo_tmp, sizeof(titulo_tmp), rarr[i].tematica, sizeof(titulo_tmp)-1);
        }
        else
        {
            snprintf(titulo_tmp, sizeof(titulo_tmp), "%s (%s)", rarr[i].tematica, sufijo);
        }
        strncpy_s(it.titulo, sizeof(it.titulo), titulo_tmp, sizeof(it.titulo)-1);
        strncpy_s(it.detalle, sizeof(it.detalle), rarr[i].nota, sizeof(it.detalle)-1);

        if (!append_agenda_item(items, cap, nitems, &it))
        {
            free(rarr);
            mostrar_error_operacion("agenda", "memoria");
            return 0;
        }
    }
    free(rarr);
    return 1;
}

static int add_partidos_to_items(AgendaItem **items, size_t *cap, size_t *nitems)
{
    sqlite3_stmt *stmt = prepare_partido_query("ORDER BY p.fecha_hora ASC");
    if (!stmt)
    {
        return 1; /* no hay partidos o error silencioso */
    }

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        AgendaItem it;
        memset(&it, 0, sizeof(it));
        const unsigned char *cancha = sqlite3_column_text(stmt, 0);
        const unsigned char *fecha = sqlite3_column_text(stmt, 1);
        const unsigned char *camiseta = sqlite3_column_text(stmt, 4);
        const unsigned char *resultado = sqlite3_column_text(stmt, 5);
        const unsigned char *comentario = sqlite3_column_text(stmt, 11);

        const char *fecha_s = fecha ? (const char*)fecha : "";
        it.ts = parse_datetime_ts(fecha_s);
        strncpy_s(it.tipo, sizeof(it.tipo), "Partido", sizeof(it.tipo)-1);
        strncpy_s(it.fechastr, sizeof(it.fechastr), fecha_s, sizeof(it.fechastr)-1);
        char titulo_tmp[128];
        snprintf(titulo_tmp, sizeof(titulo_tmp), "%s - %s",
                 cancha ? (const char*)cancha : "Cancha",
                 camiseta ? (const char*)camiseta : "");
        strncpy_s(it.titulo, sizeof(it.titulo), titulo_tmp, sizeof(it.titulo)-1);
        char detalle_tmp[512];
        snprintf(detalle_tmp, sizeof(detalle_tmp), "Resultado: %s %s",
                 resultado ? (const char*)resultado : "",
                 comentario ? (const char*)comentario : "");
        strncpy_s(it.detalle, sizeof(it.detalle), detalle_tmp, sizeof(it.detalle)-1);

        if (!append_agenda_item(items, cap, nitems, &it))
        {
            sqlite3_finalize(stmt);
            mostrar_error_operacion("agenda", "memoria");
            return 0;
        }
    }
    sqlite3_finalize(stmt);
    return 1;
}

static void mostrar_agenda(void)
{
    size_t cap = 0;
    size_t nitems = 0;
    AgendaItem *items = NULL;

    /* Inicialmente reservar una capacidad pequeña; append_agenda_item la aumentará */
    cap = 16;
    items = (AgendaItem*)malloc(sizeof(AgendaItem) * cap);
    if (!items)
    {
        mostrar_error_operacion("agenda", "memoria");
        return;
    }

    if (!add_reminders_to_items(&items, &cap, &nitems))
    {
        free(items);
        return;
    }
    if (!add_partidos_to_items(&items, &cap, &nitems))
    {
        free(items);
        return;
    }

    if (nitems == 0)
    {
        ui_puts("No hay entradas en la agenda.");
        free(items);
        return;
    }

    qsort(items, nitems, sizeof(AgendaItem), agenda_item_cmp);

    time_t now = time(NULL);

    ui_puts("=== Agenda: Próximos eventos ===");
    int shown = 0;
    for (size_t i = 0; i < nitems; i++)
    {
        if (items[i].ts >= now)
        {
            ui_printf("%s | %s - %s\n", items[i].fechastr, items[i].tipo, items[i].titulo);
            ui_printf("    %s\n", items[i].detalle);
            ui_puts("----------------------------------------");
            shown = 1;
        }
    }
    if (!shown)
    {
        ui_puts("(No hay eventos futuros)");
    }

    ui_puts("\n=== Agenda: Eventos pasados ===");
    shown = 0;
    for (size_t i = 0; i < nitems; i++)
    {
        if (items[i].ts < now && items[i].ts != (time_t)0)
        {
            ui_printf("%s | %s - %s\n", items[i].fechastr, items[i].tipo, items[i].titulo);
            ui_printf("    %s\n", items[i].detalle);
            ui_puts("----------------------------------------");
            shown = 1;
        }
    }
    if (!shown)
    {
        ui_puts("(No hay eventos pasados)");
    }

    free(items);
}

static void accion_listar_recordatorios(void)
{
    app_log_event("RECORDATORIOS", "Opcion seleccionada: Listar recordatorios");
    int count = 0;
    Reminder *arr = load_reminders(&count);
    listar_recordatorios(arr, count);
    free(arr);
    pause_console();
}

static void accion_agregar_recordatorio(void)
{
    app_log_event("RECORDATORIOS", "Opcion seleccionada: Agregar recordatorio");
    agregar_recordatorio();
    pause_console();
}

static void accion_editar_recordatorio(void)
{
    app_log_event("RECORDATORIOS", "Opcion seleccionada: Editar recordatorio");
    editar_recordatorio();
    pause_console();
}

static void accion_eliminar_recordatorio(void)
{
    app_log_event("RECORDATORIOS", "Opcion seleccionada: Eliminar recordatorio");
    eliminar_recordatorio();
    pause_console();
}

static void accion_filtrar_recordatorios(void)
{
    app_log_event("RECORDATORIOS", "Opcion seleccionada: Filtrar por tematica");
    filtrar_por_tematica();
    pause_console();
}

static void accion_exportar_recordatorios(void)
{
    app_log_event("RECORDATORIOS", "Opcion seleccionada: Exportar recordatorios");
    export_recordatorios();
    pause_console();
}

static void accion_importar_recordatorios(void)
{
    app_log_event("RECORDATORIOS", "Opcion seleccionada: Importar recordatorios");
    import_recordatorios();
    pause_console();
}

static void accion_mostrar_agenda(void)
{
    app_log_event("RECORDATORIOS", "Opcion seleccionada: Agenda");
    mostrar_agenda();
    pause_console();
}

static void accion_verificar_recurrentes(void)
{
    app_log_event("RECORDATORIOS", "Opcion seleccionada: Verificar recordatorios recurrentes");
    verificar_recordatorios_recurrentes();
    pause_console();
}

void menu_recordatorios(void)
{
    MenuItem items[] =
    {
        {1, "Listar recordatorios", &accion_listar_recordatorios},
        {2, "Agregar recordatorio", &accion_agregar_recordatorio},
        {3, "Editar recordatorio", &accion_editar_recordatorio},
        {4, "Eliminar recordatorio", &accion_eliminar_recordatorio},
        {5, "Filtrar por tematica", &accion_filtrar_recordatorios},
        {6, "Exportar recordatorios", &accion_exportar_recordatorios},
        {7, "Importar recordatorios", &accion_importar_recordatorios},
        {8, "Agenda", &accion_mostrar_agenda},
        {9, "Verificar recordatorios recurrentes", &accion_verificar_recurrentes},
        {0, "Volver", NULL}
    };

    ejecutar_menu("RECORDATORIOS", items, 10);
}
