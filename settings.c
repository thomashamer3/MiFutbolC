#include "settings.h"
#include "backup.h"
#include "busqueda.h"
#include "cJSON.h"
#include "db.h"
#include "db_integridad.h"
#include "export_all.h"
#include "export_ods.h"
#include "import.h"
#include "lang.h"
#include "menu.h"
#include "notificaciones.h"
#include "undo.h"
#include "utils.h"
#ifdef _WIN32
#include <windows.h>
#else
#include "compat_windows.h"
#endif
#ifdef _WIN32
#include <shellapi.h>
#endif
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
typedef HRESULT(WINAPI *URLDownloadToFileAFunc)(LPUNKNOWN, LPCSTR, LPCSTR, DWORD, LPVOID);
#endif

void menu_exportar(void);
void menu_update(void);

// Repositorio usado para buscar la release. Formato: owner/repo
// Si deseas cambiar, modifica esta constante.
#define UPDATE_REPO "thomashamer3/MiFutbolC"

// Configuracion global
static AppSettings current_settings = {THEME_LIGHT, LANGUAGE_SPANISH, MODE_SIMPLE,
                                       TEXT_SIZE_MEDIUM, 1, ACENTO_CELESTE
                                      };

static void settings_apply_text_size(void);
static void habilitar_menus_basicos_custom(void);

static void set_theme_int(int value)
{
    settings_set_theme((ThemeType)value);
}

static void set_language_int(int value)
{
    settings_set_language((LanguageType)value);
}

static void set_mode_int(int value)
{
    settings_set_mode((ModeType)value);
}

static void set_text_size_int(int value)
{
    settings_set_text_size((TextSizeType)value);
}

static void aplicar_config_y_pausar(void (*setter)(int), int value)
{
    setter(value);
    printf("%s\n", get_text("settings_saved"));
    pause_console();
}

static void aplicar_tema_texto_y_pausar(ThemeType theme, TextSizeType text_size)
{
    settings_set_theme(theme);
    settings_set_text_size(text_size);
    printf("%s\n", get_text("settings_saved"));
    pause_console();
}

#define DEFINE_SETTING_ACTION(name, setter, value)                                                 \
    static void name(void)                                                                         \
    {                                                                                              \
        aplicar_config_y_pausar(setter, value);                                                    \
    }

#define DEFINE_THEME_TEXT_ACTION(name, theme, text_size)                                           \
    static void name(void)                                                                         \
    {                                                                                              \
        aplicar_tema_texto_y_pausar(theme, text_size);                                             \
    }

/* Wrappers para usar como acciones en MenuItem (sin argumentos) */
DEFINE_SETTING_ACTION(theme_set_light, set_theme_int, THEME_LIGHT)
DEFINE_SETTING_ACTION(theme_set_dark, set_theme_int, THEME_DARK)
DEFINE_SETTING_ACTION(theme_set_blue, set_theme_int, THEME_BLUE)
DEFINE_SETTING_ACTION(theme_set_green, set_theme_int, THEME_GREEN)
DEFINE_SETTING_ACTION(theme_set_red, set_theme_int, THEME_RED)
DEFINE_SETTING_ACTION(theme_set_purple, set_theme_int, THEME_PURPLE)
DEFINE_SETTING_ACTION(theme_set_classic, set_theme_int, THEME_CLASSIC)
DEFINE_SETTING_ACTION(theme_set_high_contrast, set_theme_int, THEME_HIGH_CONTRAST)
DEFINE_SETTING_ACTION(lang_set_spanish, set_language_int, LANGUAGE_SPANISH)
DEFINE_SETTING_ACTION(lang_set_english, set_language_int, LANGUAGE_ENGLISH)
DEFINE_SETTING_ACTION(text_size_small, set_text_size_int, TEXT_SIZE_SMALL)
DEFINE_SETTING_ACTION(text_size_medium, set_text_size_int, TEXT_SIZE_MEDIUM)
DEFINE_SETTING_ACTION(text_size_large, set_text_size_int, TEXT_SIZE_LARGE)
DEFINE_SETTING_ACTION(accessibility_high_contrast, set_theme_int, THEME_HIGH_CONTRAST)
DEFINE_THEME_TEXT_ACTION(accessibility_normal_theme_text, THEME_LIGHT, TEXT_SIZE_MEDIUM)
DEFINE_SETTING_ACTION(mode_set_simple, set_mode_int, MODE_SIMPLE)
DEFINE_SETTING_ACTION(mode_set_advanced, set_mode_int, MODE_ADVANCED)
static void mode_set_custom(void)
{
    settings_set_mode(MODE_CUSTOM);
    menu_custom_menus();
    pause_console();
}

#define DEFINE_ABRIR_DESDE_SETTINGS(name, event, display, func_call)                               \
    static void abrir_##name##_desde_settings(void)                                                \
    {                                                                                              \
        app_log_event(event, "Ingreso a " display " desde Ajustes");                               \
        func_call;                                                                                 \
    }

DEFINE_ABRIR_DESDE_SETTINGS(busqueda_global, "BUSQUEDA", "Busqueda Global", menu_busqueda_global())
DEFINE_ABRIR_DESDE_SETTINGS(backup, "BACKUP", "Backup & Restore", menu_backup_restore())
DEFINE_ABRIR_DESDE_SETTINGS(integridad, "INTEGRIDAD", "Integridad BD", menu_integridad_bd())
DEFINE_ABRIR_DESDE_SETTINGS(notificaciones, "NOTIFICACIONES", "Notificaciones",
                            menu_notificaciones())
DEFINE_ABRIR_DESDE_SETTINGS(export_ods, "EXPORT_ODS", "Exportacion ODS", menu_exportar_ods())

static void abrir_undo_desde_settings(void)
{
    app_log_event("UNDO", "Ingreso a Deshacer desde Ajustes");
    undo_mostrar_historial();
    pause_console();
}

static void habilitar_menus_basicos_custom(void)
{
    sqlite3_stmt *stmt;
    /* OR IGNORE: volver a elegir el modo no pisa lo que el usuario oculto. */
    const char *sql = "INSERT OR IGNORE INTO custom_menus (menu_name, enabled) VALUES "
                      "('camisetas', 1), ('canchas', 1), ('partidos', 1), "
                      "('lesiones', 1), ('equipos', 1), ('estadisticas', 1);";

    if (db_prepare_stmt_with_error(&stmt, sql, "Error al preparar la consulta"))
    {
        if (sqlite3_step(stmt) != SQLITE_DONE)
        {
            ui_error("Error guardando configuracion: %s\n", sqlite3_errmsg(db));
        }
        db_stmt_release(stmt);
    }
}

struct MenuOption
{
    int opcion;
    const char *name;
    const char *display_name;
};

