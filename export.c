
#include "export.h"
#include "cancha.h"
#include "cJSON.h"
#include "db.h"
#include "utils.h"
#include <math.h>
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

char *get_export_path(const char *filename)
{
    static char path[1024];
    const char *export_dir = get_export_dir();
    if (!export_dir)
    {
        // Fallback to current directory if export dir is not available
        strcpy_s(path, sizeof(path), filename);
    }
    else
    {
        strcpy_s(path, sizeof(path), export_dir);
        strcat_s(path, sizeof(path), PATH_SEP);
        strcat_s(path, sizeof(path), filename);
    }
    return path;
}

int exportar_archivo_si_hay_registros(const char *tabla, const char *mensaje_sin_registros,
                                      const char *filename, const char *error_al_abrir,
                                      const char *cabecera_opcional, ExportWriterFn writer)
{
    if (!tabla || !mensaje_sin_registros || !filename || !error_al_abrir || !writer)
    {
        return 0;
    }

    if (!has_records(tabla))
    {
        mostrar_no_hay_registros(mensaje_sin_registros);
        return 0;
    }

    FILE *file = abrir_archivo_exportacion(filename, error_al_abrir);
    if (!file)
    {
        return 0;
    }

    if (cabecera_opcional)
    {
        fprintf(file, "%s", cabecera_opcional);
    }

    writer(file);

    return app_cerrar_exportacion(file, get_export_path(filename), "Archivo exportado a: ");
}

void export_write_json_footer(FILE *file, void *context)
{
    cJSON *root = (cJSON *)context;
    char *json_string = cJSON_PrintUnformatted(root);
    fprintf(file, "%s", json_string);
    free(json_string);
    cJSON_Delete(root);
}

/*
 * Hoja de estilos embebida del reporte HTML. El archivo es autocontenido: no
 * referencia hojas, fuentes ni scripts externos, asi que se abre igual sin
 * conexion. Se imprime con fputs para no tener que escapar los signos %.
 */
static const char *const EXPORT_HTML_CSS =
    "<style>\n"
    ":root{--bg:#eef2f7;--surface:#fff;--surface-2:#f7f9fc;--text:#101828;--text2:#5b6b83;--accent:#2563eb;--accent2:#0f3460;--success:#16a34a;--warn:#d97706;--danger:#dc2626;--border:#dfe6ef;--radius:16px;--shadow:0 12px 32px rgba(15,23,42,.10)}\n"
    "@media(prefers-color-scheme:dark){:root{--bg:#0b1220;--surface:#131c2e;--surface-2:#182238;--text:#e6edf7;--text2:#93a4bd;--accent:#60a5fa;--accent2:#93c5fd;--border:#26324a;--shadow:0 12px 32px rgba(0,0,0,.45)}}\n"
    "*{margin:0;padding:0;box-sizing:border-box}\n"
    "body{font-family:Inter,'Segoe UI',system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--text);line-height:1.6;padding:28px 18px;-webkit-font-smoothing:antialiased}\n"
    ".container{max-width:1240px;margin:0 auto;background:var(--surface);border:1px solid var(--border);border-radius:var(--radius);box-shadow:var(--shadow)}\n"
    ".page-head{position:relative;padding:26px 32px 22px;background:linear-gradient(135deg,#0f172a 0%,#16213e 55%,#1d4ed8 100%);color:#fff;border-radius:var(--radius) var(--radius) 0 0;overflow:hidden}\n"
    ".page-head::after{content:\"\";position:absolute;right:-70px;bottom:-140px;width:320px;height:320px;border-radius:50%;background:radial-gradient(circle,rgba(96,165,250,.35),transparent 65%)}\n"
    ".brand{display:flex;align-items:center;gap:10px;font-size:.74em;font-weight:700;letter-spacing:.18em;text-transform:uppercase;opacity:.85}\n"
    ".brand::before{content:\"\";width:9px;height:9px;border-radius:50%;background:#22c55e;box-shadow:0 0 0 4px rgba(34,197,94,.22)}\n"
    "h1{font-size:1.65em;font-weight:700;letter-spacing:.2px;margin-top:8px;position:relative;z-index:1}\n"
    ".page-meta{font-size:.82em;opacity:.78;margin-top:6px;position:relative;z-index:1}\n"
    ".page-body{padding:4px 0 0}\n"
    "h2{color:var(--accent2);font-size:1.05em;font-weight:700}\n"
    ".section-card{margin:18px 24px;background:var(--surface);border:1px solid var(--border);border-radius:12px}\n"
    ".section-card>h2{margin:0;padding:14px 20px;background:var(--surface-2);border-left:4px solid var(--accent);border-bottom:1px solid var(--border);border-radius:11px 11px 0 0}\n"
    ".section-card table{border:0;border-radius:0}\n"
    "table{width:100%;border-collapse:collapse;font-size:.9em}\n"
    "th{position:sticky;top:0;z-index:2;background:var(--accent2);color:#fff;text-align:left;font-weight:600;padding:12px 14px;white-space:normal}\n"
    "td{padding:11px 14px;border-bottom:1px solid var(--border);vertical-align:top;overflow-wrap:anywhere}\n"
    "tr:nth-child(even) td{background:var(--surface-2)}\n"
    "tr:hover td{background:rgba(37,99,235,.08)}\n"
    "td:first-child{font-weight:600;color:var(--accent2)}\n"
    ".stat-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(240px,1fr));gap:14px;padding:18px 24px}\n"
    ".stat-card{background:var(--surface);border:1px solid var(--border);border-left:4px solid var(--accent);border-radius:10px;padding:18px;transition:transform .15s ease,box-shadow .15s ease}\n"
    ".stat-card:hover{transform:translateY(-2px);box-shadow:0 8px 20px rgba(15,23,42,.12)}\n"
    ".stat-card h3{font-size:.76em;text-transform:uppercase;letter-spacing:.09em;color:var(--text2);margin-bottom:6px}\n"
    ".stat-card .stat-value{font-size:1.7em;font-weight:700;color:var(--accent);font-variant-numeric:tabular-nums}\n"
    ".stat-card .stat-meta{font-size:.84em;color:var(--text2);margin-top:4px}\n"
    ".stat-card .stat-label{font-weight:600;color:var(--text2)}\n"
    ".badge{display:inline-block;font-size:.76em;font-weight:700;padding:3px 10px;border-radius:999px}\n"
    ".badge-blue{background:rgba(37,99,235,.14);color:#1d4ed8}\n"
    ".badge-green{background:rgba(22,163,74,.14);color:#15803d}\n"
    ".badge-red{background:rgba(220,38,38,.14);color:#b91c1c}\n"
    ".badge-yellow{background:rgba(217,119,6,.16);color:#b45309}\n"
    ".badge-gray{background:rgba(100,116,139,.16);color:#475569}\n"
    "@media(prefers-color-scheme:dark){.badge-blue{color:#93c5fd}.badge-green{color:#86efac}.badge-red{color:#fca5a5}.badge-yellow{color:#fcd34d}.badge-gray{color:#cbd5e1}}\n"
    ".alert{padding:14px 18px;border-radius:10px;margin:14px 24px;font-size:.9em;border-left:4px solid var(--accent);background:var(--surface-2)}\n"
    ".alert-info{background:rgba(37,99,235,.08)}\n"
    ".alert-warn{background:rgba(217,119,6,.10);border-left-color:var(--warn)}\n"
    ".alert-empty{text-align:center;padding:34px 18px;color:var(--text2);font-style:italic}\n"
    ".content{padding:16px 24px}\n"
    ".content p{padding:6px 0}\n"
    ".content strong{color:var(--accent2)}\n"
    ".page-foot{display:flex;flex-wrap:wrap;gap:12px;justify-content:space-between;margin-top:8px;padding:16px 32px;background:var(--surface-2);border-top:1px solid var(--border);border-radius:0 0 var(--radius) var(--radius);color:var(--text2);font-size:.8em}\n"
    ".page-foot strong{color:var(--text)}\n"
    "@media(max-width:820px){\n"
    "body{padding:0}\n"
    ".container{border:0;border-radius:0;box-shadow:none}\n"
    ".page-head{padding:20px 18px 16px;border-radius:0}\n"
    "h1{font-size:1.25em}\n"
    ".section-card{margin:12px}\n"
    ".section-card>h2{padding:12px 14px}\n"
    "th,td{padding:9px 10px}\n"
    "table{font-size:.82em}\n"
    ".stat-grid{grid-template-columns:1fr;padding:12px}\n"
    ".content{padding:12px 14px}\n"
    ".page-foot{padding:14px 18px;border-radius:0}\n"
    "}\n"
    "@media print{\n"
    "@page{margin:14mm}\n"
    "body{background:#fff;padding:0;color:#000}\n"
    ".container{max-width:none;border:0;border-radius:0;box-shadow:none}\n"
    ".page-head{background:#0f172a!important;-webkit-print-color-adjust:exact;print-color-adjust:exact}\n"
    "th{position:static;background:#0f3460!important;-webkit-print-color-adjust:exact;print-color-adjust:exact}\n"
    "tr,.stat-card{break-inside:avoid}\n"
    ".page-foot{border-top:1px solid #ccc}\n"
    "}\n"
    "@media(prefers-reduced-motion:reduce){*{transition:none!important}}\n"
    "</style>\n";

