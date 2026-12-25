/**
 * @file utils.h
 * @brief Declaraciones de funciones utilitarias para entrada/salida y manejo de datos.
 *
 * Este archivo de cabecera declara funciones auxiliares para interactuar con el usuario,
 * manejar fechas y horas, limpiar la pantalla, verificar existencia de IDs en la base de datos,
 * y gestionar directorios de exportación.
 */

#ifndef UTILS_H
#define UTILS_H
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include "estilo.h"

#ifdef _WIN32
/* Provide CRT/Process declarations for MinGW/MSVC builds that rely on them */
#include <io.h>
#include <process.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

struct cJSON;
typedef struct cJSON cJSON;
struct sqlite3;
struct sqlite3_stmt;
typedef struct sqlite3 sqlite3;
typedef struct sqlite3_stmt sqlite3_stmt;

#ifdef __cplusplus
}
#endif

/**
 * @brief Solicita al usuario un número entero.
 *
 * Muestra el mensaje proporcionado y lee un entero desde la entrada estándar.
 *
 * @param msg El mensaje a mostrar al usuario.
 * @return El número entero ingresado por el usuario.
 */
int input_int(const char *msg);

/**
 * @brief Lee una linea del teclado (con su salto de linea, como fgets).
 *
 * Usarla en lugar de fgets(..., stdin): en EOF deja el texto vacio y, si se
 * insiste muchas veces con la entrada cerrada, cierra el programa en vez de
 * repetir la pregunta para siempre.
 *
 * @return 1 si leyo algo, 0 en EOF.
 */
int app_leer_linea(char *buffer, int size);

/** @brief Igual que app_leer_linea, pero un solo caracter (EOF si no hay). */
int app_leer_caracter(void);

/**
 * @brief Solicita al usuario un número de punto flotante.
 *
 * Muestra el mensaje proporcionado y lee un double desde la entrada estándar.
 *
 * @param msg El mensaje a mostrar al usuario.
 * @return El número double ingresado por el usuario, o -1.0 si la entrada se
 *         cerró (EOF), igual que input_int.
 */
double input_double(const char *msg);

/**
 * @brief Pide un monto y lo devuelve en centavos.
 *
 * Repite la pregunta si es negativo o si no entra en un int.
 *
 * @return Los centavos ingresados, o 0 si la entrada se cerró (EOF).
 */
int input_centavos(const char *msg);

/**
 * @brief Pide una opción numerada desde 1 y la devuelve como índice desde 0.
 *
 * @return El índice, o -1 si el número es menor que 1. El límite superior lo
 *         comprueba quien llama.
 */
static inline int input_indice(const char *msg)
{
    int numero = input_int(msg);
    return numero < 1 ? -1 : numero - 1;
}

/**
 * @brief Solicita al usuario una cadena de texto.
 *
 * Muestra el mensaje proporcionado y lee una cadena desde la entrada estándar,
 * eliminando el carácter de nueva línea al final.
 *
 * @param msg El mensaje a mostrar al usuario.
 * @param buffer El buffer donde se almacenará la cadena leída.
 * @param size El tamaño máximo del buffer.
 *
 * Si la entrada se cerró (EOF) deja el buffer vacío y vuelve.
 */
void input_string(const char *msg, char *buffer, int size);

/**
 * @brief Solicita una cadena que acepta letras, numeros, espacios y caracteres +-.,:()
 *
 * Si la entrada se cerró (EOF) deja el buffer vacío y vuelve.
 */
void input_string_extended(const char *msg, char *buffer, int size);

/**
 * @brief Solicita una linea sin filtrar caracteres (correos, URLs).
 *
 * Si la entrada se cerró (EOF) deja el buffer vacío y vuelve.
 */
void input_texto_libre(const char *msg, char *buffer, int size);

/**
 * @brief Pide una contraseña sin mostrarla (imprime '*'); exige al menos 4 caracteres.
 *
 * Devuelve 1 con la contraseña en @p buffer.
 */
int leer_contrasena_no_vacia(const char *prompt, char *buffer, int size);

/**
 * @brief Borra un buffer con datos sensibles (contraseñas) de forma que el
 * compilador no pueda eliminar el borrado. Acepta NULL.
 */
void secure_zero(void *ptr, size_t size);

/**
 * @brief Convierte texto a int como atoi (espacios al inicio, ignora lo que sigue
 * al número), pero devuelve @p defecto si no hay número o no entra en un int,
 * en vez de caer en comportamiento indefinido. Para datos externos.
 */
[[nodiscard]] int texto_a_int(const char *texto, int defecto);

/**
 * @brief Como texto_a_int pero para double (reemplaza a atof): devuelve
 * @p defecto si no hay número o si no es finito ("1e999", "nan", "inf").
 */
[[nodiscard]] double texto_a_double(const char *texto, double defecto);

#ifdef UNIT_TEST
/* Activa @p username como lo hace el login; devuelve lo mismo que el login. */
int auth_test_activar_usuario(const char *username);
/* Olvida las lecturas en EOF ya contadas. */
void app_test_reiniciar_eof(void);
#endif

/**
 * @brief Solicita al usuario una fecha con formato específico.
 *
 * Muestra el mensaje proporcionado y lee una cadena desde la entrada estándar,
 * validando que contenga solo dígitos, barras diagonales (/) y dos puntos (:).
 *
 * @param msg El mensaje a mostrar al usuario.
 * @param buffer El buffer donde se almacenará la cadena leída.
 * @param size El tamaño máximo del buffer.
 *
 * Si la entrada se cerró (EOF) deja el buffer vacío y vuelve.
 */
void input_date(const char *msg, char *buffer, int size);

/** @brief Fecha de hoy como aaaa-mm-dd. */
void fecha_hoy(char *buffer, int size);
/** @brief Pasa dd/mm/aaaa a aaaa-mm-dd. @return 0 si no es una fecha. */
int convertir_fecha_iso(const char *entrada, char *salida, int size);
/** @brief Pide dd/mm/aaaa hasta que sea valida y la deja como aaaa-mm-dd; Enter es hoy. */
void pedir_fecha(const char *prompt, char *buffer, int size);

