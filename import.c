
#include "import.h"
#include "cJSON.h"
#include "db.h"
#include "menu.h"
#include "partido.h"
#include "settings.h"
#include "sqlite3.h"
#include "utils.h"
#include <ctype.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define PATH_SEP "\\"
#else
#define PATH_SEP "/"
#endif

// Forward declaration - Estructura para agrupar datos de un partido
typedef struct
{
    sqlite3_int64 cancha_id;
    const char *fecha;
    const char *mes_anio;
    int goles;
    int asistencias;
    int camiseta_id;
    int resultado;
    int clima;
    int dia;
    int rendimiento_general;
    int cansancio;
    int estado_animo;
    const char *comentario_personal;
    int atajaste; /* 0 = el archivo no lo dice */
} PartidoData;

typedef int (*PartidoLineParser)(const char *line);

// Estructura para entrada de datos de partido (para reducir parametros)
typedef struct
{
    const char *cancha;
    const char *fecha;
    int goles;
    int asistencias;
    const char *camiseta;
    int resultado;
    int clima;
    int dia;
    int rendimiento_general;
    int cansancio;
    int estado_animo;
    const char *comentario;
    int atajaste;
} PartidoInput;

typedef struct
{
    const char *cancha;
    const char *fecha;
    int goles;
    int asistencias;
    const char *camiseta;
    const char *resultado_str;
    const char *clima_str;
    const char *dia_str;
    int rendimiento_general;
    int cansancio;
    int estado_animo;
    const char *comentario;
    int atajaste;
} PartidoRawInput;

typedef struct CamisetaData CamisetaData;
typedef int (*CamisetaLineParser)(const char *line, CamisetaData *out);
typedef struct LesionData LesionData;
typedef int (*LesionLineParser)(const char *line, LesionData *out);
typedef struct EstadisticaData EstadisticaData;
typedef int (*EstadisticaLineParser)(const char *line, EstadisticaData *out);

// Macro para obtener camiseta ID (debe definirse antes de las declaraciones forward)
#define obtener_camiseta_id(nombre) obtener_id_por_nombre("camiseta", nombre)

// Forward declaration
static char *read_file_content(const char *filename);
static int preparar_stmt(const char *sql, sqlite3_stmt **stmt);
static int insertar_camiseta(int id, const char *nombre);
static int insertar_lesion(int id, const char *jugador, const char *tipo, const char *descripcion,
                           const char *fecha);
static void importar_con_pausa(const char *inicio, const char *fin, void (*func)(void));
static int procesar_camiseta_importada(const CamisetaData *camiseta);
static int parse_camiseta_txt_line(const char *line, CamisetaData *out);
static int parse_camiseta_csv_line(const char *line, CamisetaData *out);
static void importar_camisetas_desde_archivo(const char *filename, const char *formato,
        CamisetaLineParser parser);
static bool crear_tabla_estadisticas(void);
static int obtener_camiseta_id_estadistica(const char *camiseta_nombre);
static bool estadistica_existe(int camiseta_id);
static int insertar_estadistica(int camiseta_id, int goles, int asistencias, int partidos,
                                int victorias, int empates, int derrotas);
static sqlite3_int64 obtener_o_crear_cancha_id(const char *cancha_nombre);
static int partido_existe(sqlite3_int64 cancha_id, const char *fecha, int camiseta_id);
static int insertar_partido(PartidoData data);
static int confirmar_partidos_importados(void);
static int procesar_e_insertar_partido(const PartidoInput *input);
static void importar_partidos_desde_archivo(const char *filename, const char *formato,
        PartidoLineParser parser);
static int procesar_lesion_importada(const LesionData *lesion);
static int parse_lesion_txt_line(const char *line, LesionData *out);
static int parse_lesion_csv_line(const char *line, LesionData *out);
static void importar_lesiones_desde_archivo(const char *filename, const char *formato,
        LesionLineParser parser);
static int procesar_estadistica_importada(const EstadisticaData *estadistica);
static int parse_estadistica_txt_line(const char *line, EstadisticaData *out);
static int parse_estadistica_csv_line(const char *line, EstadisticaData *out);
static void importar_estadisticas_desde_archivo(const char *filename, const char *formato,
        EstadisticaLineParser parser, int log_parse_error);

// trim_trailing_spaces() fue movido a utils.c como funci\u00f3n gen\u00e9rica
// Se puede usar directamente desde utils.h

struct CamisetaData
{
    int id;
    char nombre[256];
};

struct LesionData
{
    int id;
    char jugador[256];
    char tipo[256];
    char descripcion[512];
    char fecha[256];
};

struct EstadisticaData
{
    char camiseta[256];
    int goles;
    int asistencias;
    int partidos;
    int victorias;
    int empates;
    int derrotas;
};

static void build_filename(const char *extension, char *filename, size_t size)
{
    strcpy_s(filename, size, get_import_dir());
    size_t filename_len = safe_strnlen(filename, size);
    strncat_s(filename, size, PATH_SEP, size - filename_len - 1);
    strncat_s(filename, size, extension, size - filename_len - 1);
}

static char *read_file_content(const char *filename)
{
    FILE *file = NULL;
    errno_t err = fopen_s(&file, filename, "r");
    if (err != 0 || !file)
    {
        ui_error("Error: No se pudo abrir el archivo %s\n", filename);
        return NULL;
    }

    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (length <= 0 || length > 10485760) // Limit to 10MB to prevent excessive memory usage
    {
        fclose(file);
        return NULL;
    }

    char *content = (char *)malloc(length + 1);
    if (!content)
    {
        ui_error("Error: No se pudo asignar memoria\n");
        fclose(file);
        return NULL;
    }

    /* En modo texto, Windows convierte \r\n en \n: se leen menos bytes que
     * los que indica ftell y el resto del buffer quedaria sin inicializar. */
    size_t leidos = fread(content, 1, (size_t)length, file);
    content[leidos] = '\0';
    fclose(file);
    return content;
}

static int preparar_stmt(const char *sql, sqlite3_stmt **stmt)
{
    return db_prepare_stmt(stmt, sql);
}

static cJSON *cargar_json_array(const char *json_filename, const char *entity_name, int *out_count)
{
    char filename[1024];
    build_filename(json_filename, filename, sizeof(filename));

    printf("Importando desde: %s\n", filename);

    char *content = read_file_content(filename);
    if (!content)
    {
        return NULL;
    }

    cJSON *json = cJSON_Parse(content);
    free(content);

    if (!json)
    {
        ui_error("Error: JSON de %s invalido\n", entity_name);
        return NULL;
    }

    if (!cJSON_IsArray(json))
    {
        ui_error("Error: El JSON de %s debe ser un array\n", entity_name);
        cJSON_Delete(json);
        return NULL;
    }

    int count = cJSON_GetArraySize(json);
    printf("Importando %d %s...\n", count, entity_name);

    if (out_count)
    {
        *out_count = count;
    }

    return json;
}

static FILE *abrir_ruta_texto_importacion(const char *filename, bool skip_header)
{
    printf("Importando desde: %s\n", filename);

    FILE *file = NULL;
    errno_t err = fopen_s(&file, filename, "r");
    if (err != 0 || !file)
    {
        ui_error("Error: No se pudo abrir el archivo %s\n", filename);
        return NULL;
    }

    if (skip_header)
    {
        char line[1024];
        if (fgets(line, sizeof(line), file) == NULL)
        {
            ui_error("Error: Archivo vacio o formato incorrecto\n");
            fclose(file);
            return NULL;
        }
    }

    return file;
}

static FILE *abrir_archivo_texto_importacion(const char *txt_filename, bool skip_header)
{
    char filename[1024];
    build_filename(txt_filename, filename, sizeof(filename));
    return abrir_ruta_texto_importacion(filename, skip_header);
}

static int obtener_mes_anio_desde_fecha(const char *fecha, char *mes_anio, size_t size)
{
    if (!fecha || !mes_anio || size < 8)
    {
        return 0;
    }

    mes_anio[0] = '\0';

    if (strnlen_s(fecha, (size_t)-1) >= 10 && fecha[4] == '-' && fecha[7] == '-')
    {
        snprintf(mes_anio, size, "%.7s", fecha);
        return 1;
    }

    if (strnlen_s(fecha, (size_t)-1) >= 10 && fecha[2] == '/' && fecha[5] == '/')
    {
        snprintf(mes_anio, size, "%c%c%c%c-%c%c", fecha[6], fecha[7], fecha[8], fecha[9], fecha[3],
                 fecha[4]);
        return 1;
    }

    return 0;
}

static int procesar_e_insertar_partido(const PartidoInput *input)
{
    // Obtener ID de cancha
    sqlite3_int64 cancha_id = obtener_o_crear_cancha_id(input->cancha);
    if (cancha_id == -1)
    {
        ui_error("Error al obtener ID de cancha para '%s', omitiendo partido...\n", input->cancha);
        return 0;
    }

    // Obtener ID de camiseta
    int camiseta_id = obtener_camiseta_id(input->camiseta);

    if (camiseta_id == -1)
    {
        ui_aviso("Camiseta '%s' no encontrada, omitiendo partido...\n", input->camiseta);
        return 0;
    }

    // Las fechas dd/mm/aaaa se guardan como el resto de los partidos: aaaa-mm-dd
    const char *fecha = input->fecha;
    char fecha_iso[64];
    if (strnlen_s(fecha, sizeof(fecha_iso) - 1) >= 10 && fecha[2] == '/' && fecha[5] == '/')
    {
        convert_display_date_to_storage(fecha, fecha_iso, sizeof(fecha_iso));
        fecha = fecha_iso;
    }

    // Verificar si ya existe un partido con los mismos datos
    if (partido_existe(cancha_id, fecha, camiseta_id))
    {
        ui_aviso("Partido ya existe, omitiendo...\n");
        return 0;
    }

    char mes_anio[8] = {0};
    obtener_mes_anio_desde_fecha(fecha, mes_anio, sizeof(mes_anio));

    // Insertar partido
    PartidoData partido_data = {cancha_id,          fecha,
                                mes_anio,           input->goles,
                                input->asistencias, camiseta_id,
                                input->resultado,   input->clima,
                                input->dia,         input->rendimiento_general,
                                input->cansancio,   input->estado_animo,
                                input->comentario,  input->atajaste
                               };
    if (!insertar_partido(partido_data))
    {
        ui_error("No se pudo importar el partido en '%s'.\n", input->cancha);
        return 0;
    }

    ui_exito("Partido en '%s' importado correctamente\n", input->cancha);
    return 1;
}