static void export_html_fecha(char *buffer, size_t size)
{
    time_t ahora = time(NULL);
    struct tm tm_ahora;

    if (!buffer || size == 0)
    {
        return;
    }

#ifdef _WIN32
    localtime_s(&tm_ahora, &ahora);
#else
    localtime_r(&ahora, &tm_ahora);
#endif

    if (strftime(buffer, size, "%d/%m/%Y %H:%M", &tm_ahora) == 0)
    {
        buffer[0] = '\0';
    }
}

static int export_html_anio(void)
{
    time_t ahora = time(NULL);
    struct tm tm_ahora;

#ifdef _WIN32
    localtime_s(&tm_ahora, &ahora);
#else
    localtime_r(&ahora, &tm_ahora);
#endif

    return tm_ahora.tm_year + 1900;
}

void export_write_html_begin(FILE *f, const char *title)
{
    char fecha[32];

    if (!f)
    {
        return;
    }

    export_html_fecha(fecha, sizeof(fecha));

    fprintf(f,
            "<!DOCTYPE html>\n"
            "<html lang=\"es\">\n"
            "<head>\n"
            "<meta charset=\"UTF-8\">\n"
            "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
            "<meta name=\"generator\" content=\"MiFutbolC\">\n"
            "<title>%s - MiFutbolC</title>\n"
            "%s"
            "</head>\n"
            "<body>\n"
            "<div class=\"container\">\n"
            "<header class=\"page-head\">\n"
            "<div class=\"brand\">MiFutbolC</div>\n"
            "<h1>%s</h1>\n"
            "<p class=\"page-meta\">Reporte generado el %s</p>\n"
            "</header>\n"
            "<main class=\"page-body\">\n",
            html_texto(title), EXPORT_HTML_CSS, html_texto(title), fecha);
}

void export_write_html_footer(FILE *file, [[maybe_unused]] void *context)
{
    fprintf(file,
            "</main>\n"
            "<footer class=\"page-foot\">\n"
            "<span>Generado por <strong>MiFutbolC</strong></span>\n"
            "<span>Reporte local &mdash; &copy; %d MiFutbolC</span>\n"
            "</footer>\n"
            "</div>\n</body>\n</html>\n",
            export_html_anio());
}

void export_write_html_table_footer(FILE *file, [[maybe_unused]] void *context)
{
    fprintf(file,
            "</table>\n"
            "</main>\n"
            "<footer class=\"page-foot\">\n"
            "<span>Generado por <strong>MiFutbolC</strong></span>\n"
            "<span>Reporte local &mdash; &copy; %d MiFutbolC</span>\n"
            "</footer>\n"
            "</div>\n</body>\n</html>\n",
            export_html_anio());
}

void export_json_add_lesion_base_fields(cJSON *item, sqlite3_stmt *stmt)
{
    if (!item || !stmt)
    {
        return;
    }

    cJSON_AddNumberToObject(item, "id", sqlite3_column_int(stmt, 0));
    cJSON_AddStringToObject(item, "jugador", (const char *)sqlite3_column_text(stmt, 1));
    cJSON_AddStringToObject(item, "tipo", (const char *)sqlite3_column_text(stmt, 2));
    cJSON_AddStringToObject(item, "descripcion", (const char *)sqlite3_column_text(stmt, 3));
    cJSON_AddStringToObject(item, "fecha", (const char *)sqlite3_column_text(stmt, 4));
}

/* ===================== HELPER FUNCTIONS (STATIC) ===================== */

/* Forward declarations of static functions */
static void calcular_estadisticas_generales(Estadisticas *stats);
static void calcular_estadisticas_ultimos5(Estadisticas *stats);
static void calcular_rachas(int *mejor_racha_victorias, int *peor_racha_derrotas);
static int has_partido_records(void);

/**
 * Verifica si hay registros de partidos en la base de datos.
 * Centraliza la logica de verificacion para evitar duplicacion de codigo.
 * Retorna 1 si hay registros, 0 si no hay.
 */
static int has_partido_records(void)
{
    sqlite3_stmt *check_stmt;
    int count = 0;
    if (!preparar_stmt_export(&check_stmt, "SELECT COUNT(*) FROM partido"))
    {
        return 0;
    }
    if (sqlite3_step(check_stmt) == SQLITE_ROW)
    {
        count = sqlite3_column_int(check_stmt, 0);
    }
    sqlite3_finalize(check_stmt);
    return count > 0;
}

/**
 * Calcula todas las estadisticas necesarias para el analisis.
 * Centraliza la logica de calculo para evitar duplicacion de codigo.
 */
static void calcular_todas_estadisticas(Estadisticas *generales, Estadisticas *ultimos5,
                                        int *mejor_racha_v, int *peor_racha_d)
{
    calcular_estadisticas_generales(generales);
    calcular_estadisticas_ultimos5(ultimos5);
    calcular_rachas(mejor_racha_v, peor_racha_d);
}

/* ===================== ANALISIS ===================== */

/**
 * Calcula estadisticas generales de todos los partidos.
 * Esta funcion es utilizada por el analisis de rendimiento para obtener metricas globales.
 */
static void calcular_estadisticas_generales(Estadisticas *stats)
{
    calcular_estadisticas(stats, "SELECT COUNT(*), AVG(goles), AVG(asistencias), "
                          "AVG(rendimiento_general), AVG(cansancio), AVG(estado_animo) "
                          "FROM partido");
}

static void calcular_estadisticas_ultimos5(Estadisticas *stats)
{
    calcular_estadisticas(stats, "SELECT COUNT(*), AVG(goles), AVG(asistencias), "
                          "AVG(rendimiento_general), AVG(cansancio), AVG(estado_animo) "
                          "FROM (SELECT * FROM partido ORDER BY fecha_hora DESC LIMIT 5)");
}

static void calcular_rachas(int *mejor_racha_victorias, int *peor_racha_derrotas)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt_export(&stmt, "SELECT resultado FROM partido ORDER BY fecha_hora"))
    {
        *mejor_racha_victorias = 0;
        *peor_racha_derrotas = 0;
        return;
    }

    int racha_actual_v = 0;
    int max_racha_v = 0;
    int racha_actual_d = 0;
    int max_racha_d = 0;

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int resultado = sqlite3_column_int(stmt, 0);
        actualizar_rachas(resultado, &racha_actual_v, &max_racha_v, &racha_actual_d, &max_racha_d);
    }

    *mejor_racha_victorias = max_racha_v;
    *peor_racha_derrotas = max_racha_d;
    sqlite3_finalize(stmt);
}

/* ===================== EXPORTACIONES TXT ADICIONALES ===================== */