static int extraer_primer_caracter(const char *input, char *out)
{
    if (!input || !out)
    {
        return 0;
    }

    for (size_t i = 0; input[i] != '\0'; ++i)
    {
        char c = input[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
        {
            continue;
        }
        *out = c;
        return 1;
    }

    return 0;
}

/* Los tests no abren estas pantallas (piden datos o usan la red). */
static int en_pruebas(void)
{
#ifdef UNIT_TEST
    return 1;
#else
    return 0;
#endif
}

static const struct MenuOption *buscar_opcion_menu(const struct MenuOption *options, int opcion)
{
    for (int j = 0; options[j].name != NULL; j++)
    {
        if (options[j].opcion == opcion)
        {
            return &options[j];
        }
    }
    return NULL;
}

static void settings_exec_ignore_error(const char *sql)
{
    char *err = NULL;
    sqlite3_exec(db, sql, NULL, NULL, &err);
    if (err)
    {
        sqlite3_free(err);
    }
}

static void ensure_settings_schema(void)
{
#define ALTER_SETTINGS_COLUMN(column_def) "ALTER TABLE settings ADD COLUMN " column_def ";"
    const char *alter_statements[] = {ALTER_SETTINGS_COLUMN("mode INTEGER DEFAULT 0"),
                                      ALTER_SETTINGS_COLUMN("text_size INTEGER DEFAULT 1"),
                                      ALTER_SETTINGS_COLUMN("image_viewer TEXT DEFAULT ''"),
                                      ALTER_SETTINGS_COLUMN("colores INTEGER DEFAULT 1"),
                                      ALTER_SETTINGS_COLUMN("acento INTEGER DEFAULT 0"), NULL
                                     };

#undef ALTER_SETTINGS_COLUMN

    for (int i = 0; alter_statements[i] != NULL; i++)
    {
        settings_exec_ignore_error(alter_statements[i]);
    }
}

static void settings_prompt_mode_selection(void)
{
    clear_screen();
    print_header(get_text("settings_mode"));

    printf("1. %s\n", get_text("mode_simple"));
    printf("2. %s\n", get_text("mode_advanced"));
    printf("3. %s\n", get_text("mode_custom"));
    printf("0. %s\n", get_text("menu_exit"));

    int opcion = input_int("> ");

    switch (opcion)
    {
    case 1:
        settings_set_mode(MODE_SIMPLE);
        printf("%s\n", get_text("settings_saved"));
        break;
    case 2:
        settings_set_mode(MODE_ADVANCED);
        printf("%s\n", get_text("settings_saved"));
        break;
    case 3:
        settings_set_mode(MODE_CUSTOM);
        menu_custom_menus();
        break;
    case 0:
        db_close();
        exit(0);
    default:
        settings_set_mode(MODE_SIMPLE);
        settings_save();
    }
}

void settings_init(void)
{
    sqlite3_stmt *stmt;
    const char *sql = "SELECT theme, language, mode, text_size, IFNULL(colores, 1), "
                      "IFNULL(acento, 0) "
                      "FROM settings WHERE id = 1;";
    int has_settings = 0;

    ensure_settings_schema();

    if (db_prepare_stmt_with_error(&stmt, sql, "Error al preparar la consulta"))
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            current_settings.theme = sqlite3_column_int(stmt, 0);
            current_settings.language = sqlite3_column_int(stmt, 1);
            lang_set(current_settings.language == LANGUAGE_SPANISH ? "es" : "en");
            current_settings.mode = sqlite3_column_int(stmt, 2);
            current_settings.text_size = sqlite3_column_int(stmt, 3);
            current_settings.colores = sqlite3_column_int(stmt, 4);
            current_settings.acento = sqlite3_column_int(stmt, 5);
            has_settings = 1;
        }
        db_stmt_release(stmt);
    }

    if (!has_settings)
    {
        settings_prompt_mode_selection();
    }

    estilo_fijar_colores(current_settings.colores);
    estilo_fijar_acento(current_settings.acento);
    settings_apply_theme();
    settings_apply_text_size();
}

void settings_save(void)
{
    sqlite3_stmt *stmt;
    /* Un REPLACE borraria las columnas que no estan aca (botin y visor). */
    const char *sql = "INSERT INTO settings (id, theme, language, mode, text_size, colores, acento) "
                      "VALUES (1, ?, ?, ?, ?, ?, ?) ON CONFLICT(id) DO UPDATE SET "
                      "theme = excluded.theme, language = excluded.language, "
                      "mode = excluded.mode, text_size = excluded.text_size, "
                      "colores = excluded.colores, acento = excluded.acento;";

    if (db_prepare_stmt_with_error(&stmt, sql, "Error al preparar la consulta"))
    {
        sqlite3_bind_int(stmt, 1, current_settings.theme);
        sqlite3_bind_int(stmt, 2, current_settings.language);
        sqlite3_bind_int(stmt, 3, current_settings.mode);
        sqlite3_bind_int(stmt, 4, current_settings.text_size);
        sqlite3_bind_int(stmt, 5, current_settings.colores);
        sqlite3_bind_int(stmt, 6, current_settings.acento);
        int result = sqlite3_step(stmt);
        if (result != SQLITE_DONE)
        {
            ui_error("Error guardando configuracion: %s\n", sqlite3_errmsg(db));
        }
        db_stmt_release(stmt);
    }
}

AppSettings *settings_get(void)
{
    return &current_settings;
}

void settings_set_theme(ThemeType theme)
{
    current_settings.theme = theme;
    settings_apply_theme();
    settings_save();
}

void settings_set_language(LanguageType language)
{
    current_settings.language = language;
    lang_set(language == LANGUAGE_SPANISH ? "es" : "en");
    settings_save();
}

void settings_set_text_size(TextSizeType text_size)
{
    current_settings.text_size = text_size;
    settings_apply_text_size();
    settings_save();
}

void settings_set_colores(int activos)
{
    current_settings.colores = activos != 0;
    estilo_fijar_colores(current_settings.colores);
    settings_apply_theme();
    settings_save();
}

void settings_set_acento(int acento)
{
    current_settings.acento = acento >= 0 && acento < ACENTO_TOTAL ? acento : ACENTO_CELESTE;
    estilo_fijar_acento(current_settings.acento);
    settings_save();
}

void settings_set_mode(ModeType mode)
{
    current_settings.mode = mode;

    // Si se cambia a modo personalizado, habilitar menus basicos por defecto
    if (mode == MODE_CUSTOM)
    {
        // Habilitar menus basicos por defecto en modo personalizado
        habilitar_menus_basicos_custom();
    }

    settings_save();
}

ModeType settings_get_mode(void)
{
    return current_settings.mode;
}

static WORD get_theme_color(ThemeType theme)
{
    switch (theme)
    {
    case THEME_LIGHT:
        return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    case THEME_DARK:
        return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
    case THEME_BLUE:
        return BACKGROUND_BLUE | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    case THEME_GREEN:
        return BACKGROUND_GREEN | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    case THEME_RED:
        return BACKGROUND_RED | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    case THEME_PURPLE:
        return BACKGROUND_RED | BACKGROUND_BLUE | FOREGROUND_RED | FOREGROUND_GREEN |
               FOREGROUND_BLUE;
    case THEME_CLASSIC:
        return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    case THEME_HIGH_CONTRAST:
        return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    default:
        return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    }
}