void input_string_default(const char *msg, const char *default_val, char *buffer, int size);
double input_double_default(const char *msg, double default_val, double min_val);
void input_date_default(const char *msg, const char *default_val, char *buffer, int size);

/**
 * @brief Prepara una sentencia SQLite usando la conexion global.
 *
 * @param stmt Recibe la sentencia preparada si la operacion tiene exito.
 * @param sql Consulta SQL a preparar.
 * @return 1 si la sentencia se preparo correctamente; 0 en caso contrario.
 */
[[nodiscard]] int db_prepare_stmt(sqlite3_stmt **stmt, const char *sql);

/** @brief Empieza una transaccion de escritura. Si no puede, avisa y devuelve 0. */
[[nodiscard]] int db_transaccion_iniciar(void);

/**
 * @brief Confirma la transaccion. Si no puede, la deshace, avisa y devuelve 0: una
 * transaccion que queda abierta se llevaria todo lo que se guarde despues.
 */
[[nodiscard]] int db_transaccion_confirmar(void);

void db_stmt_release(sqlite3_stmt *stmt);

/** @brief sqlite3_errmsg(db), con palabras propias para las relaciones entre datos. */
const char *db_motivo_error(void);

/**
 * @brief Ejecuta y libera una sentencia que guarda algo. Si falla, avisa y devuelve 0: quien
 * llama no debe decir que se guardo.
 */
int db_stmt_ejecutar(sqlite3_stmt *stmt);

/** @brief Lo mismo para una sentencia cuyo unico parametro es un id. */
int db_ejecutar_por_id(const char *sql, int id);

/** @brief Ejecuta @p sqls (termina en NULL) con el mismo id: o se guardan todas o ninguna. */
[[nodiscard]] int db_ejecutar_todas_por_id(const char *const sqls[], int id);

/**
 * @brief Prepara una sentencia SQLite e imprime un mensaje descriptivo si falla.
 *
 * @param stmt Recibe la sentencia preparada si la operacion tiene exito.
 * @param sql Consulta SQL a preparar.
 * @param error_message Mensaje base a mostrar junto al error de SQLite.
 * @return 1 si la sentencia se preparo correctamente; 0 en caso contrario.
 */
int db_prepare_stmt_with_error(sqlite3_stmt **stmt, const char *sql,
                               const char *error_message);

/**
 * @brief Ejecuta un UPDATE de la forma "... SET campo=? WHERE id=?".
 *
 * @param sql Sentencia con el texto como parametro 1 y el id como parametro 2.
 * @param texto Valor de texto a asignar.
 * @param id ID del registro.
 * @return 1 si la sentencia se pudo preparar; 0 en caso contrario.
 */
int db_actualizar_texto_por_id(const char *sql, const char *texto, int id);

/**
 * @brief Copia una variable de entorno al buffer de salida si existe.
 *
 * @param name Nombre de la variable de entorno.
 * @param buffer Buffer de destino.
 * @param size Tamano del buffer de destino.
 * @return 1 si la variable existe y se copio; 0 en caso contrario.
 */
int utils_get_env_var_copy(const char *name, char *buffer, size_t size);

/**
 * @brief Limita un valor flotante a un rango.
 */
float utils_clamp_float(float value, float minv, float maxv);

/**
 * @brief Limita un valor entero a un rango.
 */
int utils_clamp_int(int value, int minv, int maxv);

/**
 * @brief Imprime texto en la UI (stdout).
 */
int ui_printf(const char *fmt, ...);

/**
 * @brief Imprime una línea en la UI (stdout).
 */
int ui_puts(const char *s);

/**
 * @brief Imprime un carácter en la UI (stdout).
 */
int ui_putchar(int c);

/**
 * @brief Imprime una línea centrada (stdout).
 */
int ui_printf_centered_line(const char *fmt, ...);

/**
 * @brief Imprime una fila de estadisticas desde una sentencia SQLite con columnas fijas.
 *
 * Se espera el siguiente orden de columnas: id, nombre, activa, partidos, goles, asistencias,
 * victorias, empates, derrotas.
 *
 * @param stmt Sentencia SQLite posicionada en una fila valida.
 * @param sep Separador visual entre columnas (por ejemplo " | " o " │ ").
 * @return 1 si se imprimio la fila correctamente; 0 si los parametros son invalidos.
 */
int ui_print_stats_row_from_stmt(sqlite3_stmt *stmt, const char *sep);

/**
 * @brief Callback que renderiza una fila de un listado paginado.
 * @param stmt Statement posicionado en la fila actual.
 * @param ctx  Contexto opcional definido por el llamador.
 */
typedef void (*ListadoFilaFn)(sqlite3_stmt *stmt, void *ctx);

/**
 * @brief Callback que imprime un resumen/totales al pie de cada pagina.
 * @param ctx Contexto opcional definido por el llamador.
 * @return 1 para continuar el listado.
 */
typedef int (*ListadoResumenFn)(void *ctx);

/**
 * @brief Callback que abre el detalle de la fila seleccionada.
 * @param id  Id (primera columna) de la fila elegida.
 * @param ctx Contexto opcional definido por el llamador.
 * @return 1 para continuar el listado; 0 para salir.
 */
typedef int (*ListadoDetalleFn)(int id, void *ctx);

/**
 * @brief Callback que exporta el listado actual (respetando filtros).
 * @param ctx Contexto opcional definido por el llamador.
 * @return 1 para continuar el listado.
 */
typedef int (*ListadoExportarFn)(void *ctx);

/**
 * @brief Callback que permite cambiar el filtro y el orden del listado.
 *
 * Debe reescribir los buffers a los que apuntan sql_conteo y sql_pagina (los
 * del llamador) segun la nueva configuracion guardada en ctx.
 * @param ctx Contexto opcional definido por el llamador.
 * @return 1 si la configuracion cambio (el listado se recuenta y vuelve a la
 *         pagina 1), 0 si el usuario cancelo.
 */