void exportar_finanzas_resumen_txt(void)
{
    FILE *file = abrir_archivo_exportacion("finanzas_resumen.txt",
                                           "Error al crear archivo de finanzas resumen TXT");
    if (!file)
    {
        return;
    }

    fprintf(file, "RESUMEN FINANCIERO\n\n");

    if (!has_records("financiamiento"))
    {
        fprintf(file, "No hay transacciones financieras registradas.\n");
        if (!app_fclose_escritura(file))
        {
            ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("finanzas_resumen.txt"));
        }
        return;
    }

    sqlite3_stmt *stmt;

    fprintf(file, "RESUMEN POR MES\n");
    fprintf(file, "----------------\n");
    if (preparar_stmt_export(&stmt, "SELECT strftime('%Y-%m', fecha) as periodo, "
                             "SUM(CASE WHEN tipo = 0 THEN monto ELSE 0 END) ingresos, "
                             "SUM(CASE WHEN tipo = 1 THEN monto ELSE 0 END) gastos "
                             "FROM financiamiento GROUP BY periodo ORDER BY periodo"))
    {
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            const char *periodo = (const char *)sqlite3_column_text(stmt, 0);
            double ingresos = sqlite3_column_double(stmt, 1);
            double gastos = sqlite3_column_double(stmt, 2);
            fprintf(file, "Mes: %s | Ingresos: %.2f | Gastos: %.2f | Balance: %.2f\n",
                    periodo ? periodo : "-", ingresos, gastos, ingresos - gastos);
        }
        sqlite3_finalize(stmt);
    }

    fprintf(file, "\nRESUMEN POR ANIO\n");
    fprintf(file, "----------------\n");
    if (preparar_stmt_export(&stmt, "SELECT strftime('%Y', fecha) as anio, "
                             "SUM(CASE WHEN tipo = 0 THEN monto ELSE 0 END) ingresos, "
                             "SUM(CASE WHEN tipo = 1 THEN monto ELSE 0 END) gastos "
                             "FROM financiamiento GROUP BY anio ORDER BY anio"))
    {
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            const char *anio = (const char *)sqlite3_column_text(stmt, 0);
            double ingresos = sqlite3_column_double(stmt, 1);
            double gastos = sqlite3_column_double(stmt, 2);
            fprintf(file, "Anio: %s | Ingresos: %.2f | Gastos: %.2f | Balance: %.2f\n",
                    anio ? anio : "-", ingresos, gastos, ingresos - gastos);
        }
        sqlite3_finalize(stmt);
    }

    if (!app_fclose_escritura(file))
    {
        ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("finanzas_resumen.txt"));
    }
}

void exportar_ranking_canchas_txt(void)
{
    FILE *file = abrir_archivo_exportacion("ranking_canchas.txt",
                                           "Error al crear archivo de ranking de canchas TXT");
    if (!file)
    {
        return;
    }

    fprintf(file, "RANKING DE CANCHAS (RENDIMIENTO Y LESIONES)\n\n");

    if (!has_records("cancha"))
    {
        fprintf(file, "No hay canchas registradas.\n");
        if (!app_fclose_escritura(file))
        {
            ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("ranking_canchas.txt"));
        }
        return;
    }

    sqlite3_stmt *stmt;
    if (preparar_stmt_export(
                &stmt, "SELECT can.nombre, "
                "COUNT(DISTINCT p.id) as partidos, "
                "COALESCE(AVG(p.rendimiento_general), 0), "
                "COUNT(l.id) as lesiones "
                "FROM cancha can "
                "LEFT JOIN partido p ON p.cancha_id = can.id "
                "LEFT JOIN lesion l ON l.partido_id = p.id "
                "GROUP BY can.id "
                "ORDER BY COALESCE(AVG(p.rendimiento_general), 0) DESC, COUNT(l.id) ASC"))
    {
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            const char *nombre = (const char *)sqlite3_column_text(stmt, 0);
            int partidos = sqlite3_column_int(stmt, 1);
            double rendimiento = sqlite3_column_double(stmt, 2);
            int lesiones = sqlite3_column_int(stmt, 3);
            fprintf(file, "Cancha: %s | Partidos: %d | Rendimiento Promedio: %.2f | Lesiones: %d\n",
                    nombre ? nombre : "-", partidos, rendimiento, lesiones);
        }
        sqlite3_finalize(stmt);
    }

    if (!app_fclose_escritura(file))
    {
        ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("ranking_canchas.txt"));
    }
}

void exportar_partidos_por_clima_txt(void)
{
    FILE *file = abrir_archivo_exportacion("partidos_por_clima.txt",
                                           "Error al crear archivo de partidos por clima TXT");
    if (!file)
    {
        return;
    }

    fprintf(file, "PARTIDOS POR CLIMA\n\n");

    if (!has_records("partido"))
    {
        fprintf(file, "No hay partidos registrados.\n");
        if (!app_fclose_escritura(file))
        {
            ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("partidos_por_clima.txt"));
        }
        return;
    }

    sqlite3_stmt *stmt;
    if (preparar_stmt_export(&stmt, "SELECT clima, COUNT(*), AVG(goles), AVG(asistencias) "
                             "FROM partido GROUP BY clima ORDER BY clima"))
    {
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            int clima = sqlite3_column_int(stmt, 0);
            int count = sqlite3_column_int(stmt, 1);
            double avg_goles = sqlite3_column_double(stmt, 2);
            double avg_asist = sqlite3_column_double(stmt, 3);
            fprintf(file,
                    "Clima: %s | Partidos: %d | Prom. Goles: %.2f | Prom. Asistencias: %.2f\n",
                    clima_to_text(clima), count, avg_goles, avg_asist);
        }
        sqlite3_finalize(stmt);
    }

    if (!app_fclose_escritura(file))
    {
        ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("partidos_por_clima.txt"));
    }
}

void exportar_lesiones_por_tipo_estado_txt(void)
{
    FILE *file = abrir_archivo_exportacion(
                     "lesiones_por_tipo_estado.txt", "Error al crear archivo de lesiones por tipo y estado TXT");
    if (!file)
    {
        return;
    }

    fprintf(file, "DISTRIBUCION DE LESIONES POR TIPO Y ESTADO\n\n");

    if (!has_records("lesion"))
    {
        fprintf(file, "No hay lesiones registradas.\n");
        if (!app_fclose_escritura(file))
        {
            ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("partidos_por_clima.txt"));
        }
        return;
    }

    sqlite3_stmt *stmt;
    if (preparar_stmt_export(&stmt, "SELECT tipo, estado, COUNT(*) FROM lesion GROUP BY tipo, "
                             "estado ORDER BY tipo, estado"))
    {
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            const char *tipo = (const char *)sqlite3_column_text(stmt, 0);
            const char *estado = (const char *)sqlite3_column_text(stmt, 1);
            int count = sqlite3_column_int(stmt, 2);
            fprintf(file, "Tipo: %s | Estado: %s | Cantidad: %d\n", tipo ? tipo : "-",
                    estado ? estado : "-", count);
        }
        sqlite3_finalize(stmt);
    }

    if (!app_fclose_escritura(file))
    {
        ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("partidos_por_clima.txt"));
    }
}