/* El mismo tema en ANSI, para que los colores vuelvan a el. */
static void fijar_base_del_tema(ThemeType theme)
{
    switch (theme)
    {
    case THEME_DARK:
        estilo_fijar_base("0;97;40", 1);
        break;
    case THEME_BLUE:
        estilo_fijar_base("0;37;44", 1);
        break;
    case THEME_GREEN:
        estilo_fijar_base("0;37;42", 1);
        break;
    case THEME_RED:
        estilo_fijar_base("0;37;41", 1);
        break;
    case THEME_PURPLE:
        estilo_fijar_base("0;37;45", 1);
        break;
    case THEME_HIGH_CONTRAST:
        estilo_fijar_base("0;93;40", 1);
        break;
    default:
        estilo_fijar_base("0", 0);
        break;
    }
}

void settings_apply_theme(void)
{
#ifdef _WIN32
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    GetConsoleScreenBufferInfo(hConsole, &csbi);

    WORD color = get_theme_color(current_settings.theme);

    SetConsoleTextAttribute(hConsole, color);
#endif
    fijar_base_del_tema(current_settings.theme);
    fputs(estilo_fin(), stdout);
}

static void settings_apply_text_size(void)
{
#ifdef _WIN32
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_FONT_INFOEX cfi;
    memset(&cfi, 0, sizeof(cfi));
    cfi.cbSize = sizeof(cfi);

    if (!GetCurrentConsoleFontEx(hConsole, FALSE, &cfi))
    {
        return;
    }

    switch (current_settings.text_size)
    {
    case TEXT_SIZE_SMALL:
        cfi.dwFontSize.Y = 16;
        break;
    case TEXT_SIZE_LARGE:
        cfi.dwFontSize.Y = 24;
        break;
    case TEXT_SIZE_MEDIUM:
    default:
        cfi.dwFontSize.Y = 20;
        break;
    }

    cfi.dwFontSize.X = 0;
    SetCurrentConsoleFontEx(hConsole, FALSE, &cfi);
#endif
}

const char *get_text(const char *key)
{
    return tr(key);
}

// Funciones wrapper para menu dinamico
static const char *get_menu_text_by_mode(const char *text_key, const char *custom_menu_name,
        int visible_simple, int visible_advanced,
        int visible_custom)
{
    ModeType mode = settings_get_mode();

    if ((visible_simple && mode == MODE_SIMPLE) || (visible_advanced && mode == MODE_ADVANCED))
    {
        return get_text(text_key);
    }

    if (visible_custom && mode == MODE_CUSTOM && custom_menu_name &&
            is_custom_menu_enabled(custom_menu_name))
    {
        return get_text(text_key);
    }

    return NULL;
}

#define DEFINE_GET_MENU(name, text_key, custom_menu, vis_simple, vis_adv, vis_custom)              \
    const char *get_menu_##name(void)                                                              \
    {                                                                                              \
        return get_menu_text_by_mode(text_key, custom_menu, vis_simple, vis_adv, vis_custom);      \
    }

#define DEFINE_GET_MENU_TEXT(name, text_key)                                                       \
    const char *get_##name(void)                                                                   \
    {                                                                                              \
        return get_text(text_key);                                                                 \
    }

DEFINE_GET_MENU(camisetas, "menu_camisetas", "camisetas", 1, 1, 1)
DEFINE_GET_MENU(canchas, "menu_canchas", "canchas", 1, 1, 1)
DEFINE_GET_MENU(botines, "menu_botines", "botines", 1, 1, 1)
DEFINE_GET_MENU(partidos, "menu_partidos", "partidos", 1, 1, 1)
DEFINE_GET_MENU(equipos, "menu_equipos", "equipos", 0, 1, 1)
DEFINE_GET_MENU(estadisticas, "menu_estadisticas", "estadisticas", 0, 1, 1)
DEFINE_GET_MENU(logros, "menu_logros", "logros", 0, 1, 1)
DEFINE_GET_MENU(analisis, "menu_analisis", "analisis", 0, 1, 1)
DEFINE_GET_MENU(bienestar, "menu_bienestar", "bienestar", 0, 1, 1)
DEFINE_GET_MENU(lesiones, "menu_lesiones", "lesiones", 1, 1, 1)
DEFINE_GET_MENU(financiamiento, "menu_financiamiento", "financiamiento", 0, 1, 1)
DEFINE_GET_MENU(exportar, "menu_exportar", "exportar", 0, 1, 1)
DEFINE_GET_MENU(importar, "menu_importar", "importar", 0, 1, 1)
DEFINE_GET_MENU(torneos, "menu_torneos", "torneos", 0, 1, 1)
DEFINE_GET_MENU(temporada, "menu_temporada", "temporada", 0, 1, 1)
DEFINE_GET_MENU(entrenador_ia, "menu_entrenador_ia", "entrenador_ia", 0, 1, 1)
DEFINE_GET_MENU(records_rankings, "menu_records_rankings", "records_rankings", 0, 1, 1)
DEFINE_GET_MENU(calendario, "menu_calendario", "calendario", 1, 1, 1)
DEFINE_GET_MENU(carrera, "menu_carrera", "carrera", 0, 1, 1)
DEFINE_GET_MENU(recordatorios, "menu_recordatorios", "recordatorios", 0, 1, 1)
DEFINE_GET_MENU(colecciones, "menu_colecciones", "colecciones", 0, 1, 1)
DEFINE_GET_MENU(tiendas, "menu_tiendas", "tiendas", 0, 1, 1)
DEFINE_GET_MENU(media, "menu_media", "media", 0, 1, 1)
DEFINE_GET_MENU(tutorial, "menu_tutorial", "tutorial", 1, 1, 1)
DEFINE_GET_MENU(resumen_compartible, "menu_resumen_compartible", "resumen_compartible", 0, 1, 1)
DEFINE_GET_MENU(ranking_amigos, "menu_ranking_amigos", "ranking_amigos", 0, 1, 1)
DEFINE_GET_MENU_TEXT(menu_settings, "menu_settings")
DEFINE_GET_MENU_TEXT(menu_exit, "menu_exit")
DEFINE_GET_MENU_TEXT(menu_title, "menu_title")
DEFINE_GET_MENU_TEXT(menu_usuario, "menu_usuario")
DEFINE_GET_MENU_TEXT(settings_theme, "settings_theme")
DEFINE_GET_MENU_TEXT(settings_language, "settings_language")
DEFINE_GET_MENU_TEXT(show_current, "show_current")
DEFINE_GET_MENU_TEXT(reset_defaults, "reset_defaults")
DEFINE_GET_MENU_TEXT(menu_back, "menu_back")

#ifdef _WIN32
static void obtener_nombre_repo(const char *owner_repo, char *repo_name, size_t repo_name_size)
{
    const char *slash = strrchr(owner_repo, '/');
    if (slash && *(slash + 1) != '\0')
    {
        snprintf(repo_name, repo_name_size, "%s", slash + 1);
        return;
    }

    snprintf(repo_name, repo_name_size, "%s", owner_repo);
}

