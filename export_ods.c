#include "export_ods.h"
#include "estilo.h"
#include "db.h"
#include "export.h"
#include "menu.h"
#include "utils.h"
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint32_t crc32_tab[256];
static int crc32_inited = 0;

static void crc32_init(void)
{
    for (uint32_t i = 0; i < 256; i++)
    {
        uint32_t c = i;
        for (int j = 0; j < 8; j++)
        {
            c = (c & 1) ? (0xEDB88320 ^ (c >> 1)) : (c >> 1);
        }
        crc32_tab[i] = c;
    }
    crc32_inited = 1;
}

static uint32_t crc32_buf(const uint8_t *buf, size_t len)
{
    if (!crc32_inited)
    {
        crc32_init();
    }
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < len; i++)
    {
        crc = crc32_tab[(crc ^ buf[i]) & 0xFF] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFF;
}

static void zip_write_local_header(FILE *file, const char *name, uint32_t crc32val, uint32_t size,
                                   uint16_t dos_time, uint16_t dos_date, uint32_t *offset_out)
{
    uint16_t name_len = (uint16_t)strnlen_s(name, (size_t)-1);
    uint32_t offset = (uint32_t)ftell(file);
    if (offset_out)
    {
        *offset_out = offset;
    }

    uint8_t hdr[30] = {0};
    hdr[0] = 'P';
    hdr[1] = 'K';
    hdr[2] = 3;
    hdr[3] = 4; // signature
    hdr[4] = 20;
    hdr[5] = 0; // version needed
    hdr[6] = 0;
    hdr[7] = 0; // flags
    hdr[8] = 0;
    hdr[9] = 0; // method: stored
    hdr[10] = dos_time & 0xFF;
    hdr[11] = (dos_time >> 8) & 0xFF;
    hdr[12] = dos_date & 0xFF;
    hdr[13] = (dos_date >> 8) & 0xFF;
    hdr[14] = crc32val & 0xFF;
    hdr[15] = (crc32val >> 8) & 0xFF;
    hdr[16] = (crc32val >> 16) & 0xFF;
    hdr[17] = (crc32val >> 24) & 0xFF;
    hdr[18] = size & 0xFF;
    hdr[19] = (size >> 8) & 0xFF;
    hdr[20] = (size >> 16) & 0xFF;
    hdr[21] = (size >> 24) & 0xFF;
    hdr[22] = size & 0xFF;
    hdr[23] = (size >> 8) & 0xFF;
    hdr[24] = (size >> 16) & 0xFF;
    hdr[25] = (size >> 24) & 0xFF;
    hdr[26] = name_len & 0xFF;
    hdr[27] = (name_len >> 8) & 0xFF;
    // extra field length = 0
    fwrite(hdr, 1, 30, file);
    fwrite(name, 1, name_len, file);
}

static void zip_write_central_dir(FILE *file, const char *name, uint32_t crc32val, uint32_t size,
                                  uint16_t dos_time, uint16_t dos_date, uint32_t local_offset)
{
    uint16_t name_len = (uint16_t)strnlen_s(name, (size_t)-1);
    uint8_t cd[46] = {0};
    cd[0] = 'P';
    cd[1] = 'K';
    cd[2] = 1;
    cd[3] = 2; // signature
    cd[4] = 20;
    cd[5] = 0; // version made by
    cd[6] = 20;
    cd[7] = 0; // version needed
    cd[8] = 0;
    cd[9] = 0; // flags
    cd[10] = 0;
    cd[11] = 0; // method: stored
    cd[12] = dos_time & 0xFF;
    cd[13] = (dos_time >> 8) & 0xFF;
    cd[14] = dos_date & 0xFF;
    cd[15] = (dos_date >> 8) & 0xFF;
    cd[16] = crc32val & 0xFF;
    cd[17] = (crc32val >> 8) & 0xFF;
    cd[18] = (crc32val >> 16) & 0xFF;
    cd[19] = (crc32val >> 24) & 0xFF;
    cd[20] = size & 0xFF;
    cd[21] = (size >> 8) & 0xFF;
    cd[22] = (size >> 16) & 0xFF;
    cd[23] = (size >> 24) & 0xFF;
    cd[24] = size & 0xFF;
    cd[25] = (size >> 8) & 0xFF;
    cd[26] = (size >> 16) & 0xFF;
    cd[27] = (size >> 24) & 0xFF;
    cd[28] = name_len & 0xFF;
    cd[29] = (name_len >> 8) & 0xFF;
    // extra field length = 0
    // file comment length = 0
    // disk number start = 0
    // internal file attributes = 0
    // external file attributes = 0
    cd[42] = local_offset & 0xFF;
    cd[43] = (local_offset >> 8) & 0xFF;
    cd[44] = (local_offset >> 16) & 0xFF;
    cd[45] = (local_offset >> 24) & 0xFF;
    fwrite(cd, 1, 46, file);
    fwrite(name, 1, name_len, file);
}