typedef int (*ListadoReconfigurarFn)(void *ctx);

/**
 * @brief Configuracion de un listado paginado enriquecido.
 *
 * Los campos resumen, detalle y exportar son opcionales (NULL los desactiva).
 * Si detalle no es NULL, la primera columna de sql_pagina debe ser el id de la
 * fila, para poder abrir su detalle por numero de fila.
 */
typedef struct
{
    const char *titulo;
    const char *sql_conteo;
    const char *sql_pagina;
    ListadoFilaFn render_fila;
    ListadoResumenFn resumen;
    ListadoDetalleFn detalle;
    ListadoExportarFn exportar;
    void *ctx;
    /**
     * Filtro de texto opcional (LIKE). Cuando no es NULL, sql_conteo debe
     * contener un unico '?' y sql_pagina debe contener el '?' del filtro antes
     * de "LIMIT ? OFFSET ?". Se bindea como parametro 1.
     */
    const char *filtro_texto;
    /** Opcion 6 "Cambiar filtro y orden" (NULL la oculta). */
    ListadoReconfigurarFn reconfigurar;
} ListadoConfig;

/**
 * @brief Muestra un listado con navegacion por paginas.
 *
 * Limpia la pantalla, imprime la cabecera, cuenta las filas con sql_conteo y
 * renderiza la pagina actual con sql_pagina. Ofrece navegacion (anterior,
 * siguiente, ir a pagina) y sale con 0 o con -1 (EOF).
 *
 * @param titulo      Titulo de la cabecera, mostrado en cada pagina.
 * @param sql_conteo  Consulta que devuelve el total de filas (una columna).
 * @param sql_pagina  Consulta de pagina; DEBE terminar en "LIMIT ? OFFSET ?"
 *                    y no tener ningun otro parametro.
 * @param render_fila Callback que imprime una fila.
 * @param ctx         Contexto opcional para render_fila.
 * @return Numero de filas renderizadas en la ultima pagina; 0 si no hay filas.
 */
int listado_paginado(const char *titulo, const char *sql_conteo, const char *sql_pagina,
                     ListadoFilaFn render_fila, void *ctx);

/**
 * @brief Listado paginado con resumen al pie, apertura de detalle y exportacion.
 *
 * Version extendida de listado_paginado que, ademas de la paginacion, permite:
 *  - imprimir totales/resumen al pie de cada pagina (resumen);
 *  - abrir el detalle de una fila por numero (detalle);
 *  - exportar exactamente lo listado, respetando el filtro activo (exportar).
 *
 * @param cfg Configuracion del listado. Los callbacks opcionales pueden ser NULL.
 * @return Numero de filas renderizadas en la ultima pagina; 0 si no hay filas.
 */
int listado_paginado_config(const ListadoConfig *cfg);

/**
 * @brief Obtiene la fecha y hora actual en formato legible.
 *
 * Formatea la fecha y hora actual en el formato "dd/mm/yyyy hh:mm".
 *
 * @param buffer El buffer donde se almacenará la cadena formateada.
 * @param size El tamaño máximo del buffer.
 */
void get_datetime(char *buffer, int size);

/**
 * @brief Obtiene un timestamp actual en formato compacto.
 *
 * Formatea la fecha y hora actual en el formato "yyyymmdd_hhmm" para usar en nombres de archivos.
 *
 * @param buffer El buffer donde se almacenará la cadena formateada.
 * @param size El tamaño máximo del buffer.
 */
void get_timestamp(char *buffer, int size);

/**
 * @brief Limpia la pantalla de la consola.
 */
void clear_screen(void);

/**
 * @brief Imprime un encabezado con el título proporcionado.
 *
 * @param titulo El título a mostrar en el encabezado.
 */
void print_header(const char *titulo);

/**
 * @brief Pausa la ejecución del programa hasta que el usuario presione una tecla.
 */
void pause_console(void);

/* Fuerza maximizar la consola en Windows y ajusta el buffer de pantalla */
void ensure_console_maximized_windows(void);

/**
 * @brief Verifica si existe un ID en una tabla de la base de datos.
 *
 * Ejecuta una consulta SQL para comprobar si un ID específico existe en la tabla indicada.
 *
 * @param tabla El nombre de la tabla a consultar.
 * @param id El ID a verificar.
 * @return 1 si el ID existe, 0 en caso contrario.
 */
int existe_id(const char *tabla, int id);

/**
 * @brief Solicita confirmación al usuario (Sí/No).
 *
 * Muestra el mensaje proporcionado seguido de "(S/N):" y lee la respuesta del usuario.
 * Acepta 's' o 'S' como afirmativo.
 *
 * @param msg El mensaje a mostrar al usuario.
 * @return 1 si el usuario confirma (sí), 0 en caso contrario.
 */
int confirmar(const char *msg);

/**
 * @brief Gestiona inicio de sesion/registro multiusuario local
 *
 * Debe ejecutarse antes de inicializar la base principal para definir
 * el perfil activo y enrutar el archivo de datos del usuario.
 *
 * @return 1 si se eligió un usuario válido, 0 si se cancela/sale
 */
int iniciar_sesion_multiusuario_local(void);

/**
 * @brief Pide el nombre del usuario en la primera ejecución
 */
void pedir_nombre_usuario(void);

/**
 * @brief Muestra el nombre actual del usuario
 */
void mostrar_nombre_usuario(void);

/**
 * @brief Permite editar el nombre del usuario
 */
void editar_nombre_usuario(void);

/**
 * @brief Solicita configurar contraseña opcional al crear usuario
 */
void configurar_password_inicial_opcional(void);

/**
 * @brief Solicita contraseña al iniciar si existe una configurada
 *
 * @return 1 si la autenticación fue exitosa o no hay contraseña, 0 si falla
 */
int autenticar_usuario_si_tiene_password(void);

/**
 * @brief Menú de gestión de usuario
 */
void menu_usuario(void);