static int cargar_descargador(URLDownloadToFileAFunc *out_downloader, HMODULE *out_module)
{
    *out_downloader = NULL;
    *out_module = LoadLibraryA("urlmon.dll");
    if (*out_module)
    {
        /* Evitar warning de cast entre tipos de funcion distintos */
        union
        {
            FARPROC fp;
            URLDownloadToFileAFunc fn;
        } downloader_union;

        downloader_union.fp = GetProcAddress(*out_module, "URLDownloadToFileA");
        *out_downloader = downloader_union.fn;
    }

    return *out_downloader != NULL;
}

static int leer_archivo_completo(const char *path, char **out_data);
static const char *obtener_release_label(const cJSON *tag, const cJSON *name);
static int descargar_archivo(URLDownloadToFileAFunc downloader, const char *url, const char *dest);

static cJSON *descargar_y_parsear_release_json(URLDownloadToFileAFunc downloader,
        const char *api_url, const char *json_path)
{
    if (!descargar_archivo(downloader, api_url, json_path))
    {
        return NULL;
    }

    char *json_data = NULL;
    if (!leer_archivo_completo(json_path, &json_data))
    {
        return NULL;
    }

    cJSON *root = cJSON_Parse(json_data);
    free(json_data);
    if (!root || !cJSON_IsObject(root))
    {
        if (root)
        {
            cJSON_Delete(root);
        }
        return NULL;
    }

    return root;
}

static void liberar_descargador(HMODULE module)
{
    if (module)
    {
        FreeLibrary(module);
    }
}

static void liberar_releases(char *release_names[], char *asset_urls[], char *asset_digests[],
                             int count)
{
    for (int i = 0; i < count; i++)
    {
        free(release_names[i]);
        free(asset_urls[i]);
        free(asset_digests[i]);
    }
}

static int descargar_archivo(URLDownloadToFileAFunc downloader, const char *url, const char *dest)
{
    HRESULT hr = E_FAIL;
    if (downloader)
    {
        hr = downloader(NULL, url, dest, 0, NULL);
    }

    return hr == S_OK;
}

static int ejecutar_instalador(const char *dest)
{
    HINSTANCE h = ShellExecuteA(NULL, "open", dest, NULL, NULL, SW_SHOWNORMAL);
    if ((INT_PTR)h <= 32)
    {
        // Intentar elevar privilegios si la ejecucion fallo la primera vez.
        HINSTANCE h2 = ShellExecuteA(NULL, "runas", dest, NULL, NULL, SW_SHOWNORMAL);
        if ((INT_PTR)h2 > 32)
        {
            return 1;
        }

        // Si falla, es probable que el ejecutable este bloqueado (porque MiFutbolC
        // esta en ejecucion).
        ui_error("Error al ejecutar el instalador. Asegurate de cerrar MiFutbolC y "
                 "vuelve a intentarlo.\n");
        return 0;
    }
    return 1;
}

/* GitHub calcula el digest al subir el asset: si no coincide, la descarga se
 * corrompio o alguien la altero en el camino, y no se ejecuta. */
static int verificar_y_ejecutar_instalador(const char *dest, const char *digest)
{
    if (!app_archivo_coincide_sha256(dest, digest))
    {
        ui_error("El instalador descargado no coincide con el publicado en GitHub (SHA-256). "
                 "No se ejecuto.\n");
        remove(dest);
        return 0;
    }
    return ejecutar_instalador(dest);
}

// Compara versiones semanticas simples (mayor.minor.patch).
// Retorna -1 si a < b, 0 si son iguales, 1 si a > b.
static void parsear_version_tripleta(const char *version, int *major, int *minor, int *patch)
{
    const char *p = version ? version : "";
    char *endptr = NULL;

    *major = 0;
    *minor = 0;
    *patch = 0;

    long value = strtol(p, &endptr, 10);
    if (endptr == p)
    {
        return;
    }
    *major = (int)value;

    if (*endptr != '.')
    {
        return;
    }

    p = endptr + 1;
    value = strtol(p, &endptr, 10);
    if (endptr == p)
    {
        return;
    }
    *minor = (int)value;

    if (*endptr != '.')
    {
        return;
    }

    p = endptr + 1;
    value = strtol(p, &endptr, 10);
    if (endptr == p)
    {
        return;
    }
    *patch = (int)value;
}

// Las etiquetas del repo son "Version-4.6"; tambien se acepta "v4.6" y "4.6".
static const char *saltar_prefijo_version(const char *version)
{
    return version ? version + strcspn(version, "0123456789") : "";
}

static int comparar_versiones(const char *a, const char *b)
{
    int am = 0;
    int an = 0;
    int ap = 0;
    int bm = 0;
    int bn = 0;
    int bp = 0;

    parsear_version_tripleta(saltar_prefijo_version(a), &am, &an, &ap);
    parsear_version_tripleta(saltar_prefijo_version(b), &bm, &bn, &bp);

    if (am != bm)
    {
        return am < bm ? -1 : 1;
    }
    if (an != bn)
    {
        return an < bn ? -1 : 1;
    }
    if (ap != bp)
    {
        return ap < bp ? -1 : 1;
    }
    return 0;
}

// Tag (tag_name o name) de una respuesta de GitHub guardada en archivo, o NULL.
// El valor devuelto debe liberarse con free() por el llamador.
static char *leer_tag_de_json(const char *json_path)
{
    char *json_data = NULL;
    if (!leer_archivo_completo(json_path, &json_data))
    {
        return NULL;
    }

    cJSON *root = cJSON_Parse(json_data);
    free(json_data);
    char *result = NULL;
    if (cJSON_IsObject(root))
    {
        result = strdup(obtener_release_label(cJSON_GetObjectItem(root, "tag_name"),
                                              cJSON_GetObjectItem(root, "name")));
    }
    cJSON_Delete(root);
    return result;
}

// Descarga la informacion de la ultima release desde GitHub y devuelve su tag
// (tag_name o name). El valor devuelto debe liberarse con free() por el
// llamador.
static char *obtener_latest_release_tag(const char *owner_repo, const char *repo_name,
                                        const char *temp_path)
{
    URLDownloadToFileAFunc downloader;
    HMODULE module;
    if (!cargar_descargador(&downloader, &module))
    {
        return NULL;
    }

    char api_url[1024];
    char json_path[1024];
    snprintf(api_url, sizeof(api_url), "https://api.github.com/repos/%s/releases/latest",
             owner_repo);
    snprintf(json_path, sizeof(json_path), "%s%s_latest_release.json", temp_path, repo_name);

    if (!descargar_archivo(downloader, api_url, json_path))
    {
        liberar_descargador(module);
        return NULL;
    }

    char *result = leer_tag_de_json(json_path);
    liberar_descargador(module);
    return result;
}