static int insertar_camiseta(int id, const char *nombre)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("INSERT OR IGNORE INTO camiseta(id, nombre, sorteada) VALUES(?, ?, 0)",
                       &stmt))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_text(stmt, 2, nombre, -1, DB_TRANSIENT);
    int rc = sqlite3_step(stmt);
    int inserted = (rc == SQLITE_DONE) ? (sqlite3_changes(db) > 0) : 0;
    sqlite3_finalize(stmt);
    return inserted;
}

static int insertar_lesion(int id, const char *jugador, const char *tipo, const char *descripcion,
                           const char *fecha)
{
    sqlite3_stmt *stmt;
    /* El archivo no trae la camiseta. */
    if (!preparar_stmt("INSERT OR IGNORE INTO lesion(id, jugador, tipo, descripcion, fecha) "
                       "VALUES(?, ?, ?, ?, ?)",
                       &stmt))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_text(stmt, 2, jugador, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 3, tipo, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 4, descripcion, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 5, fecha, -1, DB_TRANSIENT);
    int rc = sqlite3_step(stmt);
    int inserted = (rc == SQLITE_DONE) ? (sqlite3_changes(db) > 0) : 0;
    sqlite3_finalize(stmt);
    return inserted;
}

static void importar_con_pausa(const char *inicio, const char *fin, void (*func)(void))
{
    printf("%s\n", inicio);
    func();
    printf("%s\n", fin);
    pause_console();
}

static void importar_con_pausa_formato(const char *entidad, const char *formato, void (*func)(void))
{
    char inicio[128];
    char fin[128];

    snprintf(inicio, sizeof(inicio), "Importando %s desde %s...", entidad, formato);
    snprintf(fin, sizeof(fin), "Importacion de %s completada.", entidad);

    importar_con_pausa(inicio, fin, func);
}

#define DEFINE_IMPORT_CON_PAUSA(func_name, entidad, formato, func)                                 \
    static void func_name(void)                                                                    \
    {                                                                                              \
        importar_con_pausa_formato(entidad, formato, func);                                        \
    }

/* Cada item ya imprime su linea: la barra va al final, con los que entraron. */
static void imprimir_barra_importados(int importados, int total)
{
    if (total > 0)
    {
        double porcentaje = importados * 100.0 / total;
        barra_imprimir(porcentaje, 20, estilo_de_avance(porcentaje));
    }
}

typedef struct
{
    const char *inicio;
    const char *fin;
    void (*importar_camisetas)(void);
    void (*importar_partidos)(void);
    void (*importar_lesiones)(void);
    void (*importar_estadisticas)(void);
} ImportTodoConfig;

static void importar_todo_con_config(const ImportTodoConfig *config)
{
    printf("%s\n", config->inicio);
    progreso_paso("Camisetas", 1, 4);
    config->importar_camisetas();
    progreso_paso("Partidos", 2, 4);
    config->importar_partidos();
    progreso_paso("Lesiones", 3, 4);
    config->importar_lesiones();
    progreso_paso("Estadisticas", 4, 4);
    config->importar_estadisticas();
    barra_imprimir(100.0, 20, ESTILO_EXITO);
    printf("%s\n", config->fin);
    pause_console();
}

/* Importa un partido por linea (salteando el encabezado) en una sola
 * transaccion. Las lineas invalidas se omiten y las validas se confirman.
 * Devuelve la cantidad importada o -1 si no se pudo abrir el archivo. */
static int importar_partidos_desde_ruta_texto(const char *ruta, const char *formato,
        PartidoLineParser parser)
{
    FILE *file = abrir_ruta_texto_importacion(ruta, true);
    if (!file)
    {
        return -1;
    }

    printf("Importando partidos desde %s...\n", formato);
    char line[2048];
    int count = 0;

    if (!db_transaccion_iniciar())
    {
        fclose(file);
        return 0;
    }
    while (fgets(line, sizeof(line), file))
    {
        if (parser(line))
        {
            count++;
        }
    }
    if (!confirmar_partidos_importados())
    {
        count = 0;
    }

    fclose(file);
    printf("Importacion de partidos desde %s completada. %d partidos importados\n", formato, count);
    return count;
}

static void importar_partidos_desde_archivo(const char *filename, const char *formato,
        PartidoLineParser parser)
{
    char ruta[1024];
    build_filename(filename, ruta, sizeof(ruta));
    importar_partidos_desde_ruta_texto(ruta, formato, parser);
}

static int procesar_camiseta_importada(const CamisetaData *camiseta)
{
    if (!insertar_camiseta(camiseta->id, camiseta->nombre))
    {
        ui_aviso("Camiseta ID %d ya existe, omitiendo...\n", camiseta->id);
        return 0;
    }

    ui_exito("Camiseta '%s' importada correctamente\n", camiseta->nombre);
    return 1;
}

static int parse_camiseta_data(int id, char *nombre, CamisetaData *out)
{
    if (!nombre || !out)
    {
        return 0;
    }

    trim_trailing_spaces(nombre);
    out->id = id;
    strncpy_s(out->nombre, sizeof(out->nombre), nombre, sizeof(out->nombre) - 1);
    return 1;
}

/* Una coma dentro de comillas viaja como este byte hasta separar los campos. */
#define COMA_PROTEGIDA '\x1F'

/* Copia la linea sin las comillas que agrega csv_texto(). */
static const char *csv_sin_comillas(const char *linea, char *dest, size_t tam)
{
    size_t n = 0;
    int adentro = 0;
    int inicio_de_campo = 1;
    const char *p = linea;
    while (*p && n + 1 < tam)
    {
        if (*p == '"' && adentro && p[1] == '"')
        {
            p++;
            dest[n++] = '"';
        }
        else if (*p == '"' && (adentro || inicio_de_campo))
        {
            adentro = !adentro;
        }
        else
        {
            dest[n++] = adentro && *p == ',' ? COMA_PROTEGIDA : *p;
        }
        inicio_de_campo = *p == ',' && !adentro;
        p++;
    }
    dest[n] = '\0';
    return dest;
}

static void csv_restaurar_comas(char *campo)
{
    for (; *campo; campo++)
    {
        if (*campo == COMA_PROTEGIDA)
        {
            *campo = ',';
        }
    }
}

/* Formatos literales para que el ancho de cada lectura se pueda verificar. */
static int parse_camiseta_line(const char *line, int es_csv, CamisetaData *out)
{
    int id = 0;
    char nombre[256] = {0};
    int leidos;

    if (!line)
    {
        return 0;
    }
#if defined(_WIN32) && defined(_MSC_VER)
    leidos = es_csv ? sscanf_s(line, "%d, %255[^,\r\n]", &id, nombre,
                               (unsigned)_countof(nombre))
             : sscanf_s(line, "%d - %255[^\r\n]", &id, nombre,
                        (unsigned)_countof(nombre));
#else
    leidos = es_csv ? sscanf(line, "%d, %255[^,\r\n]", &id, nombre)
             : sscanf(line, "%d - %255[^\r\n]", &id, nombre);
#endif
    if (leidos != 2)
    {
        return 0;
    }
    return parse_camiseta_data(id, nombre, out);
}

static int parse_camiseta_txt_line(const char *line, CamisetaData *out)
{
    return parse_camiseta_line(line, 0, out);
}

static int parse_camiseta_csv_line(const char *line, CamisetaData *out)
{
    char limpia[1024];
    int ok = line && parse_camiseta_line(csv_sin_comillas(line, limpia, sizeof(limpia)), 1, out);
    if (ok)
    {
        csv_restaurar_comas(out->nombre);
    }
    return ok;
}

static void importar_camisetas_desde_archivo(const char *filename, const char *formato,
        CamisetaLineParser parser)
{
    FILE *file = abrir_archivo_texto_importacion(filename, true);
    if (!file)
    {
        return;
    }

    printf("Importando camisetas desde %s...\n", formato);
    char line[1024];
    int count = 0;

    if (!db_transaccion_iniciar())
    {
        fclose(file);
        return;
    }
    while (fgets(line, sizeof(line), file))
    {
        CamisetaData data = {0};
        if (parser(line, &data))
        {
            count += procesar_camiseta_importada(&data);
        }
    }
    if (!db_transaccion_confirmar())
    {
        count = 0;
    }

    fclose(file);
    printf("Importacion de camisetas desde %s completada. %d camisetas importadas\n", formato,
           count);
}

static int procesar_lesion_importada(const LesionData *lesion)
{
    if (!insertar_lesion(lesion->id, lesion->jugador, lesion->tipo, lesion->descripcion,
                         lesion->fecha))
    {
        ui_aviso("Lesion ID %d ya existe, omitiendo...\n", lesion->id);
        return 0;
    }

    ui_exito("Lesion de '%s' importada correctamente\n", lesion->jugador);
    return 1;
}

static int parse_lesion_data(int id, const char *jugador, const char *tipo, const char *descripcion,
                             const char *fecha, LesionData *out)
{
    if (!jugador || !tipo || !descripcion || !fecha || !out)
    {
        return 0;
    }

    out->id = id;
    strncpy_s(out->jugador, sizeof(out->jugador), jugador, sizeof(out->jugador) - 1);
    strncpy_s(out->tipo, sizeof(out->tipo), tipo, sizeof(out->tipo) - 1);
    strncpy_s(out->descripcion, sizeof(out->descripcion), descripcion, sizeof(out->descripcion) - 1);
    strncpy_s(out->fecha, sizeof(out->fecha), fecha, sizeof(out->fecha) - 1);
    return 1;
}

typedef int (*LesionFieldScanner)(const char *line, int *id, char *jugador, char *tipo,
                                  char *descripcion, char *fecha);

static int copy_trimmed_span(const char *start, const char *end, char *dest, size_t dest_size)
{
    if (!start || !end || !dest || dest_size == 0 || end < start)
    {
        return 0;
    }

    while (start < end && isspace((unsigned char)*start))
    {
        start++;
    }
    while (end > start && isspace((unsigned char)*(end - 1)))
    {
        end--;
    }

    size_t i = 0;
    while (start < end && i < (dest_size - 1))
    {
        dest[i] = *start;
        i++;
        start++;
    }

    if (start < end)
    {
        return 0;
    }

    dest[i] = '\0';
    return i != 0;
}