/**
 * @brief Formatea una fecha para mostrar en el formato dd/mm/yyyy hh:mm
 *
 * Convierte una fecha en formato de almacenamiento a formato de visualización.
 * Actualmente ambos formatos son iguales (dd/mm/yyyy hh:mm), pero esta función
 * permite cambiar el formato de almacenamiento en el futuro sin afectar la visualización.
 *
 * @param input_date Fecha de entrada en formato de almacenamiento
 * @param output_buffer Buffer donde se almacenará la fecha formateada
 * @param buffer_size Tamaño máximo del buffer
 */
void format_date_for_display(const char *input_date, char *output_buffer, int buffer_size);

/**
 * @brief Formatea fecha para mostrar incluyendo dia de la semana
 *
 * Toma una fecha en formato de almacenamiento o visualizacion y produce
 * una salida tipo "Domingo dd/mm/yyyy hh:mm" cuando puede resolver el dia.
 * Si no puede resolverlo, conserva solo la fecha formateada.
 *
 * @param input_date Fecha de entrada
 * @param output_buffer Buffer de salida
 * @param buffer_size Tamaño maximo del buffer
 */
void format_date_with_weekday_for_display(const char *input_date, char *output_buffer, int buffer_size);

/**
 * @brief Convierte una fecha en formato de visualización a formato de almacenamiento
 *
 * Convierte una fecha en formato dd/mm/yyyy hh:mm a formato de almacenamiento.
 * Actualmente ambos formatos son iguales, pero esta función permite cambiar
 * el formato de almacenamiento en el futuro.
 *
 * @param display_date Fecha en formato de visualización (dd/mm/yyyy hh:mm)
 * @param storage_buffer Buffer donde se almacenará la fecha en formato de almacenamiento
 * @param buffer_size Tamaño máximo del buffer
 */
void convert_display_date_to_storage(const char *display_date, char *storage_buffer, int buffer_size);

/**
 * @brief Remueve tildes y caracteres acentuados de una cadena
 *
 * Convierte caracteres acentuados a su equivalente sin tilde.
 *
 * @param str La cadena a procesar
 * @return La cadena sin tildes
 */
char* remover_tildes(const char *str);

/**
 * @brief Sanitiza texto a ASCII imprimible para exportaciones.
 *
 * Conserva caracteres ASCII 32..126, convierte tab/nueva linea a espacio
 * y reemplaza el resto por '?'.
 */
void sanitizar_ascii_basico(const char *src, char *dst, size_t dst_size);

/**
 * @brief Versión segura y portátil de strnlen que limita la longitud máxima.
 *
 * @param s Cadena a medir
 * @param maxlen Máximo número de caracteres a examinar
 * @return Longitud de la cadena (máximo `maxlen`)
 */
size_t safe_strnlen(const char *s, size_t maxlen);

/* On Windows builds without Annex K, use the local bounded-length helper
 * instead of declaring another global strlen_s symbol. */
#if !defined(__STDC_LIB_EXT1__) && defined(_WIN32)
#define strlen_s safe_strnlen
#endif

/**
 * @brief Convierte un valor de resultado a texto
 *
 * @param resultado El valor numérico del resultado
 * @return La representación textual del resultado
 */
const char *resultado_to_text(int resultado);

/**
 * @brief resultado_to_text con su color, para mostrar en pantalla
 *
 * No usar en textos que se guardan o exportan. Hasta 4 llamadas por printf.
 */
const char *resultado_con_color(int resultado);

/**
 * @brief Convierte un valor de clima a texto
 *
 * @param clima El valor numérico del clima
 * @return La representación textual del clima
 */
const char *clima_to_text(int clima);

/**
 * @brief Convierte un valor de día a texto
 *
 * @param dia El valor numérico del día
 * @return La representación textual del día
 */
const char *dia_to_text(int dia);

/**
 * @brief Genera SQL CASE para mapear clima numerico a texto
 * @return SQL CASE expression para usar en consultas
 */
const char *get_clima_case_sql(void);

/**
 * @brief Genera SQL CASE para clasificar columna numerica en Bajo/Medio/Alto
 * @param columna Nombre de la columna SQL
 * @return SQL CASE expression (usa buffer estatico, llamar solo una vez por SQL)
 */
const char *get_nivel_case_sql(const char *columna);

/**
 * @brief Genera SQL CASE para mapear dolor_fisico a texto descriptivo
 * @return SQL CASE expression
 */
const char *get_dolor_fisico_case_sql(void);

/**
 * @brief Genera SQL CASE para mapear arbitraje_score a texto descriptivo
 * @return SQL CASE expression
 */
const char *get_arbitraje_case_sql(void);

/**
 * @brief Obtiene el nombre de una entidad por su ID desde la base de datos
 *
 * Función genérica que obtiene el nombre de cualquier entidad (camiseta, torneo, etc.)
 * dada una tabla y un ID. Evita duplicación de código para consultas comunes.
 *
 * @param tabla Nombre de la tabla (ej: "camiseta", "torneo", "cancha")
 * @param id ID de la entidad a buscar
 * @param buffer Buffer donde se almacenará el nombre encontrado
 * @param size Tamaño máximo del buffer
 * @return 1 si se encontró la entidad, 0 si no se encontró
 */
int obtener_nombre_entidad(const char *tabla, int id, char *buffer, size_t size);

/**
 * @brief Lista equipos disponibles para selección
 *
 * @param no_records_msg Mensaje a mostrar si no hay equipos
 * @param pause_on_empty Pausar la consola si no hay equipos
 * @return 1 si hay equipos disponibles, 0 si no
 */
int list_available_teams(const char *no_records_msg, int pause_on_empty);

/**
 * @brief Obtiene el ID de un equipo seleccionado por el usuario
 *
 * @param prompt Mensaje para solicitar el ID
 * @param no_records_msg Mensaje si no hay equipos disponibles
 * @param pause_on_error Pausar la consola ante error de selección
 * @return ID del equipo seleccionado o 0 si se cancela o es inválido
 */