static int leer_archivo_completo(const char *path, char **out_data)
{
    FILE *f = NULL;
    errno_t open_err = fopen_s(&f, path, "rb");
    if (open_err != 0 || !f)
    {
        return 0;
    }

    if (fseek(f, 0, SEEK_END) != 0)
    {
        fclose(f);
        return 0;
    }

    long fsize = ftell(f);
    if (fsize <= 0)
    {
        fclose(f);
        return 0;
    }

    if (fseek(f, 0, SEEK_SET) != 0)
    {
        fclose(f);
        return 0;
    }

    size_t bytes = (size_t)fsize;
    char *data = (char *)malloc(bytes + 1);
    if (!data)
    {
        fclose(f);
        return 0;
    }

    size_t read_bytes = fread(data, 1, bytes, f);
    fclose(f);

    if (read_bytes != bytes)
    {
        free(data);
        return 0;
    }

    data[bytes] = '\0';
    *out_data = data;
    return 1;
}

static const char *obtener_release_label(const cJSON *tag, const cJSON *name)
{
    if (tag && cJSON_IsString(tag) && tag->valuestring)
    {
        return tag->valuestring;
    }
    if (name && cJSON_IsString(name) && name->valuestring)
    {
        return name->valuestring;
    }
    return "(sin nombre)";
}

/* @p asset_digest queda en NULL si la release no publica el SHA-256 del asset. */
static int extraer_asset_exe(const cJSON *assets, const char **asset_url, const char **asset_digest)
{
    if (!assets || !cJSON_IsArray(assets))
    {
        return 0;
    }

    const cJSON *asset = NULL;
    cJSON_ArrayForEach(asset, assets)
    {
        const cJSON *asset_name_item = cJSON_GetObjectItem(asset, "name");
        const cJSON *url_item = cJSON_GetObjectItem(asset, "browser_download_url");
        if (!asset_name_item || !url_item || !cJSON_IsString(asset_name_item) ||
                !cJSON_IsString(url_item))
        {
            continue;
        }

        if (strstr(asset_name_item->valuestring, ".exe") != NULL)
        {
            *asset_url = url_item->valuestring;
            *asset_digest = cJSON_GetStringValue(cJSON_GetObjectItem(asset, "digest"));
            return 1;
        }
    }

    return 0;
}

static const char *buscar_nombre_asset(const cJSON *assets, const char *target_url)
{
    if (!assets || !cJSON_IsArray(assets) || !target_url)
    {
        return NULL;
    }

    const cJSON *asset = NULL;
    cJSON_ArrayForEach(asset, assets)
    {
        const cJSON *name_item = cJSON_GetObjectItem(asset, "name");
        const cJSON *url_item = cJSON_GetObjectItem(asset, "browser_download_url");
        if (name_item && cJSON_IsString(name_item) && url_item && cJSON_IsString(url_item) &&
                strcmp(url_item->valuestring, target_url) == 0)
        {
            return name_item->valuestring;
        }
    }

    return NULL;
}

static int cargar_releases_ejecutables(cJSON *root, char *release_names[], char *asset_urls[],
                                       char *asset_digests[], int max_releases)
{
    int count = 0;
    cJSON *rel = NULL;

    cJSON_ArrayForEach(rel, root)
    {
        if (count >= max_releases)
        {
            break;
        }

        const cJSON *tag = cJSON_GetObjectItem(rel, "tag_name");
        const cJSON *name = cJSON_GetObjectItem(rel, "name");
        const char *release_label = obtener_release_label(tag, name);
        const cJSON *assets = cJSON_GetObjectItem(rel, "assets");
        const char *asset_url = NULL;
        const char *asset_digest = NULL;

        if (!extraer_asset_exe(assets, &asset_url, &asset_digest))
        {
            continue;
        }

        release_names[count] = strdup(release_label);
        asset_urls[count] = strdup(asset_url);
        asset_digests[count] = strdup(asset_digest ? asset_digest : "");
        if (!release_names[count] || !asset_urls[count] || !asset_digests[count])
        {
            free(release_names[count]);
            free(asset_urls[count]);
            free(asset_digests[count]);
            break;
        }
        count++;
    }

    return count;
}

static int descargar_y_ejecutar_latest(const char *owner_repo, const char *repo_name,
                                       const char *temp_path)
{
    URLDownloadToFileAFunc downloader;
    HMODULE module = NULL;
    cJSON *root = NULL;
    char dest[1024];
    char api_url[1024];
    char json_path[1024];
    int success = 0;

    if (!cargar_descargador(&downloader, &module))
    {
        ui_error("Error cargando modulo de descarga (urlmon.dll).\n");
        return 0;
    }

    snprintf(api_url, sizeof(api_url), "https://api.github.com/repos/%s/releases/latest",
             owner_repo);
    snprintf(json_path, sizeof(json_path), "%s%s_latest_release.json", temp_path, repo_name);

    printf("Obteniendo informacion de la ultima release...\n");
    root = descargar_y_parsear_release_json(downloader, api_url, json_path);
    if (!root)
    {
        ui_error("Error obteniendo informacion de la release.\n");
        goto cleanup;
    }

    const cJSON *assets = cJSON_GetObjectItem(root, "assets");
    const char *asset_url = NULL;
    const char *asset_digest = NULL;
    if (!extraer_asset_exe(assets, &asset_url, &asset_digest))
    {
        printf("No se encontro ningun asset .exe en la ultima release.\n");
        goto cleanup;
    }

    const char *asset_name = buscar_nombre_asset(assets, asset_url);
    if (asset_name && asset_name[0] != '\0')
    {
        snprintf(dest, sizeof(dest), "%s%s", temp_path, asset_name);
    }
    else
    {
        snprintf(dest, sizeof(dest), "%s%s_latest.exe", temp_path, repo_name);
    }

    printf("Descargando %s -> %s\n", asset_url, dest);
    if (!descargar_archivo(downloader, asset_url, dest))
    {
        ui_error("Error descargando la release.\n");
        goto cleanup;
    }

    printf("Descarga completada: %s\n", dest);
    success = verificar_y_ejecutar_instalador(dest, asset_digest);

cleanup:
    if (root)
    {
        cJSON_Delete(root);
    }
    liberar_descargador(module);
    return success;
}