void exportar_rachas_historial_txt(void)
{
    FILE *file =
        abrir_archivo_exportacion("rachas_historial.txt", "Error al crear archivo de rachas TXT");
    if (!file)
    {
        return;
    }

    fprintf(file, "HISTORIAL DE RACHAS\n\n");

    if (!has_records("partido"))
    {
        fprintf(file, "No hay partidos registrados.\n");
        if (!app_fclose_escritura(file))
        {
            ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("rachas_historial.txt"));
        }
        return;
    }

    sqlite3_stmt *stmt;
    if (!preparar_stmt_export(&stmt,
                              "SELECT resultado, fecha_hora FROM partido ORDER BY fecha_hora"))
    {
        (void)app_fclose_escritura(file);
        return;
    }

    int racha_resultado = -1;
    int racha_count = 0;
    char fecha_inicio[32] = "";
    char fecha_fin[32] = "";

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int resultado = sqlite3_column_int(stmt, 0);
        const char *fecha_raw = (const char *)sqlite3_column_text(stmt, 1);
        char fecha_formateada[32];
        if (fecha_raw)
        {
            format_date_for_display(fecha_raw, fecha_formateada, sizeof(fecha_formateada));
        }
        else
        {
            strcpy_s(fecha_formateada, sizeof(fecha_formateada), "-");
        }

        if (racha_resultado == -1)
        {
            racha_resultado = resultado;
            racha_count = 1;
            strcpy_s(fecha_inicio, sizeof(fecha_inicio), fecha_formateada);
            strcpy_s(fecha_fin, sizeof(fecha_fin), fecha_formateada);
            continue;
        }

        if (resultado == racha_resultado)
        {
            racha_count++;
            strcpy_s(fecha_fin, sizeof(fecha_fin), fecha_formateada);
        }
        else
        {
            fprintf(file, "Racha %s: %d partido(s) | Desde %s hasta %s\n",
                    resultado_to_text(racha_resultado), racha_count, fecha_inicio, fecha_fin);
            racha_resultado = resultado;
            racha_count = 1;
            strcpy_s(fecha_inicio, sizeof(fecha_inicio), fecha_formateada);
            strcpy_s(fecha_fin, sizeof(fecha_fin), fecha_formateada);
        }
    }

    if (racha_resultado != -1)
    {
        fprintf(file, "Racha %s: %d partido(s) | Desde %s hasta %s\n",
                resultado_to_text(racha_resultado), racha_count, fecha_inicio, fecha_fin);
    }

    sqlite3_finalize(stmt);
    if (!app_fclose_escritura(file))
    {
        ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("rachas_historial.txt"));
    }
}

void exportar_estado_animo_cansancio_txt(void)
{
    FILE *file = abrir_archivo_exportacion(
                     "estado_animo_cansancio.txt", "Error al crear archivo de estado de animo y cansancio TXT");
    if (!file)
    {
        return;
    }

    fprintf(file, "DISTRIBUCION DE ESTADO DE ANIMO Y CANSANCIO\n\n");

    if (!has_records("partido"))
    {
        fprintf(file, "No hay partidos registrados.\n");
        if (!app_fclose_escritura(file))
        {
            ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("rachas_historial.txt"));
        }
        return;
    }

    sqlite3_stmt *stmt;

    fprintf(file, "ESTADO DE ANIMO\n");
    fprintf(file, "---------------\n");
    if (preparar_stmt_export(&stmt, "SELECT estado_animo, COUNT(*) FROM partido GROUP BY "
                             "estado_animo ORDER BY estado_animo"))
    {
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            int valor = sqlite3_column_int(stmt, 0);
            int count = sqlite3_column_int(stmt, 1);
            fprintf(file, "Estado de animo %d: %d partido(s)\n", valor, count);
        }
        sqlite3_finalize(stmt);
    }

    fprintf(file, "\nCANSANCIO\n");
    fprintf(file, "---------\n");
    if (preparar_stmt_export(
                &stmt, "SELECT cansancio, COUNT(*) FROM partido GROUP BY cansancio ORDER BY cansancio"))
    {
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            int valor = sqlite3_column_int(stmt, 0);
            int count = sqlite3_column_int(stmt, 1);
            fprintf(file, "Cansancio %d: %d partido(s)\n", valor, count);
        }
        sqlite3_finalize(stmt);
    }

    if (!app_fclose_escritura(file))
    {
        ui_error("Error: no se pudo escribir el archivo exportado.\n");
    }
}

static const char *mensaje_motivacional(const Estadisticas *ultimos, const Estadisticas *generales)
{
    double diff_goles = ultimos->avg_goles - generales->avg_goles;
    double diff_rendimiento = ultimos->avg_rendimiento - generales->avg_rendimiento;

    if (diff_goles > 0.5 && diff_rendimiento > 0.5)
    {
        return "Excelente. Estas en racha ascendente. Sigue asi, tu esfuerzo esta dando frutos. "
               "Mantien la consistencia y continua trabajando duro en los entrenamientos.";
    }
    else if (diff_goles < -0.5 || diff_rendimiento < -0.5)
    {
        return "No te desanimes. Todos tenemos dias dificiles. Analiza que puedes mejorar: Revisa "
               "tu preparacion fisica y tecnica. Habla con tu entrenador sobre estrategias. "
               "Recuerda: el futbol es un deporte de perseverancia.";
    }
    else
    {
        return "Buen trabajo manteniendo el nivel. La consistencia es clave en el futbol. Sigue "
               "entrenando y manten la motivacion alta. Cada partido es una oportunidad!";
    }
}

/**
 * @name Escritores de analisis (reutilizan stats precalculados)
 */
/** @{ */

static void write_analisis_csv(FILE *file, const Estadisticas *generales,
                               const Estadisticas *ultimos5, int mejor_racha_v, int peor_racha_d,
                               const char *msg)
{
    fprintf(file, "Tipo,Promedio_Goles,Promedio_Asistencias,Promedio_Rendimiento,Promedio_"
            "Cansancio,Promedio_Animo,Total_Partidos\n");
    fprintf(file, "Generales,%.2f,%.2f,%.2f,%.2f,%.2f,%d\n", generales->avg_goles,
            generales->avg_asistencias, generales->avg_rendimiento, generales->avg_cansancio,
            generales->avg_animo, generales->total_partidos);
    fprintf(file, "Ultimos5,%.2f,%.2f,%.2f,%.2f,%.2f,%d\n", ultimos5->avg_goles,
            ultimos5->avg_asistencias, ultimos5->avg_rendimiento, ultimos5->avg_cansancio,
            ultimos5->avg_animo, ultimos5->total_partidos);
    fprintf(file, "Rachas,%d,%d\n", mejor_racha_v, peor_racha_d);
    fprintf(file, "Mensaje,%s\n", msg);
}

static void write_analisis_txt(FILE *file, const Estadisticas *generales,
                               const Estadisticas *ultimos5, int mejor_racha_v, int peor_racha_d,
                               const char *msg)
{
    fprintf(file, "ANALISIS DE RENDIMIENTO\n\n");
    fprintf(file, "ESTADISTICAS GENERALES:\n");
    fprintf(file, "Total Partidos: %d\n", generales->total_partidos);
    fprintf(file, "Promedio Goles: %.2f\n", generales->avg_goles);
    fprintf(file, "Promedio Asistencias: %.2f\n", generales->avg_asistencias);
    fprintf(file, "Promedio Rendimiento: %.2f\n", generales->avg_rendimiento);
    fprintf(file, "Promedio Cansancio: %.2f\n", generales->avg_cansancio);
    fprintf(file, "Promedio Estado Animo: %.2f\n\n", generales->avg_animo);
    fprintf(file, "ULTIMOS 5 PARTIDOS:\n");
    fprintf(file, "Total Partidos: %d\n", ultimos5->total_partidos);
    fprintf(file, "Promedio Goles: %.2f\n", ultimos5->avg_goles);
    fprintf(file, "Promedio Asistencias: %.2f\n", ultimos5->avg_asistencias);
    fprintf(file, "Promedio Rendimiento: %.2f\n", ultimos5->avg_rendimiento);
    fprintf(file, "Promedio Cansancio: %.2f\n", ultimos5->avg_cansancio);
    fprintf(file, "Promedio Estado Animo: %.2f\n\n", ultimos5->avg_animo);
    fprintf(file, "RACHAS:\n");
    fprintf(file, "Mejor racha de victorias: %d partidos\n", mejor_racha_v);
    fprintf(file, "Peor racha de derrotas: %d partidos\n\n", peor_racha_d);
    fprintf(file, "ANALISIS MOTIVACIONAL:\n%s\n", msg);
}