static void zip_write_end(FILE *file, uint32_t cd_offset, uint32_t cd_size, uint16_t entries)
{
    uint8_t eocd[22] = {0};
    eocd[0] = 'P';
    eocd[1] = 'K';
    eocd[2] = 5;
    eocd[3] = 6; // signature
    eocd[4] = 0;
    eocd[5] = 0; // disk number
    eocd[6] = 0;
    eocd[7] = 0; // disk of cd
    eocd[8] = entries & 0xFF;
    eocd[9] = (entries >> 8) & 0xFF;
    eocd[10] = entries & 0xFF;
    eocd[11] = (entries >> 8) & 0xFF;
    eocd[12] = cd_size & 0xFF;
    eocd[13] = (cd_size >> 8) & 0xFF;
    eocd[14] = (cd_size >> 16) & 0xFF;
    eocd[15] = (cd_size >> 24) & 0xFF;
    eocd[16] = cd_offset & 0xFF;
    eocd[17] = (cd_offset >> 8) & 0xFF;
    eocd[18] = (cd_offset >> 16) & 0xFF;
    eocd[19] = (cd_offset >> 24) & 0xFF;
    // comment length = 0
    fwrite(eocd, 1, 22, file);
}

static uint16_t dos_time_now(void)
{
    time_t now = time(NULL);
    struct tm local_tm;
    if (localtime_s(&local_tm, &now) != 0)
    {
        return 0;
    }
    return (uint16_t)((local_tm.tm_sec / 2) | (local_tm.tm_min << 5) | (local_tm.tm_hour << 11));
}

static uint16_t dos_date_now(void)
{
    time_t now = time(NULL);
    struct tm local_tm;
    if (localtime_s(&local_tm, &now) != 0)
    {
        return 0;
    }
    return (uint16_t)(local_tm.tm_mday | ((local_tm.tm_mon + 1) << 5) |
                      ((local_tm.tm_year - 80) << 9));
}

static int preparar_stmt(const char *sql, sqlite3_stmt **stmt)
{
    return sqlite3_prepare_v2(db, sql, -1, stmt, NULL) == SQLITE_OK;
}

typedef struct
{
    uint8_t *data;
    size_t len;
    size_t cap;
} DynBuf;

static void dynbuf_init(DynBuf *buffer)
{
    buffer->data = NULL;
    buffer->len = 0;
    buffer->cap = 0;
}

static int dynbuf_write(DynBuf *buffer, const void *src, size_t n)
{
    if (n == 0)
    {
        return 1;
    }
    if (n > SIZE_MAX - buffer->len)
    {
        return 0;
    }
    size_t required = buffer->len + n;
    if (!buffer->data || required > buffer->cap)
    {
        size_t newcap = buffer->cap ? buffer->cap : 65536;
        while (newcap < required)
        {
            if (newcap > SIZE_MAX / 2)
            {
                return 0;
            }
            newcap *= 2;
        }
        uint8_t *p = (uint8_t *)realloc(buffer->data, newcap);
        if (!p)
        {
            return 0;
        }
        buffer->data = p;
        buffer->cap = newcap;
    }
    memcpy(buffer->data + buffer->len, src, n);
    buffer->len += n;
    return 1;
}