static int parse_id_prefix(const char *line, char separator, int *id, const char **rest)
{
    const char *sep = line ? strchr(line, separator) : NULL;
    char id_text[32];
    char *end_ptr = NULL;
    long long value;

    if (!sep || !id || !rest)
    {
        return 0;
    }

    if (!copy_trimmed_span(line, sep, id_text, sizeof(id_text)))
    {
        return 0;
    }

    value = strtoll(id_text, &end_ptr, 10);
    if (*end_ptr != '\0' || value < INT_MIN || value > INT_MAX)
    {
        return 0;
    }

    *id = (int)value;
    *rest = sep + 1;
    return 1;
}

static int parse_delimited_field(const char **cursor, char delimiter, char *dest, size_t dest_size)
{
    const char *start;
    const char *end;

    if (!cursor || !*cursor)
    {
        return 0;
    }

    start = *cursor;
    end = strchr(start, delimiter);
    if (!end)
    {
        return 0;
    }

    if (!copy_trimmed_span(start, end, dest, dest_size))
    {
        return 0;
    }

    *cursor = end + 1;
    return 1;
}

static int parse_tail_field(const char *cursor, char *dest, size_t dest_size)
{
    const char *line_end;

    if (!cursor || !dest || dest_size == 0)
    {
        return 0;
    }

    line_end = cursor + strcspn(cursor, "\r\n");
    return copy_trimmed_span(cursor, line_end, dest, dest_size);
}

static int scan_lesion_txt_fields(const char *line, int *id, char *jugador, char *tipo,
                                  char *descripcion, char *fecha)
{
    const char *cursor = NULL;

    if (!parse_id_prefix(line, '-', id, &cursor))
    {
        return 0;
    }

    return parse_delimited_field(&cursor, '|', jugador, 256) &&
           parse_delimited_field(&cursor, '|', tipo, 256) &&
           parse_delimited_field(&cursor, '|', descripcion, 512) &&
           parse_tail_field(cursor, fecha, 256);
}

static int scan_lesion_csv_fields(const char *line, int *id, char *jugador, char *tipo,
                                  char *descripcion, char *fecha)
{
    const char *cursor = NULL;

    if (!parse_id_prefix(line, ',', id, &cursor))
    {
        return 0;
    }

    return parse_delimited_field(&cursor, ',', jugador, 256) &&
           parse_delimited_field(&cursor, ',', tipo, 256) &&
           parse_delimited_field(&cursor, ',', descripcion, 512) &&
           parse_tail_field(cursor, fecha, 256);
}

static int parse_lesion_line(const char *line, LesionData *out, LesionFieldScanner scanner)
{
    int id;
    char jugador[256];
    char tipo[256];
    char descripcion[512];
    char fecha[256];

    if (!line || !scanner)
    {
        return 0;
    }

    if (!scanner(line, &id, jugador, tipo, descripcion, fecha))
    {
        return 0;
    }

    return parse_lesion_data(id, jugador, tipo, descripcion, fecha, out);
}

static int parse_lesion_txt_line(const char *line, LesionData *out)
{
    return parse_lesion_line(line, out, scan_lesion_txt_fields);
}

static int parse_lesion_csv_line(const char *line, LesionData *out)
{
    char limpia[1024];
    int ok = line &&
             parse_lesion_line(csv_sin_comillas(line, limpia, sizeof(limpia)), out, scan_lesion_csv_fields);
    if (ok)
    {
        csv_restaurar_comas(out->jugador);
        csv_restaurar_comas(out->tipo);
        csv_restaurar_comas(out->descripcion);
    }
    return ok;
}

static void importar_lesiones_desde_archivo(const char *filename, const char *formato,
        LesionLineParser parser)
{
    FILE *file = abrir_archivo_texto_importacion(filename, true);
    if (!file)
    {
        return;
    }

    printf("Importando lesiones desde %s...\n", formato);
    char line[1024];
    int count = 0;

    if (!db_transaccion_iniciar())
    {
        fclose(file);
        return;
    }
    while (fgets(line, sizeof(line), file))
    {
        LesionData data;
        if (parser(line, &data) && procesar_lesion_importada(&data))
        {
            count++;
        }
    }
    if (!db_transaccion_confirmar())
    {
        count = 0;
    }

    fclose(file);
    printf("Importacion de lesiones desde %s completada. %d lesiones importadas\n", formato, count);
}

static int procesar_estadistica_importada(const EstadisticaData *estadistica)
{
    int camiseta_id = obtener_camiseta_id_estadistica(estadistica->camiseta);

    if (camiseta_id == -1)
    {
        ui_aviso("Camiseta '%s' no encontrada, omitiendo estadistica...\n", estadistica->camiseta);
        return 0;
    }

    if (estadistica_existe(camiseta_id))
    {
        ui_aviso("Estadistica para camiseta '%s' ya existe, omitiendo...\n", estadistica->camiseta);
        return 0;
    }

    if (!insertar_estadistica(camiseta_id, estadistica->goles, estadistica->asistencias,
                              estadistica->partidos, estadistica->victorias, estadistica->empates,
                              estadistica->derrotas))
    {
        return 0;
    }

    ui_exito("Estadistica de '%s' importada correctamente\n", estadistica->camiseta);
    return 1;
}

static int parse_estadistica_data(const EstadisticaData *parsed, EstadisticaData *out)
{
    if (!parsed || !out)
    {
        return 0;
    }

    strncpy_s(out->camiseta, sizeof(out->camiseta), parsed->camiseta, sizeof(out->camiseta) - 1);
    out->goles = parsed->goles;
    out->asistencias = parsed->asistencias;
    out->partidos = parsed->partidos;
    out->victorias = parsed->victorias;
    out->empates = parsed->empates;
    out->derrotas = parsed->derrotas;
    return 1;
}

/* Formatos literales para que el ancho de cada lectura se pueda verificar. */
static int parse_estadistica_line(const char *line, int es_csv, EstadisticaData *out)
{
    EstadisticaData p;
    int leidos;

    if (!line)
    {
        return 0;
    }
#if defined(_WIN32) && defined(_MSC_VER)
    leidos = es_csv
             ? sscanf_s(line, "%255[^,],%d,%d,%d,%d,%d,%d", p.camiseta,
                        (unsigned)_countof(p.camiseta), &p.goles, &p.asistencias, &p.partidos,
                        &p.victorias, &p.empates, &p.derrotas)
             : sscanf_s(line, "%255[^|] | G:%d A:%d P:%d V:%d E:%d D:%d", p.camiseta,
                        (unsigned)_countof(p.camiseta), &p.goles, &p.asistencias, &p.partidos,
                        &p.victorias, &p.empates, &p.derrotas);
#else
    leidos = es_csv
             ? sscanf(line, "%255[^,],%d,%d,%d,%d,%d,%d", p.camiseta, &p.goles, &p.asistencias,
                      &p.partidos, &p.victorias, &p.empates, &p.derrotas)
             : sscanf(line, "%255[^|] | G:%d A:%d P:%d V:%d E:%d D:%d", p.camiseta, &p.goles,
                      &p.asistencias, &p.partidos, &p.victorias, &p.empates, &p.derrotas);
#endif
    if (leidos != 7)
    {
        return 0;
    }
    trim_whitespace(p.camiseta);

    return parse_estadistica_data(&p, out);
}

static int parse_estadistica_txt_line(const char *line, EstadisticaData *out)
{
    return parse_estadistica_line(line, 0, out);
}

static int parse_estadistica_csv_line(const char *line, EstadisticaData *out)
{
    char limpia[1024];
    int ok = line && parse_estadistica_line(csv_sin_comillas(line, limpia, sizeof(limpia)), 1, out);
    if (ok)
    {
        csv_restaurar_comas(out->camiseta);
    }
    return ok;
}

static void importar_estadisticas_desde_archivo(const char *filename, const char *formato,
        EstadisticaLineParser parser, int log_parse_error)
{
    if (!crear_tabla_estadisticas())
    {
        return;
    }

    FILE *file = abrir_archivo_texto_importacion(filename, true);
    if (!file)
    {
        return;
    }

    printf("Importando estadisticas desde %s...\n", formato);
    char line[1024];
    int count = 0;

    while (fgets(line, sizeof(line), file))
    {
        EstadisticaData data;
        if (parser(line, &data) && procesar_estadistica_importada(&data))
        {
            count++;
        }
        else if (log_parse_error)
        {
            ui_error("Error parsing line: %s", line);
        }
    }

    fclose(file);
    printf("Importacion de estadisticas desde %s completada. %d estadisticas importadas\n", formato,
           count);
}

static int parse_camiseta_json(cJSON const *item)
{
    if (!cJSON_IsObject(item))
    {
        return 0;
    }

    cJSON const *id_json = cJSON_GetObjectItem(item, "id");
    cJSON const *nombre_json = cJSON_GetObjectItem(item, "nombre");

    if (!cJSON_IsNumber(id_json) || !cJSON_IsString(nombre_json))
    {
        return 0;
    }

    int id = id_json->valueint;
    const char *nombre = nombre_json->valuestring;

    if (!insertar_camiseta(id, nombre))
    {
        ui_aviso("Camiseta ID %d ya existe, omitiendo...\n", id);
        return 0;
    }

    ui_exito("Camiseta '%s' importada correctamente\n", nombre);
    return 1;
}

static void import_json_generic(const char *extension, int (*parser)(cJSON const *))
{
    char filename[1024];
    build_filename(extension, filename, sizeof(filename));

    printf("Importando desde: %s\n", filename);

    char *content = read_file_content(filename);
    if (!content)
    {
        return;
    }

    cJSON *json = cJSON_Parse(content);
    free(content);

    if (!json)
    {
        ui_error("Error: JSON invalido\n");
        return;
    }

    if (!cJSON_IsArray(json))
    {
        ui_error("Error: El JSON debe ser un array\n");
        cJSON_Delete(json);
        return;
    }

    int total = cJSON_GetArraySize(json);
    printf("Importando %d items...\n", total);

    int imported = 0;
    for (int i = 0; i < total; i++)
    {
        cJSON const *item = cJSON_GetArrayItem(json, i);
        if (parser(item))
        {
            imported++;
        }
    }

    cJSON_Delete(json);
    imprimir_barra_importados(imported, total);
    printf("Importacion completada. %d items importados\n", imported);
}

void importar_camisetas_json(void)
{
    import_json_generic("camisetas.json", parse_camiseta_json);
}