static void write_analisis_json(FILE *file, const Estadisticas *generales,
                                const Estadisticas *ultimos5, int mejor_racha_v, int peor_racha_d,
                                const char *msg)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *generales_obj = cJSON_CreateObject();
    cJSON_AddNumberToObject(generales_obj, "total_partidos", generales->total_partidos);
    cJSON_AddNumberToObject(generales_obj, "avg_goles", generales->avg_goles);
    cJSON_AddNumberToObject(generales_obj, "avg_asistencias", generales->avg_asistencias);
    cJSON_AddNumberToObject(generales_obj, "avg_rendimiento", generales->avg_rendimiento);
    cJSON_AddNumberToObject(generales_obj, "avg_cansancio", generales->avg_cansancio);
    cJSON_AddNumberToObject(generales_obj, "avg_animo", generales->avg_animo);
    cJSON_AddItemToObject(root, "generales", generales_obj);
    cJSON *ultimos5_obj = cJSON_CreateObject();
    cJSON_AddNumberToObject(ultimos5_obj, "total_partidos", ultimos5->total_partidos);
    cJSON_AddNumberToObject(ultimos5_obj, "avg_goles", ultimos5->avg_goles);
    cJSON_AddNumberToObject(ultimos5_obj, "avg_asistencias", ultimos5->avg_asistencias);
    cJSON_AddNumberToObject(ultimos5_obj, "avg_rendimiento", ultimos5->avg_rendimiento);
    cJSON_AddNumberToObject(ultimos5_obj, "avg_cansancio", ultimos5->avg_cansancio);
    cJSON_AddNumberToObject(ultimos5_obj, "avg_animo", ultimos5->avg_animo);
    cJSON_AddItemToObject(root, "ultimos5", ultimos5_obj);
    cJSON *rachas_obj = cJSON_CreateObject();
    cJSON_AddNumberToObject(rachas_obj, "mejor_racha_victorias", mejor_racha_v);
    cJSON_AddNumberToObject(rachas_obj, "peor_racha_derrotas", peor_racha_d);
    cJSON_AddItemToObject(root, "rachas", rachas_obj);
    cJSON_AddStringToObject(root, "mensaje_motivacional", msg);
    char *json_string = cJSON_PrintUnformatted(root);
    fprintf(file, "%s", json_string);
    free(json_string);
    cJSON_Delete(root);
}

static void write_analisis_table(FILE *file, const char *titulo, const Estadisticas *stats)
{
    fprintf(file, "<div class=\"section-card\"><h2>%s</h2><table>", html_texto(titulo));
    fprintf(file, "<tr><th>Total Partidos</th><td>%d</td></tr>", stats->total_partidos);
    fprintf(file, "<tr><th>Promedio Goles</th><td>%.2f</td></tr>", stats->avg_goles);
    fprintf(file, "<tr><th>Promedio Asistencias</th><td>%.2f</td></tr>", stats->avg_asistencias);
    fprintf(file, "<tr><th>Promedio Rendimiento</th><td>%.2f</td></tr>", stats->avg_rendimiento);
    fprintf(file, "<tr><th>Promedio Cansancio</th><td>%.2f</td></tr>", stats->avg_cansancio);
    fprintf(file, "<tr><th>Promedio Estado Animo</th><td>%.2f</td></tr>", stats->avg_animo);
    fprintf(file, "</table></div>\n");
}

static void write_analisis_html(FILE *file, const Estadisticas *generales,
                                const Estadisticas *ultimos5, int mejor_racha_v, int peor_racha_d,
                                const char *msg)
{
    export_write_html_begin(file, "Analisis de Rendimiento");
    write_analisis_table(file, "Estadisticas Generales", generales);
    write_analisis_table(file, "Ultimos 5 Partidos", ultimos5);
    fprintf(file, "<div class=\"section-card\"><h2>Rachas</h2><table>");
    fprintf(file, "<tr><th>Mejor Racha Victorias</th><td>%d partidos</td></tr>", mejor_racha_v);
    fprintf(file, "<tr><th>Peor Racha Derrotas</th><td>%d partidos</td></tr>", peor_racha_d);
    fprintf(file, "</table></div>\n");
    fprintf(file, "<div class=\"section-card\"><h2>Analisis Motivacional</h2><div class=\"content\"><p>%s</p></div></div>\n", html_texto(msg));
    export_write_html_footer(file, NULL);
}

/** @} */

/**
 * Exporta el analisis de rendimiento a un archivo CSV.
 * Usa funciones auxiliares para mantener el codigo conciso y dentro del limite de lineas.
 */
void exportar_analisis_csv(void)
{
    if (!has_partido_records())
    {
        mostrar_no_hay_registros("registros de partidos para exportar analisis");
        return;
    }

    FILE *file =
        abrir_archivo_exportacion("analisis.csv", "Error al crear archivo de analisis CSV");
    if (!file)
    {
        return;
    }

    Estadisticas generales = {0};
    Estadisticas ultimos5 = {0};
    int mejor_racha_v;
    int peor_racha_d;
    calcular_todas_estadisticas(&generales, &ultimos5, &mejor_racha_v, &peor_racha_d);
    const char *msg = mensaje_motivacional(&ultimos5, &generales);
    write_analisis_csv(file, &generales, &ultimos5, mejor_racha_v, peor_racha_d, msg);

    app_cerrar_exportacion(file, get_export_path("analisis.csv"), "Archivo exportado a: ");
}

/**
 * Exporta el analisis de rendimiento a un archivo de texto plano.
 * Usa funciones auxiliares para mantener el codigo conciso y dentro del limite de lineas.
 */
void exportar_analisis_txt(void)
{
    if (!has_partido_records())
    {
        mostrar_no_hay_registros("registros de partidos para exportar analisis");
        return;
    }

    FILE *file =
        abrir_archivo_exportacion("analisis.txt", "Error al crear archivo de analisis TXT");
    if (!file)
    {
        return;
    }

    Estadisticas generales = {0};
    Estadisticas ultimos5 = {0};
    int mejor_racha_v;
    int peor_racha_d;
    calcular_todas_estadisticas(&generales, &ultimos5, &mejor_racha_v, &peor_racha_d);
    const char *msg = mensaje_motivacional(&ultimos5, &generales);
    write_analisis_txt(file, &generales, &ultimos5, mejor_racha_v, peor_racha_d, msg);

    app_cerrar_exportacion(file, get_export_path("analisis.txt"), "Archivo exportado a: ");
}

/**
 * Exporta el analisis de rendimiento a un archivo JSON.
 * Usa funciones auxiliares para mantener el codigo conciso y dentro del limite de lineas.
 */
void exportar_analisis_json(void)
{
    if (!has_partido_records())
    {
        mostrar_no_hay_registros("registros de partidos para exportar analisis");
        return;
    }

    FILE *file =
        abrir_archivo_exportacion("analisis.json", "Error al crear archivo de analisis JSON");
    if (!file)
    {
        return;
    }

    Estadisticas generales = {0};
    Estadisticas ultimos5 = {0};
    int mejor_racha_v;
    int peor_racha_d;
    calcular_todas_estadisticas(&generales, &ultimos5, &mejor_racha_v, &peor_racha_d);
    const char *msg = mensaje_motivacional(&ultimos5, &generales);
    write_analisis_json(file, &generales, &ultimos5, mejor_racha_v, peor_racha_d, msg);

    app_cerrar_exportacion(file, get_export_path("analisis.json"), "Archivo exportado a: ");
}

/**
 * Exporta el analisis de rendimiento a un archivo HTML.
 * Usa funciones auxiliares para mantener el codigo conciso y dentro del limite de lineas.
 */
void exportar_analisis_html(void)
{
    if (!has_partido_records())
    {
        mostrar_no_hay_registros("registros de partidos para exportar analisis");
        return;
    }

    FILE *file =
        abrir_archivo_exportacion("analisis.html", "Error al crear archivo de analisis HTML");
    if (!file)
    {
        return;
    }

    Estadisticas generales = {0};
    Estadisticas ultimos5 = {0};
    int mejor_racha_v;
    int peor_racha_d;
    calcular_todas_estadisticas(&generales, &ultimos5, &mejor_racha_v, &peor_racha_d);
    const char *msg = mensaje_motivacional(&ultimos5, &generales);
    write_analisis_html(file, &generales, &ultimos5, mejor_racha_v, peor_racha_d, msg);

    app_cerrar_exportacion(file, get_export_path("analisis.html"), "Archivo exportado a: ");
}

/**
 * Exporta el analisis de rendimiento a los 4 formatos con una sola
 * ejecucion de calcular_todas_estadisticas().
 */