int select_team_id(const char *prompt, const char *no_records_msg, int pause_on_error);

/**
 * @brief Obtiene el siguiente ID disponible para una tabla (reutiliza espacios)
 *
 * Función genérica que calcula el siguiente ID disponible reutilizando IDs
 * eliminados. Implementa el patrón usado en camiseta, cancha, lesion, etc.
 *
 * @param tabla Nombre de la tabla (ej: "camiseta", "partido")
 * @return El ID disponible más pequeño (comenzando desde 1 si está vacía)
 */
long long obtener_siguiente_id(const char *tabla);

/**
 * @brief Verifica si hay registros en una tabla
 *
 * Función genérica para verificar si una tabla tiene al menos un registro.
 * Reemplaza múltiples funciones hay_camisetas(), hay_cancha(), etc.
 *
 * @param tabla Nombre de la tabla a verificar
 * @return 1 si hay registros, 0 si está vacía
 */
int hay_registros(const char *tabla);

/**
 * @brief Escapa texto para HTML en un buffer propio
 *
 * Convierte &, <, >, " y ' en sus entidades, para que los datos con
 * simbolos (por ejemplo "Pena & Cia") no rompan el marcado del reporte.
 *
 * @param dest Buffer de salida
 * @param tam Tamano del buffer de salida
 * @param src Texto de entrada (NULL se trata como cadena vacia)
 */
void html_escape_a(char *dest, size_t tam, const char *src);

/**
 * @brief Devuelve el texto escapado listo para usar en un fprintf de HTML
 *
 * Usa un anillo interno de buffers para poder escapar varias celdas dentro de
 * la misma llamada a fprintf sin que se pisen entre si. El puntero devuelto es
 * valido hasta que se agoten los buffers del anillo (16 usos) o hasta el
 * siguiente uso del mismo slot, por lo que debe consumirse en la misma
 * expresion y no guardarse.
 *
 * @param texto Texto de entrada (NULL se trata como cadena vacia)
 * @return Puntero a un buffer interno con el texto escapado
 */
const char *html_texto(const char *texto);

/**
 * @brief Texto listo para un campo CSV
 *
 * Agrega comillas solo si el texto tiene comas, comillas o saltos de linea; si
 * no, devuelve el mismo texto. Con NULL devuelve "". Usa memoria estatica que
 * rota, igual que html_texto().
 */
const char *csv_texto(const char *texto);

/** @brief Texto listo para ir entre comillas en un JSON escrito a mano; misma memoria rotativa. */
const char *json_texto(const char *texto);

/**
 * @brief Cuenta los registros activos de una tabla
 *
 * Cuenta las filas con IFNULL(activa, 1) = 1. Reemplaza contadores locales
 * como contar_total_camisetas_activas() o contar_total_botines_activos().
 *
 * @param tabla Nombre de la tabla
 * @return Cantidad de registros activos, 0 si la consulta falla
 */
int contar_registros_activos(const char *tabla);

/**
 * @brief Cuenta los registros de una tabla segun su estado de sorteo
 *
 * Requiere que la tabla tenga la columna "sorteada".
 *
 * @param tabla Nombre de la tabla (camiseta, botin, ...)
 * @param sorteados 1 para contar los ya sorteados, 0 para los pendientes
 * @return Cantidad de registros, 0 si la consulta falla
 */
int sorteo_contar(const char *tabla, int sorteados);

/**
 * @brief Reinicia el sorteo habilitando de nuevo todos los registros activos
 *
 * @param tabla Nombre de la tabla (camiseta, botin, ...)
 * @return Cantidad de registros habilitados, o -1 si falla la consulta
 * @see sorteo_tomar_pendiente()
 */
int sorteo_reiniciar(const char *tabla);

/**
 * @brief Elige al azar un registro pendiente de sorteo y lo marca como sorteado
 *
 * La eleccion es aleatoria entre las filas activas con sorteada = 0.
 *
 * @param tabla Nombre de la tabla (camiseta, botin, ...)
 * @param nombre_out Buffer donde se copia el nombre del registro elegido
 * @param nombre_size Tamano de nombre_out
 * @return ID del registro elegido, o -1 si no hay pendientes o falla la consulta
 */
int sorteo_tomar_pendiente(const char *tabla, char *nombre_out, int nombre_size);

/**
 * @brief Obtiene el ID de una entidad buscándola por nombre
 *
 * Función genérica para obtener un ID cuando se conoce el nombre.
 * Reemplaza obtener_camiseta_id(), etc.
 *
 * @param tabla Nombre de la tabla
 * @param nombre Nombre de la entidad a buscar
 * @return ID encontrado, o -1 si no existe
 */
int obtener_id_por_nombre(const char *tabla, const char *nombre);

/**
 * @brief Lista todas las entidades de una tabla (id, nombre)
 *
 * Función genérica para mostrar listado de entidades. Limpia pantalla,
 * muestra encabezado, lista entidades y pausa.
 *
 * @param tabla Nombre de la tabla a listar
 * @param titulo Título a mostrar en el encabezado
 * @param mensaje_vacio Mensaje si la tabla está vacía
 */
void listar_entidades(const char *tabla, const char *titulo, const char *mensaje_vacio);

/**
 * @brief Lista una tabla y pide el ID de un registro existente
 *
 * Si la tabla esta vacia, el usuario cancela o el ID no existe, informa, pausa
 * y devuelve 0.
 *
 * @param tabla Tabla a consultar
 * @param entidad_plural Texto para "no hay registros"
 * @param titulo Encabezado del listado
 * @param mensaje_vacio Mensaje del listado vacio
 * @param prompt Pregunta del ID
 * @param entidad Texto para "no existe"
 * @return ID valido (> 0) o 0 si no hay seleccion
 */
int seleccionar_id_existente(const char *tabla, const char *entidad_plural, const char *titulo,
                             const char *mensaje_vacio, const char *prompt, const char *entidad);

