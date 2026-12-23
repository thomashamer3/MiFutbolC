/**
 * @file settings.h
 * @brief Declaraciones para el sistema de configuración avanzada
 *
 * Incluye temas de interfaz, internacionalización y otras preferencias.
 */

#ifndef SETTINGS_H
#define SETTINGS_H

// Version actual de la aplicacion. Debe mantenerse en sincronia con el
// instalador (MiFutbolC.iss)
#define APP_VERSION "4.8.1"

#include <stdio.h>

// Enumeraciones para configuraciones
typedef enum
{
    THEME_LIGHT = 0,
    THEME_DARK = 1,
    THEME_BLUE = 2,
    THEME_GREEN = 3,
    THEME_RED = 4,
    THEME_PURPLE = 5,
    THEME_CLASSIC = 6,
    THEME_HIGH_CONTRAST = 7
} ThemeType;

typedef enum
{
    TEXT_SIZE_SMALL = 0,
    TEXT_SIZE_MEDIUM = 1,
    TEXT_SIZE_LARGE = 2
} TextSizeType;

typedef enum { LANGUAGE_SPANISH = 0, LANGUAGE_ENGLISH = 1 } LanguageType;

typedef enum { MODE_SIMPLE = 0, MODE_ADVANCED = 1, MODE_CUSTOM = 2 } ModeType;

// Estructura para almacenar configuración
typedef struct
{
    ThemeType theme;
    LanguageType language;
    ModeType mode;
    TextSizeType text_size;
    int colores; /**< 1 con colores ANSI, 0 sin colores. */
    int acento;  /**< Color de titulos y opciones (Acento de estilo.h). */
} AppSettings;

/**
 * @brief Inicializa el sistema de configuración
 *
 * Carga configuración desde base de datos o establece valores por defecto.
 */
void settings_init(void);

/**
 * @brief Guarda la configuración actual en la base de datos
 */
void settings_save(void);

/**
 * @brief Obtiene la configuración actual
 */
AppSettings *settings_get(void);

/**
 * @brief Establece el tema de la interfaz
 */
void settings_set_theme(ThemeType theme);

/**
 * @brief Establece el idioma de la aplicación
 */
void settings_set_language(LanguageType language);

/**
 * @brief Establece el tamaño de texto de la aplicación
 */
void settings_set_text_size(TextSizeType text_size);

/**
 * @brief Activa (1) o apaga (0) los colores ANSI y lo guarda
 */
void settings_set_colores(int activos);

/**
 * @brief Cambia el color de acento (Acento de estilo.h) y lo guarda
 */
void settings_set_acento(int acento);

/**
 * @brief Menu para elegir el color de acento, con cada color de muestra
 */
void menu_color_acento(void);

/**
 * @brief Aplica el tema actual a la consola
 */
void settings_apply_theme(void);

/**
 * @brief Obtiene el texto correspondiente al idioma actual
 */
const char *get_text(const char *key);

/**
 * @brief Establece el modo de la aplicación
 */
void settings_set_mode(ModeType mode);

/**
 * @brief Obtiene el modo actual de la aplicación
 */
ModeType settings_get_mode(void);

// Funciones wrapper para internacionalización de menús
const char * get_menu_camisetas(void);
const char * get_menu_canchas(void);
const char * get_menu_botines(void);
const char * get_menu_partidos(void);
const char * get_menu_equipos(void);
const char * get_menu_estadisticas(void);
const char * get_menu_logros(void);
const char * get_menu_analisis(void);
const char * get_menu_bienestar(void);
const char * get_menu_lesiones(void);
const char * get_menu_financiamiento(void);
const char * get_menu_exportar(void);
const char * get_menu_importar(void);
const char * get_menu_torneos(void);
const char * get_menu_temporada(void);
const char * get_menu_entrenador_ia(void);
const char * get_menu_calendario(void);
const char * get_menu_carrera(void);
const char * get_menu_recordatorios(void);
const char * get_menu_colecciones(void);
const char * get_menu_settings(void);
const char * get_menu_records_rankings(void);
const char * get_menu_exit(void);
const char * get_menu_title(void);
const char * get_settings_theme(void);
const char * get_settings_language(void);
const char * get_menu_usuario(void);
const char * get_show_current(void);
const char * get_reset_defaults(void);
const char * get_menu_back(void);
const char * get_menu_tiendas(void);
const char * get_menu_media(void);
const char * get_menu_tutorial(void);
const char * get_menu_resumen_compartible(void);
const char * get_menu_ranking_amigos(void);

/**
 * @brief Menú para configurar menús personalizados en modo Custom
 */
void menu_custom_menus(void);

/**
 * @brief Verifica si un menú está habilitado en modo Custom
 */
int is_custom_menu_enabled(const char *menu_name);

/**
 * @brief Establece el estado de un menú en modo Custom
 */
void set_custom_menu_enabled(const char *menu_name, int enabled);

/**
 * @brief Menú principal de configuración
 */
void menu_settings(void);

/**
 * @brief Consulta en segundo plano si hay una version nueva en GitHub
 *
 * Como mucho una vez por dia y sin esperar la respuesta (solo Windows).
 */
void actualizacion_iniciar(void);

/**
 * @brief Si la consulta ya termino y hay una version nueva, muestra el aviso
 *
 * No bloquea: se llama cada vez que se dibuja el menu principal.
 */
void actualizacion_procesar(void);

#if defined(UNIT_TEST) && defined(_WIN32)
/* Muestra el aviso segun una respuesta de GitHub guardada en archivo. */
void actualizacion_test_avisar(const char *json_path);
#endif

#endif /* SETTINGS_H */