void exportar_analisis_all(void)
{
    if (!has_partido_records())
    {
        mostrar_no_hay_registros("registros de partidos para exportar analisis");
        return;
    }

    Estadisticas generales = {0};
    Estadisticas ultimos5 = {0};
    int mejor_racha_v;
    int peor_racha_d;
    calcular_todas_estadisticas(&generales, &ultimos5, &mejor_racha_v, &peor_racha_d);
    const char *msg = mensaje_motivacional(&ultimos5, &generales);

    FILE *file;

    file = abrir_archivo_exportacion("analisis.csv", "Error al crear CSV");
    if (file)
    {
        write_analisis_csv(file, &generales, &ultimos5, mejor_racha_v, peor_racha_d, msg);
        app_cerrar_exportacion(file, get_export_path("analisis.csv"), "Archivo exportado a: ");
    }

    file = abrir_archivo_exportacion("analisis.txt", "Error al crear TXT");
    if (file)
    {
        write_analisis_txt(file, &generales, &ultimos5, mejor_racha_v, peor_racha_d, msg);
        app_cerrar_exportacion(file, get_export_path("analisis.txt"), "Archivo exportado a: ");
    }

    file = abrir_archivo_exportacion("analisis.json", "Error al crear JSON");
    if (file)
    {
        write_analisis_json(file, &generales, &ultimos5, mejor_racha_v, peor_racha_d, msg);
        app_cerrar_exportacion(file, get_export_path("analisis.json"), "Archivo exportado a: ");
    }

    file = abrir_archivo_exportacion("analisis.html", "Error al crear HTML");
    if (file)
    {
        write_analisis_html(file, &generales, &ultimos5, mejor_racha_v, peor_racha_d, msg);
        app_cerrar_exportacion(file, get_export_path("analisis.html"), "Archivo exportado a: ");
    }
}

/* ===================== EXPORTACION PARA MIFUTBOLMOBILE ===================== */

static void mm_add_text(cJSON *obj, const char *key, sqlite3_stmt *stmt, int col)
{
    const unsigned char *valor = sqlite3_column_text(stmt, col);
    cJSON_AddStringToObject(obj, key, valor ? (const char *)valor : "");
}

static void mm_add_nullable_number(cJSON *obj, const char *key, sqlite3_stmt *stmt, int col)
{
    if (sqlite3_column_type(stmt, col) == SQLITE_NULL)
    {
        cJSON_AddNullToObject(obj, key);
        return;
    }
    cJSON_AddNumberToObject(obj, key, sqlite3_column_double(stmt, col));
}

static void mm_fecha_hora_iso(const char *origen, char *destino, size_t tamano)
{
    if (!destino || tamano == 0)
    {
        return;
    }
    destino[0] = '\0';
    if (!origen || origen[0] == '\0')
    {
        return;
    }

    snprintf(destino, tamano, "%s", origen);
    for (size_t i = 0; destino[i] != '\0'; i++)
    {
        if (destino[i] == ' ')
        {
            destino[i] = 'T';
        }
    }
    size_t largo = strlen(destino);
    if (largo == 16 && largo + 3 < tamano)
    {
        snprintf(destino + largo, tamano - largo, "%s", ":00");
    }
}

static int mm_clima_mobile(int clima)
{
    switch (clima)
    {
    case 1:
        return 1;
    case 2:
        return 2;
    case 3:
        return 3;
    case 4:
        return 4;
    case 5:
        return 6;
    case 6:
        return 5;
    case 7:
        return 5;
    case 8:
        return 6;
    case 9:
    case 10:
    case 11:
    case 12:
        return 3;
    default:
        return 0;
    }
}

static int mm_categoria_mobile(int categoria)
{
    switch (categoria)
    {
    case 0:
        return 4;
    case 1:
        return 2;
    case 2:
    case 3:
    case 4:
        return 1;
    case 5:
        return 3;
    case 6:
    case 7:
    default:
        return 5;
    }
}

static int mm_tipo_futbol_mobile(int tipo)
{
    switch (tipo)
    {
    case 0:
        return 5;
    case 1:
        return 7;
    case 2:
        return 8;
    case 3:
        return 11;
    default:
        return 5;
    }
}

/* Esqueleto comun de las tablas exportadas; el arreglo se agrega aunque falle la consulta. */
static void mm_exportar_filas(cJSON *root, const char *clave, const char *sql,
                              void (*llenar_item)(cJSON *item, sqlite3_stmt *stmt))
{
    cJSON *arr = cJSON_AddArrayToObject(root, clave);
    sqlite3_stmt *stmt = NULL;

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        cJSON *item = cJSON_CreateObject();
        llenar_item(item, stmt);
        cJSON_AddItemToArray(arr, item);
    }

    sqlite3_finalize(stmt);
}

static void mm_item_canchas(cJSON *item, sqlite3_stmt *stmt)
{
    mm_add_text(item, "nombre", stmt, 0);
    mm_add_text(item, "telefono", stmt, 1);
    mm_add_text(item, "direccion", stmt, 2);
    mm_add_text(item, "localidad", stmt, 3);
    cJSON_AddStringToObject(item, "tipoCancha",
                            cancha_texto_tipo(sqlite3_column_int(stmt, 4)));
    cJSON_AddStringToObject(item, "superficie",
                            cancha_texto_superficie(sqlite3_column_int(stmt, 5)));
    cJSON_AddStringToObject(item, "techadaEstado",
                            cancha_texto_techada(sqlite3_column_int(stmt, 6)));
    cJSON_AddBoolToObject(item, "tieneIluminacion", sqlite3_column_int(stmt, 7) != 0);
    cJSON_AddNumberToObject(item, "horarioAperturaMin", sqlite3_column_int(stmt, 8));
    cJSON_AddNumberToObject(item, "horarioCierreMin", sqlite3_column_int(stmt, 9));
    cJSON_AddNumberToObject(item, "precioHoraDiaCentavos",
                            sqlite3_column_int(stmt, 10));
    cJSON_AddNumberToObject(item, "precioHoraNocheCentavos",
                            sqlite3_column_int(stmt, 11));
    cJSON_AddBoolToObject(item, "tieneVestuarios", sqlite3_column_int(stmt, 12) != 0);
    cJSON_AddBoolToObject(item, "tieneDuchas", sqlite3_column_int(stmt, 13) != 0);
    cJSON_AddBoolToObject(item, "tieneBuffet", sqlite3_column_int(stmt, 14) != 0);
    cJSON_AddBoolToObject(item, "tieneEstacionamiento",
                          sqlite3_column_int(stmt, 15) != 0);
    cJSON_AddNumberToObject(item, "cantidadCanchas", sqlite3_column_int(stmt, 16));
    mm_add_text(item, "estado", stmt, 17);
    mm_add_text(item, "descripcion", stmt, 18);
    mm_add_text(item, "imagenRuta", stmt, 19);
    cJSON_AddBoolToObject(item, "activa", sqlite3_column_int(stmt, 20) != 0);
    cJSON_AddBoolToObject(item, "tieneGrabacion", sqlite3_column_int(stmt, 21) != 0);
    mm_add_nullable_number(item, "latitud", stmt, 22);
    mm_add_nullable_number(item, "longitud", stmt, 23);
}

static void mm_exportar_canchas(cJSON *root)
{
    const char *sql =
        "SELECT nombre, telefono, direccion, localidad, tipo_cancha_codigo, "
        "superficie_codigo, techada_estado_codigo, tiene_iluminacion, "
        "horario_apertura_min, horario_cierre_min, precio_hora_dia_centavos, "
        "precio_hora_noche_centavos, tiene_vestuarios, tiene_duchas, tiene_buffet, "
        "tiene_estacionamiento, cantidad_canchas, estado, descripcion, imagen_ruta, "
        "activa, tiene_grabacion, latitud, longitud FROM cancha ORDER BY id;";
    mm_exportar_filas(root, "canchas", sql, mm_item_canchas);
}