static int descargar_y_ejecutar_release_seleccionada(const char *owner_repo, const char *repo_name,
        const char *temp_path)
{
    URLDownloadToFileAFunc downloader;
    HMODULE module;
    if (!cargar_descargador(&downloader, &module))
    {
        ui_error("Error cargando modulo de descarga (urlmon.dll).\n");
        return 0;
    }

    char api_url[1024];
    char json_path[1024];
    snprintf(api_url, sizeof(api_url), "https://api.github.com/repos/%s/releases", owner_repo);
    snprintf(json_path, sizeof(json_path), "%s%s_releases.json", temp_path, repo_name);

    printf("Obteniendo lista de releases...\n");
    if (!descargar_archivo(downloader, api_url, json_path))
    {
        ui_error("Error descargando lista de releases.\n");
        liberar_descargador(module);
        return 0;
    }

    char *json_data = NULL;
    if (!leer_archivo_completo(json_path, &json_data))
    {
        ui_error("Error abriendo o leyendo archivo de releases descargado.\n");
        liberar_descargador(module);
        return 0;
    }

    cJSON *root = cJSON_Parse(json_data);
    free(json_data);
    if (!root || !cJSON_IsArray(root))
    {
        ui_error("Respuesta invalida de GitHub API.\n");
        if (root)
        {
            cJSON_Delete(root);
        }
        liberar_descargador(module);
        return 0;
    }

    enum
    {
        SETTINGS_MAX_RELEASES = 64
    };
    char *asset_urls[SETTINGS_MAX_RELEASES] = {0};
    char *release_names[SETTINGS_MAX_RELEASES] = {0};
    char *asset_digests[SETTINGS_MAX_RELEASES] = {0};
    int count = cargar_releases_ejecutables(root, release_names, asset_urls, asset_digests,
                                            SETTINGS_MAX_RELEASES);
    cJSON_Delete(root);

    if (count == 0)
    {
        printf("No se encontraron assets .exe en las releases.\n");
        liberar_descargador(module);
        return 0;
    }

    printf("Selecciona la version a descargar:\n");
    for (int i = 0; i < count; i++)
    {
        printf("%d. %s\n", i + 1, release_names[i]);
    }
    printf("0. %s\n", get_text("menu_back"));

    int choice = input_int("> ");
    if (choice <= 0 || choice > count)
    {
        liberar_releases(release_names, asset_urls, asset_digests, count);
        liberar_descargador(module);
        return 0;
    }

    int selected_index = choice - 1;
    const char *chosen_url = asset_urls[selected_index];
    char dest[1024];
    snprintf(dest, sizeof(dest), "%s%s_selected.exe", temp_path, repo_name);

    printf("Descargando %s -> %s\n", chosen_url, dest);
    int ok = descargar_archivo(downloader, chosen_url, dest);
    liberar_descargador(module);

    if (ok)
    {
        printf("Descarga completada: %s\n", dest);
        ok = verificar_y_ejecutar_instalador(dest, asset_digests[selected_index]);
    }
    else
    {
        ui_error("Error descargando el asset.\n");
    }
    liberar_releases(release_names, asset_urls, asset_digests, count);
    return ok;
}
#endif

static void menu_theme_settings(void)
{
    MenuItem items[] = {{1, get_text("theme_light"), &theme_set_light},
        {2, get_text("theme_dark"), &theme_set_dark},
        {3, get_text("theme_blue"), &theme_set_blue},
        {4, get_text("theme_green"), &theme_set_green},
        {5, get_text("theme_red"), &theme_set_red},
        {6, get_text("theme_purple"), &theme_set_purple},
        {7, get_text("theme_classic"), &theme_set_classic},
        {8, get_text("theme_high_contrast"), &theme_set_high_contrast},
        {0, get_text("menu_back"), NULL}
    };

    ejecutar_menu(get_text("settings_theme"), items, (int)(sizeof(items) / sizeof(items[0])));
}

static void menu_language_settings(void)
{
    MenuItem items[] = {{1, get_text("lang_spanish"), &lang_set_spanish},
        {2, get_text("lang_english"), &lang_set_english},
        {0, get_text("menu_back"), NULL}
    };

    ejecutar_menu(get_text("settings_language"), items, (int)(sizeof(items) / sizeof(items[0])));
}

static const char *get_current_theme_name(void)
{
    switch (current_settings.theme)
    {
    case THEME_LIGHT:
        return get_text("theme_light");
    case THEME_DARK:
        return get_text("theme_dark");
    case THEME_BLUE:
        return get_text("theme_blue");
    case THEME_GREEN:
        return get_text("theme_green");
    case THEME_RED:
        return get_text("theme_red");
    case THEME_PURPLE:
        return get_text("theme_purple");
    case THEME_CLASSIC:
        return get_text("theme_classic");
    case THEME_HIGH_CONTRAST:
        return get_text("theme_high_contrast");
    default:
        return get_text("theme_light");
    }
}

static const char *get_current_text_size_name(void)
{
    switch (current_settings.text_size)
    {
    case TEXT_SIZE_SMALL:
        return get_text("text_size_small");
    case TEXT_SIZE_LARGE:
        return get_text("text_size_large");
    case TEXT_SIZE_MEDIUM:
    default:
        return get_text("text_size_medium");
    }
}

static const char *const ACENTO_CLAVES[ACENTO_TOTAL] =
{
    [ACENTO_CELESTE] = "accent_cyan",
    [ACENTO_AZUL] = "accent_blue",
    [ACENTO_VIOLETA] = "accent_violet",
    [ACENTO_VERDE] = "accent_green",
    [ACENTO_AMARILLO] = "accent_yellow",
    [ACENTO_BLANCO] = "accent_white"
};

static const char *nombre_acento(int acento)
{
    return get_text(ACENTO_CLAVES[acento >= 0 && acento < ACENTO_TOTAL ? acento : ACENTO_CELESTE]);
}

static void show_current_settings(void)
{
    clear_screen();
    print_header(get_text("current_settings"));

    printf("%s: %s\n", get_text("settings_theme"), get_current_theme_name());
    printf("%s: %s\n", get_text("settings_language"),
           current_settings.language == LANGUAGE_SPANISH ? get_text("lang_spanish")
           : get_text("lang_english"));
    printf("%s: %s\n", get_text("settings_text_size"), get_current_text_size_name());
    printf("%s\n", get_text(current_settings.colores ? "settings_colors_on"
                            : "settings_colors_off"));
    printf("%s: %s\n", get_text("settings_accent_current"), nombre_acento(current_settings.acento));

    char *usuario = get_user_name();
    if (usuario)
    {
        printf("%s: %s\n", get_text("menu_usuario"), usuario);
        free(usuario);
    }
    else
    {
        printf("%s: %s\n", get_text("menu_usuario"), get_text("not_configured"));
    }

    printf("\n");
    pause_console();
}

static void menu_text_size_settings(void)
{
    MenuItem items[] = {{1, get_text("text_size_small"), &text_size_small},
        {2, get_text("text_size_medium"), &text_size_medium},
        {3, get_text("text_size_large"), &text_size_large},
        {0, get_text("menu_back"), NULL}
    };

    ejecutar_menu(get_text("settings_text_size"), items, (int)(sizeof(items) / sizeof(items[0])));
}

/* Cada opcion se muestra en su propio color; despues se restaura el elegido. */
void menu_color_acento(void)
{
    clear_screen();
    print_header(get_text("settings_accent"));
    printf("%s: %s\n\n", get_text("settings_accent_current"), nombre_acento(current_settings.acento));
    for (int i = 0; i < ACENTO_TOTAL; i++)
    {
        estilo_fijar_acento(i);
        printf("%d) %s%s%s\n", i + 1, estilo(ESTILO_TITULO), nombre_acento(i), estilo_fin());
    }
    estilo_fijar_acento(current_settings.acento);
    printf("0) %s\n", get_text("menu_back"));

    int opcion = input_int("> ");
    if (opcion >= 1 && opcion <= ACENTO_TOTAL)
    {
        settings_set_acento(opcion - 1);
        ui_exito("%s: %s\n", get_text("settings_accent_current"), nombre_acento(current_settings.acento));
        pause_console();
    }
    else if (opcion != 0 && !feof(stdin))
    {
        ui_error("%s\n", get_text("invalid_option"));
        pause_console();
    }
}