static int dynbuf_printf(DynBuf *buffer, const char *fmt, ...) // NOSONAR
{
    char tmp[4096];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap); // NOSONAR
    va_end(ap);
    if (n < 0)
    {
        return 0;
    }
    if ((size_t)n >= sizeof(tmp))
    {
        n = (int)(sizeof(tmp) - 1);
    }
    return dynbuf_write(buffer, tmp, (size_t)n);
}

static void dynbuf_free(DynBuf *buffer)
{
    free(buffer->data);
    buffer->data = NULL;
    buffer->len = 0;
    buffer->cap = 0;
}

static void escribir_xml(DynBuf *buffer, const char *texto)
{
    if (!texto)
    {
        return;
    }
    for (const char *p = texto; *p; p++)
    {
        switch (*p)
        {
        case '&':
            dynbuf_write(buffer, "&amp;", 5);
            break;
        case '<':
            dynbuf_write(buffer, "&lt;", 4);
            break;
        case '>':
            dynbuf_write(buffer, "&gt;", 4);
            break;
        case '"':
            dynbuf_write(buffer, "&quot;", 6);
            break;
        case '\'':
            dynbuf_write(buffer, "&apos;", 6);
            break;
        default:
            /* XML no admite caracteres de control. */
            dynbuf_write(buffer, (unsigned char)*p < 0x20 ? " " : p, 1);
            break;
        }
    }
}

static void dynbuf_texto(DynBuf *buffer, const char *texto)
{
    dynbuf_write(buffer, texto, strlen(texto));
}

/* ---------- partes del ZIP ---------- */

typedef struct
{
    const char *nombre;
    const void *datos;
    size_t largo;
} ParteZip;

#define MAX_PARTES 5

/* Guarda las partes sin comprimir, en ese orden, en un archivo nuevo. */
static int guardar_zip(const char *path, const ParteZip *partes, uint16_t cantidad)
{
    uint32_t crc[MAX_PARTES];
    uint32_t inicio[MAX_PARTES];
    uint32_t cd_size = 0;
    uint16_t dtime = dos_time_now();
    uint16_t ddate = dos_date_now();
    FILE *file = NULL;
    if (fopen_s(&file, path, "wb") != 0 || !file)
    {
        ui_error("Error al crear archivo: %s\n", path);
        return 0;
    }

    for (uint16_t i = 0; i < cantidad; i++)
    {
        crc[i] = crc32_buf(partes[i].datos, partes[i].largo);
        zip_write_local_header(file, partes[i].nombre, crc[i], (uint32_t)partes[i].largo, dtime,
                               ddate, &inicio[i]);
        fwrite(partes[i].datos, 1, partes[i].largo, file);
    }

    uint32_t cd_offset = (uint32_t)ftell(file);
    for (uint16_t i = 0; i < cantidad; i++)
    {
        zip_write_central_dir(file, partes[i].nombre, crc[i], (uint32_t)partes[i].largo, dtime,
                              ddate, inicio[i]);
        cd_size += 46 + (uint32_t)strlen(partes[i].nombre);
    }
    zip_write_end(file, cd_offset, cd_size, cantidad);
    return app_cerrar_exportacion(file, path, "Exportado a: ");
}

static ParteZip parte_texto(const char *nombre, const char *texto)
{
    return (ParteZip){nombre, texto, strlen(texto)};
}

/* ---------- tablas ---------- */

typedef struct
{
    const char *extension;
    const char *fila_abre;
    const char *fila_cierra;
    const char *numero_abre;
    const char *numero_repite; /* ODS lleva el valor dos veces: dato y texto visible */
    const char *numero_cierra;
    const char *texto_abre;
    const char *texto_cierra;
} FormatoTabla;

static const FormatoTabla FORMATO_ODS =
{
    "ods", "<table:table-row>", "</table:table-row>\n",
    "<table:table-cell office:value-type=\"float\" office:value=\"", "\"><text:p>",
    "</text:p></table:table-cell>",
    "<table:table-cell office:value-type=\"string\"><text:p>", "</text:p></table:table-cell>"
};