static sqlite3_int64 obtener_o_crear_cancha_id(const char *cancha_nombre)
{
    // Buscar cancha existente
    sqlite3_stmt *cancha_stmt;
    if (!preparar_stmt("SELECT id FROM cancha WHERE nombre = ?", &cancha_stmt))
    {
        return -1;
    }
    sqlite3_bind_text(cancha_stmt, 1, cancha_nombre, -1, DB_TRANSIENT);
    sqlite3_int64 cancha_id = -1;
    if (sqlite3_step(cancha_stmt) == SQLITE_ROW)
    {
        cancha_id = sqlite3_column_int64(cancha_stmt, 0);
    }
    sqlite3_finalize(cancha_stmt);

    if (cancha_id == -1)
    {
        ui_aviso("Cancha '%s' no encontrada, creando...\n", cancha_nombre);
        // Crear cancha si no existe
        sqlite3_stmt *insert_cancha;
        if (!preparar_stmt("INSERT INTO cancha(nombre) VALUES(?)", &insert_cancha))
        {
            return -1;
        }
        sqlite3_bind_text(insert_cancha, 1, cancha_nombre, -1, DB_TRANSIENT);
        if (!db_stmt_ejecutar(insert_cancha))
        {
            return -1;
        }
        cancha_id = sqlite3_last_insert_rowid(db);
    }

    return cancha_id;
}

static int partido_existe(sqlite3_int64 cancha_id, const char *fecha, int camiseta_id)
{
    sqlite3_stmt *dup_stmt;
    if (!preparar_stmt("SELECT COUNT(*) FROM partido WHERE cancha_id = ? AND "
                       "fecha_hora IN (?, ?) AND camiseta_id = ?",
                       &dup_stmt))
    {
        return 0;
    }
    // Un partido viejo puede estar guardado como dd/mm/aaaa
    char fecha_vieja[64];
    format_date_for_display(fecha, fecha_vieja, sizeof(fecha_vieja));
    sqlite3_bind_int64(dup_stmt, 1, cancha_id);
    sqlite3_bind_text(dup_stmt, 2, fecha, -1, DB_TRANSIENT);
    sqlite3_bind_text(dup_stmt, 3, fecha_vieja, -1, DB_TRANSIENT);
    sqlite3_bind_int(dup_stmt, 4, camiseta_id);
    int exists = sqlite3_step(dup_stmt) == SQLITE_ROW ? sqlite3_column_int(dup_stmt, 0) : 0;
    sqlite3_finalize(dup_stmt);

    return exists;
}

// Estructura PartidoData ya definida en forward declarations

/* Prepararla es lo mas caro de cada alta, por los disparadores: se prepara una
 * vez por importacion y se libera al confirmar. */
static sqlite3_stmt *g_alta_partido;

static int confirmar_partidos_importados(void)
{
    sqlite3_finalize(g_alta_partido);
    g_alta_partido = NULL;
    return db_transaccion_confirmar();
}

static int insertar_partido(PartidoData data)
{
    long long id = partido_siguiente_id();
    if (!g_alta_partido &&
            !preparar_stmt("INSERT INTO partido(id, cancha_id, fecha_hora, mes_anio, goles, asistencias, "
                           "camiseta_id, resultado, clima, dia, rendimiento_general, cansancio, "
                           "estado_animo, comentario_personal, atajaste_todo_el_partido) "
                           "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
                           &g_alta_partido))
    {
        return 0;
    }
    sqlite3_stmt *stmt = g_alta_partido;
    sqlite3_bind_int64(stmt, 1, id);
    sqlite3_bind_int64(stmt, 2, data.cancha_id);
    sqlite3_bind_text(stmt, 3, data.fecha, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 4, data.mes_anio ? data.mes_anio : "", -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 5, data.goles);
    sqlite3_bind_int(stmt, 6, data.asistencias);
    sqlite3_bind_int(stmt, 7, data.camiseta_id);
    sqlite3_bind_int(stmt, 8, data.resultado);
    sqlite3_bind_int(stmt, 9, data.clima);
    sqlite3_bind_int(stmt, 10, data.dia);
    sqlite3_bind_int(stmt, 11, data.rendimiento_general);
    sqlite3_bind_int(stmt, 12, data.cansancio);
    sqlite3_bind_int(stmt, 13, data.estado_animo);
    sqlite3_bind_text(stmt, 14, data.comentario_personal, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 15, data.atajaste);
    int result = sqlite3_step(stmt);
    sqlite3_reset(stmt);
    return result == SQLITE_DONE;
}

static int convertir_resultado(const char *resultado_str);
static int convertir_clima(const char *clima_str);
static int convertir_dia(const char *dia_str);

/* La exportacion escribe estos campos como texto; otros archivos traen el numero. */
static int json_numero_o_texto(cJSON const *campo, int (*convertir)(const char *))
{
    if (cJSON_IsString(campo))
    {
        return convertir(campo->valuestring);
    }
    return campo ? campo->valueint : 0;
}

static int procesar_partido_json_item(cJSON const *item)
{
    if (!cJSON_IsObject(item))
    {
        return 0;
    }

    cJSON const *cancha_json = cJSON_GetObjectItem(item, "cancha");
    cJSON const *fecha_json = cJSON_GetObjectItem(item, "fecha");
    cJSON const *goles_json = cJSON_GetObjectItem(item, "goles");
    cJSON const *asistencias_json = cJSON_GetObjectItem(item, "asistencias");
    cJSON const *camiseta_json = cJSON_GetObjectItem(item, "camiseta");
    cJSON const *resultado_json = cJSON_GetObjectItem(item, "resultado");
    cJSON const *clima_json = cJSON_GetObjectItem(item, "clima");
    cJSON const *dia_json = cJSON_GetObjectItem(item, "dia");
    cJSON const *rendimiento_general_json = cJSON_GetObjectItem(item, "rendimiento_general");
    cJSON const *cansancio_json = cJSON_GetObjectItem(item, "cansancio");
    cJSON const *estado_animo_json = cJSON_GetObjectItem(item, "estado_animo");
    cJSON const *comentario_personal_json = cJSON_GetObjectItem(item, "comentario_personal");

    if (!cJSON_IsString(cancha_json) || !cJSON_IsString(fecha_json) ||
            !cJSON_IsNumber(goles_json) || !cJSON_IsNumber(asistencias_json) ||
            !cJSON_IsString(camiseta_json))
    {
        return 0;
    }

    const char *cancha_nombre = cancha_json->valuestring;
    const char *fecha = fecha_json->valuestring;
    int goles = goles_json->valueint;
    int asistencias = asistencias_json->valueint;
    const char *camiseta_nombre = camiseta_json->valuestring;
    int resultado = json_numero_o_texto(resultado_json, convertir_resultado);
    int clima = json_numero_o_texto(clima_json, convertir_clima);
    int dia = json_numero_o_texto(dia_json, convertir_dia);
    cJSON const *atajaste_json = cJSON_GetObjectItem(item, "atajaste_todo_el_partido");
    int atajaste = atajaste_json ? atajaste_json->valueint : 0;
    int rendimiento_general = rendimiento_general_json ? rendimiento_general_json->valueint : 0;
    int cansancio = cansancio_json ? cansancio_json->valueint : 0;
    int estado_animo = estado_animo_json ? estado_animo_json->valueint : 0;
    const char *comentario_personal =
        comentario_personal_json ? comentario_personal_json->valuestring : "";

    PartidoInput input = {cancha_nombre,       fecha,     goles,        asistencias,
                          camiseta_nombre,     resultado, clima,        dia,
                          rendimiento_general, cansancio, estado_animo, comentario_personal,
                          atajaste == 1 || atajaste == 2 ? atajaste : 0
                         };

    return procesar_e_insertar_partido(&input);
}

/* Importa todos los partidos de un array JSON en una sola transaccion. */
static int importar_partidos_json_array(cJSON const *json)
{
    int imported = 0;
    cJSON const *item = NULL;

    if (!db_transaccion_iniciar())
    {
        return 0;
    }
    cJSON_ArrayForEach(item, json)
    {
        if (procesar_partido_json_item(item))
        {
            imported++;
        }
    }
    if (!confirmar_partidos_importados())
    {
        imported = 0;
    }
    return imported;
}

void importar_partidos_json(void)
{
    int count;
    cJSON *json = cargar_json_array("partidos.json", "partidos", &count);
    if (!json)
    {
        return;
    }

    int imported = importar_partidos_json_array(json);

    cJSON_Delete(json);
    imprimir_barra_importados(imported, count);
    printf("Importacion de partidos completada. %d partidos importados\n", imported);
}

int importar_partidos_desde_ruta(const char *ruta)
{
    if (!ruta || ruta[0] == '\0')
    {
        return -1;
    }
    char *content = read_file_content(ruta);
    if (!content)
    {
        return -1;
    }
    cJSON *json = cJSON_Parse(content);
    free(content);
    if (!json || !cJSON_IsArray(json))
    {
        ui_error("Error: el archivo no contiene un array JSON de partidos.\n");
        cJSON_Delete(json);
        return -1;
    }

    int count = cJSON_GetArraySize(json);
    int imported = importar_partidos_json_array(json);
    cJSON_Delete(json);
    imprimir_barra_importados(imported, count);
    printf("Sincronizacion completada: %d de %d partidos importados.\n", imported, count);
    return imported;
}

static int archivo_existe(const char *ruta)
{
    FILE *f = NULL;
#ifdef _WIN32
    if (fopen_s(&f, ruta, "rb") != 0)
    {
        f = NULL;
    }
#else
    f = fopen(ruta, "rb");
#endif
    if (f)
    {
        fclose(f);
        return 1;
    }
    return 0;
}

static void ruta_partidos_pendientes(char *buffer, size_t size)
{
    snprintf_s(buffer, size, "%s%s%s", get_import_dir(), PATH_SEP, "partidos.json");
}

static void ruta_marcador_auto_sync(char *buffer, size_t size)
{
    snprintf_s(buffer, size, "%s%s%s", get_import_dir(), PATH_SEP, ".sync_partidos_auto");
}

int sincronizacion_automatica_activa(void)
{
    char marcador[1024];
    ruta_marcador_auto_sync(marcador, sizeof(marcador));
    return archivo_existe(marcador);
}

void alternar_sincronizacion_automatica(void)
{
    char marcador[1024];
    ruta_marcador_auto_sync(marcador, sizeof(marcador));
    if (sincronizacion_automatica_activa())
    {
        remove(marcador);
        printf("Sincronizacion automatica al iniciar: DESACTIVADA.\n");
    }
    else
    {
        FILE *f = NULL;
#ifdef _WIN32
        fopen_s(&f, marcador, "w");
#else
        f = fopen(marcador, "w");
#endif
        if (f)
        {
            fputs("activo\n", f);
            fclose(f);
            printf("Sincronizacion automatica al iniciar: ACTIVADA.\n");
            printf("Al abrir MiFutbolC se importara Importaciones%spartidos.json.\n", PATH_SEP);
        }
        else
        {
            ui_error("Error: no se pudo crear el marcador de auto-sync.\n");
        }
    }
    pause_console();
}