/**
 * @brief Solicita un entero validado dentro de un rango
 *
 * Función que solicita al usuario un entero y valida que esté en [min, max].
 * Repite el mensaje de error mientras el valor esté fuera de rango.
 *
 * @param msg Mensaje a mostrar al usuario
 * @param min Valor mínimo permitido (inclusive)
 * @param max Valor máximo permitido (inclusive)
 * @return El entero validado dentro del rango
 */
int input_int_rango(const char *msg, int min, int max);

/**
 * @brief Muestra mensaje de "no hay registros" de manera consistente
 *
 * @param entidad Nombre de la entidad (ej: "camisetas", "canchas")
 */
void mostrar_no_hay_registros(const char *entidad);

/**
 * @brief Muestra mensaje de "entidad no existe" de manera consistente
 *
 * @param entidad Nombre de la entidad (ej: "Camiseta", "Cancha")
 */
void mostrar_no_existe(const char *entidad);

/**
 * @brief Muestra mensaje de error de manera consistente
 *
 * @param entidad Nombre de la entidad (ej: "Camiseta", "Cancha")
 * @param operacion Operación que falló (ej: "guardar", "eliminar")
 */
void mostrar_error_operacion(const char *entidad, const char *operacion);

/**
 * @brief Atajo para clear_screen + print_header
 *
 * @param titulo Título a mostrar
 */
void mostrar_pantalla(const char *titulo);

/**
 * @brief Elimina espacios en blanco al final de una cadena
 *
 * @param str Cadena a procesar
 * @return La misma cadena sin espacios finales
 */
char* trim_trailing_spaces(char *str);

/**
 * @brief Exporta un record simple a CSV
 *
 * @param titulo Título del record
 * @param sql Consulta SQL para obtener los datos
 * @param filename Nombre del archivo de salida
 */
void exportar_record_simple_csv(const char *titulo, const char *sql, const char *filename);

/**
 * @brief Muestra un record simple
 *
 * @param titulo Título del record
 * @param sql Consulta SQL para obtener los datos
 */
void mostrar_record_simple(const char *titulo, const char *sql);

/**
 * @brief Función genérica para exportar un partido específico a CSV
 * Centraliza la lógica común de exportación de partidos específicos
 */
void exportar_partido_especifico_csv(const char *order_by, const char *filename);

/**
 * @brief Función genérica para exportar un partido específico a TXT
 * Centraliza la lógica común de exportación de partidos específicos
 */
void exportar_partido_especifico_txt(const char *order_by, const char *filename, const char *title);

/**
 * @brief Escribe fila CSV con datos de partido
 * Función común para exportar datos de partidos a CSV
 */
void write_partido_csv_row(FILE *f, sqlite3_stmt *stmt);

/**
 * @brief Escribe fila TXT con datos de partido
 * Función común para exportar datos de partidos a TXT
 */
void write_partido_txt_row(FILE *f, sqlite3_stmt *stmt);

/**
 * @brief Escribe fila HTML con datos de partido
 * Función común para exportar datos de partidos a HTML
 */
void write_partido_html_row(FILE *f, sqlite3_stmt *stmt);

/**
 * @brief Escribe objeto JSON con datos de partido
 * Función común para exportar datos de partidos a JSON
 */
void write_partido_json_object(cJSON *item, sqlite3_stmt *stmt);

/**
 * @brief Estructura para almacenar estadísticas de partidos
 */
typedef struct
{
    double avg_goles;
    double avg_asistencias;
    double avg_rendimiento;
    double avg_cansancio;
    double avg_animo;
    int total_partidos;
} Estadisticas;

/**
 * @brief Reinicia una estructura de estadísticas a cero
 * @param stats Puntero a la estructura de estadísticas
 */
void reset_estadisticas(Estadisticas *stats);

/**
 * @brief Calcula estadísticas usando una consulta SQL
 * @param stats Puntero a la estructura donde almacenar las estadísticas
 * @param sql Consulta SQL para obtener las estadísticas
 */
void calcular_estadisticas(Estadisticas *stats, const char *sql);

/**
 * @brief Actualiza rachas basado en el resultado del partido
 * @param resultado Resultado del partido (1=Victoria, 2=Empate, 3=Derrota)
 * @param racha_actual_v Puntero a racha actual de victorias
 * @param max_racha_v Puntero a máxima racha de victorias
 * @param racha_actual_d Puntero a racha actual de derrotas
 * @param max_racha_d Puntero a máxima racha de derrotas
 */
void actualizar_rachas(int resultado, int *racha_actual_v, int *max_racha_v,
                       int *racha_actual_d, int *max_racha_d);

/**
 * @brief Prepara una sentencia SQL
 * @param stmt Doble puntero a la sentencia SQLite
 * @param sql Consulta SQL a preparar
 * @return 1 si la preparación fue exitosa, 0 en caso contrario
 */
int preparar_stmt_export(sqlite3_stmt **stmt, const char *sql);

/**
 * @brief Prepara una consulta verificando primero si hay registros
 * @param stmt Doble puntero a la sentencia SQLite
 * @param tabla Nombre de la tabla para verificar
 * @param mensaje Mensaje a mostrar si no hay registros
 * @param sql Consulta SQL principal a preparar
 * @param count Puntero para almacenar el número de registros encontrados
 * @return 1 si hay registros y la preparación fue exitosa, 0 en caso contrario
 */
int preparar_consulta_con_verificacion(sqlite3_stmt **stmt, const char *tabla,
                                       const char *mensaje, const char *sql, int *count);

/**
 * @brief Abre un archivo para exportación
 * @param filename Nombre del archivo a crear
 * @param error_msg Mensaje de error a mostrar si falla
 * @return Puntero al archivo abierto o NULL si falla
 */
FILE *abrir_archivo_exportacion(const char *filename, const char *error_msg);

/**
 * @brief Verifica si una tabla tiene registros
 * @param table_name Nombre de la tabla a verificar
 * @return 1 si tiene registros, 0 si no
 */
int has_records(const char *table_name);

/**
 * @brief Elimina espacios en blanco al inicio y final de una cadena
 * @param str Cadena a limpiar (se modifica in-place)
 */