static const FormatoTabla FORMATO_XLSX =
{
    "xlsx", "<row>", "</row>\n", "<c><v>", NULL, "</v></c>",
    "<c t=\"inlineStr\"><is><t xml:space=\"preserve\">", "</t></is></c>"
};

static void escribir_celda(DynBuf *buf, const FormatoTabla *formato, sqlite3_stmt *stmt, int col)
{
    int tipo = sqlite3_column_type(stmt, col);
    if (tipo == SQLITE_INTEGER || tipo == SQLITE_FLOAT)
    {
        char num[64];
        snprintf(num, sizeof(num), "%.10g", sqlite3_column_double(stmt, col));
        dynbuf_texto(buf, formato->numero_abre);
        dynbuf_texto(buf, num);
        if (formato->numero_repite)
        {
            dynbuf_texto(buf, formato->numero_repite);
            dynbuf_texto(buf, num);
        }
        dynbuf_texto(buf, formato->numero_cierra);
        return;
    }
    const char *texto = (const char *)sqlite3_column_text(stmt, col);
    dynbuf_texto(buf, formato->texto_abre);
    escribir_xml(buf, texto ? texto : "");
    dynbuf_texto(buf, formato->texto_cierra);
}

static void escribir_filas(DynBuf *buf, const FormatoTabla *formato, const char *sql,
                           const char *encabezados[], int num_cols)
{
    dynbuf_texto(buf, formato->fila_abre);
    for (int i = 0; i < num_cols; i++)
    {
        dynbuf_texto(buf, formato->texto_abre);
        escribir_xml(buf, encabezados[i] ? encabezados[i] : "");
        dynbuf_texto(buf, formato->texto_cierra);
    }
    dynbuf_texto(buf, formato->fila_cierra);

    sqlite3_stmt *stmt;
    if (preparar_stmt(sql, &stmt))
    {
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            dynbuf_texto(buf, formato->fila_abre);
            for (int i = 0; i < num_cols; i++)
            {
                escribir_celda(buf, formato, stmt, i);
            }
            dynbuf_texto(buf, formato->fila_cierra);
        }
        sqlite3_finalize(stmt);
    }
}

#define XML_INICIO "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
#define OOXML "http://schemas.openxmlformats.org/"
#define ODF "urn:oasis:names:tc:opendocument:xmlns:"
#define TIPO_ODS "application/vnd.oasis.opendocument.spreadsheet"

static int guardar_ods(const char *path, const DynBuf *contenido)
{
    /* "mimetype" tiene que ser la primera parte: asi se reconoce un ODS. */
    ParteZip partes[] =
    {
        parte_texto("mimetype", TIPO_ODS),
        parte_texto("META-INF/manifest.xml",
                    XML_INICIO "<manifest:manifest xmlns:manifest=\"" ODF "manifest:1.0\" "
                    "manifest:version=\"1.2\">"
                    "<manifest:file-entry manifest:full-path=\"/\" manifest:version=\"1.2\" "
                    "manifest:media-type=\"" TIPO_ODS "\"/>"
                    "<manifest:file-entry manifest:full-path=\"content.xml\" "
                    "manifest:media-type=\"text/xml\"/></manifest:manifest>"),
        {"content.xml", contenido->data, contenido->len}
    };
    return guardar_zip(path, partes, 3);
}