int sincronizar_partidos_pendientes(void)
{
    if (!sincronizacion_automatica_activa())
    {
        return 0;
    }
    char ruta[1024];
    ruta_partidos_pendientes(ruta, sizeof(ruta));
    if (!archivo_existe(ruta))
    {
        return 0;
    }
    printf("\n[Sincronizacion] Importando partidos desde %s\n", ruta);
    int importados = importar_partidos_desde_ruta(ruta);
    if (importados <= 0)
    {
        return 0;
    }

    // Renombrar el archivo procesado para no reimportarlo en cada inicio.
    char marca[32];
    time_t ahora = time(NULL);
    struct tm tm_ahora;
    int tm_ok = 0;
#ifdef _WIN32
    tm_ok = localtime_s(&tm_ahora, &ahora) == 0;
#else
    tm_ok = localtime_r(&ahora, &tm_ahora) != NULL;
#endif
    if (tm_ok)
    {
        strftime(marca, sizeof(marca), "%Y%m%d_%H%M%S", &tm_ahora);
    }
    else
    {
        snprintf_s(marca, sizeof(marca), "%s", "procesado");
    }
    char destino[1024];
    snprintf_s(destino, sizeof(destino), "%s%spartidos_importados_%s.json",
               get_import_dir(), PATH_SEP, marca);
    if (rename(ruta, destino) != 0)
    {
        remove(ruta);
    }
    printf("[Sincronizacion] %d partidos importados. Archivo movido a %s\n",
           importados, destino);
    return importados;
}

void importar_lesiones_json(void)
{
    int count;
    cJSON *json = cargar_json_array("lesiones.json", "lesiones", &count);
    if (!json)
    {
        return;
    }

    for (int i = 0; i < count; i++)
    {
        cJSON const *item = cJSON_GetArrayItem(json, i);
        if (!cJSON_IsObject(item))
        {
            continue;
        }

        cJSON const *id_json = cJSON_GetObjectItem(item, "id");
        cJSON const *jugador_json = cJSON_GetObjectItem(item, "jugador");
        cJSON const *tipo_json = cJSON_GetObjectItem(item, "tipo");
        cJSON const *descripcion_json = cJSON_GetObjectItem(item, "descripcion");
        cJSON const *fecha_json = cJSON_GetObjectItem(item, "fecha");
        if (!cJSON_IsNumber(id_json) || !cJSON_IsString(jugador_json) ||
                !cJSON_IsString(tipo_json) || !cJSON_IsString(descripcion_json) ||
                !cJSON_IsString(fecha_json))
        {
            continue;
        }

        int id = id_json->valueint;
        const char *jugador = jugador_json->valuestring;
        const char *tipo = tipo_json->valuestring;
        const char *descripcion = descripcion_json->valuestring;
        const char *fecha = fecha_json->valuestring;

        if (!insertar_lesion(id, jugador, tipo, descripcion, fecha))
        {
            ui_aviso("Lesion ID %d ya existe, omitiendo...\n", id);
            continue;
        }

        ui_exito("Lesion de '%s' importada correctamente\n", jugador);
    }

    cJSON_Delete(json);
    printf("Importacion de lesiones completada\n");
}

void importar_estadisticas_json(void)
{
    if (!crear_tabla_estadisticas())
    {
        return;
    }

    int count;
    cJSON *json = cargar_json_array("estadisticas.json", "estadisticas", &count);
    if (!json)
    {
        return;
    }

    for (int i = 0; i < count; i++)
    {
        cJSON const *item = cJSON_GetArrayItem(json, i);
        if (!cJSON_IsObject(item))
        {
            continue;
        }

        cJSON const *camiseta_json = cJSON_GetObjectItem(item, "camiseta");
        cJSON const *goles_json = cJSON_GetObjectItem(item, "goles");
        cJSON const *asistencias_json = cJSON_GetObjectItem(item, "asistencias");
        cJSON const *partidos_json = cJSON_GetObjectItem(item, "partidos");
        cJSON const *victorias_json = cJSON_GetObjectItem(item, "victorias");
        cJSON const *empates_json = cJSON_GetObjectItem(item, "empates");
        cJSON const *derrotas_json = cJSON_GetObjectItem(item, "derrotas");

        if (!cJSON_IsString(camiseta_json) || !cJSON_IsNumber(goles_json) ||
                !cJSON_IsNumber(asistencias_json) || !cJSON_IsNumber(partidos_json))
        {
            continue;
        }

        const char *camiseta = camiseta_json->valuestring;
        int goles = goles_json->valueint;
        int asistencias = asistencias_json->valueint;
        int partidos = partidos_json->valueint;
        int victorias = victorias_json ? victorias_json->valueint : 0;
        int empates = empates_json ? empates_json->valueint : 0;
        int derrotas = derrotas_json ? derrotas_json->valueint : 0;

        // Obtener ID de camiseta
        int camiseta_id = obtener_camiseta_id_estadistica(camiseta);

        if (camiseta_id == -1)
        {
            ui_aviso("Camiseta '%s' no encontrada, omitiendo estadistica...\n", camiseta);
            continue;
        }

        // Verificar si ya existe estadistica para esta camiseta
        if (estadistica_existe(camiseta_id))
        {
            ui_aviso("Estadistica para camiseta '%s' ya existe, omitiendo...\n", camiseta);
            continue;
        }

        // Insertar estadistica
        if (insertar_estadistica(camiseta_id, goles, asistencias, partidos, victorias, empates,
                                 derrotas))
        {
            ui_exito("Estadistica de '%s' importada correctamente\n", camiseta);
        }
    }

    cJSON_Delete(json);
    printf("Importacion de estadisticas completada\n");
}

DEFINE_IMPORT_CON_PAUSA(importar_camisetas_json_con_pausa, "camisetas", "JSON",
                        importar_camisetas_json)

DEFINE_IMPORT_CON_PAUSA(importar_partidos_json_con_pausa, "partidos", "JSON",
                        importar_partidos_json)

DEFINE_IMPORT_CON_PAUSA(importar_lesiones_json_con_pausa, "lesiones", "JSON",
                        importar_lesiones_json)

DEFINE_IMPORT_CON_PAUSA(importar_estadisticas_json_con_pausa, "estadisticas", "JSON",
                        importar_estadisticas_json)

DEFINE_IMPORT_CON_PAUSA(importar_camisetas_txt_con_pausa, "camisetas", "TXT",
                        importar_camisetas_txt)

DEFINE_IMPORT_CON_PAUSA(importar_partidos_txt_con_pausa, "partidos", "TXT", importar_partidos_txt)

DEFINE_IMPORT_CON_PAUSA(importar_lesiones_txt_con_pausa, "lesiones", "TXT", importar_lesiones_txt)

DEFINE_IMPORT_CON_PAUSA(importar_estadisticas_txt_con_pausa, "estadisticas", "TXT",
                        importar_estadisticas_txt)

DEFINE_IMPORT_CON_PAUSA(importar_camisetas_csv_con_pausa, "camisetas", "CSV",
                        importar_camisetas_csv)

DEFINE_IMPORT_CON_PAUSA(importar_partidos_csv_con_pausa, "partidos", "CSV", importar_partidos_csv)

DEFINE_IMPORT_CON_PAUSA(importar_lesiones_csv_con_pausa, "lesiones", "CSV", importar_lesiones_csv)

DEFINE_IMPORT_CON_PAUSA(importar_estadisticas_csv_con_pausa, "estadisticas", "CSV",
                        importar_estadisticas_csv)

static void importar_todo_csv_con_pausa(void)
{
    ImportTodoConfig config =
    {
        "Importando todo desde CSV...", "Importacion de todo desde CSV completada.",
        importar_camisetas_csv,         importar_partidos_csv,
        importar_lesiones_csv,          importar_estadisticas_csv
    };
    importar_todo_con_config(&config);
}

DEFINE_IMPORT_CON_PAUSA(importar_camisetas_html_con_pausa, "camisetas", "HTML",
                        importar_camisetas_html)

DEFINE_IMPORT_CON_PAUSA(importar_partidos_html_con_pausa, "partidos", "HTML",
                        importar_partidos_html)

DEFINE_IMPORT_CON_PAUSA(importar_lesiones_html_con_pausa, "lesiones", "HTML",
                        importar_lesiones_html)

DEFINE_IMPORT_CON_PAUSA(importar_estadisticas_html_con_pausa, "estadisticas", "HTML",
                        importar_estadisticas_html)

static void importar_todo_html_con_pausa(void)
{
    ImportTodoConfig config =
    {
        "Importando todo desde HTML...", "Importacion de todo desde HTML completada.",
        importar_camisetas_html,         importar_partidos_html,
        importar_lesiones_html,          importar_estadisticas_html
    };
    importar_todo_con_config(&config);
}

static void importar_todo_txt_con_pausa(void)
{
    ImportTodoConfig config =
    {
        "Importando todo desde TXT...", "Importacion de todo desde TXT completada.",
        importar_camisetas_txt,         importar_partidos_txt,
        importar_lesiones_txt,          importar_estadisticas_txt
    };
    importar_todo_con_config(&config);
}

/* ===================== IMPORTACIoN DESDE TXT ===================== */

void importar_camisetas_txt(void)
{
    importar_camisetas_desde_archivo("camisetas.txt", "TXT", parse_camiseta_txt_line);
}

static int convertir_resultado(const char *resultado_str)
{
    for (int i = 1; i <= 3; i++)
    {
        /* La planilla HTML los escribe como "Victoria". */
        const char *nombre = resultado_to_text(i);
        size_t n = 0;
        while (nombre[n] && toupper((unsigned char)resultado_str[n]) == nombre[n])
        {
            n++;
        }
        if (!nombre[n])
        {
            return i;
        }
    }
    return 0;
}