void trim_whitespace(char *str);

/**
 * @brief Estructura para almacenar datos de estadísticas por año
 */
typedef struct
{
    const char *anio;
    const char *camiseta;
    int partidos;
    int total_goles;
    int total_asistencias;
    double avg_goles;
    double avg_asistencias;
} EstadisticaAnio;

/**
 * @brief Extrae datos de estadísticas por año desde un statement SQLite
 * @param stmt Statement preparado con la consulta de estadísticas por año
 * @param stats Puntero a estructura donde almacenar los datos extraídos
 * @note Asume que el statement tiene las columnas en el orden:
 *       anio, camiseta, partidos, total_goles, total_asistencias, avg_goles, avg_asistencias
 */
void extraer_estadistica_anio(sqlite3_stmt *stmt, EstadisticaAnio *stats);

/**
 * @brief Muestra una alerta visual de operacion exitosa
 *
 * Notifica al usuario cuando una entidad ha sido creada, modificada o eliminada
 * exitosamente. Muestra un mensaje formateado con bordes y registra el evento
 * en el log de la aplicacion.
 *
 * @param entidad El tipo de entidad (ej: "Camiseta", "Cancha", "Partido", "Lesion", "Equipo")
 * @param operacion El tipo de operacion realizada (ej: "Creada", "Modificada", "Eliminada")
 * @param nombre_item Nombre o descripcion especifica del item (opcional, puede ser NULL)
 *
 * @example
 * mostrar_alerta_operacion("Camiseta", "Creada", "Real Madrid 2023");
 * mostrar_alerta_operacion("Partido", "Eliminado", NULL);
 */
void mostrar_alerta_operacion(const char *entidad, const char *operacion, const char *nombre_item);

/**
 * @brief Lee un archivo completo a un buffer asignado con malloc.
 *
 * Abre el archivo en modo binario, obtiene su tamaño, asigna memoria,
 * lee el contenido y lo retorna. El llamante debe liberar el buffer con free().
 *
 * @param path Ruta del archivo a leer.
 * @param out_size Opcional, recibe el tamaño leído (puede ser NULL).
 * @return Puntero al buffer con el contenido, o NULL si falla.
 */
char *utils_file_read_to_buffer(const char *path, long *out_size);

int app_is_path_safe_for_shell(const char *path);

/** Tamaño de buffer suficiente para cualquier hash guardado (nuevo o viejo). */
#define AUTH_HASH_SIZE 128

/** Escribe 32 hex aleatorios. Devuelve 0 (y deja la sal vacia) si no hay
 * generador aleatorio o @p out_size < 33: no hay sal de respaldo. */
[[nodiscard]] int auth_generate_salt_hex(char *salt_out, size_t out_size);

/**
 * @brief Calcula el hash a guardar: "pbkdf2-sha256$<iteraciones>$<64 hex>".
 * Deja @p hash_out vacío si @p out_size no alcanza (usar AUTH_HASH_SIZE).
 */
void auth_build_password_hash(const char *plain_password, const char *salt_hex,
                              char *hash_out, size_t out_size);

/**
 * @brief Verifica una contraseña contra el hash guardado, en formato PBKDF2 o en
 * el formato viejo (FNV-1a) de versiones anteriores.
 * @param rehash Si no es NULL, recibe 1 cuando la contraseña coincide pero el hash
 * es viejo o tiene menos iteraciones de las actuales: conviene regenerarlo.
 * @return 1 si coincide.
 */
[[nodiscard]] int auth_password_matches(const char *plain_password, const char *salt_hex,
                                        const char *stored_hash, int *rehash);
int app_validate_file_exists(const char *path);
const char *app_get_file_extension_simple(const char *filename);
int app_get_file_extension(const char *filename, char *ext, size_t size);
int app_seleccionar_y_copiar_imagen(const char *config_file, const char *prefijo, char *ruta_out, size_t ruta_size);
int app_get_file_name_from_path(const char *path, char *nombre, size_t size);
void app_build_path(char *dest, size_t size, const char *dir, const char *file_name);
int app_optimize_image_file(const char *input_path, const char *output_path);
/** Copia a "<dest>.tmp" y reemplaza @p dest_path solo si la copia se escribio completa; si falla, el destino queda intacto. */
[[nodiscard]] int app_copy_binary_file(const char *source_path, const char *dest_path);
/** Cierra un archivo abierto para escritura. Devuelve 1 solo si no hubo error de escritura ni al cerrar. */
[[nodiscard]] int app_fclose_escritura(FILE *archivo);
/** Reemplaza @p destino por @p origen (rutas en la pagina de codigos de fopen). Devuelve 1 si lo logra. */
[[nodiscard]] int app_reemplazar_archivo(const char *origen, const char *destino);
/** Escribe @p largo bytes en "<ruta>.tmp" y reemplaza @p ruta solo si se escribieron completos. */
[[nodiscard]] int app_escribir_archivo_atomico(const char *ruta, const char *datos, size_t largo);
/** Cierra una exportacion: imprime "<prefijo_exito><ruta>" si se escribio entera, o un error. Devuelve 1 si se escribio. */
int app_cerrar_exportacion(FILE *archivo, const char *ruta, const char *prefijo_exito);
/** Cuantas exportaciones fallaron (al abrir o al escribir) desde que arranco la app. */
int app_exportaciones_fallidas(void);
/** Fin de un menu que exporta varios archivos: muestra @p mensaje_exito solo si ninguno fallo desde @p fallidas_antes. */
void app_informar_fin_exportacion(int fallidas_antes, const char *mensaje_exito);
int app_copy_file_binary(const char *source_path, const char *dest_path);
int app_cargar_imagen_entidad(int id, const char *tabla, const char *config_file);
int app_select_existing_file(char *ruta, size_t size, const char *prompt,
                             const char *windows_filter,
                             const char *windows_userprofile_subdir);