static int guardar_xlsx(const char *path, const char *nombre_hoja, const DynBuf *contenido)
{
    char libro[512];
    snprintf(libro, sizeof(libro),
             XML_INICIO "<workbook xmlns=\"" OOXML "spreadsheetml/2006/main\" "
             "xmlns:r=\"" OOXML "officeDocument/2006/relationships\"><sheets>"
             "<sheet name=\"%s\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>", nombre_hoja);
    ParteZip partes[] =
    {
        parte_texto("[Content_Types].xml",
                    XML_INICIO "<Types xmlns=\"" OOXML "package/2006/content-types\">"
                    "<Default Extension=\"rels\" "
                    "ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                    "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                    "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/"
                    "vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
                    "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/"
                    "vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/></Types>"),
        parte_texto("_rels/.rels",
                    XML_INICIO "<Relationships xmlns=\"" OOXML "package/2006/relationships\">"
                    "<Relationship Id=\"rId1\" Type=\"" OOXML
                    "officeDocument/2006/relationships/officeDocument\" "
                    "Target=\"xl/workbook.xml\"/></Relationships>"),
        parte_texto("xl/workbook.xml", libro),
        parte_texto("xl/_rels/workbook.xml.rels",
                    XML_INICIO "<Relationships xmlns=\"" OOXML "package/2006/relationships\">"
                    "<Relationship Id=\"rId1\" Type=\"" OOXML
                    "officeDocument/2006/relationships/worksheet\" "
                    "Target=\"worksheets/sheet1.xml\"/></Relationships>"),
        {"xl/worksheets/sheet1.xml", contenido->data, contenido->len}
    };
    return guardar_zip(path, partes, MAX_PARTES);
}

static int exportar_tabla(const FormatoTabla *formato, const char *nombre_hoja, const char *sql,
                          const char *encabezados[], int num_cols)
{
    char filename[256];
    snprintf(filename, sizeof(filename), "%s_%ld.%s", nombre_hoja, (long)time(NULL),
             formato->extension);
    char *path = get_export_path(filename);
    if (!path || !path[0])
    {
        ui_error("Error al obtener ruta de exportacion.\n");
        return 0;
    }

    DynBuf buf;
    int ok;
    dynbuf_init(&buf);
    if (formato == &FORMATO_ODS)
    {
        dynbuf_printf(&buf, XML_INICIO "<office:document-content xmlns:office=\"" ODF "office:1.0\" "
                      "xmlns:table=\"" ODF "table:1.0\" xmlns:text=\"" ODF "text:1.0\" "
                      "office:version=\"1.2\"><office:body><office:spreadsheet>"
                      "<table:table table:name=\"%s\">\n", nombre_hoja);
        escribir_filas(&buf, formato, sql, encabezados, num_cols);
        dynbuf_texto(&buf, "</table:table></office:spreadsheet></office:body>"
                     "</office:document-content>\n");
        ok = guardar_ods(path, &buf);
    }
    else
    {
        dynbuf_texto(&buf, XML_INICIO "<worksheet xmlns=\"" OOXML "spreadsheetml/2006/main\">"
                     "<sheetData>\n");
        escribir_filas(&buf, formato, sql, encabezados, num_cols);
        dynbuf_texto(&buf, "</sheetData></worksheet>\n");
        ok = guardar_xlsx(path, nombre_hoja, &buf);
    }
    dynbuf_free(&buf);
    app_log_event("EXPORT_TABLA", ok ? "Planilla generada" : "No se pudo generar la planilla");
    return ok;
}

static int ods_exportar_tabla(const char *nombre_hoja, const char *sql, const char *encabezados[],
                              int num_cols)
{
    return exportar_tabla(&FORMATO_ODS, nombre_hoja, sql, encabezados, num_cols);
}

static int xlsx_exportar_tabla(const char *nombre_hoja, const char *sql, const char *encabezados[],
                               int num_cols)
{
    return exportar_tabla(&FORMATO_XLSX, nombre_hoja, sql, encabezados, num_cols);
}