static int convertir_clima(const char *clima_str)
{
    static const struct
    {
        const char *nombre;
        int valor;
    } mapa_clima[] = {{"Despejado", 1},
        {"Nublado", 2},
        {"Lluvia", 3},
        {"Ventoso", 4},
        {"Mucho Calor", 5},
        {"Mucho", 5},
        {"Mucho Frio", 6},
        {"Frio", 7},
        {"Calor", 8},
        {"Llovizna leve", 9},
        {"Lluvia Moderada", 10},
        {"Lluvia fuerte", 11},
        {"Cancha inundada", 12},
        {"Inundada", 12}
    };

    if (!clima_str)
    {
        return 0;
    }

    for (size_t i = 0; i < (sizeof(mapa_clima) / sizeof(mapa_clima[0])); ++i)
    {
        if (strcmp(clima_str, mapa_clima[i].nombre) == 0)
        {
            return mapa_clima[i].valor;
        }
    }

    return 0;
}

static int convertir_dia(const char *dia_str)
{
    for (int i = 1; i <= 6; i++)
    {
        if (strcmp(dia_str, dia_to_text(i)) == 0)
        {
            return i;
        }
    }
    return 0;
}

static int procesar_partido_desde_raw(const PartidoRawInput *raw)
{
    int resultado = convertir_resultado(raw->resultado_str);
    int clima = convertir_clima(raw->clima_str);
    int dia = convertir_dia(raw->dia_str);

    PartidoInput input =
    {
        raw->cancha,       raw->fecha,     raw->goles, raw->asistencias,         raw->camiseta,
        resultado,         clima,          dia,        raw->rendimiento_general, raw->cansancio,
        raw->estado_animo, raw->comentario, raw->atajaste
    };

    return procesar_e_insertar_partido(&input);
}

static int parsear_campo_meta_partido(const char *meta, const char *inicio_tag, const char *fin_tag,
                                      char *dest, size_t dest_size)
{
    if (!meta || !inicio_tag || !dest || dest_size == 0)
    {
        return 0;
    }

    const char *inicio = strstr(meta, inicio_tag);
    if (!inicio)
    {
        return 0;
    }

    inicio += strlen_s(inicio_tag, (size_t)-1);
    const char *fin = fin_tag ? strstr(inicio, fin_tag) : NULL;
    if (!fin)
    {
        fin = meta + strlen_s(meta, (size_t)-1);
    }

    if (fin < inicio)
    {
        return 0;
    }

    size_t i = 0;
    while (inicio < fin && i < (dest_size - 1))
    {
        dest[i] = *inicio;
        i++;
        inicio++;
    }

    dest[i] = '\0';

    if (i == 0)
    {
        return 0;
    }

    trim_whitespace(dest);
    return dest[0] != '\0';
}

/* Como lo escriben las exportaciones: "SI" o 1, "NO" o 2, "-" si no se cargo. */
static int convertir_atajaste(const char *texto)
{
    if (strncmp(texto, "SI", 2) == 0 || texto[0] == '1')
    {
        return 1;
    }
    return strncmp(texto, "NO", 2) == 0 || texto[0] == '2' ? 2 : 0;
}

static int procesar_partido_txt_line(const char *line)
{
    char cancha[256];
    char fecha[256];
    char camiseta[256];
    char meta[512];
    char resultado_str[32];
    char clima_str[64];
    char dia_str[32];
    char rg_str[16];
    char can_str[16];
    char ea_str[16];
    char comentario[512];
    int goles;
    int asistencias;
    int rendimiento_general = 0;
    int cansancio = 0;
    int estado_animo = 0;

    // Formato: CANCHA | FECHA | G:Goles A:Asistencias | CAMISETA |
    // Res:Resultado Cli:Clima Dia:Dia RG:Rendimiento Can:Cansancio EA:EstadoAnimo | Comentario
#if defined(_WIN32) && defined(_MSC_VER)
    if (sscanf_s(line, " %255[^|] | %255[^|] | G:%d A:%d | %255[^|] | %511[^|] | %511[^\n]", cancha,
                 (unsigned)sizeof(cancha), fecha, (unsigned)sizeof(fecha), &goles, &asistencias,
                 camiseta, (unsigned)sizeof(camiseta), meta, (unsigned)sizeof(meta), comentario,
                 (unsigned)sizeof(comentario)) != 7)
#else
    if (sscanf(line, " %255[^|] | %255[^|] | G:%d A:%d | %255[^|] | %511[^|] | %511[^\n]", cancha,
               fecha, &goles, &asistencias, camiseta, meta, comentario) != 7)
#endif
    {
        return 0;
    }

    trim_whitespace(cancha);
    trim_whitespace(fecha);
    trim_whitespace(camiseta);
    trim_whitespace(meta);
    trim_whitespace(comentario);

    /* La exportacion pone "Atajaste:SI | " delante del comentario. */
    int atajaste = 0;
    const char *fin_atajaste = strchr(comentario, '|');
    if (strncmp(comentario, "Atajaste:", 9) == 0 && fin_atajaste)
    {
        atajaste = convertir_atajaste(comentario + 9);
        memmove(comentario, fin_atajaste + 1, strlen(fin_atajaste + 1) + 1);
        trim_whitespace(comentario);
    }

    if (!parsear_campo_meta_partido(meta, "Res:", " Cli:", resultado_str, sizeof(resultado_str)) ||
            !parsear_campo_meta_partido(meta, "Cli:", " Dia:", clima_str, sizeof(clima_str)) ||
            !parsear_campo_meta_partido(meta, "Dia:", " RG:", dia_str, sizeof(dia_str)) ||
            !parsear_campo_meta_partido(meta, "RG:", " Can:", rg_str, sizeof(rg_str)) ||
            !parsear_campo_meta_partido(meta, "Can:", " EA:", can_str, sizeof(can_str)) ||
            !parsear_campo_meta_partido(meta, "EA:", NULL, ea_str, sizeof(ea_str)))
    {
        return 0;
    }

    rendimiento_general = texto_a_int(rg_str, 0);
    cansancio = texto_a_int(can_str, 0);
    estado_animo = texto_a_int(ea_str, 0);

    PartidoRawInput raw = {cancha,        fecha,     goles,   asistencias,         camiseta,
                           resultado_str, clima_str, dia_str, rendimiento_general, cansancio,
                           estado_animo,  comentario, atajaste
                          };

    return procesar_partido_desde_raw(&raw);
}

void importar_partidos_txt(void)
{
    importar_partidos_desde_archivo("partidos.txt", "TXT", procesar_partido_txt_line);
}

void importar_lesiones_txt(void)
{
    importar_lesiones_desde_archivo("lesiones.txt", "TXT", parse_lesion_txt_line);
}

void importar_estadisticas_txt(void)
{
    importar_estadisticas_desde_archivo("estadisticas.txt", "TXT", parse_estadistica_txt_line, 1);
}

/* ===================== IMPORTACIoN DESDE CSV ===================== */

void importar_camisetas_csv(void)
{
    importar_camisetas_desde_archivo("camisetas.csv", "CSV", parse_camiseta_csv_line);
}

/* La exportacion agrega al final la columna "atajaste" ("-", 1 o 2). */
static int separar_columna_atajaste(char *comentario)
{
    comentario[strcspn(comentario, "\r\n")] = '\0';
    char *coma = strrchr(comentario, ',');
    if (coma && coma[1] != '\0' && coma[2] == '\0' && strchr("-012", coma[1]))
    {
        *coma = '\0';
        return convertir_atajaste(coma + 1);
    }
    return 0;
}