int app_command_exists(const char *cmd);
int app_command_exists_public(const char *cmd);
int app_open_with_default_app(const char *path);
int app_open_with_command(const char *command, const char *path);

/**
 * @brief Ejecuta un programa sin intérprete de comandos y captura su stdout.
 *
 * Evita construir una linea de comandos con datos externos: los argumentos
 * viajan en un arreglo terminado en NULL, por lo que no hay riesgo de
 * inyeccion de comandos (CWE-78). La salida se escribe en un archivo
 * temporal y se devuelve en @p salida (liberar con free()).
 *
 * @param argv Arreglo de argumentos terminado en NULL (argv[0] = programa).
 * @param salida Recibe el stdout del programa; NULL si falla.
 * @param codigo_salida Recibe el codigo de salida (opcional).
 * @return 1 si se lanzo y se leyo la salida, 0 si fallo.
 */
[[nodiscard]] int app_executar_captura(const char *const argv[], char **salida, int *codigo_salida);

/**
 * @brief Programa curl que se debe ejecutar.
 *
 * En Windows es la ruta completa al de System32: por nombre, Windows ejecuta
 * antes un curl.exe que haya en la carpeta actual o junto al programa.
 *
 * @return Texto estatico; "" si no se pudo resolver (lanzarlo falla).
 */
const char *app_ruta_curl(void);

/**
 * @brief Proceso hijo lanzado sin esperar (sondeo desde el hilo principal).
 *
 * En Windows @c handle es el HANDLE del proceso; en POSIX se usa @c pid.
 */
typedef struct
{
    void *handle;
    long pid;
    int activo;
    int codigo_salida;
} AppProceso;

/**
 * @brief Lanza un programa sin interprete de comandos y sin esperar.
 *
 * El hijo no escribe en la consola (Windows: CREATE_NO_WINDOW; POSIX: stdout
 * y stderr a /dev/null); si necesita dejar datos debe escribirlos a archivo.
 *
 * @return 1 si se lanzo, 0 si fallo.
 */
int app_proceso_iniciar(const char *const argv[], AppProceso *p);

/**
 * @brief Consulta sin bloquear el estado del proceso.
 * @return 0 si sigue corriendo, 1 si termino (codigo en @p codigo_salida),
 *         -1 si hubo error o nunca se lanzo.
 */
int app_proceso_estado(AppProceso *p, int *codigo_salida);

/** @brief Termina el proceso si sigue corriendo y libera sus recursos. */
void app_proceso_terminar(AppProceso *p);

/**
 * @brief Crea un archivo temporal vacio y unico, y devuelve su ruta.
 * @return 1 si se creo, 0 si fallo. El llamador debe borrarlo con remove().
 */
int app_ruta_temporal(char *ruta, size_t tam);

/**
 * @brief Lee un archivo completo a un string terminado en NUL.
 * @param tam Recibe la cantidad de bytes leidos (opcional).
 * @return Buffer a liberar con free(), o NULL si no se pudo abrir.
 */
char *app_leer_archivo_completo(const char *ruta, size_t *tam);

/**
 * @brief Comprueba un archivo contra un digest con el formato de GitHub ("sha256:<64 hex>").
 * @return 1 solo si el archivo existe y su SHA-256 coincide; 0 si no, o si el digest falta o es invalido.
 */
[[nodiscard]] int app_archivo_coincide_sha256(const char *ruta, const char *digest);

/**
 * @brief Formatea un double en un buffer usando siempre punto como separador
 *        decimal (locale "C"/en_US), independientemente del locale del sistema.
 *
 * Util para generar URLs, JSON, o archivos que requieran punto decimal.
 *
 * @param val Valor double a formatear
 * @param buf Buffer de salida
 * @param size Tamaño del buffer
 * @param precision Cantidad de decimales (ej: 6 para DECIMAL(9,6))
 */
void format_double_en_us(double val, char *buf, size_t size, int precision);

/**
 * @brief Formatea un double con coma como separador decimal (locale español).
 *
 * Internamente llama a format_double_en_us() y reemplaza el punto por coma.
 * Util para mostrar valores al usuario en locale español.
 *
 * @param val Valor double a formatear
 * @param buf Buffer de salida
 * @param size Tamaño del buffer
 * @param precision Cantidad de decimales
 */
void format_double_es(double val, char *buf, size_t size, int precision);

/**
 * @brief Fecha de partido normalizada a "aaaa-mm-dd" para ordenar en SQL
 *
 * fecha_hora puede venir como "aaaa-mm-dd hh:mm" o "dd/mm/aaaa hh:mm"; ordenar
 * por el texto crudo mezclaria los formatos.
 */
#define SQL_FECHA_ORD(col)                                                                         \
    "CASE "                                                                                        \
    "  WHEN " col " LIKE '____-__-__%' THEN substr(" col ", 1, 10) "                               \
    "  WHEN " col " LIKE '__/__/____%' THEN substr(" col ", 7, 4) || '-' || substr(" col           \
    ", 4, 2) || '-' || substr(" col ", 1, 2) "                                                     \
    "  ELSE " col " "                                                                              \
    "END"

/* Año ("aaaa"), mes ("aaaa-mm") y fecha con hora, para agrupar o comparar sin
 * depender del formato en que se guardo la fecha. */
#define SQL_FECHA_ANIO(col) "substr(" SQL_FECHA_ORD(col) ", 1, 4)"
#define SQL_FECHA_MES(col) "substr(" SQL_FECHA_ORD(col) ", 1, 7)"
#define SQL_FECHA_HORA_ORD(col) "(" SQL_FECHA_ORD(col) " || substr(" col ", 11))"

/* Orden cronologico de partidos: los IDs son estables y no siguen la fecha,
 * asi que se ordena por fecha normalizada, luego por fecha_hora (hora) y se
 * desempata por id. */
#define SQL_PARTIDO_CRONO(prefijo, sentido) \
    SQL_FECHA_ORD(prefijo "fecha_hora") " " sentido ", " prefijo "fecha_hora " sentido ", " \
    prefijo "id " sentido

#endif