static void alternar_colores(void)
{
    settings_set_colores(!current_settings.colores);
    printf("%s\n", get_text(current_settings.colores ? "settings_colors_on"
                            : "settings_colors_off"));
    pause_console();
}

static void menu_accessibility_settings(void)
{
    MenuItem items[] =
    {
        {1, get_text("settings_text_size"), &menu_text_size_settings},
        {2, get_text("settings_high_contrast"), &accessibility_high_contrast},
        {3, get_text("settings_accessibility_normal"), &accessibility_normal_theme_text},
        {4, get_text("settings_colors"), &alternar_colores},
        {5, get_text("settings_accent"), &menu_color_acento},
        {0, get_text("menu_back"), NULL}
    };

    ejecutar_menu(get_text("settings_accessibility"), items,
                  (int)(sizeof(items) / sizeof(items[0])));
}

static void reset_settings_to_defaults(void)
{
    clear_screen();
    print_header(get_text("reset_settings"));

    printf("%s\n", get_text("reset_confirm"));
    printf("(S/N): ");

    char confirm;
    char input[16];
    if (!fgets(input, sizeof(input), stdin) || !extraer_primer_caracter(input, &confirm))
    {
        confirm = 'N';
    }

    if (confirm == 's' || confirm == 'S')
    {
        current_settings.theme = THEME_LIGHT;
        current_settings.language = LANGUAGE_SPANISH;
        lang_set("es");
        current_settings.mode = MODE_SIMPLE;
        current_settings.text_size = TEXT_SIZE_MEDIUM;
        current_settings.colores = 1;
        current_settings.acento = ACENTO_CELESTE;
        estilo_fijar_colores(1);
        estilo_fijar_acento(ACENTO_CELESTE);
        settings_apply_theme();
        settings_apply_text_size();
        settings_save();

        // Limpiar nombre de usuario tambien
        sqlite3_stmt *stmt;
        const char *sql = "DELETE FROM usuario;";
        if (db_prepare_stmt_with_error(&stmt, sql, "Error al preparar la consulta"))
        {
            sqlite3_step(stmt);
            db_stmt_release(stmt);
        }

        printf("%s\n", get_text("reset_success"));
    }
    else
    {
        printf("%s\n", get_text("reset_cancelled"));
    }

    pause_console();
}

int is_custom_menu_enabled(const char *menu_name)
{
    sqlite3_stmt *stmt;
    const char *sql = "SELECT enabled FROM custom_menus WHERE menu_name = ?;";
    int enabled = 0;

    if (db_prepare_stmt_with_error(&stmt, sql, "Error al preparar la consulta"))
    {
        sqlite3_bind_text(stmt, 1, menu_name, -1, SQLITE_STATIC);
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            enabled = sqlite3_column_int(stmt, 0);
        }
        db_stmt_release(stmt);
    }

    return enabled;
}

void set_custom_menu_enabled(const char *menu_name, int enabled)
{
    sqlite3_stmt *stmt;
    const char *sql = "INSERT OR REPLACE INTO custom_menus (menu_name, enabled) VALUES (?, ?);";

    if (db_prepare_stmt_with_error(&stmt, sql, "Error al preparar la consulta"))
    {
        sqlite3_bind_text(stmt, 1, menu_name, -1, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 2, enabled);
        sqlite3_step(stmt);
        db_stmt_release(stmt);
    }
}

static void menu_mode_settings(void)
{
    MenuItem items[] = {{1, get_text("mode_simple"), &mode_set_simple},
        {2, get_text("mode_advanced"), &mode_set_advanced},
        {3, get_text("mode_custom"), &mode_set_custom},
        {0, get_text("menu_back"), NULL}
    };

    ejecutar_menu(get_text("settings_mode"), items, (int)(sizeof(items) / sizeof(items[0])));
}

void menu_custom_menus(void)
{
    struct MenuOption options[] =
    {
        {1, "calendario", get_text("menu_calendario")},
        {2, "camisetas", get_text("menu_camisetas")},
        {3, "canchas", get_text("menu_canchas")},
        {4, "botines", get_text("menu_botines")},
        {5, "equipos", get_text("menu_equipos")},
        {6, "partidos", get_text("menu_partidos")},
        {7, "lesiones", get_text("menu_lesiones")},
        {8, "estadisticas", get_text("menu_estadisticas")},
        {9, "logros", get_text("menu_logros")},
        {10, "financiamiento", get_text("menu_financiamiento")},
        {11, "torneos", get_text("menu_torneos")},
        {12, "temporada", get_text("menu_temporada")},
        {13, "analisis", get_text("menu_analisis")},
        {14, "bienestar", get_text("menu_bienestar")},
        {15, "carrera", get_text("menu_carrera")},
        {16, "recordatorios", get_text("menu_recordatorios")},
        {17, "colecciones", get_text("menu_colecciones")},
        {18, "records_rankings", get_text("menu_records_rankings")},
        {19, "tiendas", get_text("menu_tiendas")},
        {20, "media", get_text("menu_media")},
        {21, "tutorial", get_text("menu_tutorial")},
        {22, "resumen_compartible", get_text("menu_resumen_compartible")},
        {23, "ranking_amigos", get_text("menu_ranking_amigos")},
        {0, NULL, NULL}
    };

    while (1)
    {
        clear_screen();
        print_header(get_text("menu_settings"));

        printf("Selecciona los menus que deseas habilitar/deshabilitar:\n\n");

        for (int j = 0; options[j].name != NULL; j++)
        {
            int enabled = is_custom_menu_enabled(options[j].name);
            printf("%d. [%s] %s\n", options[j].opcion, enabled ? "X" : " ",
                   options[j].display_name);
        }

        printf("0. %s\n", get_text("menu_back"));
        printf("\nIngresa el numero del menu para alternar su estado:\n");

        int opcion = input_int("> ");

        /* -1: entrada cerrada (EOF) o invalida repetida. */
        if (opcion == 0 || opcion == -1)
        {
            return;
        }

        const struct MenuOption *option = buscar_opcion_menu(options, opcion);
        if (!option)
        {
            printf("%s\n", get_text("invalid_option"));
            pause_console();
            continue;
        }

        int current_state = is_custom_menu_enabled(option->name);
        set_custom_menu_enabled(option->name, !current_state);
        printf("Menu %s %s.\n", option->display_name,
               !current_state ? "habilitado" : "deshabilitado");
        pause_console();
    }
}