static int exportar_partidos_ods_local(void)
{
    const char *headers[] = {"Fecha", "Goles", "Asistencias", "Resultado",
                             "Clima", "Dia",   "Cancha"
                            };
    return ods_exportar_tabla(
               "Partidos",
               "SELECT p.fecha_hora, p.goles, p.asistencias, p.resultado, p.clima, p.dia, can.nombre "
               "FROM partido p LEFT JOIN cancha can ON p.cancha_id = can.id WHERE p.resultado > 0 ORDER "
               "BY p.fecha_hora DESC",
               headers, 7);
}
static int exportar_equipos_ods_local(void)
{
    const char *headers[] = {"Nombre", "Tipo", "Futbol", "Jugadores"};
    return ods_exportar_tabla(
               "Equipos", "SELECT nombre, CASE tipo WHEN 0 THEN 'Fijo' ELSE 'Momentaneo' END, "
               "CASE tipo_futbol WHEN 0 THEN 5 WHEN 1 THEN 7 WHEN 2 THEN 8 ELSE 11 END, "
               "num_jugadores FROM equipo ORDER BY nombre", headers, 4);
}
static int exportar_canchas_ods_local(void)
{
    const char *headers[] = {"Nombre", "Localidad", "Canchas"};
    return ods_exportar_tabla(
               "Canchas", "SELECT nombre, localidad, cantidad_canchas FROM cancha ORDER BY nombre", headers, 3);
}
static int exportar_camisetas_ods_local(void)
{
    const char *headers[] = {"Nombre", "Marca", "Temporada", "Color"};
    return ods_exportar_tabla(
               "Camisetas", "SELECT nombre, marca, temporada, color_principal FROM camiseta ORDER BY nombre",
               headers, 4);
}
static int exportar_lesiones_ods_local(void)
{
    const char *headers[] = {"Jugador", "Tipo", "Descripcion", "Fecha", "Estado"};
    return ods_exportar_tabla(
               "Lesiones",
               "SELECT jugador, tipo, descripcion, fecha, estado FROM lesion "
               "ORDER BY " SQL_FECHA_ORD("fecha") " DESC",
               headers, 5);
}
static int exportar_torneo_ods_local(void)
{
    const char *headers[] = {"Nombre", "Equipos", "Fase"};
    return ods_exportar_tabla(
               "Torneos",
               "SELECT nombre, cantidad_equipos, fase_actual FROM torneo ORDER BY nombre", headers,
               3);
}

int exportar_partidos_ods(void)
{
    return exportar_partidos_ods_local();
}
int exportar_equipos_ods(void)
{
    return exportar_equipos_ods_local();
}
int exportar_canchas_ods(void)
{
    return exportar_canchas_ods_local();
}
int exportar_camisetas_ods(void)
{
    return exportar_camisetas_ods_local();
}
int exportar_lesiones_ods(void)
{
    return exportar_lesiones_ods_local();
}
int exportar_torneo_ods(void)
{
    return exportar_torneo_ods_local();
}

static void menu_exportar_partidos_ods_fn(void)
{
    exportar_partidos_ods_local();
}
static void menu_exportar_equipos_ods_fn(void)
{
    exportar_equipos_ods_local();
}
static void menu_exportar_canchas_ods_fn(void)
{
    exportar_canchas_ods_local();
}
static void menu_exportar_camisetas_ods_fn(void)
{
    exportar_camisetas_ods_local();
}
static void menu_exportar_lesiones_ods_fn(void)
{
    exportar_lesiones_ods_local();
}
static void menu_exportar_torneo_ods_fn(void)
{
    exportar_torneo_ods_local();
}

void menu_exportar_ods(void)
{
    MenuItem items[] = {{1, "Exportar Partidos a ODS", &menu_exportar_partidos_ods_fn},
        {2, "Exportar Equipos a ODS", &menu_exportar_equipos_ods_fn},
        {3, "Exportar Canchas a ODS", &menu_exportar_canchas_ods_fn},
        {4, "Exportar Camisetas a ODS", &menu_exportar_camisetas_ods_fn},
        {5, "Exportar Lesiones a ODS", &menu_exportar_lesiones_ods_fn},
        {6, "Exportar Torneos a ODS", &menu_exportar_torneo_ods_fn},
        {0, "Volver", NULL}
    };
    ejecutar_menu("EXPORTAR A ODS", items, 7);
}

//------------------------------------------------------------------------------
// XLSX export (ZIP-wrapped ODS XML)
//------------------------------------------------------------------------------

static int exportar_partidos_xlsx_local(void)
{
    const char *headers[] = {"Fecha", "Goles", "Asistencias", "Resultado", "Clima", "Cancha"};
    return xlsx_exportar_tabla(
               "Partidos",
               "SELECT p.fecha_hora, p.goles, p.asistencias, p.resultado, p.clima, can.nombre "
               "FROM partido p LEFT JOIN cancha can ON p.cancha_id=can.id WHERE p.resultado>0 ORDER BY "
               "p.fecha_hora DESC",
               headers, 6);
}