static int procesar_partido_csv_line(const char *linea)
{
    char line[2048];
    csv_sin_comillas(linea, line, sizeof(line));
    char csv_cancha[256];
    char csv_fecha[256];
    char csv_camiseta[256];
    char resultado_str[32];
    char clima_str[32];
    char dia_str[32];
    char csv_comentario[512];
    int goles;
    int asistencias;
    int csv_rendimiento;
    int csv_cansancio;
    int csv_animo;

    // Formato:
    // cancha,fecha,goles,asistencias,camiseta,resultado,clima,dia,rendimiento_general,cansancio,estado_animo,comentario
#if defined(_WIN32) && defined(_MSC_VER)
    if (sscanf_s(line,
                 "%255[^,],%255[^,],%d,%d,%255[^,],%31[^,],%31[^,],%31[^,],%d,%d,%d,%511[^\n]",
                 csv_cancha, (unsigned)sizeof(csv_cancha), csv_fecha, (unsigned)sizeof(csv_fecha), &goles,
                 &asistencias, csv_camiseta, (unsigned)sizeof(csv_camiseta), resultado_str,
                 (unsigned)sizeof(resultado_str), clima_str, (unsigned)sizeof(clima_str), dia_str,
                 (unsigned)sizeof(dia_str), &csv_rendimiento, &csv_cansancio, &csv_animo,
                 csv_comentario, (unsigned)sizeof(csv_comentario)) != 12)
    {
#else
    if (sscanf(line, "%255[^,],%255[^,],%d,%d,%255[^,],%31[^,],%31[^,],%31[^,],%d,%d,%d,%511[^\n]",
               csv_cancha, csv_fecha, &goles, &asistencias, csv_camiseta, resultado_str, clima_str, dia_str,
               &csv_rendimiento, &csv_cansancio, &csv_animo, csv_comentario) != 12)
    {
#endif
        return 0;
    }

    int atajaste = separar_columna_atajaste(csv_comentario);
    csv_restaurar_comas(csv_cancha);
    csv_restaurar_comas(csv_camiseta);
    csv_restaurar_comas(csv_comentario);

    PartidoRawInput raw = {csv_cancha,   csv_fecha,   goles,   asistencias,         csv_camiseta,
                           resultado_str, clima_str, dia_str, csv_rendimiento, csv_cansancio,
                           csv_animo,     csv_comentario, atajaste
                          };

    return procesar_partido_desde_raw(&raw);
}

void importar_partidos_csv(void)
{
    importar_partidos_desde_archivo("partidos.csv", "CSV", procesar_partido_csv_line);
}

void importar_lesiones_csv(void)
{
    importar_lesiones_desde_archivo("lesiones.csv", "CSV", parse_lesion_csv_line);
}

void importar_estadisticas_csv(void)
{
    importar_estadisticas_desde_archivo("estadisticas.csv", "CSV", parse_estadistica_csv_line, 0);
}

/* ===================== IMPORTACIoN DESDE HTML ===================== */

/* Deshace en el lugar lo que escribe html_escape_a. */
static void html_desescapar(char *texto)
{
    static const struct
    {
        const char *entidad;
        size_t largo;
        char caracter;
    } ENTIDADES[] = {{"&amp;", 5, '&'}, {"&lt;", 4, '<'}, {"&gt;", 4, '>'},
        {"&quot;", 6, '"'}, {"&#39;", 5, '\''}
    };
    char *destino = texto;

    while (*texto != '\0')
    {
        size_t largo = 1;
        char caracter = *texto;
        for (size_t i = 0; i < sizeof(ENTIDADES) / sizeof(ENTIDADES[0]); i++)
        {
            if (strncmp(texto, ENTIDADES[i].entidad, ENTIDADES[i].largo) == 0)
            {
                largo = ENTIDADES[i].largo;
                caracter = ENTIDADES[i].caracter;
                break;
            }
        }
        *destino++ = caracter;
        texto += largo;
    }
    *destino = '\0';
}

static int extraer_siguiente_td_html(char **ptr, char **td_value)
{
    if (!ptr || !*ptr || !td_value)
    {
        return 0;
    }

    /* Una fila corta no se completa con las celdas de la siguiente. */
    const char *fin_fila = strstr(*ptr, "</tr>");
    char *td = strstr(*ptr, "<td>");
    if (!td || (fin_fila && td > fin_fila))
    {
        return 0;
    }
    td += 4;

    char *end = strstr(td, "</td>");
    if (!end)
    {
        return 0;
    }

    *end = '\0';
    html_desescapar(td);
    *td_value = td;
    *ptr = end + 5;
    return 1;
}

void importar_camisetas_html(void)
{
    char filename[1024];
    build_filename("camisetas.html", filename, sizeof(filename));

    printf("Importando desde: %s\n", filename);

    char *content = read_file_content(filename);
    if (!content)
    {
        return;
    }

    printf("Importando camisetas desde HTML...\n");
    int count = 0;
    char *ptr = content;
    char *celda = NULL;

    // Solo las dos primeras celdas: las demas son estadisticas que se recalculan
    while ((ptr = strstr(ptr, "<tr>")) != NULL)
    {
        ptr += 4; // Saltar <tr>
        if (!extraer_siguiente_td_html(&ptr, &celda))
        {
            continue;
        }
        int id = texto_a_int(celda, 0);
        char nombre[256];

        if (!extraer_siguiente_td_html(&ptr, &celda))
        {
            continue;
        }
        strncpy_s(nombre, sizeof(nombre), celda, sizeof(nombre) - 1);

        if (!insertar_camiseta(id, nombre))
        {
            ui_aviso("Camiseta ID %d ya existe, omitiendo...\n", id);
            continue;
        }

        ui_exito("Camiseta '%s' importada correctamente\n", nombre);
        count++;
    }

    free(content);
    printf("Importacion de camisetas desde HTML completada. %d camisetas "
           "importadas\n",
           count);
}

typedef struct
{
    char h_cancha[256];
    char h_fecha[256];
    char h_camiseta[256];
    char resultado_str[32];
    char clima_str[32];
    char dia_str[32];
    char h_comentario[512];
    int goles;
    int asistencias;
    int h_rendimiento;
    int h_cansancio;
    int h_animo;
    int h_atajaste;
} PartidoHtmlRowData;

static void asignar_celda_partido_html(PartidoHtmlRowData *data, int idx, const char *value)
{
    switch (idx)
    {
    case 0:
        strncpy_s(data->h_cancha, sizeof(data->h_cancha), value, sizeof(data->h_cancha) - 1);
        break;
    case 1:
        strncpy_s(data->h_fecha, sizeof(data->h_fecha), value, sizeof(data->h_fecha) - 1);
        break;
    case 2:
        data->goles = texto_a_int(value, 0);
        break;
    case 3:
        data->asistencias = texto_a_int(value, 0);
        break;
    case 4:
        strncpy_s(data->h_camiseta, sizeof(data->h_camiseta), value, sizeof(data->h_camiseta) - 1);
        break;
    case 5:
        /* Viene dentro de una insignia: <span ...>Victoria</span> */
        value = strchr(value, '>') ? strchr(value, '>') + 1 : value;
        strncpy_s(data->resultado_str, sizeof(data->resultado_str), value, sizeof(data->resultado_str) - 1);
        break;
    case 6:
        strncpy_s(data->clima_str, sizeof(data->clima_str), value, sizeof(data->clima_str) - 1);
        break;
    case 7:
        strncpy_s(data->dia_str, sizeof(data->dia_str), value, sizeof(data->dia_str) - 1);
        break;
    case 8:
        data->h_rendimiento = texto_a_int(value, 0);
        break;
    case 9:
        data->h_cansancio = texto_a_int(value, 0);
        break;
    case 10:
        data->h_animo = texto_a_int(value, 0);
        break;
    case 11:
        strncpy_s(data->h_comentario, sizeof(data->h_comentario), value, sizeof(data->h_comentario) - 1);
        break;
    case 12:
        data->h_atajaste = convertir_atajaste(value);
        break;
    default:
        break;
    }
}

static int procesar_partido_html_row(char **ptr)
{
    PartidoHtmlRowData data;
    memset(&data, 0, sizeof(data));

    // Extraer celdas
    for (int i = 0; i < 13; i++)
    {
        char *td = NULL;
        /* La ultima celda (atajaste) falta en los archivos viejos. */
        const char *fin_fila = strstr(*ptr, "</tr>");
        const char *celda = strstr(*ptr, "<td");
        if (i == 12 && (!celda || (fin_fila && fin_fila < celda)))
        {
            break;
        }
        if (!extraer_siguiente_td_html(ptr, &td))
        {
            return 0;
        }
        asignar_celda_partido_html(&data, i, td);
    }

    PartidoRawInput input = {data.h_cancha,    data.h_fecha,      data.goles,
                             data.asistencias, data.h_camiseta,   data.resultado_str,
                             data.clima_str,   data.dia_str,      data.h_rendimiento,
                             data.h_cansancio, data.h_animo,      data.h_comentario,
                             data.h_atajaste
                            };

    return procesar_partido_desde_raw(&input);
}

void importar_partidos_html(void)
{
    char filename[1024];
    build_filename("partidos.html", filename, sizeof(filename));

    printf("Importando desde: %s\n", filename);

    char *content = read_file_content(filename);
    if (!content)
    {
        return;
    }

    printf("Importando partidos desde HTML...\n");
    int count = 0;
    char *ptr = content;

    // Buscar filas de tabla
    if (!db_transaccion_iniciar())
    {
        free(content);
        return;
    }
    while ((ptr = strstr(ptr, "<tr>")) != NULL)
    {
        ptr += 4; // Saltar <tr>
        if (procesar_partido_html_row(&ptr))
        {
            count++;
        }
    }
    if (!confirmar_partidos_importados())
    {
        count = 0;
    }

    free(content);
    printf("Importacion de partidos desde HTML completada. %d partidos importados\n", count);
}

void importar_lesiones_html(void)
{
    char filename[1024];
    build_filename("lesiones.html", filename, sizeof(filename));

    printf("Importando desde: %s\n", filename);

    char *content = read_file_content(filename);
    if (!content)
    {
        return;
    }

    printf("Importando lesiones desde HTML...\n");
    int count = 0;
    char *ptr = content;

    // Buscar filas de tabla
    while ((ptr = strstr(ptr, "<tr>")) != NULL)
    {
        ptr += 4; // Saltar <tr>
        int id;
        char jugador[256];
        char tipo[256];
        char descripcion[512];
        char fecha_str[256];

        char *celda = NULL;

        if (!extraer_siguiente_td_html(&ptr, &celda))
        {
            continue;
        }
        id = texto_a_int(celda, 0);
        if (!extraer_siguiente_td_html(&ptr, &celda))
        {
            continue;
        }
        strncpy_s(jugador, sizeof(jugador), celda, sizeof(jugador) - 1);
        if (!extraer_siguiente_td_html(&ptr, &celda))
        {
            continue;
        }
        strncpy_s(tipo, sizeof(tipo), celda, sizeof(tipo) - 1);
        if (!extraer_siguiente_td_html(&ptr, &celda))
        {
            continue;
        }
        strncpy_s(descripcion, sizeof(descripcion), celda, sizeof(descripcion) - 1);
        if (!extraer_siguiente_td_html(&ptr, &celda))
        {
            continue;
        }
        strncpy_s(fecha_str, sizeof(fecha_str), celda, sizeof(fecha_str) - 1);

        if (!insertar_lesion(id, jugador, tipo, descripcion, fecha_str))
        {
            ui_aviso("Lesion ID %d ya existe, omitiendo...\n", id);
            continue;
        }

        ui_exito("Lesion de '%s' importada correctamente\n", jugador);
        count++;
    }

    free(content);
    printf("Importacion de lesiones desde HTML completada. %d lesiones importadas\n", count);
}

static bool crear_tabla_estadisticas(void)
{
    const char *create_table_sql = "CREATE TABLE IF NOT EXISTS estadistica ("
                                   "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                                   "camiseta_id INTEGER,"
                                   "goles INTEGER,"
                                   "asistencias INTEGER,"
                                   "partidos INTEGER,"
                                   "victorias INTEGER,"
                                   "empates INTEGER,"
                                   "derrotas INTEGER,"
                                   "FOREIGN KEY (camiseta_id) REFERENCES camiseta(id));";
    char *err_msg = NULL;
    if (sqlite3_exec(db, create_table_sql, NULL, NULL, &err_msg) != SQLITE_OK)
    {
        ui_error("Error creando tabla estadistica: %s\n", err_msg);
        sqlite3_free(err_msg);
        return false;
    }
    return true;
}

typedef struct
{
    char nombre_camiseta[256];
    int goles;
    int asistencias;
    int partidos;
    int victorias;
    int empates;
    int derrotas;
} EstadisticasData;

static bool extraer_datos_estadisticas_html(char **ptr, EstadisticasData *data)
{
    // Extraer celdas
    for (int i = 0; i < 7; i++)
    {
        char *td = NULL;
        if (!extraer_siguiente_td_html(ptr, &td))
        {
            return false;
        }

        if (i == 0)
        {
            strncpy_s(data->nombre_camiseta, sizeof(data->nombre_camiseta), td,
                      sizeof(data->nombre_camiseta) - 1);
        }
        else if (i == 1)
        {
            data->goles = texto_a_int(td, 0);
        }
        else if (i == 2)
        {
            data->asistencias = texto_a_int(td, 0);
        }
        else if (i == 3)
        {
            data->partidos = texto_a_int(td, 0);
        }
        else if (i == 4)
        {
            data->victorias = texto_a_int(td, 0);
        }
        else if (i == 5)
        {
            data->empates = texto_a_int(td, 0);
        }
        else if (i == 6)
        {
            data->derrotas = texto_a_int(td, 0);
        }
    }
    return true;
}

static int obtener_camiseta_id_estadistica(const char *camiseta_nombre)
{
    sqlite3_stmt *camiseta_stmt;
    if (!preparar_stmt("SELECT id FROM camiseta WHERE nombre = ?", &camiseta_stmt))
    {
        return -1;
    }
    sqlite3_bind_text(camiseta_stmt, 1, camiseta_nombre, -1, DB_TRANSIENT);
    int camiseta_id = -1;
    if (sqlite3_step(camiseta_stmt) == SQLITE_ROW)
    {
        camiseta_id = sqlite3_column_int(camiseta_stmt, 0);
    }
    sqlite3_finalize(camiseta_stmt);
    return camiseta_id;
}

static bool estadistica_existe(int camiseta_id)
{
    sqlite3_stmt *check_stmt;
    if (!preparar_stmt("SELECT COUNT(*) FROM estadistica WHERE camiseta_id = ?", &check_stmt))
    {
        return false;
    }
    sqlite3_bind_int(check_stmt, 1, camiseta_id);
    int exists = sqlite3_step(check_stmt) == SQLITE_ROW ? sqlite3_column_int(check_stmt, 0) : 0;
    sqlite3_finalize(check_stmt);
    return exists > 0;
}

static int insertar_estadistica(int camiseta_id, int goles, int asistencias, int partidos,
                                int victorias, int empates, int derrotas)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("INSERT INTO estadistica(camiseta_id, goles, asistencias, partidos, "
                       "victorias, empates, derrotas) VALUES(?, ?, ?, ?, ?, ?, ?)",
                       &stmt))
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, camiseta_id);
    sqlite3_bind_int(stmt, 2, goles);
    sqlite3_bind_int(stmt, 3, asistencias);
    sqlite3_bind_int(stmt, 4, partidos);
    sqlite3_bind_int(stmt, 5, victorias);
    sqlite3_bind_int(stmt, 6, empates);
    sqlite3_bind_int(stmt, 7, derrotas);
    return db_stmt_ejecutar(stmt);
}