void menu_update(void)
{
    if (en_pruebas())
    {
        return;
    }
#ifdef _WIN32
    clear_screen();
    print_header(get_text("menu_update"));
    const char *owner_repo = UPDATE_REPO; // formato owner/repo
    char repo_name[128] = {0};
    obtener_nombre_repo(owner_repo, repo_name, sizeof(repo_name));

    // Verificar version actual contra la ultima version en GitHub.
    char temp_path[MAX_PATH];
    if (GetTempPathA(MAX_PATH, temp_path) == 0)
    {
        ui_error("Error obteniendo carpeta temporal.\n");
        pause_console();
        return;
    }

    char *latest_tag = obtener_latest_release_tag(owner_repo, repo_name, temp_path);
    if (latest_tag)
    {
        int cmp = comparar_versiones(APP_VERSION, latest_tag);
        if (cmp >= 0)
        {
            printf("Ya tienes la ultima version (%s).\n", APP_VERSION);
            free(latest_tag);
            pause_console();
            return;
        }

        printf("Nueva version disponible: %s (actual: %s).\n", latest_tag, APP_VERSION);
        free(latest_tag);
    }

    // Opciones al usuario
    printf("1. %s\n", "Ultima version (latest)");
    printf("2. %s\n", "Elegir una version de la lista");
    printf("0. %s\n", get_text("menu_back"));

    int modo = input_int("> ");
    if (modo == 0)
    {
        return;
    }

    if (modo == 1)
    {
        descargar_y_ejecutar_latest(owner_repo, repo_name, temp_path);
        pause_console();
        return;
    }

    descargar_y_ejecutar_release_seleccionada(owner_repo, repo_name, temp_path);
    pause_console();
#else
    printf("Actualizar solo esta soportado en Windows.\n");
    pause_console();
#endif
}

void menu_settings(void)
{
    MenuItem items[] =
    {
        {1, get_text("settings_theme"), &menu_theme_settings},
        {2, get_text("settings_language"), &menu_language_settings},
        {3, get_text("settings_accessibility"), &menu_accessibility_settings},
        {4, get_text("menu_usuario"), &menu_usuario},
        {5, get_text("show_current"), &show_current_settings},
        {6, get_text("reset_defaults"), &reset_settings_to_defaults},
        {7, get_text("settings_mode"), &menu_mode_settings},
        {8, get_text("menu_exportar"), &menu_exportar},
        {9, get_text("menu_importar"), &menu_importar},
        {10, get_text("menu_exportar_ods"), &abrir_export_ods_desde_settings},
        {11, get_text("menu_busqueda_global"), &abrir_busqueda_global_desde_settings},
        {12, get_text("menu_update"), &menu_update},
        {13, get_text("menu_backup_restore"), &abrir_backup_desde_settings},
        {14, get_text("menu_integridad_bd"), &abrir_integridad_desde_settings},
        {15, get_text("menu_undo"), &abrir_undo_desde_settings},
        {16, get_text("menu_notificaciones"), &abrir_notificaciones_desde_settings},
        {0, get_text("menu_back"), NULL}
    };

    const int item_count = (int)(sizeof(items) / sizeof(items[0]));

    ejecutar_menu(get_text("menu_settings"), items, item_count);
}

#ifdef _WIN32
#define UPDATE_CHECK_INTERVALO_SEG (24LL * 60LL * 60LL)
#define UPDATE_CHECK_ARCHIVO "update_check.stamp"

/* Consulta en curso: curl escribe la respuesta en "ruta". */
static AppProceso g_consulta_proceso;
static char g_consulta_ruta[1024];
static int g_consulta_activa = 0;

static void ruta_marca_actualizacion(char *ruta, size_t tam)
{
    app_build_path(ruta, tam, get_data_dir(), UPDATE_CHECK_ARCHIVO);
}

/* Se consulta como mucho una vez por dia. */
static int actualizacion_corresponde_verificar(void)
{
    char ruta[1200];
    char linea[32] = {0};
    FILE *f = NULL;
    long long ahora = (long long)time(NULL);
    long long ultimo = 0;

    ruta_marca_actualizacion(ruta, sizeof(ruta));
    if (fopen_s(&f, ruta, "r") == 0 && f)
    {
        if (fgets(linea, sizeof(linea), f))
        {
            ultimo = strtoll(linea, NULL, 10);
        }
        fclose(f);
    }
    return !(ultimo > 0 && ahora >= ultimo && ahora - ultimo < UPDATE_CHECK_INTERVALO_SEG);
}

/* Solo tras una respuesta: si se sale antes o falla la red, se repite la
 * proxima vez. */
static void actualizacion_marcar_verificada(void)
{
    char ruta[1200];
    FILE *f = NULL;

    ruta_marca_actualizacion(ruta, sizeof(ruta));
    if (fopen_s(&f, ruta, "w") == 0 && f)
    {
        fprintf(f, "%lld\n", (long long)time(NULL));
        fclose(f);
    }
}

static void avisar_si_hay_version_nueva(const char *json_path)
{
    char *latest_tag = leer_tag_de_json(json_path);
    if (latest_tag && comparar_versiones(APP_VERSION, latest_tag) < 0)
    {
        clear_screen();
        printf("\n");
        printf("╔══════════════════════════════════════════════════════════════╗\n");
        printf("║                                                              ║\n");
        printf("║           ¡NUEVA VERSION DISPONIBLE!                        ║\n");
        printf("║                                                              ║\n");
        printf("║  Version actual:  %-10s                             ║\n", APP_VERSION);
        printf("║  Nueva version:   %-10s                             ║\n",
               saltar_prefijo_version(latest_tag));
        printf("║                                                              ║\n");
        printf("║  Para actualizar, ve a Ajustes > Actualizar                 ║\n");
        printf("║                                                              ║\n");
        printf("╚══════════════════════════════════════════════════════════════╝\n");
        printf("\n");
        pause_console();
    }
    free(latest_tag);
}

static void actualizacion_finalizar(void)
{
    if (g_consulta_activa)
    {
        app_proceso_terminar(&g_consulta_proceso);
        remove(g_consulta_ruta);
        g_consulta_activa = 0;
    }
}
#endif

void actualizacion_iniciar(void)
{
#ifdef _WIN32
    if (g_consulta_activa || !actualizacion_corresponde_verificar() ||
            !app_ruta_temporal(g_consulta_ruta, sizeof(g_consulta_ruta)))
    {
        return;
    }
    const char *argv[] = {app_ruta_curl(), "-s", "-f", "-L", "--connect-timeout", "5", "--max-time", "15",
                          "-o", g_consulta_ruta,
                          "https://api.github.com/repos/" UPDATE_REPO "/releases/latest", NULL
                         };
    if (!app_proceso_iniciar(argv, &g_consulta_proceso))
    {
        remove(g_consulta_ruta);
        return;
    }
    g_consulta_activa = 1;
    atexit(actualizacion_finalizar);
#endif
}

void actualizacion_procesar(void)
{
#ifdef _WIN32
    int codigo = -1;
    if (!g_consulta_activa)
    {
        return;
    }
    int estado = app_proceso_estado(&g_consulta_proceso, &codigo);
    if (estado == 0)
    {
        return;
    }
    g_consulta_activa = 0;
    if (estado == 1 && codigo == 0)
    {
        actualizacion_marcar_verificada();
        avisar_si_hay_version_nueva(g_consulta_ruta);
    }
    remove(g_consulta_ruta);
#endif
}

#if defined(UNIT_TEST) && defined(_WIN32)
void actualizacion_test_avisar(const char *json_path)
{
    avisar_si_hay_version_nueva(json_path);
}
#endif