static int exportar_equipos_xlsx_local(void)
{
    const char *headers[] = {"Nombre", "Tipo", "Futbol", "Jugadores"};
    return xlsx_exportar_tabla(
               "Equipos", "SELECT nombre, CASE tipo WHEN 0 THEN 'Fijo' ELSE 'Momentaneo' END, "
               "CASE tipo_futbol WHEN 0 THEN 5 WHEN 1 THEN 7 WHEN 2 THEN 8 ELSE 11 END, "
               "num_jugadores FROM equipo ORDER BY nombre", headers, 4);
}

static int exportar_canchas_xlsx_local(void)
{
    const char *headers[] = {"Nombre", "Localidad", "Canchas"};
    return xlsx_exportar_tabla(
               "Canchas", "SELECT nombre, localidad, cantidad_canchas FROM cancha ORDER BY nombre", headers, 3);
}

static int exportar_camisetas_xlsx_local(void)
{
    const char *headers[] = {"Nombre", "Marca", "Temporada", "Color"};
    return xlsx_exportar_tabla(
               "Camisetas", "SELECT nombre, marca, temporada, color_principal FROM camiseta ORDER BY nombre",
               headers, 4);
}

static int exportar_lesiones_xlsx_local(void)
{
    const char *headers[] = {"Jugador", "Tipo", "Descripcion", "Fecha", "Estado"};
    return xlsx_exportar_tabla(
               "Lesiones",
               "SELECT jugador, tipo, descripcion, fecha, estado FROM lesion "
               "ORDER BY " SQL_FECHA_ORD("fecha") " DESC",
               headers, 5);
}

static int exportar_torneo_xlsx_local(void)
{
    const char *headers[] = {"Nombre", "Equipos", "Fase"};
    return xlsx_exportar_tabla(
               "Torneos",
               "SELECT nombre, cantidad_equipos, fase_actual FROM torneo ORDER BY nombre", headers,
               3);
}

int exportar_partidos_xlsx(void)
{
    return exportar_partidos_xlsx_local();
}
int exportar_equipos_xlsx(void)
{
    return exportar_equipos_xlsx_local();
}
int exportar_canchas_xlsx(void)
{
    return exportar_canchas_xlsx_local();
}
int exportar_camisetas_xlsx(void)
{
    return exportar_camisetas_xlsx_local();
}
int exportar_lesiones_xlsx(void)
{
    return exportar_lesiones_xlsx_local();
}
int exportar_torneo_xlsx(void)
{
    return exportar_torneo_xlsx_local();
}

static void menu_exportar_partidos_xlsx_fn(void)
{
    exportar_partidos_xlsx_local();
}
static void menu_exportar_equipos_xlsx_fn(void)
{
    exportar_equipos_xlsx_local();
}
static void menu_exportar_canchas_xlsx_fn(void)
{
    exportar_canchas_xlsx_local();
}
static void menu_exportar_camisetas_xlsx_fn(void)
{
    exportar_camisetas_xlsx_local();
}
static void menu_exportar_lesiones_xlsx_fn(void)
{
    exportar_lesiones_xlsx_local();
}
static void menu_exportar_torneo_xlsx_fn(void)
{
    exportar_torneo_xlsx_local();
}

void menu_exportar_xlsx(void)
{
    MenuItem items[] = {{1, "Exportar Partidos a XLSX", &menu_exportar_partidos_xlsx_fn},
        {2, "Exportar Equipos a XLSX", &menu_exportar_equipos_xlsx_fn},
        {3, "Exportar Canchas a XLSX", &menu_exportar_canchas_xlsx_fn},
        {4, "Exportar Camisetas a XLSX", &menu_exportar_camisetas_xlsx_fn},
        {5, "Exportar Lesiones a XLSX", &menu_exportar_lesiones_xlsx_fn},
        {6, "Exportar Torneos a XLSX", &menu_exportar_torneo_xlsx_fn},
        {0, "Volver", NULL}
    };
    ejecutar_menu("EXPORTAR A XLSX", items, 7);
}