void importar_estadisticas_html(void)
{
    if (!crear_tabla_estadisticas())
    {
        return;
    }

    char filename[1024];
    build_filename("estadisticas.html", filename, sizeof(filename));

    printf("Importando desde: %s\n", filename);

    char *content = read_file_content(filename);
    if (!content)
    {
        return;
    }

    printf("Importando estadisticas desde HTML...\n");
    int count = 0;
    char *ptr = content;

    // Buscar filas de tabla
    while ((ptr = strstr(ptr, "<tr>")) != NULL)
    {
        ptr += 4; // Saltar <tr>

        EstadisticasData data;

        if (!extraer_datos_estadisticas_html(&ptr, &data))
        {
            continue;
        }

        int camiseta_id = obtener_camiseta_id_estadistica(data.nombre_camiseta);
        if (camiseta_id == -1)
        {
            ui_aviso("Camiseta '%s' no encontrada, omitiendo estadistica...\n", data.nombre_camiseta);
            continue;
        }

        if (estadistica_existe(camiseta_id))
        {
            ui_aviso("Estadistica para camiseta '%s' ya existe, omitiendo...\n", data.nombre_camiseta);
            continue;
        }

        if (!insertar_estadistica(camiseta_id, data.goles, data.asistencias, data.partidos,
                                  data.victorias, data.empates, data.derrotas))
        {
            continue;
        }
        ui_exito("Estadistica de '%s' importada correctamente\n", data.nombre_camiseta);
        count++;
    }

    free(content);
    printf("Importacion de estadisticas desde HTML completada. %d estadisticas "
           "importadas\n",
           count);
}

static void importar_todo_con_pausa(void)
{
    ImportTodoConfig config = {"Importando todo...",    "Importacion de todo completada.",
                               importar_camisetas_json, importar_partidos_json,
                               importar_lesiones_json,  importar_estadisticas_json
                              };
    importar_todo_con_config(&config);
}

static void submenu_importar_json(void)
{
    MenuItem items[] = {{1, get_text("import_camisetas"), &importar_camisetas_json_con_pausa},
        {2, get_text("import_partidos"), &importar_partidos_json_con_pausa},
        {3, get_text("import_lesiones"), &importar_lesiones_json_con_pausa},
        {4, get_text("import_estadisticas"), &importar_estadisticas_json_con_pausa},
        {5, get_text("import_todo"), &importar_todo_con_pausa},
        {0, get_text("menu_back"), NULL}
    };
    ejecutar_menu(get_text("import_menu_json_title"), items, 6);
}

static void submenu_importar_txt(void)
{
    MenuItem items[] = {{1, get_text("import_camisetas"), &importar_camisetas_txt_con_pausa},
        {2, get_text("import_partidos"), &importar_partidos_txt_con_pausa},
        {3, get_text("import_lesiones"), &importar_lesiones_txt_con_pausa},
        {4, get_text("import_estadisticas"), &importar_estadisticas_txt_con_pausa},
        {5, get_text("import_todo"), &importar_todo_txt_con_pausa},
        {0, get_text("menu_back"), NULL}
    };
    ejecutar_menu(get_text("import_menu_txt_title"), items, 6);
}

static void submenu_importar_csv(void)
{
    MenuItem items[] = {{1, get_text("import_camisetas"), &importar_camisetas_csv_con_pausa},
        {2, get_text("import_partidos"), &importar_partidos_csv_con_pausa},
        {3, get_text("import_lesiones"), &importar_lesiones_csv_con_pausa},
        {4, get_text("import_estadisticas"), &importar_estadisticas_csv_con_pausa},
        {5, get_text("import_todo"), &importar_todo_csv_con_pausa},
        {0, get_text("menu_back"), NULL}
    };
    ejecutar_menu(get_text("import_menu_csv_title"), items, 6);
}

static void submenu_importar_html(void)
{
    MenuItem items[] = {{1, get_text("import_camisetas"), &importar_camisetas_html_con_pausa},
        {2, get_text("import_partidos"), &importar_partidos_html_con_pausa},
        {3, get_text("import_lesiones"), &importar_lesiones_html_con_pausa},
        {4, get_text("import_estadisticas"), &importar_estadisticas_html_con_pausa},
        {5, get_text("import_todo"), &importar_todo_html_con_pausa},
        {0, get_text("menu_back"), NULL}
    };
    ejecutar_menu(get_text("import_menu_html_title"), items, 6);
}

static void menu_importar_json_con_backup(void)
{
    backup_base_datos_automatico("import_json");
    submenu_importar_json();
}

static void menu_importar_txt_con_backup(void)
{
    backup_base_datos_automatico("import_txt");
    submenu_importar_txt();
}

static void menu_importar_csv_con_backup(void)
{
    backup_base_datos_automatico("import_csv");
    submenu_importar_csv();
}

static void menu_importar_html_con_backup(void)
{
    backup_base_datos_automatico("import_html");
    submenu_importar_html();
}

static void importar_todo_json_rapido(void)
{
    backup_base_datos_automatico("import_json");
    importar_todo_con_pausa();
}

static void importar_todo_csv_rapido(void)
{
    backup_base_datos_automatico("import_csv");
    importar_todo_csv_con_pausa();
}

static void importar_base_datos_con_backup(void)
{
    backup_base_datos_automatico("import_db");
    importar_base_datos();
}

static void importar_partidos_pendientes_menu(void)
{
    char ruta[1024];
    ruta_partidos_pendientes(ruta, sizeof(ruta));
    printf("Importando desde: %s\n", ruta);
    importar_partidos_desde_ruta(ruta);
    pause_console();
}

static void importar_partidos_archivo_menu(void)
{
    char ruta[1024];
    input_texto_libre("Ruta completa del partidos.json exportado por el movil: ", ruta,
                 sizeof(ruta));
    if (ruta[0] == '\0')
    {
        ui_aviso("Importacion cancelada.\n");
        pause_console();
        return;
    }
    if (!archivo_existe(ruta))
    {
        ui_error("Error: el archivo no existe.\n");
        pause_console();
        return;
    }
    importar_partidos_desde_ruta(ruta);
    pause_console();
}

static void menu_sincronizar_movil(void)
{
    char estado[64];
    snprintf_s(estado, sizeof(estado), "%s",
               sincronizacion_automatica_activa() ? "ACTIVADA" : "DESACTIVADA");
    printf("Auto-sync al iniciar: %s\n\n", estado);
    MenuItem items[] =
    {
        {1, get_text("import_sync_now"), &importar_partidos_pendientes_menu},
        {2, get_text("import_sync_path"), &importar_partidos_archivo_menu},
        {3, get_text("import_sync_auto"), &alternar_sincronizacion_automatica},
        {0, get_text("menu_back"), NULL}
    };
    ejecutar_menu(get_text("import_sync_title"), items, 4);
}

void menu_importar(void)
{
    MenuItem items[] = {{1, get_text("import_from_json"), &menu_importar_json_con_backup},
        {2, get_text("import_from_txt"), &menu_importar_txt_con_backup},
        {3, get_text("import_from_csv"), &menu_importar_csv_con_backup},
        {4, get_text("import_from_html"), &menu_importar_html_con_backup},
        {5, get_text("import_todo_json_rapido"), &importar_todo_json_rapido},
        {6, get_text("import_todo_csv_rapido"), &importar_todo_csv_rapido},
        {7, get_text("import_from_db"), &importar_base_datos_con_backup},
        {8, get_text("import_sync_mobile"), &menu_sincronizar_movil},
        {0, get_text("menu_back"), NULL}
    };
    ejecutar_menu(get_text("import_menu_title"), items, 9);
}

#ifdef UNIT_TEST
int import_test_partidos_csv_desde_ruta(const char *ruta)
{
    return importar_partidos_desde_ruta_texto(ruta, "CSV", procesar_partido_csv_line);
}

int import_test_partidos_txt_desde_ruta(const char *ruta)
{
    return importar_partidos_desde_ruta_texto(ruta, "TXT", procesar_partido_txt_line);
}

int import_test_parse_camiseta(const char *line, int es_csv, int *id, char *nombre,
                               int nombre_size)
{
    CamisetaData data;
    int ok = es_csv ? parse_camiseta_csv_line(line, &data) : parse_camiseta_txt_line(line, &data);
    if (ok)
    {
        *id = data.id;
        snprintf(nombre, (size_t)nombre_size, "%s", data.nombre);
    }
    return ok;
}
#endif