static void mm_item_camisetas(cJSON *item, sqlite3_stmt *stmt)
{
    mm_add_text(item, "nombre", stmt, 0);
    mm_add_text(item, "colorPrincipal", stmt, 1);
    mm_add_text(item, "colorSecundario", stmt, 2);
    mm_add_text(item, "marca", stmt, 3);
    mm_add_text(item, "modelo", stmt, 4);
    mm_add_text(item, "temporada", stmt, 5);
    mm_add_text(item, "estadoFisico", stmt, 6);
    mm_add_text(item, "fechaCompra", stmt, 7);
    cJSON_AddNumberToObject(item, "costoCentavos", sqlite3_column_int(stmt, 8));
    mm_add_text(item, "observaciones", stmt, 9);
    mm_add_text(item, "proveedor", stmt, 10);
    cJSON_AddBoolToObject(item, "fueRegalo", sqlite3_column_int(stmt, 11) != 0);
    mm_add_text(item, "regaloDe", stmt, 12);
    mm_add_text(item, "imagenRuta", stmt, 13);
    cJSON_AddBoolToObject(item, "sorteada", sqlite3_column_int(stmt, 14) != 0);
    cJSON_AddBoolToObject(item, "activa", sqlite3_column_int(stmt, 15) != 0);
}

static void mm_exportar_camisetas(cJSON *root)
{
    const char *sql =
        "SELECT nombre, color_principal, color_secundario, marca, modelo, temporada, "
        "estado_fisico, fecha_compra, costo_centavos, observaciones, proveedor, "
        "fue_regalo, regalo_de, imagen_ruta, sorteada, activa "
        "FROM camiseta ORDER BY id;";
    mm_exportar_filas(root, "camisetas", sql, mm_item_camisetas);
}

static void mm_item_equipos(cJSON *item, sqlite3_stmt *stmt)
{
    mm_add_text(item, "nombre", stmt, 0);
    cJSON_AddNumberToObject(item, "tipo",
                            sqlite3_column_int(stmt, 1) == 0 ? 1 : 2);
    cJSON_AddNumberToObject(item, "tipoFutbol",
                            mm_tipo_futbol_mobile(sqlite3_column_int(stmt, 2)));
    mm_add_text(item, "imagenRuta", stmt, 3);
    cJSON_AddBoolToObject(item, "activa", sqlite3_column_int(stmt, 4) != 0);
}

static void mm_exportar_equipos(cJSON *root)
{
    const char *sql = "SELECT nombre, tipo, tipo_futbol, imagen_ruta, activa "
                      "FROM equipo ORDER BY id;";
    mm_exportar_filas(root, "equipos", sql, mm_item_equipos);
}

static void mm_item_botines(cJSON *item, sqlite3_stmt *stmt)
{
    mm_add_text(item, "nombre", stmt, 0);
    cJSON_AddBoolToObject(item, "sorteada", sqlite3_column_int(stmt, 1) != 0);
    cJSON_AddBoolToObject(item, "activa", sqlite3_column_int(stmt, 2) != 0);
}

static void mm_exportar_botines(cJSON *root)
{
    const char *sql = "SELECT nombre, sorteada, activa FROM botin ORDER BY id;";
    mm_exportar_filas(root, "botines", sql, mm_item_botines);
}

static void mm_item_partidos(cJSON *item, sqlite3_stmt *stmt)
{
    char fecha_iso[64];
    mm_fecha_hora_iso((const char *)sqlite3_column_text(stmt, 0), fecha_iso,
                      sizeof(fecha_iso));
    cJSON_AddStringToObject(item, "fechaHora", fecha_iso);
    cJSON_AddNumberToObject(item, "goles", sqlite3_column_int(stmt, 1));
    cJSON_AddNumberToObject(item, "asistencias", sqlite3_column_int(stmt, 2));
    cJSON_AddNumberToObject(item, "resultado", sqlite3_column_int(stmt, 3));
    cJSON_AddNumberToObject(item, "rendimientoGeneral", sqlite3_column_int(stmt, 4));
    cJSON_AddNumberToObject(item, "cansancio", sqlite3_column_int(stmt, 5));
    cJSON_AddNumberToObject(item, "estadoAnimo", sqlite3_column_int(stmt, 6));
    mm_add_text(item, "comentarioPersonal", stmt, 7);
    cJSON_AddNumberToObject(item, "clima",
                            mm_clima_mobile(sqlite3_column_int(stmt, 8)));
    cJSON_AddNumberToObject(item, "dia", sqlite3_column_int(stmt, 9));
    cJSON_AddNumberToObject(item, "precioCentavos",
                            sqlite3_column_int(stmt, 10) * 100);
    cJSON_AddNumberToObject(item, "tipoPartido", sqlite3_column_int(stmt, 11));
    mm_add_text(item, "rivalNombre", stmt, 12);
    mm_add_text(item, "tipoRival", stmt, 13);
    mm_add_text(item, "posicionJugada", stmt, 14);
    cJSON_AddNumberToObject(item, "minutosJugados", sqlite3_column_int(stmt, 15));
    cJSON_AddNumberToObject(item, "intensidad", sqlite3_column_int(stmt, 16));
    cJSON_AddNumberToObject(item, "esfuerzoPercibido", sqlite3_column_int(stmt, 17));
    mm_add_text(item, "condicionCancha", stmt, 18);
    mm_add_text(item, "arbitraje", stmt, 19);
    mm_add_text(item, "eventosClave", stmt, 20);
    cJSON_AddNumberToObject(item, "ratingTecnico", sqlite3_column_int(stmt, 21));
    cJSON_AddNumberToObject(item, "ratingFisico", sqlite3_column_int(stmt, 22));
    cJSON_AddNumberToObject(item, "ratingMental", sqlite3_column_int(stmt, 23));
    cJSON_AddNumberToObject(item, "estadoCancha", sqlite3_column_int(stmt, 24));
    cJSON_AddNumberToObject(item, "golesEquipo", sqlite3_column_int(stmt, 25));
    cJSON_AddNumberToObject(item, "golesRival", sqlite3_column_int(stmt, 26));
    mm_add_text(item, "formatoPartido", stmt, 27);
    cJSON_AddNumberToObject(item, "tarjeta", sqlite3_column_int(stmt, 28));
    cJSON_AddNumberToObject(item, "golesEnContra", sqlite3_column_int(stmt, 29));
    cJSON_AddNumberToObject(item, "dolorFisico", sqlite3_column_int(stmt, 30));
    mm_add_nullable_number(item, "temperaturaC", stmt, 31);
    cJSON_AddNumberToObject(item, "arbitrajeScore", sqlite3_column_int(stmt, 32));
    mm_add_text(item, "loMejor", stmt, 33);
    mm_add_text(item, "queMejorar", stmt, 34);
    mm_add_text(item, "tags", stmt, 35);
    mm_add_text(item, "golesDetalle", stmt, 36);
    mm_add_text(item, "asistenciasDetalle", stmt, 37);
    cJSON_AddBoolToObject(item, "atajasteTodoElPartido",
                          sqlite3_column_int(stmt, 38) != 2);
    mm_add_nullable_number(item, "precipMm", stmt, 39);
    mm_add_nullable_number(item, "windKmh", stmt, 40);
    mm_add_nullable_number(item, "weatherCode", stmt, 41);
    mm_add_nullable_number(item, "apparentTempC", stmt, 42);
    mm_add_text(item, "climaJson", stmt, 43);
    cJSON_AddNumberToObject(item, "diferenciaGol", sqlite3_column_int(stmt, 44));
    mm_add_text(item, "cancha", stmt, 45);
    mm_add_text(item, "camiseta", stmt, 46);
    if (sqlite3_column_type(stmt, 47) != SQLITE_NULL)
    {
        mm_add_text(item, "botin", stmt, 47);
    }
    if (sqlite3_column_type(stmt, 48) != SQLITE_NULL)
    {
        mm_add_text(item, "equipo", stmt, 48);
    }
    cJSON_AddStringToObject(item, "estado", "finalizado");
    cJSON_AddBoolToObject(item, "favorito", false);
}

static void mm_exportar_partidos(cJSON *root)
{
    const char *sql =
        "SELECT p.fecha_hora, p.goles, p.asistencias, p.resultado, "
        "p.rendimiento_general, p.cansancio, p.estado_animo, p.comentario_personal, "
        "p.clima, p.dia, p.precio, p.tipo_partido, p.rival_nombre, p.tipo_rival, "
        "p.posicion_jugada, p.minutos_jugados, p.intensidad, p.esfuerzo_percibido, "
        "p.condicion_cancha, p.arbitraje, p.eventos_clave, p.rating_tecnico, "
        "p.rating_fisico, p.rating_mental, p.estado_cancha, p.goles_equipo, "
        "p.goles_rival, p.formato_partido, p.tarjeta, p.goles_en_contra, "
        "p.dolor_fisico, p.temperatura_c, p.arbitraje_score, p.lo_mejor, "
        "p.que_mejorar, p.tags, p.goles_detalle, p.asistencias_detalle, "
        "p.atajaste_todo_el_partido, p.precip_mm, p.wind_kmh, p.weather_code, "
        "p.apparent_temp_c, p.clima_json, p.diferencia_gol, can.nombre, c.nombre, "
        "(SELECT nombre FROM botin WHERE id = p.botin_id) AS botin_nombre, "
        "(SELECT nombre FROM equipo WHERE partido_id = p.id ORDER BY id LIMIT 1) "
        "AS equipo_nombre "
        "FROM partido p JOIN cancha can ON can.id = p.cancha_id "
        "JOIN camiseta c ON c.id = p.camiseta_id "
        "ORDER BY p.fecha_hora DESC, p.id DESC;";
    mm_exportar_filas(root, "partidos", sql, mm_item_partidos);
}

static void mm_item_lesiones(cJSON *item, sqlite3_stmt *stmt)
{
    mm_add_text(item, "tipo", stmt, 0);
    mm_add_text(item, "descripcion", stmt, 1);
    mm_add_text(item, "fecha", stmt, 2);
    if (sqlite3_column_type(stmt, 3) != SQLITE_NULL)
    {
        mm_add_text(item, "camiseta", stmt, 3);
    }
    mm_add_text(item, "estado", stmt, 4);
}

static void mm_exportar_lesiones(cJSON *root)
{
    const char *sql =
        "SELECT l.tipo, l.descripcion, l.fecha, c.nombre, l.estado "
        "FROM lesion l LEFT JOIN camiseta c ON c.id = l.camiseta_id ORDER BY l.id;";
    mm_exportar_filas(root, "lesiones", sql, mm_item_lesiones);
}

static void mm_item_financiamiento(cJSON *item, sqlite3_stmt *stmt)
{
    mm_add_text(item, "fecha", stmt, 0);
    cJSON_AddNumberToObject(item, "tipo",
                            sqlite3_column_int(stmt, 1) == 0 ? 2 : 1);
    cJSON_AddNumberToObject(item, "categoria",
                            mm_categoria_mobile(sqlite3_column_int(stmt, 2)));
    mm_add_text(item, "descripcion", stmt, 3);
    cJSON_AddNumberToObject(item, "montoCentavos",
                            (double)llround(sqlite3_column_double(stmt, 4) * 100.0));
    if (sqlite3_column_type(stmt, 5) != SQLITE_NULL)
    {
        mm_add_text(item, "itemEspecifico", stmt, 5);
    }
}

static void mm_exportar_financiamiento(cJSON *root)
{
    const char *sql =
        "SELECT fecha, tipo, categoria, descripcion, monto, item_especifico "
        "FROM financiamiento ORDER BY id;";
    mm_exportar_filas(root, "financiamiento", sql, mm_item_financiamiento);
}

static cJSON *mm_item_recordatorio(const cJSON *origen)
{
    const cJSON *fecha = cJSON_GetObjectItemCaseSensitive(origen, "fecha");
    const cJSON *tematica = cJSON_GetObjectItemCaseSensitive(origen, "tematica");
    const cJSON *nota = cJSON_GetObjectItemCaseSensitive(origen, "nota");
    char fecha_iso[64];

    cJSON *item = cJSON_CreateObject();
    const char *titulo = (tematica && cJSON_IsString(tematica) &&
                          tematica->valuestring[0] != '\0')
                         ? tematica->valuestring
                         : "Recordatorio";
    cJSON_AddStringToObject(item, "titulo", titulo);
    cJSON_AddStringToObject(item, "descripcion",
                            (nota && cJSON_IsString(nota)) ? nota->valuestring : "");
    mm_fecha_hora_iso((fecha && cJSON_IsString(fecha)) ? fecha->valuestring : "",
                      fecha_iso, sizeof(fecha_iso));
    cJSON_AddStringToObject(item, "fechaHora", fecha_iso);
    cJSON_AddStringToObject(item, "tematica",
                            (tematica && cJSON_IsString(tematica))
                            ? tematica->valuestring
                            : "");
    cJSON_AddBoolToObject(item, "completado", false);
    return item;
}

static void mm_exportar_recordatorios(cJSON *root)
{
    cJSON *arr = cJSON_AddArrayToObject(root, "recordatorios");
    char ruta[1024];
    const char *import_dir = get_import_dir();
    if (import_dir)
    {
        app_build_path(ruta, sizeof(ruta), import_dir, "recordatorios.json");
    }
    else
    {
        snprintf(ruta, sizeof(ruta), "Importaciones/recordatorios.json");
    }

    long len = 0;
    char *buf = utils_file_read_to_buffer(ruta, &len);
    if (!buf)
    {
        return;
    }

    cJSON *json = cJSON_Parse(buf);
    free(buf);
    if (!json || !cJSON_IsArray(json))
    {
        cJSON_Delete(json);
        return;
    }

    int total = cJSON_GetArraySize(json);
    for (int i = 0; i < total; i++)
    {
        const cJSON *origen = cJSON_GetArrayItem(json, i);
        if (!cJSON_IsObject(origen))
        {
            continue;
        }

        cJSON_AddItemToArray(arr, mm_item_recordatorio(origen));
    }

    cJSON_Delete(json);
}

void exportar_para_mifutbolmobile(void)
{
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ui_error("No se pudo crear el JSON para MiFutbolMobile.\n");
        return;
    }

    cJSON_AddStringToObject(root, "formato", "mifutbolmobile-import");
    cJSON_AddNumberToObject(root, "version", 1);
    cJSON_AddStringToObject(root, "origen", "MiFutbolC");

    time_t ahora = time(NULL);
    struct tm tm_ahora;
#ifdef _WIN32
    localtime_s(&tm_ahora, &ahora);
#else
    localtime_r(&ahora, &tm_ahora);
#endif
    char generado[32];
    if (strftime(generado, sizeof(generado), "%Y-%m-%dT%H:%M:%S", &tm_ahora) == 0)
    {
        generado[0] = '\0';
    }
    cJSON_AddStringToObject(root, "generadoEn", generado);

    char *usuario = get_user_name();
    if (usuario && usuario[0] != '\0')
    {
        cJSON *perfil = cJSON_AddObjectToObject(root, "perfil");
        cJSON_AddStringToObject(perfil, "nombre", usuario);
    }
    free(usuario);

    mm_exportar_canchas(root);
    mm_exportar_camisetas(root);
    mm_exportar_equipos(root);
    mm_exportar_botines(root);
    mm_exportar_partidos(root);
    mm_exportar_lesiones(root);
    mm_exportar_financiamiento(root);
    mm_exportar_recordatorios(root);

    const char *ruta = get_export_path("mifutbolmobile_import.json");
    FILE *file = NULL;
#ifdef _WIN32
    fopen_s(&file, ruta, "w");
#else
    file = fopen(ruta, "w");
#endif
    if (!file)
    {
        ui_error("No se pudo crear el archivo %s\n", ruta);
        cJSON_Delete(root);
        return;
    }

    char *json = cJSON_Print(root);
    if (json)
    {
        fputs(json, file);
        free(json);
    }
    if (!app_fclose_escritura(file))
    {
        ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path("mifutbolmobile_import.json"));
    }
    cJSON_Delete(root);
    printf("Archivo para MiFutbolMobile exportado a: %s\n", ruta);
}
