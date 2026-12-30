#include "utils.h"
#include "ascii_art.h"
#include "cJSON.h"
#include "db.h"
#include "export.h"
#include "export_partidos_helpers.h"
#include "pbkdf2_sha256.h"
#include "random_utils.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <stdarg.h>
#include <stdckdint.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <conio.h>
#include <io.h>
#include <process.h>
#include <shellapi.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#endif

#ifndef _WIN32
extern char **environ;
#endif

int db_prepare_stmt(sqlite3_stmt **stmt, const char *sql)
{
    if (!stmt || !sql)
    {
        return 0;
    }
    if (sqlite3_prepare_v2(db, sql, -1, stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    return 1;
}

int db_transaccion_iniciar(void)
{
    if (sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK)
    {
        ui_error("No se pudo empezar a guardar: %s\n", sqlite3_errmsg(db));
        return 0;
    }
    return 1;
}

int db_transaccion_confirmar(void)
{
    if (sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) != SQLITE_OK)
    {
        ui_error("No se guardaron los cambios: %s\n", sqlite3_errmsg(db));
        sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
        return 0;
    }
    return 1;
}

int db_savepoint_cerrar(const char *nombre, int ok, char *motivo, size_t tam_motivo)
{
    char liberar[80];
    char deshacer[80];
    snprintf(liberar, sizeof(liberar), "RELEASE %s", nombre);
    snprintf(deshacer, sizeof(deshacer), "ROLLBACK TO %s", nombre);
    if (ok)
    {
        if (sqlite3_exec(db, liberar, NULL, NULL, NULL) == SQLITE_OK)
        {
            return 1;
        }
        snprintf(motivo, tam_motivo, "No se pudo guardar: %s", sqlite3_errmsg(db));
    }
    sqlite3_exec(db, deshacer, NULL, NULL, NULL);
    /* Dentro de otra transaccion RELEASE no escribe en el disco y no falla: si falla es
     * la de afuera, y se cierra entera. */
    if (sqlite3_exec(db, liberar, NULL, NULL, NULL) != SQLITE_OK)
    {
        sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
    }
    return 0;
}

void db_stmt_release(sqlite3_stmt *stmt)
{
    sqlite3_finalize(stmt);
}

const char *db_motivo_error(void)
{
    return sqlite3_extended_errcode(db) == SQLITE_CONSTRAINT_FOREIGNKEY
           ? "otros datos dependen de este registro, o falta uno que tendria que existir"
           : sqlite3_errmsg(db);
}

int db_stmt_ejecutar(sqlite3_stmt *stmt)
{
    int ok = sqlite3_step(stmt) == SQLITE_DONE;
    if (!ok)
    {
        ui_error("No se pudo guardar: %s\n", db_motivo_error());
        app_log_event("DB", sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
    return ok;
}

int db_ejecutar_por_id(const char *sql, int id)
{
    sqlite3_stmt *stmt;
    if (!db_prepare_stmt_with_error(&stmt, sql, "No se pudo guardar"))
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, id);
    return db_stmt_ejecutar(stmt);
}

int db_prepare_stmt_with_error(sqlite3_stmt **stmt, const char *sql, const char *error_message)
{
    if (db_prepare_stmt(stmt, sql))
    {
        return 1;
    }

    if (error_message)
    {
        printf("%s: %s\n", error_message, sqlite3_errmsg(db));
    }
    return 0;
}

int db_actualizar_texto_por_id(const char *sql, const char *texto, int id)
{
    sqlite3_stmt *stmt;
    if (!db_prepare_stmt_with_error(&stmt, sql, "No se pudo guardar"))
    {
        return 0;
    }

    sqlite3_bind_text(stmt, 1, texto, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 2, id);
    int rc = sqlite3_step(stmt);
    /* changes() == 0 significa que el id no existe (SQLite cuenta filas coincidentes). */
    int ok = rc == SQLITE_DONE && sqlite3_changes(db) > 0;
    if (!ok)
    {
        ui_error("No se pudo guardar: %s\n",
                 rc == SQLITE_DONE ? "el registro no existe" : sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
    return ok;
}

int db_ejecutar_todas_por_id(const char *const sqls[], int id)
{
    if (!db_transaccion_iniciar())
    {
        return 0;
    }
    for (int i = 0; sqls[i]; i++)
    {
        if (!db_ejecutar_por_id(sqls[i], id))
        {
            sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
            return 0;
        }
    }
    return db_transaccion_confirmar();
}

int utils_get_env_var_copy(const char *name, char *buffer, size_t size)
{
    if (!name || !buffer || size == 0)
    {
        return 0;
    }

#if defined(_WIN32) && defined(_MSC_VER)
    char *value = NULL;
    size_t value_len = 0;
    if (_dupenv_s(&value, &value_len, name) != 0 || !value || value_len == 0)
    {
        if (value)
        {
            free(value);
        }
        buffer[0] = '\0';
        return 0;
    }

    strncpy_s(buffer, size, value, _TRUNCATE);
    free(value);
    return buffer[0] != '\0';
#else
    const char *value = getenv(name);
    if (!value || value[0] == '\0')
    {
        buffer[0] = '\0';
        return 0;
    }

    strncpy_s(buffer, size, value, _TRUNCATE);
    return buffer[0] != '\0';
#endif
}

static void uppercase_ascii(const char *src, char *dst, size_t size)
{
    size_t i = 0;
    if (!dst || size == 0)
    {
        return;
    }
    if (!src)
    {
        dst[0] = '\0';
        return;
    }
    while (src[i] != '\0' && i + 1 < size)
    {
        unsigned char ch = (unsigned char)src[i];
        dst[i] = (char)toupper(ch);
        i++;
    }
    dst[i] = '\0';
}

int ui_printf(const char *fmt, ...) // NOSONAR
{
    va_list args;
    va_start(args, fmt);
    char *formatted = sqlite3_vmprintf(fmt, args);
    va_end(args);

    if (!formatted)
    {
        return -1;
    }
    int rc = fprintf(stdout, "%s", formatted);
    sqlite3_free(formatted);
    return rc;
}

int ui_puts(const char *s)
{
    const char *text = s;
    if (!text)
    {
        text = "";
    }
    if (fputs(text, stdout) < 0)
    {
        return EOF;
    }
    if (fputc('\n', stdout) == EOF)
    {
        return EOF;
    }
    return 0;
}

int ui_putchar(int c)
{
    return fputc(c, stdout);
}

/* La consola de Windows no tiene bufer: cada fputs es una escritura. */
void ui_repetir(const char *texto, int veces)
{
    char linea[512];
    size_t largo = strlen(texto);
    size_t usado = 0;

    for (int i = 0; i < veces; i++)
    {
        if (usado + largo >= sizeof(linea))
        {
            fputs(linea, stdout);
            usado = 0;
        }
        usado += (size_t)snprintf(linea + usado, sizeof(linea) - usado, "%s", texto);
    }
    if (usado > 0)
    {
        fputs(linea, stdout);
    }
}

int ui_printf_centered_line(const char *fmt, ...) // NOSONAR
{
    char buffer[512];
    va_list args;
    va_start(args, fmt);
    char *formatted = sqlite3_vmprintf(fmt, args);
    va_end(args);

    if (!formatted)
    {
        return -1;
    }

    snprintf(buffer, sizeof(buffer), "%s", formatted);
    sqlite3_free(formatted);

    return fprintf(stdout, "%s\n", buffer);
}

/* Cantidad de filas mostradas por pagina en los listados paginados. */
#define LISTADO_POR_PAGINA 20

/**
 * Renderiza la pagina indicada y devuelve cuantas filas mostro.
 */
static int listado_render_pagina(const char *sql_pagina, ListadoFilaFn render_fila, void *ctx,
                                 int pagina_actual, int *ids_pagina, int ids_capacidad,
                                 const char *filtro_texto)
{
    sqlite3_stmt *stmt = NULL;
    int filas_pagina = 0;
    int offset = (pagina_actual - 1) * LISTADO_POR_PAGINA;

    if (!db_prepare_stmt(&stmt, sql_pagina))
    {
        return 0;
    }

    int indice = 1;
    if (filtro_texto)
    {
        sqlite3_bind_text(stmt, indice++, filtro_texto, -1, DB_TRANSIENT);
    }
    sqlite3_bind_int(stmt, indice++, LISTADO_POR_PAGINA);
    sqlite3_bind_int(stmt, indice++, offset);

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        if (ids_pagina && filas_pagina < ids_capacidad)
        {
            ids_pagina[filas_pagina] = sqlite3_column_int(stmt, 0);
        }
        render_fila(stmt, ctx);
        filas_pagina++;
    }

    sqlite3_finalize(stmt);
    return filas_pagina;
}

/**
 * Aplica la opcion elegida sobre la pagina actual.
 * Devuelve 1 para seguir en el listado y 0 para salir.
 */
static int listado_procesar_opcion(int opcion, int total_paginas, int *pagina_actual)
{
    if (!pagina_actual || opcion == 0 || opcion == -1)
    {
        return 0;
    }

    if (opcion == 1)
    {
        if (*pagina_actual > 1)
        {
            (*pagina_actual)--;
        }
        else
        {
            ui_printf_centered_line("Ya esta en la primera pagina.");
            pause_console();
        }
        return 1;
    }

    if (opcion == 2)
    {
        if (*pagina_actual < total_paginas)
        {
            (*pagina_actual)++;
        }
        else
        {
            ui_printf_centered_line("Ya esta en la ultima pagina.");
            pause_console();
        }
        return 1;
    }

    if (opcion == 3)
    {
        int destino = input_int("Numero de pagina: ");
        if (destino == -1)
        {
            return 0;
        }

        if (destino >= 1 && destino <= total_paginas)
        {
            *pagina_actual = destino;
        }
        else
        {
            ui_error("Pagina invalida.\n");
            pause_console();
        }
        return 1;
    }

    ui_error("Opcion invalida.\n");
    pause_console();
    return 1;
}

int listado_paginado(const char *titulo, const char *sql_conteo, const char *sql_pagina,
                     ListadoFilaFn render_fila, void *ctx)
{
    ListadoConfig cfg = {titulo, sql_conteo, sql_pagina, render_fila, NULL, NULL, NULL, ctx, NULL,
                         NULL
                        };
    return listado_paginado_config(&cfg);
}

static int listado_contar_filas(const char *sql_conteo, const char *filtro_texto)
{
    sqlite3_stmt *stmt = NULL;
    int total = 0;

    if (!db_prepare_stmt(&stmt, sql_conteo))
    {
        return 0;
    }

    if (filtro_texto)
    {
        sqlite3_bind_text(stmt, 1, filtro_texto, -1, DB_TRANSIENT);
    }

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        total = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);
    return total;
}

static void listado_mostrar_opciones(const ListadoConfig *cfg)
{
    ui_printf_centered_line("0) Volver");
    ui_printf_centered_line("1) Pagina anterior");
    ui_printf_centered_line("2) Pagina siguiente");
    ui_printf_centered_line("3) Ir a pagina");
    if (cfg->detalle)
    {
        ui_printf_centered_line("4) Ver detalle de una fila");
    }
    if (cfg->exportar)
    {
        ui_printf_centered_line("5) Exportar este listado");
    }
    if (cfg->reconfigurar)
    {
        ui_printf_centered_line("6) Cambiar filtro y orden");
    }
}

/**
 * Ejecuta la opcion de ver el detalle de una fila.
 * @return 1 para continuar en el listado, 0 para salir.
 */
static int listado_ejecutar_detalle(const ListadoConfig *cfg, const int *ids, int filas)
{
    int fila = input_int("Numero de fila: ");

    if (fila < 1 || fila > filas)
    {
        ui_error("Fila invalida.\n");
        pause_console();
        return 1;
    }

    return cfg->detalle(ids[fila - 1], cfg->ctx) ? 1 : 0;
}

/* 1 si la configuracion tiene los campos obligatorios para listar. */
static int listado_config_valida(const ListadoConfig *cfg)
{
    return cfg && cfg->titulo && cfg->sql_conteo && cfg->sql_pagina && cfg->render_fila;
}

/* Opcion 6: con otro filtro cambia el total, asi que se recuenta y se vuelve a
 * la primera pagina. Un filtro sin resultados deja el listado abierto para
 * poder elegir otro. */
static void listado_ejecutar_reconfigurar(const ListadoConfig *cfg, int *total,
        int *total_paginas, int *pagina_actual)
{
    if (!cfg->reconfigurar(cfg->ctx))
    {
        return;
    }
    *total = listado_contar_filas(cfg->sql_conteo, cfg->filtro_texto);
    *total_paginas = *total > 0 ? (*total + LISTADO_POR_PAGINA - 1) / LISTADO_POR_PAGINA : 1;
    *pagina_actual = 1;
}

int listado_paginado_config(const ListadoConfig *cfg)
{
    if (!listado_config_valida(cfg))
    {
        return 0;
    }

    int total = listado_contar_filas(cfg->sql_conteo, cfg->filtro_texto);
    if (total <= 0)
    {
        clear_screen();
        print_header(cfg->titulo);
        return 0;
    }

    int total_paginas = (total + LISTADO_POR_PAGINA - 1) / LISTADO_POR_PAGINA;
    int pagina_actual = 1;
    int filas_ultima_pagina = 0;

    int salir = 0;

    while (!salir)
    {
        clear_screen();
        print_header(cfg->titulo);
        ui_printf_centered_line("Pagina %d de %d | Total: %d", pagina_actual, total_paginas, total);

        int ids_pagina[LISTADO_POR_PAGINA];
        filas_ultima_pagina = listado_render_pagina(cfg->sql_pagina, cfg->render_fila, cfg->ctx,
                              pagina_actual, ids_pagina, LISTADO_POR_PAGINA, cfg->filtro_texto);

        if (cfg->resumen)
        {
            cfg->resumen(cfg->ctx);
        }

        listado_mostrar_opciones(cfg);

        int opcion = input_int("Opcion: ");

        if (cfg->detalle && opcion == 4)
        {
            salir = !listado_ejecutar_detalle(cfg, ids_pagina, filas_ultima_pagina);
            continue;
        }

        if (cfg->exportar && opcion == 5)
        {
            cfg->exportar(cfg->ctx);
            continue;
        }

        if (cfg->reconfigurar && opcion == 6)
        {
            listado_ejecutar_reconfigurar(cfg, &total, &total_paginas, &pagina_actual);
            continue;
        }

        salir = !listado_procesar_opcion(opcion, total_paginas, &pagina_actual);
    }

    return filas_ultima_pagina;
}

/* Lecturas seguidas con la entrada cerrada que se toleran. Alcanza para volver
 * por todos los menus abiertos, que salen solos en EOF. */
#define MAX_LECTURAS_EOF 50
static int g_lecturas_eof = 0;

/* Con la entrada cerrada nadie puede contestar: una pantalla que insiste hasta
 * tener un dato valido no terminaria nunca. En vez de guardar un registro
 * vacio, se cierra el programa; lo que no se confirmo se descarta. */
static void registrar_lectura(int leyo)
{
    if (leyo)
    {
        g_lecturas_eof = 0;
        return;
    }
    if (++g_lecturas_eof < MAX_LECTURAS_EOF)
    {
        return;
    }
    g_lecturas_eof = 0;
    app_log_event("APP", "Entrada cerrada (EOF): se cierra el programa");
    db_close();
    exit(0);
}

#ifdef UNIT_TEST
void app_test_reiniciar_eof(void)
{
    g_lecturas_eof = 0;
}
#endif

int app_leer_linea(char *buffer, int size)
{
    if (!buffer || size <= 0)
    {
        return 0;
    }

    int leyo = fgets(buffer, size, stdin) != NULL;
    if (!leyo)
    {
        /* fgets no toca el buffer en EOF: el llamador veria el texto anterior. */
        buffer[0] = '\0';
    }
    registrar_lectura(leyo);
    return leyo;
}

int app_leer_caracter(void)
{
    int c = getchar();
    registrar_lectura(c != EOF);
    return c;
}

/**
 * Permite la entrada de valores numericos por parte del usuario,
 * facilitando la configuracion de parametros enteros en el sistema.
 */
int input_int(const char *msg)
{
    char buffer[64];
    int v = 0;
    int attempts = 0;
    int eof_count = 0;

    while (attempts < 5)
    {
        ui_printf("%s", msg);

        if (!app_leer_linea(buffer, sizeof(buffer)))
        {
            eof_count++;
            if (eof_count >= 2)
            {
                ui_printf("Entrada cerrada (EOF).\n");
                return -1;
            }
            attempts++;
            continue;
        }

        size_t len = strlen_s(buffer, sizeof(buffer));
        while (len > 0 && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r'))
        {
            buffer[--len] = '\0';
        }

        if (len == 0)
        {
            ui_printf("Entrada vacia. Intente nuevamente.\n");
            continue;
        }

        char extra = '\0';
#if defined(_WIN32) && defined(_MSC_VER)
        if (sscanf_s(buffer, "%d %c", &v, &extra, 1) == 1)
        {
            return v;
        }
#else
        if (sscanf(buffer, "%d %c", &v, &extra) == 1)
        {
            return v;
        }
#endif

        ui_error("Entrada invalida. Intente nuevamente.\n");
        attempts++;
    }

    ui_printf("Se alcanzo el maximo de intentos.\n");
    return -1;
}

/* Implementacion portable de safe_strnlen */
size_t safe_strnlen(const char *s, size_t maxlen)
{
    if (s == NULL)
    {
        return 0;
    }
    size_t i;
    for (i = 0; i < maxlen; i++)
    {
        if (s[i] == '\0')
        {
            break;
        }
    }
    return i;
}

/**
 * Determina si un punto en la posicion dada es un separador de miles o decimal.
 * Un punto se considera separador de miles si hay al menos 3 digitos despues de
 * el.
 */
static int is_thousands_separator(const char *buffer, int position)
{
    int remaining_digits = 0;

    // Contar digitos despues del punto actual
    for (int k = position + 1; buffer[k] != '\0'; k++)
    {
        if (isdigit((unsigned char)buffer[k]))
        {
            remaining_digits++;
        }
        else if (buffer[k] == ',' || buffer[k] == '.')
        {
            break;
        }
    }

    // Si hay al menos 3 digitos despues, es separador de miles
    return remaining_digits >= 3;
}

/**
 * Procesa un caracter individual y lo agrega al buffer de salida si es valido.
 * Devuelve 1 si se agrego un caracter, 0 si se omitio, -1 si se alcanzo el
 * limite.
 */
static int process_character(char c, char *output, size_t *j, size_t output_size,
                             int *has_decimal, const char *input, int i)
{
    // Procesar coma como separador decimal
    if (c == ',' && !*has_decimal)
    {
        if (*j >= output_size - 1)
        {
            return -1;
        }
        output[(*j)++] = '.';
        *has_decimal = 1;
        return 1;
    }

    // Procesar punto (puede ser separador de miles o decimal)
    if (c == '.' && !*has_decimal)
    {
        if (is_thousands_separator(input, i))
        {
            return 0; // Omitir separador de miles
        }
        if (*j >= output_size - 1)
        {
            return -1;
        }
        output[(*j)++] = '.';
        *has_decimal = 1;
        return 1;
    }

    // Procesar digitos y el signo menos, si va adelante
    if (isdigit((unsigned char)c) || (c == '-' && *j == 0))
    {
        if (*j >= output_size - 1)
        {
            return -1;
        }
        output[(*j)++] = c;
        return 1;
    }

    // Ignorar otros caracteres
    return 0;
}

/**
 * Procesa un buffer de entrada para convertir separadores de miles y decimales
 * a formato estandar. Convierte comas a puntos decimales y elimina separadores
 * de miles.
 */
static void process_numeric_input(const char *input, char *output, size_t output_size)
{
    size_t j = 0;
    int has_decimal = 0;

    if (input == NULL || output == NULL || output_size == 0)
    {
        if (output && output_size > 0)
        {
            output[0] = '\0';
        }
        return;
    }

    int i = 0;
    while (input[i] != '\0' &&
            process_character(input[i], output, &j, output_size, &has_decimal, input, i) != -1)
    {
        i++;
    }

    output[j] = '\0';
}

/**
 * Permite la entrada de valores de punto flotante por parte del usuario,
 * facilitando la configuracion de parametros decimales en el sistema.
 * Acepta tanto punto como coma como separador decimal, y maneja separadores de
 * miles.
 */
/* Con la entrada cerrada, o con Enter si se admite, devuelve @p sin_dato. */
static double leer_double(const char *msg, double sin_dato, int admite_vacio)
{
    char buffer[100];
    char processed[100];
    double v = 0.0;

    while (1)
    {
        ui_printf("%s", msg);

        if (!app_leer_linea(buffer, sizeof(buffer)))
        {
            return sin_dato;
        }
        buffer[strcspn(buffer, "\n")] = 0;
        if (admite_vacio && buffer[0] == '\0')
        {
            return sin_dato;
        }

        process_numeric_input(buffer, processed, sizeof(processed));

#if defined(_WIN32) && defined(_MSC_VER)
        if (sscanf_s(processed, "%lf", &v) == 1 && isfinite(v))
        {
#else
        if (sscanf(processed, "%lf", &v) == 1 && isfinite(v))
        {
#endif
            return v;
        }
        ui_error("Entrada invalida. Ingrese un numero valido (ej: 250, 1.500, "
                 "12.500, 250.000): ");
    }
}

double input_double(const char *msg)
{
    return leer_double(msg, -1.0, 0);
}

int input_centavos(const char *msg)
{
    while (1)
    {
        double monto = input_double(msg);
        if (monto < 0.0)
        {
            if (feof(stdin))
            {
                return 0;
            }
            printf("El monto no puede ser negativo.\n");
            continue;
        }

        // Se guarda en un int: un monto mayor quedaria como un numero sin sentido
        double centavos = monto * 100.0 + 0.5;
        if (centavos > (double)INT_MAX)
        {
            printf("El monto es demasiado grande (maximo %d).\n", INT_MAX / 100);
            continue;
        }
        return (int)centavos;
    }
}

/* Enie y vocales con tilde o dieresis: en UTF-8 son 0xC3 y un byte 0x80-0xBF.
 * El resto (emojis, bytes sueltos) no entra: el PDF no los puede escribir. */
static int es_letra_acentuada_utf8(const char *s)
{
    return (unsigned char)s[0] == 0xC3 && ((unsigned char)s[1] & 0xC0) == 0x80;
}

/* 1 si el texto solo tiene letras, numeros, espacios y los signos indicados. */
static int texto_permitido(const char *s, const char *signos)
{
    while (*s != '\0')
    {
        unsigned char c = (unsigned char)*s;
        if (es_letra_acentuada_utf8(s))
        {
            s += 2;
        }
        else if (isalnum(c) || isspace(c) || strchr(signos, c))
        {
            s++;
        }
        else
        {
            return 0;
        }
    }
    return 1;
}

/**
 * Valida la entrada de texto para asegurar la integridad de los datos y
 * prevenir errores en el procesamiento posterior, aceptando caracteres
 * alfanumericos (con enie y tildes), espacios, guiones, puntos y parentesis.
 */
void input_string(const char *msg, char *buffer, int size)
{
    while (1)
    {
        ui_printf("%s", msg);

        if (!app_leer_linea(buffer, size))
        {
            return;
        }
        buffer[strcspn(buffer, "\n")] = 0;

        if (texto_permitido(buffer, "-.()"))
        {
            return;
        }
        ui_error("Entrada invalida. Solo se permiten letras, espacios, numeros, "
                 "guiones, puntos y parentesis.\n");
    }
}

void input_string_extended(const char *msg, char *buffer, int size)
{
    while (1)
    {
        ui_printf("%s", msg);

        if (!app_leer_linea(buffer, size))
        {
            return;
        }
        buffer[strcspn(buffer, "\n")] = 0;

        if (texto_permitido(buffer, "+-.,():"))
        {
            return;
        }
        ui_error("Entrada invalida. Caracteres no permitidos.\n");
    }
}

void input_texto_libre(const char *msg, char *buffer, int size)
{
    ui_printf("%s", msg);
    if (!app_leer_linea(buffer, size))
    {
        return;
    }
    buffer[strcspn(buffer, "\r\n")] = 0;
}

void convert_display_date_to_storage(const char *display_date, char *storage_buffer,
                                     int buffer_size);

static void get_current_date(char *buffer, int size)
{
    time_t t = time(NULL);
    struct tm tm_struct;
#ifdef _WIN32
    localtime_s(&tm_struct, &t);
#else
    localtime_r(&t, &tm_struct);
#endif
    strftime(buffer, size, "%d/%m/%Y", &tm_struct);
}

static void get_current_time(char *buffer, int size)
{
    time_t t = time(NULL);
    struct tm tm_struct;
#ifdef _WIN32
    localtime_s(&tm_struct, &t);
#else
    localtime_r(&t, &tm_struct);
#endif
    strftime(buffer, size, "%H:%M", &tm_struct);
}

static void get_current_datetime(char *buffer, int size)
{
    time_t t = time(NULL);
    struct tm tm_struct;
#ifdef _WIN32
    localtime_s(&tm_struct, &t);
#else
    localtime_r(&t, &tm_struct);
#endif
    strftime(buffer, size, "%d/%m/%Y %H:%M", &tm_struct);
}

static int es_hora_sola(const char *buffer)
{
    return strchr(buffer, ':') != NULL && strchr(buffer, '/') == NULL &&
           strchr(buffer, '-') == NULL;
}

static int msg_pide_datetime(const char *msg)
{
    if (!msg)
    {
        return 0;
    }
    return (strstr(msg, "HH:MM") || strstr(msg, "hh:mm")) &&
           (strstr(msg, "DD") || strstr(msg, "dd") || strstr(msg, "YYYY") || strstr(msg, "AAAA") ||
            strstr(msg, "/"));
}

static int msg_pide_hora(const char *msg)
{
    if (!msg)
    {
        return 0;
    }
    return (strstr(msg, "HH:MM") || strstr(msg, "hh:mm")) && !msg_pide_datetime(msg);
}

static void completar_fecha_por_defecto(const char *msg, char *buffer, int size)
{
    if (msg_pide_datetime(msg))
    {
        get_current_datetime(buffer, size);
        return;
    }

    if (msg_pide_hora(msg))
    {
        get_current_time(buffer, size);
        return;
    }

    get_current_date(buffer, size);
}

static int validar_fecha_chars(const char *buffer)
{
    for (int i = 0; buffer[i] != '\0'; i++)
    {
        if (!isdigit((unsigned char)buffer[i]) && buffer[i] != '/' && buffer[i] != ':' && buffer[i] != ' ' &&
                buffer[i] != '-')
        {
            return 0;
        }
    }
    return 1;
}

static int procesar_input_date(const char *msg, char *buffer, int size)
{
    if (safe_strnlen(buffer, (size_t)size) == 0)
    {
        completar_fecha_por_defecto(msg, buffer, size);
    }

    if (!validar_fecha_chars(buffer))
    {
        ui_error("Entrada invalida. Solo se permiten digitos, barras diagonales (/), "
                 "guiones (-) y dos puntos (:).\n");
        return 0;
    }

    if (!es_hora_sola(buffer) && strchr(buffer, '/') != NULL)
    {
        char storage[64];
        convert_display_date_to_storage(buffer, storage, sizeof(storage));
        strncpy_s(buffer, (size_t)size, storage, (size_t)size - 1);
    }

    return 1;
}

/**
 * Valida la entrada de fecha para asegurar el formato correcto,
 * aceptando solo digitos, barras diagonales (/), guiones (-) y dos puntos (:).
 */
void input_date(const char *msg, char *buffer, int size)
{
    while (1)
    {
        ui_printf("%s", msg);

        if (!app_leer_linea(buffer, size))
        {
            return;
        }
        buffer[strcspn(buffer, "\n")] = 0;

        if (procesar_input_date(msg, buffer, size))
        {
            return;
        }
    }
}

static int validar_fecha(const char *fecha)
{
    if (!fecha || safe_strnlen(fecha, 11) != 10)
    {
        return 0;
    }

    for (int i = 0; i < 10; i++)
    {
        if (i == 2 || i == 5)
        {
            if (fecha[i] != '/')
            {
                return 0;
            }
        }
        else if (!isdigit((unsigned char)fecha[i]))
        {
            return 0;
        }
    }
    int dia = (fecha[0] - '0') * 10 + fecha[1] - '0';
    int mes = (fecha[3] - '0') * 10 + fecha[4] - '0';
    return dia >= 1 && dia <= 31 && mes >= 1 && mes <= 12;
}

void fecha_hoy(char *buffer, int size)
{
    time_t ahora = time(NULL);
    struct tm tm_info;
#ifdef _WIN32
    if (localtime_s(&tm_info, &ahora) != 0)
    {
        buffer[0] = '\0';
        return;
    }
#else
    if (!localtime_r(&ahora, &tm_info))
    {
        buffer[0] = '\0';
        return;
    }
#endif
    strftime(buffer, (size_t)size, "%Y-%m-%d", &tm_info);
}

int convertir_fecha_iso(const char *entrada, char *salida, int size)
{
    if (!validar_fecha(entrada) || size < 11)
    {
        return 0;
    }

    char dia[3] = {entrada[0], entrada[1], '\0'};
    char mes[3] = {entrada[3], entrada[4], '\0'};
    char yyyy[5] = {entrada[6], entrada[7], entrada[8], entrada[9], '\0'};

    snprintf(salida, (size_t)size, "%s-%s-%s", yyyy, mes, dia);
    return 1;
}

void pedir_fecha(const char *prompt, char *buffer, int size)
{
    while (1)
    {
        char entrada[32];
        ui_printf("%s", prompt);
        if (!app_leer_linea(entrada, sizeof(entrada)))
        {
            continue;
        }
        entrada[strcspn(entrada, "\r\n")] = '\0';

        if (safe_strnlen(entrada, sizeof(entrada)) == 0)
        {
            fecha_hoy(buffer, size);
            if (safe_strnlen(buffer, (size_t)size) > 0)
            {
                return;
            }
        }

        if (convertir_fecha_iso(entrada, buffer, size))
        {
            return;
        }
        ui_error("Fecha invalida. Use formato DD/MM/AAAA o Enter para hoy.\n");
    }
}

/**
 * Proporciona una representacion legible de la fecha y hora actual para mostrar
 * en interfaces de usuario, mejorando la experiencia al contextualizar acciones
 * con el tiempo.
 */
void get_datetime(char *buffer, int size)
{
    time_t t = time(NULL);
    struct tm tm_struct;
#ifdef _WIN32
    localtime_s(&tm_struct, &t);
#else
    localtime_r(&t, &tm_struct);
#endif
    strftime(buffer, size, "%d/%m/%Y %H:%M", &tm_struct);
}

/**
 * Genera un identificador temporal compacto para usar en nombres de archivos,
 * asegurando unicidad y orden cronologico en exportaciones y backups.
 */
void get_timestamp(char *buffer, int size)
{
    time_t t = time(NULL);
    struct tm tm_struct;
#ifdef _WIN32
    localtime_s(&tm_struct, &t);
#else
    localtime_r(&t, &tm_struct);
#endif
    strftime(buffer, size, "%Y%m%d_%H%M", &tm_struct);
}

/**
 * Verifica la existencia de registros en la base de datos para mantener la
 * integridad referencial y evitar operaciones invalidas que puedan corromper
 * los datos.
 */
int existe_id(const char *tabla, int id)
{
    sqlite3_stmt *stmt;
    char sql[128];

    snprintf(sql, sizeof(sql), "SELECT 1 FROM %s WHERE id=?", tabla);
    if (!db_prepare_stmt(&stmt, sql))
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, id);

    int existe = (sqlite3_step(stmt) == SQLITE_ROW);
    db_stmt_release(stmt);
    return existe;
}

/**
 * Limpia la pantalla de la consola para proporcionar una interfaz limpia y
 * organizada, mejorando la legibilidad de la informacion mostrada.
 */
static void clear_screen_with_ansi(void)
{
    estilo_habilitar_ansi();
    printf("\033[2J\033[3J\033[H");
    fflush(stdout);
}

#ifdef _WIN32
static int clear_windows_console_buffer(HANDLE h_out)
{
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    COORD origin = {0, 0};
    DWORD written = 0;

    if (h_out == INVALID_HANDLE_VALUE || !GetConsoleScreenBufferInfo(h_out, &csbi))
    {
        return 0;
    }

    SHORT window_width = (SHORT)(csbi.srWindow.Right - csbi.srWindow.Left + 1);
    SHORT window_height = (SHORT)(csbi.srWindow.Bottom - csbi.srWindow.Top + 1);

    if (window_width <= 0 || window_height <= 0)
    {
        return 0;
    }

    SMALL_RECT reset_window = {0, 0, (SHORT)(window_width - 1), (SHORT)(window_height - 1)};
    COORD resized_buffer = csbi.dwSize;

    if (resized_buffer.X < window_width)
    {
        resized_buffer.X = window_width;
    }
    resized_buffer.Y = window_height;

    SetConsoleCursorPosition(h_out, origin);
    SetConsoleWindowInfo(h_out, TRUE, &reset_window);
    SetConsoleScreenBufferSize(h_out, resized_buffer);

    if (!GetConsoleScreenBufferInfo(h_out, &csbi))
    {
        return 0;
    }

    DWORD total_cells = (DWORD)csbi.dwSize.X * (DWORD)csbi.dwSize.Y;
    if (!FillConsoleOutputCharacterA(h_out, ' ', total_cells, origin, &written))
    {
        return 0;
    }
    if (!FillConsoleOutputAttribute(h_out, csbi.wAttributes, total_cells, origin, &written))
    {
        return 0;
    }

    return SetConsoleCursorPosition(h_out, origin) != 0;
}
#endif

void clear_screen(void)
{
#ifdef _WIN32
    HANDLE h_out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (clear_windows_console_buffer(h_out))
    {
        clear_screen_with_ansi();
        return;
    }
#endif
    clear_screen_with_ansi();
}

typedef struct
{
    const char *ascii;
    const char *keyword_primary;
    const char *keyword_secondary;
} HeaderAsciiRule;

static int titulo_coincide_regla_ascii(const char *titulo, const HeaderAsciiRule *rule)
{
    if (!titulo || !rule || !rule->keyword_primary)
    {
        return 0;
    }

    if (strstr(titulo, rule->keyword_primary))
    {
        return 1;
    }

    return rule->keyword_secondary && strstr(titulo, rule->keyword_secondary);
}

/**
 * Muestra informacion contextual del usuario y fecha para personalizar la
 * experiencia y registrar el momento de las operaciones, incluyendo arte ASCII
 * contextual.
 */
static const char *obtener_ascii_por_titulo(const char *titulo)
{
    static const HeaderAsciiRule rules[] = {{ASCII_BIENVENIDA, "MI FUTBOL C", NULL},
        {ASCII_CAMISETA, "CAMISETA", "CAMISETAS"},
        {ASCII_CANCHA, "CANCHAS", NULL},
        {ASCII_FUTBOL, "PARTIDO", "PARTIDOS"},
        {ASCII_EQUIPO, "EQUIPOS", NULL},
        {ASCII_ESTADISTICAS, "ESTADISTICA", "ESTADISTICAS"},
        {ASCII_LOGROS, "LOGROS", NULL},
        {ASCII_ANALISIS, "ANALISIS", "EVOLUCION TEMPORAL"},
        {ASCII_BIENESTAR, "BIENESTAR", "WELLNESS"},
        {ASCII_LESIONES, "LESIONES", NULL},
        {ASCII_FINANCIAMIENTO, "FINANCIAMIENTO", NULL},
        {ASCII_EXPORTAR, "EXPORTAR", NULL},
        {ASCII_IMPORTAR, "IMPORTAR", NULL},
        {ASCII_TORNEOS, "TORNEOS", NULL},
        {ASCII_AJUSTES, "AJUSTES", "SETTINGS"},
        {ASCII_TEMPORADA, "TEMPORADA", "SEASON"},
        {ASCII_TIENDAS, "TIENDAS", NULL},
        {ASCII_RECORDATORIOS, "RECORDATORIOS", NULL},
        {ASCII_COLECCIONES, "COLECCIONES", NULL},
        {ASCII_ENTRENADOR_IA, "ENTRENADOR IA", NULL},
        {ASCII_CARRERA, "CARRERA", NULL},
        {ASCII_CALENDARIO, "CALENDARIO", NULL},
        {ASCII_BOTINES, "BOTIN", "BOTINES"},
        {ASCII_RECORDS_RANKINGS, "RECORDS", "RECORDS & RANKINGS"},
        {ASCII_MEDIA, "MEDIA", "REFERENCIAS MULTIMEDIA"}
    };

    for (size_t i = 0; i < sizeof(rules) / sizeof(rules[0]); i++)
    {
        if (titulo_coincide_regla_ascii(titulo, &rules[i]))
        {
            return rules[i].ascii;
        }
    }

    return NULL;
}

static void free_nombre_usuario_if_needed(char *nombre_usuario)
{
    if (nombre_usuario && strcmp(nombre_usuario, "Usuario Desconocido") != 0)
    {
        free(nombre_usuario);
    }
}

#define CABECERA_ANCHO 40


static void imprimir_titulo_enmarcado(const char *titulo)
{
    int columnas = texto_columnas(titulo);
    int interior = columnas + 2 > CABECERA_ANCHO - 2 ? columnas + 2 : CABECERA_ANCHO - 2;

    printf("%s\xE2\x95\x94", estilo(ESTILO_TITULO));
    ui_repetir("\xE2\x95\x90", interior);
    printf("\xE2\x95\x97\n\xE2\x95\x91 %s%*s\xE2\x95\x91\n\xE2\x95\x9A", titulo,
           interior - columnas - 1, "");
    ui_repetir("\xE2\x95\x90", interior);
    printf("\xE2\x95\x9D%s\n", estilo_fin());
}

static void print_header_stdout(const char *ascii, const char *titulo_display,
                                const char *nombre_usuario, const char *fecha, int mostrar_datos)
{
    if (ascii)
    {
        printf("%s%s%s\n", estilo(ESTILO_ACENTO), ascii, estilo_fin());
    }

    int unicode = consola_soporta_unicode();
    if (unicode)
    {
        imprimir_titulo_enmarcado(titulo_display);
    }
    else
    {
        printf("%s%s%s\n", estilo(ESTILO_TITULO), titulo_display, estilo_fin());
    }
    if (mostrar_datos)
    {
        printf(" Usuario: %s\n", nombre_usuario);
        printf(" Fecha  : %s\n", fecha);
    }
    fputs(estilo(ESTILO_ACENTO), stdout);
    ui_repetir(unicode ? "\xE2\x94\x80" : "=", CABECERA_ANCHO);
    printf("%s\n\n", estilo_fin());
}

void print_header(const char *titulo)
{
    char fecha[20];
    get_datetime(fecha, sizeof(fecha));
    char titulo_buf[128];
    const char *titulo_display;

    char *nombre_usuario = get_user_name();
    if (!nombre_usuario)
    {
        nombre_usuario = "Usuario Desconocido";
    }

    uppercase_ascii(titulo, titulo_buf, sizeof(titulo_buf));
    titulo_display = titulo ? titulo_buf : "";
    const char *ascii = obtener_ascii_por_titulo(titulo_display);
    int mostrar_datos = 1;
    if (titulo && strstr(titulo, "LISTADO") != NULL)
    {
        mostrar_datos = 0;
    }

    print_header_stdout(ascii, titulo_display, nombre_usuario, fecha, mostrar_datos);
    free_nombre_usuario_if_needed(nombre_usuario);
}

/**
 * Pausa la ejecucion para permitir al usuario revisar informacion antes de
 * continuar, mejorando la interaccion controlada.
 */
void pause_console(void)
{
    ui_printf("\nPresione ENTER para continuar...");
    app_leer_caracter();
}

/**
 * Solicita confirmacion binaria del usuario para operaciones criticas,
 * previniendo acciones accidentales que puedan afectar datos.
 */
int confirmar(const char *msg)
{
    char linea[16];
    ui_printf("%s (S/N): ", msg);
    if (!fgets(linea, sizeof(linea), stdin))
    {
        return 0;
    }
    size_t len = strlen_s(linea, sizeof(linea));
    if (len > 0 && linea[len - 1] == '\n')
    {
        linea[len - 1] = '\0';
    }
    if (linea[0] == '\0')
    {
        return 0;
    }
    return (linea[0] == 's' || linea[0] == 'S');
}

void secure_zero(void *ptr, size_t size)
{
    if (!ptr || size == 0)
    {
        return;
    }
#if defined(__STDC_VERSION_STRING_H__) && __STDC_VERSION_STRING_H__ >= 202311L
    memset_explicit(ptr, 0, size);
#elif defined(_WIN32)
    SecureZeroMemory(ptr, size);
#else
    /* Ni glibc 2.39 ni newlib traen memset_explicit: el puntero volatile impide
     * que el optimizador quite un memset sobre un buffer que ya no se lee. */
    static void *(*const volatile borrar)(void *, int, size_t) = memset;
    borrar(ptr, 0, size);
#endif
}

int texto_a_int(const char *texto, int defecto)
{
    if (!texto)
    {
        return defecto;
    }
    char *fin = NULL;
    errno = 0;
    long valor = strtol(texto, &fin, 10);
    if (fin == texto || errno == ERANGE || valor < INT_MIN || valor > INT_MAX)
    {
        return defecto;
    }
    return (int)valor;
}

double texto_a_double(const char *texto, double defecto)
{
    if (!texto)
    {
        return defecto;
    }
    char *fin = NULL;
    errno = 0;
    double valor = strtod(texto, &fin);
    if (fin == texto || errno == ERANGE || !isfinite(valor))
    {
        return defecto;
    }
    return valor;
}

int leer_contrasena_no_vacia(const char *prompt, char *buffer, int size)
{
    if (!buffer || size <= 1)
    {
        return 0;
    }

    while (1)
    {
        ui_printf("%s", prompt);
        int pos = 0;
        int done = 0;

        memset(buffer, 0, (size_t)size);

        while (!done)
        {
#ifdef _WIN32
            int ch = _getch();
            registrar_lectura(ch != EOF);
#else
            struct termios oldt;
            struct termios newt;
            int ch;

            if (tcgetattr(STDIN_FILENO, &oldt) != 0)
            {
                return 0;
            }
            newt = oldt;
            newt.c_lflag &= (unsigned int)~(ECHO | ICANON);
            tcsetattr(STDIN_FILENO, TCSANOW, &newt);
            ch = app_leer_caracter();
            tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
#endif

            if (ch == '\r' || ch == '\n')
            {
                done = 1;
                ui_printf("\n");
            }
            else if ((ch == 8 || ch == 127) && pos > 0)
            {
                pos--;
                buffer[pos] = '\0';
                ui_printf("\b \b");
            }
            else if (ch >= 32 && ch <= 126 && pos < (size - 1))
            {
                buffer[pos++] = (char)ch;
                buffer[pos] = '\0';
                ui_printf("*");
            }
        }

        if (safe_strnlen(buffer, (size_t)size) >= 4)
        {
            return 1;
        }

        ui_printf("La contrasena debe tener al menos 4 caracteres.\n");
    }
}

/**
 * Adapta fechas del almacenamiento interno a un formato amigable para la
 * visualizacion, permitiendo flexibilidad en formatos futuros.
 */
void format_date_for_display(const char *input_date, char *output_buffer, int buffer_size)
{
    if (!input_date || buffer_size <= 0)
    {
        return;
    }

    if (safe_strnlen(input_date, (size_t)buffer_size) >= 10 && input_date[4] == '-' &&
            input_date[7] == '-')
    {
        char fecha[16];
        fecha[0] = input_date[8];
        fecha[1] = input_date[9];
        fecha[2] = '/';
        fecha[3] = input_date[5];
        fecha[4] = input_date[6];
        fecha[5] = '/';
        fecha[6] = input_date[0];
        fecha[7] = input_date[1];
        fecha[8] = input_date[2];
        fecha[9] = input_date[3];
        fecha[10] = '\0';

        if (input_date[10] == ' ')
        {
            snprintf(output_buffer, (size_t)buffer_size, "%s%s", fecha, input_date + 10);
        }
        else
        {
            strncpy_s(output_buffer, buffer_size, fecha, buffer_size - 1);
        }
        return;
    }

    strncpy_s(output_buffer, buffer_size, input_date, buffer_size - 1);
}

void format_date_with_weekday_for_display(const char *input_date, char *output_buffer,
        int buffer_size)
{
    static const char *dias_semana[] = {"Domingo", "Lunes",   "Martes", "Miercoles",
                                        "Jueves",  "Viernes", "Sabado"
                                       };

    if (!output_buffer || buffer_size <= 0)
    {
        return;
    }

    output_buffer[0] = '\0';
    if (!input_date)
    {
        return;
    }

    char fecha_formateada[32] = {0};
    format_date_for_display(input_date, fecha_formateada, sizeof(fecha_formateada));
    if (fecha_formateada[0] == '\0')
    {
        return;
    }

    if (safe_strnlen(fecha_formateada, sizeof(fecha_formateada)) >= 10)
    {
        int dia = 0;
        int mes = 0;
        int anio = 0;
#if defined(_WIN32) && defined(_MSC_VER)
        if (sscanf_s(fecha_formateada, "%2d/%2d/%4d", &dia, &mes, &anio) == 3)
#else
        if (sscanf(fecha_formateada, "%2d/%2d/%4d", &dia, &mes, &anio) == 3)
#endif
        {
            struct tm tm_fecha = {0};
            tm_fecha.tm_mday = dia;
            tm_fecha.tm_mon = mes - 1;
            tm_fecha.tm_year = anio - 1900;

            if (mktime(&tm_fecha) != (time_t)-1 && tm_fecha.tm_wday >= 0 && tm_fecha.tm_wday <= 6)
            {
                snprintf(output_buffer, (size_t)buffer_size, "%s %s", dias_semana[tm_fecha.tm_wday],
                         fecha_formateada);
                return;
            }
        }
    }

    strncpy_s(output_buffer, buffer_size, fecha_formateada, _TRUNCATE);
}

/**
 * Convierte fechas ingresadas por el usuario a un formato interno consistente,
 * facilitando el almacenamiento y procesamiento uniforme.
 */
void convert_display_date_to_storage(const char *display_date, char *storage_buffer,
                                     int buffer_size)
{
    if (!display_date || buffer_size <= 0)
    {
        return;
    }

    if (strchr(display_date, '/') != NULL && safe_strnlen(display_date, (size_t)buffer_size) >= 10)
    {
        char yyyy[5] = {display_date[6], display_date[7], display_date[8], display_date[9], '\0'};
        char mm[3] = {display_date[3], display_date[4], '\0'};
        char dd[3] = {display_date[0], display_date[1], '\0'};

        if (display_date[10] == ' ')
        {
            snprintf(storage_buffer, (size_t)buffer_size, "%s-%s-%s%s", yyyy, mm, dd,
                     display_date + 10);
        }
        else
        {
            snprintf(storage_buffer, (size_t)buffer_size, "%s-%s-%s", yyyy, mm, dd);
        }
        return;
    }

    strncpy_s(storage_buffer, buffer_size, display_date, buffer_size - 1);
}

/**
 * Normaliza cadenas de texto removiendo caracteres acentuados para asegurar
 * compatibilidad con sistemas que no los soportan y mejorar la consistencia en
 * busquedas.
 */
char *remover_tildes(const char *str)
{
    static char buffer[256];
    size_t j = 0;

    if (!str)
    {
        buffer[0] = '\0';
        return buffer;
    }

    const unsigned char acentos[][3] = {{0xE1, 0xC1, 'a'}, {0xE9, 0xC9, 'e'}, {0xED, 0xCD, 'i'},
        {0xF3, 0xD3, 'o'}, {0xFA, 0xDA, 'u'}, {0xF1, 0xD1, 'n'},
        {0xFC, 0xDC, 'u'}
    };

    const char *p = str;
    while (*p != '\0' && j < sizeof(buffer) - 1)
    {
        unsigned char c = (unsigned char)*p++;
        char out = (char)c;

        for (size_t i = 0; i < sizeof(acentos) / sizeof(acentos[0]); i++)
        {
            if (c == acentos[i][0] || c == acentos[i][1])
            {
                out = (char)acentos[i][2];
                break;
            }
        }

        buffer[j++] = out;
    }
    buffer[j] = '\0';
    return buffer;
}

void sanitizar_ascii_basico(const char *src, char *dst, size_t dst_size)
{
    if (!dst || dst_size == 0)
    {
        return;
    }

    dst[0] = '\0';
    if (!src)
    {
        return;
    }

    size_t limit = safe_strnlen(src, dst_size - 1);
    for (size_t i = 0; i < limit; i++)
    {
        unsigned char c = (unsigned char)src[i];

        if (c >= 32 && c <= 126)
        {
            dst[i] = (char)c;
        }
        else if (c == '\n' || c == '\r' || c == '\t')
        {
            dst[i] = ' ';
        }
        else
        {
            dst[i] = '?';
        }
    }

    dst[limit] = '\0';
}

/* Cantidad de buffers del anillo usado por html_texto(). */
#define HTML_ESCAPE_SLOTS 16
/* Longitud maxima por celda escapada. */
#define HTML_ESCAPE_LEN 512

void html_escape_a(char *dest, size_t tam, const char *src)
{
    size_t usado = 0;

    if (!dest || tam == 0)
    {
        return;
    }

    dest[0] = '\0';
    if (!src)
    {
        return;
    }

    for (const char *p = src; *p != '\0' && usado + 1 < tam; p++)
    {
        const char *entidad = NULL;

        switch (*p)
        {
        case '&':
            entidad = "&amp;";
            break;
        case '<':
            entidad = "&lt;";
            break;
        case '>':
            entidad = "&gt;";
            break;
        case '"':
            entidad = "&quot;";
            break;
        case '\'':
            entidad = "&#39;";
            break;
        default:
            break;
        }

        if (!entidad)
        {
            dest[usado++] = *p;
            continue;
        }

        size_t largo = safe_strnlen(entidad, 8);
        if (usado + largo >= tam)
        {
            break;
        }

        memcpy(dest + usado, entidad, largo);
        usado += largo;
    }

    dest[usado] = '\0';
}

const char *html_texto(const char *texto)
{
    static char slots[HTML_ESCAPE_SLOTS][HTML_ESCAPE_LEN];
    static unsigned siguiente = 0;

    unsigned slot = siguiente % HTML_ESCAPE_SLOTS;
    siguiente = (siguiente + 1) % HTML_ESCAPE_SLOTS;

    html_escape_a(slots[slot], HTML_ESCAPE_LEN, texto);
    return slots[slot];
}

const char *json_texto(const char *texto)
{
    static char slots[HTML_ESCAPE_SLOTS][HTML_ESCAPE_LEN];
    static unsigned siguiente = 0;
    char *dest = slots[siguiente];
    siguiente = (siguiente + 1) % HTML_ESCAPE_SLOTS;

    size_t n = 0;
    const char *p = texto ? texto : "";
    while (*p && n + 3 < HTML_ESCAPE_LEN)
    {
        if (*p == '"' || *p == '\\')
        {
            dest[n++] = '\\';
        }
        dest[n++] = (unsigned char)*p < 0x20 ? ' ' : *p;
        p++;
    }
    dest[n] = '\0';
    return dest;
}

const char *csv_texto(const char *texto)
{
    static char slots[HTML_ESCAPE_SLOTS][2048];
    static unsigned siguiente = 0;
    if (!texto)
    {
        return "";
    }
    if (!strpbrk(texto, ",\"\r\n"))
    {
        return texto;
    }

    char *dest = slots[siguiente];
    siguiente = (siguiente + 1) % HTML_ESCAPE_SLOTS;
    size_t n = 0;
    dest[n++] = '"';
    /* Lugar para un caracter doble, la comilla final y el cero. */
    const char *p = texto;
    while (*p && n < sizeof(slots[0]) - 4)
    {
        if (*p == '"')
        {
            dest[n++] = '"';
        }
        /* El importador lee un registro por linea. */
        dest[n++] = *p == '\r' || *p == '\n' ? ' ' : *p;
        p++;
    }
    dest[n++] = '"';
    dest[n] = '\0';
    return dest;
}

/**
 * Convierte un valor de resultado a texto
 *
 * @param resultado El valor numerico del resultado
 * @return La representacion textual del resultado
 */
const char *resultado_to_text(int resultado)
{
    static const char *lookup[] = {[1] = "VICTORIA", [2] = "EMPATE", [3] = "DERROTA"};
    if (resultado >= 1 && resultado <= 3)
    {
        return lookup[resultado];
    }
    return "DESCONOCIDO";
}

const char *resultado_con_color(int resultado)
{
    static char textos[4][64];
    static int turno = 0;
    char *texto = textos[turno++ % 4];

    snprintf(texto, sizeof(textos[0]), "%s%s%s", estilo(estilo_de_resultado(resultado)),
             resultado_to_text(resultado), estilo_fin());
    return texto;
}

/**
 * Convierte un valor de clima a texto
 *
 * @param clima El valor numerico del clima
 * @return La representacion textual del clima
 */
const char *clima_to_text(int clima)
{
    static const char *clima_names[] = {[1] = "Despejado",      [2] = "Nublado",
                                        [3] = "Lluvia",         [4] = "Ventoso",
                                        [5] = "Mucho Calor",    [6] = "Mucho Frio",
                                        [7] = "Frio",           [8] = "Calor",
                                        [9] = "Llovizna leve",  [10] = "Lluvia Moderada",
                                        [11] = "Lluvia fuerte", [12] = "Cancha inundada"
                                       };
    if (clima >= 1 && clima <= 12)
    {
        return clima_names[clima];
    }
    return "DESCONOCIDO";
}

/**
 * Convierte un valor de dia a texto
 *
 * @param dia El valor numerico del dia
 * @return La representacion textual del dia
 */
const char *dia_to_text(int dia)
{
    static const char *lookup[] = {[1] = "Madrugada", [2] = "Manana",    [3] = "Mediodia",
                                   [4] = "Tarde",     [5] = "Atardecer", [6] = "Noche"
                                  };
    if (dia >= 1 && dia <= 6)
    {
        return lookup[dia];
    }
    return "DESCONOCIDO";
}

const char *get_clima_case_sql(void)
{
    return "CASE WHEN clima = 1 THEN 'Despejado' WHEN clima = 2 THEN 'Nublado' "
           "WHEN clima = 3 THEN 'Lluvia' WHEN clima = 4 THEN 'Ventoso' WHEN "
           "clima = 5 THEN 'Mucho Calor' WHEN clima = 6 THEN 'Mucho Frio' WHEN "
           "clima = 7 THEN 'Frio' WHEN clima = 8 THEN 'Calor' WHEN clima = 9 "
           "THEN 'Llovizna leve' WHEN clima = 10 THEN 'Lluvia Moderada' WHEN "
           "clima = 11 THEN 'Lluvia fuerte' WHEN clima = 12 THEN 'Cancha "
           "inundada' END";
}

const char *get_nivel_case_sql(const char *columna)
{
    static char sql[256];
    snprintf(sql, sizeof(sql),
             "CASE WHEN %s <= 3 THEN 'Bajo (1-3)' WHEN %s <= 7 THEN 'Medio "
             "(4-7)' ELSE 'Alto (8-10)' END",
             columna, columna);
    return sql;
}

/**
 * Obtiene el nombre de una entidad por su ID desde la base de datos.
 * Funcion generica para evitar duplicacion de codigo en consultas SQL comunes.
 *
 * @param tabla Nombre de la tabla (ej: "camiseta", "torneo", "cancha")
 * @param id ID de la entidad a buscar
 * @param buffer Buffer donde se almacenara el nombre encontrado
 * @param size Tamano maximo del buffer
 * @return 1 si se encontro la entidad, 0 si no se encontro
 */
int obtener_nombre_entidad(const char *tabla, int id, char *buffer, size_t size)
{
    sqlite3_stmt *stmt;
    char sql[256];

    if (!tabla || !buffer || size == 0)
    {
        return 0;
    }

    snprintf(sql, sizeof(sql), "SELECT nombre FROM %s WHERE id = ?", tabla);

    if (!db_prepare_stmt(&stmt, sql))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, id);

    int found = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *nombre = (const char *)sqlite3_column_text(stmt, 0);
        if (nombre)
        {
            snprintf(buffer, size, "%s", nombre);
            found = 1;
        }
    }

    db_stmt_release(stmt);
    return found;
}

long long obtener_siguiente_id(const char *tabla)
{
    sqlite3_stmt *stmt;
    char sql[512];

    if (!tabla)
    {
        return 1;
    }

    for (size_t i = 0; tabla[i] != '\0'; i++)
    {
        unsigned char ch = (unsigned char)tabla[i];
        if (!(isalnum(ch) || ch == '_'))
        {
            return 1;
        }
    }

    /* Devuelve el menor ID positivo libre (reutiliza huecos). Recorre los IDs
     * en orden y corta en el primer hueco, en lugar de un LEFT JOIN de la
     * tabla consigo misma. */
    snprintf(sql, sizeof(sql), "SELECT id FROM %s WHERE id > 0 ORDER BY id", tabla);

    if (!db_prepare_stmt(&stmt, sql))
    {
        return 1;
    }

    long long esperado = 1;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        long long id = sqlite3_column_int64(stmt, 0);
        if (id > esperado)
        {
            break;
        }
        if (id == esperado)
        {
            esperado++;
        }
    }
    db_stmt_release(stmt);
    return esperado;
}

int hay_registros(const char *tabla)
{
    sqlite3_stmt *stmt;
    char sql[256];

    if (!tabla)
    {
        return 0;
    }

    snprintf(sql, sizeof(sql), "SELECT COUNT(*) FROM %s", tabla);
    if (!db_prepare_stmt(&stmt, sql))
    {
        return 0;
    }

    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        count = sqlite3_column_int(stmt, 0);
    }
    db_stmt_release(stmt);

    return count > 0;
}

int contar_registros_activos(const char *tabla)
{
    sqlite3_stmt *stmt;
    char sql[256];
    int total = 0;

    if (!tabla)
    {
        return 0;
    }

    snprintf(sql, sizeof(sql), "SELECT COUNT(*) FROM %s WHERE IFNULL(activa, 1) = 1", tabla);
    if (!db_prepare_stmt(&stmt, sql))
    {
        return 0;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        total = sqlite3_column_int(stmt, 0);
    }
    db_stmt_release(stmt);

    return total;
}

int sorteo_contar(const char *tabla, int sorteados)
{
    sqlite3_stmt *stmt;
    char sql[256];
    int total = 0;

    if (!tabla)
    {
        return 0;
    }

    snprintf(sql, sizeof(sql),
             "SELECT COUNT(*) FROM %s WHERE IFNULL(sorteada, 0) = ? AND IFNULL(activa, 1) = 1",
             tabla);
    if (!db_prepare_stmt(&stmt, sql))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, sorteados ? 1 : 0);
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        total = sqlite3_column_int(stmt, 0);
    }
    db_stmt_release(stmt);

    return total;
}

int sorteo_reiniciar(const char *tabla)
{
    sqlite3_stmt *stmt;
    char sql[256];
    int cambios = -1;

    if (!tabla)
    {
        return -1;
    }

    snprintf(sql, sizeof(sql), "UPDATE %s SET sorteada = 0 WHERE IFNULL(activa, 1) = 1", tabla);
    if (!db_prepare_stmt(&stmt, sql))
    {
        return -1;
    }

    if (sqlite3_step(stmt) == SQLITE_DONE)
    {
        cambios = sqlite3_changes(db);
    }
    db_stmt_release(stmt);

    return cambios;
}

int sorteo_tomar_pendiente(const char *tabla, char *nombre_out, int nombre_size)
{
    sqlite3_stmt *stmt;
    char sql[320];
    int id = -1;
    int pendientes;

    if (!tabla || !nombre_out || nombre_size <= 0)
    {
        return -1;
    }

    nombre_out[0] = '\0';

    pendientes = sorteo_contar(tabla, 0);
    if (pendientes <= 0)
    {
        return -1;
    }

    snprintf(sql, sizeof(sql),
             "SELECT id, nombre FROM %s WHERE IFNULL(sorteada, 0) = 0 AND IFNULL(activa, 1) = 1 "
             "LIMIT 1 OFFSET ?", tabla);
    if (!db_prepare_stmt(&stmt, sql))
    {
        return -1;
    }

    sqlite3_bind_int(stmt, 1, secure_rand_range(pendientes));
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *nombre = (const char *)sqlite3_column_text(stmt, 1);
        id = sqlite3_column_int(stmt, 0);
        snprintf(nombre_out, (size_t)nombre_size, "%s", nombre ? nombre : "");
    }
    db_stmt_release(stmt);

    if (id < 0)
    {
        return -1;
    }

    snprintf(sql, sizeof(sql), "UPDATE %s SET sorteada = 1 WHERE id = ?", tabla);
    if (db_prepare_stmt(&stmt, sql))
    {
        sqlite3_bind_int(stmt, 1, id);
        db_stmt_ejecutar(stmt);
    }

    return id;
}

int obtener_id_por_nombre(const char *tabla, const char *nombre)
{
    sqlite3_stmt *stmt;
    char sql[256];

    if (!tabla || !nombre)
    {
        return -1;
    }

    snprintf(sql, sizeof(sql), "SELECT id FROM %s WHERE nombre = ?", tabla);
    if (!db_prepare_stmt(&stmt, sql))
    {
        return -1;
    }
    sqlite3_bind_text(stmt, 1, nombre, -1, DB_TRANSIENT);

    int id = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        id = sqlite3_column_int(stmt, 0);
    }
    db_stmt_release(stmt);

    return id;
}

void listar_entidades(const char *tabla, const char *titulo, const char *mensaje_vacio)
{
    if (!tabla || !titulo || !mensaje_vacio)
    {
        return;
    }

    clear_screen();
    print_header(titulo);

    sqlite3_stmt *stmt;
    char sql[256];
    const char *nombre = "nombre";
    if (strcmp(tabla, "media") == 0)
    {
        nombre = "titulo";
    }
    else if (strcmp(tabla, "equipamiento_historial") == 0)
    {
        nombre = "TRIM(marca || ' ' || modelo)";
    }
    snprintf(sql, sizeof(sql), "SELECT id, %s FROM %s ORDER BY id", nombre, tabla);
    if (!db_prepare_stmt(&stmt, sql))
    {
        pause_console();
        return;
    }

    int hay = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        ui_printf_centered_line("%d - %s", sqlite3_column_int(stmt, 0),
                                sqlite3_column_text(stmt, 1));
        hay = 1;
    }

    if (!hay)
    {
        ui_printf_centered_line("%s", mensaje_vacio);
    }

    db_stmt_release(stmt);
    pause_console();
}

int seleccionar_id_existente(const char *tabla, const char *entidad_plural, const char *titulo,
                             const char *mensaje_vacio, const char *prompt, const char *entidad)
{
    if (!hay_registros(tabla))
    {
        mostrar_no_hay_registros(entidad_plural);
        pause_console();
        return 0;
    }

    listar_entidades(tabla, titulo, mensaje_vacio);

    int id = input_int(prompt);
    if (id <= 0 || !existe_id(tabla, id))
    {
        if (id > 0)
        {
            mostrar_no_existe(entidad);
        }
        pause_console();
        return 0;
    }
    return id;
}

int input_int_rango(const char *msg, int min, int max)
{
    int valor;
    do
    {
        valor = input_int(msg);
        if (valor < min || valor > max)
        {
            printf("Ingrese un valor entre %d y %d.\n", min, max);
            /* Con la entrada cerrada no va a llegar ninguno. */
            if (feof(stdin))
            {
                return min;
            }
        }
    }
    while (valor < min || valor > max);
    return valor;
}

void input_string_default(const char *msg, const char *default_val, char *buffer, int size)
{
    printf("%s [%s]: ", msg, default_val);
    input_string("", buffer, size);
    if (buffer[0] == '\0')
    {
        strncpy_s(buffer, (size_t)size, default_val, _TRUNCATE);
    }
}

double input_double_default(const char *msg, double default_val, double min_val)
{
    printf("%s [%.2f]: ", msg, default_val);
    double v = leer_double("", default_val, 1);
    return (v < min_val) ? default_val : v;
}

void mostrar_no_hay_registros(const char *entidad)
{
    if (!entidad)
    {
        return;
    }
    size_t len = safe_strnlen(entidad, SIZE_MAX);
    printf("No hay %s registrad%s.\n", entidad,
           (entidad[len - 1] == 'a' || entidad[len - 1] == 'o') ? "o" : "os");
}

void mostrar_no_existe(const char *entidad)
{
    if (!entidad)
    {
        return;
    }
    ui_error("El %s no existe.\n", entidad);
}

void mostrar_error_operacion(const char *entidad, const char *operacion)
{
    if (!entidad || !operacion)
    {
        return;
    }
    ui_error("Error al %s el %s.\n", operacion, entidad);
}

void mostrar_pantalla(const char *titulo)
{
    clear_screen();
    print_header(titulo);
}

char *trim_trailing_spaces(char *str)
{
    if (!str)
    {
        return str;
    }

    size_t len = safe_strnlen(str, SIZE_MAX);
    while (len > 0 && (str[len - 1] == ' ' || str[len - 1] == '\t' || str[len - 1] == '\n' ||
                       str[len - 1] == '\r'))
    {
        str[--len] = '\0';
    }
    return str;
}

sqlite3_stmt *execute_query(const char *sql)
{
    sqlite3_stmt *stmt;
    if (!db_prepare_stmt(&stmt, sql))
    {
        return NULL;
    }
    return stmt;
}

int list_available_teams(const char *no_records_msg, int pause_on_empty)
{
    sqlite3_stmt *stmt;
    const char *sql = "SELECT id, nombre FROM equipo ORDER BY id;";

    if (db_prepare_stmt(&stmt, sql))
    {
        ui_printf_centered_line("=== EQUIPOS DISPONIBLES ===");
        ui_printf("\n");

        int found = 0;
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            found = 1;
            int id = sqlite3_column_int(stmt, 0);
            const char *nombre = (const char *)sqlite3_column_text(stmt, 1);
            ui_printf_centered_line("%d. %s", id, nombre);
        }

        if (!found)
        {
            mostrar_no_hay_registros(no_records_msg);
            db_stmt_release(stmt);
            if (pause_on_empty)
            {
                pause_console();
            }
            return 0;
        }
        db_stmt_release(stmt);
        return 1;
    }

    if (pause_on_empty)
    {
        pause_console();
    }
    return 0;
}

int select_team_id(const char *prompt, const char *no_records_msg, int pause_on_error)
{
    if (!list_available_teams(no_records_msg, pause_on_error))
    {
        return 0;
    }
    int equipo_id = input_int(prompt);
    if (equipo_id == 0)
    {
        return 0;
    }
    if (!existe_id("equipo", equipo_id))
    {
        ui_error("ID de equipo invalido.\n");
        if (pause_on_error)
        {
            pause_console();
        }
        return 0;
    }
    return equipo_id;
}

void write_csv_header(FILE *f, const char *header)
{
    fprintf(f, "%s\n", header);
}

static char *get_trimmed_cancha_from_stmt(sqlite3_stmt *stmt)
{
    char *cancha_trimmed = strdup((const char *)sqlite3_column_text(stmt, 0));
    trim_trailing_spaces(cancha_trimmed);
    return cancha_trimmed;
}

void write_partido_csv_row(FILE *f, sqlite3_stmt *stmt)
{
    char *cancha_trimmed = get_trimmed_cancha_from_stmt(stmt);
    int atajaste_raw = sqlite3_column_int(stmt, 12);
    if (sqlite3_column_type(stmt, 12) == SQLITE_NULL || atajaste_raw == 0)
    {
        fprintf(
            f, "%s,%s,%d,%d,%s,%s,%s,%s,%d,%d,%d,%s,%s\n", csv_texto(cancha_trimmed),
            csv_texto((const char *)sqlite3_column_text(stmt, 1)), sqlite3_column_int(stmt, 2), sqlite3_column_int(stmt, 3),
            csv_texto((const char *)sqlite3_column_text(stmt, 4)), csv_texto(resultado_to_text(sqlite3_column_int(stmt, 5))),
            csv_texto(clima_to_text(sqlite3_column_int(stmt, 6))), csv_texto(dia_to_text(sqlite3_column_int(stmt, 7))),
            sqlite3_column_int(stmt, 8), sqlite3_column_int(stmt, 9), sqlite3_column_int(stmt, 10),
            csv_texto((const char *)sqlite3_column_text(stmt, 11)), csv_texto("-"));
    }
    else
    {
        fprintf(
            f, "%s,%s,%d,%d,%s,%s,%s,%s,%d,%d,%d,%s,%d\n", csv_texto(cancha_trimmed),
            csv_texto((const char *)sqlite3_column_text(stmt, 1)), sqlite3_column_int(stmt, 2), sqlite3_column_int(stmt, 3),
            csv_texto((const char *)sqlite3_column_text(stmt, 4)), csv_texto(resultado_to_text(sqlite3_column_int(stmt, 5))),
            csv_texto(clima_to_text(sqlite3_column_int(stmt, 6))), csv_texto(dia_to_text(sqlite3_column_int(stmt, 7))),
            sqlite3_column_int(stmt, 8), sqlite3_column_int(stmt, 9), sqlite3_column_int(stmt, 10),
            csv_texto((const char *)sqlite3_column_text(stmt, 11)), atajaste_raw);
    }
    free(cancha_trimmed);
}

void write_partido_txt_row(FILE *f, sqlite3_stmt *stmt)
{
    char *cancha_trimmed = get_trimmed_cancha_from_stmt(stmt);
    int atajaste_val = sqlite3_column_int(stmt, 12);
    const char *atajaste_txt;
    if (sqlite3_column_type(stmt, 12) == SQLITE_NULL || atajaste_val == 0)
    {
        atajaste_txt = "-";
    }
    else
    {
        atajaste_txt = (atajaste_val == 1) ? "SI" : "NO";
    }
    fprintf(f,
            "%s | %s | G:%d A:%d | %s | Res:%s Cli:%s Dia:%s RG:%d Can:%d EA:%d "
            "| Atajaste:%s | %s\n",
            cancha_trimmed, sqlite3_column_text(stmt, 1), sqlite3_column_int(stmt, 2),
            sqlite3_column_int(stmt, 3), sqlite3_column_text(stmt, 4),
            resultado_to_text(sqlite3_column_int(stmt, 5)),
            clima_to_text(sqlite3_column_int(stmt, 6)), dia_to_text(sqlite3_column_int(stmt, 7)),
            sqlite3_column_int(stmt, 8), sqlite3_column_int(stmt, 9), sqlite3_column_int(stmt, 10),
            atajaste_txt, sqlite3_column_text(stmt, 11));
    free(cancha_trimmed);
}

void write_partido_json_object(cJSON *item, sqlite3_stmt *stmt)
{
    char *cancha_trimmed = get_trimmed_cancha_from_stmt(stmt);

    cJSON_AddStringToObject(item, "cancha", cancha_trimmed);
    cJSON_AddStringToObject(item, "fecha", (const char *)sqlite3_column_text(stmt, 1));
    cJSON_AddNumberToObject(item, "goles", sqlite3_column_int(stmt, 2));
    cJSON_AddNumberToObject(item, "asistencias", sqlite3_column_int(stmt, 3));
    cJSON_AddStringToObject(item, "camiseta", (const char *)sqlite3_column_text(stmt, 4));
    cJSON_AddStringToObject(item, "resultado", resultado_to_text(sqlite3_column_int(stmt, 5)));
    cJSON_AddStringToObject(item, "clima", clima_to_text(sqlite3_column_int(stmt, 6)));
    cJSON_AddStringToObject(item, "dia", dia_to_text(sqlite3_column_int(stmt, 7)));
    cJSON_AddNumberToObject(item, "rendimiento_general", sqlite3_column_int(stmt, 8));
    cJSON_AddNumberToObject(item, "cansancio", sqlite3_column_int(stmt, 9));
    cJSON_AddNumberToObject(item, "estado_animo", sqlite3_column_int(stmt, 10));
    cJSON_AddStringToObject(item, "comentario_personal",
                            (const char *)sqlite3_column_text(stmt, 11));
    int atajaste_j = sqlite3_column_int(stmt, 12);
    if (sqlite3_column_type(stmt, 12) == SQLITE_NULL || atajaste_j == 0)
    {
        cJSON_AddNumberToObject(item, "atajaste_todo_el_partido", -1);
    }
    else
    {
        cJSON_AddNumberToObject(item, "atajaste_todo_el_partido", atajaste_j);
    }

    free(cancha_trimmed);
}

/* Resultado como insignia de color, solo para el reporte HTML. */
static const char *resultado_badge_html(int resultado)
{
    switch (resultado)
    {
    case 1:
        return "<span class=\"badge badge-green\">Victoria</span>";
    case 2:
        return "<span class=\"badge badge-yellow\">Empate</span>";
    case 3:
        return "<span class=\"badge badge-red\">Derrota</span>";
    default:
        return "<span class=\"badge badge-gray\">N/A</span>";
    }
}

void write_partido_html_row(FILE *f, sqlite3_stmt *stmt)
{
    char *cancha_trimmed = get_trimmed_cancha_from_stmt(stmt);
    int atajaste_h = sqlite3_column_int(stmt, 12);
    const char *atajaste_html;
    if (sqlite3_column_type(stmt, 12) == SQLITE_NULL || atajaste_h == 0)
    {
        atajaste_html = "-";
    }
    else
    {
        atajaste_html = (atajaste_h == 1) ? "SI" : "NO";
    }
    fprintf(f,
            "<tr><td>%s</td><td>%s</td><td>%d</td><td>%d</td><td>%s</td><td>%s</"
            "td><td>%s</td><td>%s</td><td>%d</td><td>%d</td><td>%d</td><td>%s</"
            "td><td>%s</td></tr>",
            html_texto(cancha_trimmed), html_texto((const char *)sqlite3_column_text(stmt, 1)),
            sqlite3_column_int(stmt, 2), sqlite3_column_int(stmt, 3),
            html_texto((const char *)sqlite3_column_text(stmt, 4)),
            resultado_badge_html(sqlite3_column_int(stmt, 5)),
            clima_to_text(sqlite3_column_int(stmt, 6)), dia_to_text(sqlite3_column_int(stmt, 7)),
            sqlite3_column_int(stmt, 8), sqlite3_column_int(stmt, 9), sqlite3_column_int(stmt, 10),
            html_texto((const char *)sqlite3_column_text(stmt, 11)), atajaste_html);
    free(cancha_trimmed);
}

void mostrar_record_simple(const char *titulo, const char *sql)
{
    sqlite3_stmt *stmt = execute_query(sql);
    if (!stmt)
    {
        return;
    }

    printf("\n%s\n", titulo);
    printf("----------------------------------------\n");

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        printf("Valor: %d\n", sqlite3_column_int(stmt, 0));
        if (sqlite3_column_count(stmt) > 1)
        {
            printf("Camiseta: %s\n", sqlite3_column_text(stmt, 1));
        }
        if (sqlite3_column_count(stmt) > 2)
        {
            printf("Fecha: %s\n", sqlite3_column_text(stmt, 2));
        }
    }
    else
    {
        mostrar_no_hay_registros("datos disponibles");
    }
    db_stmt_release(stmt);
}

/* Los menus que exportan varios archivos lo comparan para no informar exito si alguno fallo. */
static int exportaciones_fallidas = 0;

int app_exportaciones_fallidas(void)
{
    return exportaciones_fallidas;
}

void app_informar_fin_exportacion(int fallidas_antes, const char *mensaje_exito)
{
    int fallidas = exportaciones_fallidas - fallidas_antes;
    if (fallidas > 0)
    {
        ui_error("La exportacion termino con %d archivo(s) sin escribir: revise los errores anteriores.\n",
                 fallidas);
        return;
    }
    printf("%s\n", mensaje_exito);
}

int app_cerrar_exportacion(FILE *archivo, const char *ruta, const char *prefijo_exito)
{
    if (!app_fclose_escritura(archivo))
    {
        exportaciones_fallidas++;
        ui_error("Error: no se pudo escribir el archivo %s\n", ruta);
        return 0;
    }
    printf("%s%s\n", prefijo_exito, ruta);
    return 1;
}

void exportar_record_simple_csv(const char *titulo, const char *sql, const char *filename)
{
    FILE *file = abrir_archivo_exportacion(filename, "Error al crear el archivo");
    if (!file)
    {
        return;
    }

    fprintf(file, "%s\n", titulo);
    fprintf(file, "Valor,Camiseta,Fecha\n");

    sqlite3_stmt *stmt = execute_query(sql);
    if (stmt && sqlite3_step(stmt) == SQLITE_ROW)
    {
        fprintf(file, "%d,%s,%s\n", sqlite3_column_int(stmt, 0), csv_texto((const char *)sqlite3_column_text(stmt, 1)),
                csv_texto((const char *)sqlite3_column_text(stmt, 2)));
    }

    if (stmt)
    {
        db_stmt_release(stmt);
    }
    app_cerrar_exportacion(file, get_export_path(filename), "Exportado a ");
}

void exportar_partido_especifico_csv(const char *order_by, const char *filename)
{
    if (!has_records("partido"))
    {
        mostrar_no_hay_registros("partidos para exportar");
        return;
    }
    FILE *f = abrir_archivo_exportacion(filename, "Error al crear el archivo");
    if (!f)
    {
        return;
    }
    write_csv_header(f, "Cancha,Fecha,Goles,Asistencias,Camiseta,Resultado,Clima,Dia,"
                     "Rendimiento_General,Cansancio,Estado_Animo,Comentario_Personal,Atajaste");
    sqlite3_stmt *stmt = prepare_partido_query(order_by);
    if (stmt)
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            write_partido_csv_row(f, stmt);
        }
        db_stmt_release(stmt);
    }
    app_cerrar_exportacion(f, get_export_path(filename), "Archivo exportado a: ");
}

void exportar_partido_especifico_txt(const char *order_by, const char *filename, const char *title)
{
    if (!has_records("partido"))
    {
        mostrar_no_hay_registros("partidos para exportar");
        return;
    }
    FILE *f = abrir_archivo_exportacion(filename, "Error al crear el archivo");
    if (!f)
    {
        return;
    }
    fprintf(f, "%s\n\n", title);
    sqlite3_stmt *stmt = prepare_partido_query(order_by);
    if (stmt)
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            write_partido_txt_row(f, stmt);
        }
        db_stmt_release(stmt);
    }
    app_cerrar_exportacion(f, get_export_path(filename), "Archivo exportado a: ");
}

/* ===================== FUNCIONES DE ESTADiSTICAS COMPARTIDAS
 * ===================== */

void reset_estadisticas(Estadisticas *stats)
{
    memset(stats, 0, sizeof(*stats));
}

void calcular_estadisticas(Estadisticas *stats, const char *sql)
{
    sqlite3_stmt *stmt;
    reset_estadisticas(stats);
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        stats->total_partidos = sqlite3_column_int(stmt, 0);
        stats->avg_goles = sqlite3_column_double(stmt, 1);
        stats->avg_asistencias = sqlite3_column_double(stmt, 2);
        stats->avg_rendimiento = sqlite3_column_double(stmt, 3);
        stats->avg_cansancio = sqlite3_column_double(stmt, 4);
        stats->avg_animo = sqlite3_column_double(stmt, 5);
    }
    db_stmt_release(stmt);
}

void actualizar_rachas(int resultado, int *racha_actual_v, int *max_racha_v, int *racha_actual_d,
                       int *max_racha_d)
{
    if (resultado == 1)
    {
        (*racha_actual_v)++;
        if (*racha_actual_v > *max_racha_v)
        {
            *max_racha_v = *racha_actual_v;
        }
        *racha_actual_d = 0;
        return;
    }

    if (resultado == 3)
    {
        (*racha_actual_d)++;
        if (*racha_actual_d > *max_racha_d)
        {
            *max_racha_d = *racha_actual_d;
        }
        *racha_actual_v = 0;
        return;
    }

    *racha_actual_v = 0;
    *racha_actual_d = 0;
}

int preparar_stmt_export(sqlite3_stmt **stmt, const char *sql)
{
    return sqlite3_prepare_v2(db, sql, -1, stmt, NULL) == SQLITE_OK;
}

int preparar_consulta_con_verificacion(sqlite3_stmt **stmt, const char *tabla, const char *mensaje,
                                       const char *sql, int *count)
{
    sqlite3_stmt *check_stmt;
    *count = 0;

    // Construir consulta de conteo
    char count_sql[256];
    snprintf(count_sql, sizeof(count_sql), "SELECT COUNT(*) FROM %s", tabla);

    // Verificar si hay registros
    if (!preparar_stmt_export(&check_stmt, count_sql))
    {
        return 0;
    }

    if (sqlite3_step(check_stmt) == SQLITE_ROW)
    {
        *count = sqlite3_column_int(check_stmt, 0);
    }
    db_stmt_release(check_stmt);

    if (*count == 0)
    {
        mostrar_no_hay_registros(mensaje);
        return 0;
    }

    // Preparar la consulta principal
    if (!preparar_stmt_export(stmt, sql))
    {
        return 0;
    }

    return 1;
}

FILE *abrir_archivo_exportacion(const char *filename, const char *error_msg)
{
    FILE *file;
    const char *path = get_export_path(filename);
    errno_t err = fopen_s(&file, path, "w");
    if (err != 0 || file == NULL)
    {
        exportaciones_fallidas++;
        ui_error("%s\n", error_msg);
        return NULL;
    }
    setvbuf(file, NULL, _IOFBF, 65536);
    return file;
}

int has_records(const char *table_name)
{
    sqlite3_stmt *stmt;
    char sql[256];
    int result = 0;

    /* "SELECT 1 ... LIMIT 1" se detiene en la primera fila: es O(1), frente al
     * COUNT(*) que recorre la tabla entera. Se invoca decenas de veces por
     * exportacion completa, y la semantica ("hay al menos una fila") no cambia.
     * Si la tabla no existe, el prepare falla y se devuelve 0, igual que antes. */
    snprintf(sql, sizeof(sql), "SELECT 1 FROM %s LIMIT 1", table_name);

    if (preparar_stmt_export(&stmt, sql))
    {
        result = (sqlite3_step(stmt) == SQLITE_ROW);
        db_stmt_release(stmt);
    }

    return result;
}

void trim_whitespace(char *str)
{
    if (!str)
    {
        return;
    }

    size_t total = strlen_s(str, SIZE_MAX);
    if (total == 0)
    {
        return;
    }

    char const *start = str;
    while (*start && isspace((unsigned char)*start))
    {
        start++;
    }

    char const *end = start + strlen_s(start, SIZE_MAX);
    while (end > start && isspace((unsigned char)*(end - 1)))
    {
        end--;
    }

    size_t len = (size_t)(end - start);
    if (start != str)
    {
        memmove(str, start, len); // NOSONAR: start esta dentro de str y len no pasa de su largo
    }
    str[len] = '\0';
}

void extraer_estadistica_anio(sqlite3_stmt *stmt, EstadisticaAnio *stats)
{
    stats->anio = (const char *)sqlite3_column_text(stmt, 0);
    stats->camiseta = (const char *)sqlite3_column_text(stmt, 1);
    stats->partidos = sqlite3_column_int(stmt, 2);
    stats->total_goles = sqlite3_column_int(stmt, 3);
    stats->total_asistencias = sqlite3_column_int(stmt, 4);
    stats->avg_goles = sqlite3_column_double(stmt, 5);
    stats->avg_asistencias = sqlite3_column_double(stmt, 6);
}

static int app_command_has_safe_chars(const char *cmd)
{
    if (!cmd || cmd[0] == '\0')
    {
        return 0;
    }

    const unsigned char *p = (const unsigned char *)cmd;
    while (*p != '\0')
    {
        if (!(isalnum(*p) || *p == '_' || *p == '-' || *p == '.' || *p == '/' || *p == '\\' ||
                *p == ':'))
        {
            return 0;
        }
        p++;
    }
    return 1;
}

static int app_command_has_path_separator(const char *cmd)
{
    if (!cmd)
    {
        return 0;
    }

    while (*cmd != '\0')
    {
        if (*cmd == '/' || *cmd == '\\')
        {
            return 1;
        }
        cmd++;
    }
    return 0;
}

static int app_path_is_executable_file(const char *path)
{
    if (!path || path[0] == '\0')
    {
        return 0;
    }

#ifdef _WIN32
    DWORD attrs = GetFileAttributesA(path);
    if (attrs == INVALID_FILE_ATTRIBUTES)
    {
        return 0;
    }
    return (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
#else
    /* Solo dice si el programa existe: no se abre ni se ejecuta por esta ruta. */
    return access(path, X_OK) == 0; /* Flawfinder: ignore */
#endif
}

#ifdef _WIN32
static int app_search_in_windows_path(const char *name)
{
    char resolved[MAX_PATH];
    DWORD found = SearchPathA(NULL, name, NULL, (DWORD)sizeof(resolved), resolved, NULL);
    return found > 0 && found < (DWORD)sizeof(resolved);
}

static int app_command_exists_windows(const char *cmd)
{
    if (app_command_has_path_separator(cmd))
    {
        return app_path_is_executable_file(cmd);
    }

    if (app_search_in_windows_path(cmd))
    {
        return 1;
    }

    if (strchr(cmd, '.') != NULL)
    {
        return 0;
    }

    const char *extensions[] = {".exe", ".cmd", ".bat", ".com", NULL};
    for (int i = 0; extensions[i] != NULL; i++)
    {
        char candidate[MAX_PATH];
        int n = snprintf(candidate, sizeof(candidate), "%s%s", cmd, extensions[i]);
        if ((size_t)n >= sizeof(candidate))
        {
            continue;
        }

        if (app_search_in_windows_path(candidate))
        {
            return 1;
        }
    }

    return 0;
}
#else
static int app_resolve_command_path_posix(const char *cmd, char *resolved_path,
        size_t resolved_size)
{
    if (!cmd || !resolved_path || resolved_size == 0)
    {
        return 0;
    }

    resolved_path[0] = '\0';

    if (!app_command_has_safe_chars(cmd))
    {
        return 0;
    }

    if (app_command_has_path_separator(cmd))
    {
        if (!app_path_is_executable_file(cmd))
        {
            return 0;
        }

        int n = snprintf(resolved_path, resolved_size, "%s", cmd);
        return (size_t)n < resolved_size;
    }

    const char *path_env = getenv("PATH");
    if (!path_env || path_env[0] == '\0')
    {
        return 0;
    }

    size_t path_len = strlen_s(path_env, SIZE_MAX);
    char *path_copy = (char *)malloc(path_len + 1);
    if (!path_copy)
    {
        return 0;
    }

    memcpy(path_copy, path_env, path_len + 1);

    char *segment = path_copy;
    while (segment)
    {
        char *sep = strchr(segment, ':');
        if (sep)
        {
            *sep = '\0';
        }

        const char *dir = (segment[0] == '\0') ? "." : segment;
        size_t needed = strlen_s(dir, SIZE_MAX) + 1 + strlen_s(cmd, SIZE_MAX) + 1;
        char *candidate = (char *)malloc(needed);
        if (candidate)
        {
            snprintf(candidate, needed, "%s/%s", dir, cmd);
            if (app_path_is_executable_file(candidate))
            {
                int n = snprintf(resolved_path, resolved_size, "%s", candidate);
                free(candidate);
                free(path_copy);
                return (size_t)n < resolved_size;
            }
            free(candidate);
        }

        if (!sep)
        {
            break;
        }
        segment = sep + 1;
    }

    free(path_copy);
    return 0;
}

static int app_command_exists_posix(const char *cmd)
{
    char resolved[4096];
    return app_resolve_command_path_posix(cmd, resolved, sizeof(resolved));
}
#endif

int app_command_exists(const char *cmd)
{
    if (!app_command_has_safe_chars(cmd))
    {
        return 0;
    }

#ifdef _WIN32
    return app_command_exists_windows(cmd);
#else
    return app_command_exists_posix(cmd);
#endif
}

#ifndef _WIN32
static int app_spawn_command_posix(const char *command, const char *arg1, const char *arg2)
{
    if (!command || command[0] == '\0')
    {
        return 0;
    }

    char *argv[4] = {0};
    int argc = 0;
    argv[argc++] = (char *)command;
    if (arg1 && arg1[0] != '\0')
    {
        argv[argc++] = (char *)arg1;
    }
    if (arg2 && arg2[0] != '\0')
    {
        argv[argc++] = (char *)arg2;
    }

    pid_t pid = (pid_t)0;
    if (posix_spawnp(&pid, command, NULL, NULL, argv, environ) != 0)
    {
        return 0;
    }

    int status = 0;
    if (waitpid(pid, &status, 0) < 0)
    {
        return 0;
    }

    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}
#endif

int app_open_with_command(const char *command, const char *path)
{
    if (!path || path[0] == '\0' || !app_validate_file_exists(path))
    {
        return 0;
    }

    if (!command || command[0] == '\0')
    {
        return app_open_with_default_app(path);
    }

    if (!app_command_has_safe_chars(command))
    {
        return 0;
    }

#ifdef _WIN32
    if (!app_command_exists_windows(command))
    {
        return 0;
    }

    char parameters[2048];
    int n = snprintf(parameters, sizeof(parameters), "\"%s\"", path);
    if ((size_t)n >= sizeof(parameters))
    {
        return 0;
    }

    HINSTANCE h = ShellExecuteA(NULL, "open", command, parameters, NULL, SW_SHOWNORMAL);
    return (INT_PTR)h > 32;
#else
    if (!app_command_exists_posix(command))
    {
        return 0;
    }

    if (strcmp(command, "gio") == 0)
    {
        return app_spawn_command_posix(command, "open", path);
    }

    return app_spawn_command_posix(command, path, NULL);
#endif
}

/** Amplia el buffer de lectura de la captura al doble de su capacidad. */
static int app_captura_ampliar(char **datos, size_t *capacidad)
{
    size_t nueva;
    if (ckd_mul(&nueva, *capacidad, 2))
    {
        return 0;
    }
    char *ampliado = (char *)realloc(*datos, nueva);

    if (!ampliado)
    {
        return 0;
    }
    *datos = ampliado;
    *capacidad = nueva;
    return 1;
}

/** Lee el archivo temporal completo con la salida del comando. */
static char *app_captura_leer_archivo(const char *ruta, size_t *total)
{
    FILE *lectura = NULL;
    size_t capacidad = 8192;
    char *datos;

    if (fopen_s(&lectura, ruta, "rb") != 0 || !lectura)
    {
        return NULL;
    }
    datos = (char *)malloc(capacidad);
    while (datos)
    {
        size_t leidos = fread(datos + *total, 1, capacidad - *total - 1, lectura);

        *total += leidos;
        if (leidos == 0)
        {
            break;
        }
        if (capacidad - *total - 1 == 0 && !app_captura_ampliar(&datos, &capacidad))
        {
            free(datos);
            datos = NULL;
        }
    }
    fclose(lectura);
    return datos;
}

#ifdef _WIN32
/** Ejecuta el comando en Windows redirigiendo su salida a @p ruta. */
static int app_captura_ejecutar(const char *const argv[], char *ruta,
                                int *estado)
{
    char directorio[MAX_PATH];
    DWORD largo = GetTempPathA(MAX_PATH, directorio);
    FILE *archivo = NULL;
    int guardado;

    if (largo == 0 || largo >= MAX_PATH ||
            GetTempFileNameA(directorio, "mfc", 0, ruta) == 0)
    {
        return 0;
    }

    guardado = _dup(_fileno(stdout));
    if (guardado < 0 || fopen_s(&archivo, ruta, "wb") != 0 || !archivo)
    {
        if (guardado >= 0)
        {
            _close(guardado);
        }
        remove(ruta);
        return 0;
    }

    fflush(stdout);
    if (_dup2(_fileno(archivo), _fileno(stdout)) != 0)
    {
        fclose(archivo);
        _close(guardado);
        remove(ruta);
        return 0;
    }

    *estado = (int)_spawnvp(_P_WAIT, argv[0], argv);
    fflush(stdout);
    _dup2(guardado, _fileno(stdout));
    _close(guardado);
    fclose(archivo);

    if (*estado < 0)
    {
        remove(ruta);
        return 0;
    }
    return 1;
}
#else
/** Ejecuta el comando en POSIX redirigiendo su salida a @p ruta. */
static int app_captura_ejecutar(const char *const argv[], char *ruta,
                                size_t tam, int *estado)
{
    posix_spawn_file_actions_t acciones;
    pid_t pid = (pid_t)0;
    int descriptor;
    int espera = 0;
    int lanzado;

    if (snprintf(ruta, tam, "%s/mifutbol_captura_XXXXXX", P_tmpdir) <= 0)
    {
        return 0;
    }
    descriptor = mkstemp(ruta);
    if (descriptor < 0)
    {
        return 0;
    }
    close(descriptor);

    if (posix_spawn_file_actions_init(&acciones) != 0)
    {
        remove(ruta);
        return 0;
    }
    if (posix_spawn_file_actions_addopen(&acciones, STDOUT_FILENO, ruta,
                                         O_WRONLY | O_TRUNC, 0600) != 0)
    {
        posix_spawn_file_actions_destroy(&acciones);
        remove(ruta);
        return 0;
    }
    lanzado = posix_spawnp(&pid, argv[0], &acciones, NULL,
                           (char *const *)argv, environ);
    posix_spawn_file_actions_destroy(&acciones);
    if (lanzado != 0)
    {
        remove(ruta);
        return 0;
    }
    if (waitpid(pid, &espera, 0) < 0)
    {
        remove(ruta);
        return 0;
    }
    *estado = WIFEXITED(espera) ? WEXITSTATUS(espera) : -1;
    return 1;
}
#endif

const char *app_ruta_curl(void)
{
#ifdef _WIN32
    static char ruta[MAX_PATH + 16];
    if (ruta[0] == '\0')
    {
        char sistema[MAX_PATH];
        UINT largo = GetSystemDirectoryA(sistema, MAX_PATH);
        if (largo > 0 && largo < MAX_PATH)
        {
            snprintf(ruta, sizeof(ruta), "%s\\curl.exe", sistema);
        }
    }
    return ruta;
#else
    return "curl";
#endif
}

int app_executar_captura(const char *const argv[], char **salida, int *codigo_salida)
{
    char ruta[1024];
    char *datos;
    size_t total = 0;
    int estado = -1;
    int ejecutado;

    if (!argv || !argv[0] || argv[0][0] == '\0' || !salida)
    {
        return 0;
    }

    *salida = NULL;
    if (codigo_salida)
    {
        *codigo_salida = -1;
    }

#ifdef _WIN32
    ejecutado = app_captura_ejecutar(argv, ruta, &estado);
#else
    ejecutado = app_captura_ejecutar(argv, ruta, sizeof(ruta), &estado);
#endif

    datos = ejecutado ? app_captura_leer_archivo(ruta, &total) : NULL;
    if (ejecutado)
    {
        remove(ruta);
    }
    if (codigo_salida)
    {
        *codigo_salida = estado;
    }
    if (!datos || total == 0)
    {
        free(datos);
        return 0;
    }

    datos[total] = '\0';
    *salida = datos;
    return 1;
}

char *app_leer_archivo_completo(const char *ruta, size_t *tam)
{
    size_t total = 0;
    char *datos;

    if (tam)
    {
        *tam = 0;
    }
    if (!ruta || ruta[0] == '\0')
    {
        return NULL;
    }
    datos = app_captura_leer_archivo(ruta, &total);
    if (!datos)
    {
        return NULL;
    }
    /* app_captura_leer_archivo siempre deja un byte libre para el terminador. */
    datos[total] = '\0';
    if (tam)
    {
        *tam = total;
    }
    return datos;
}

int app_archivo_coincide_sha256(const char *ruta, const char *digest)
{
    static const char prefijo[] = "sha256:";
    const size_t largo_prefijo = sizeof(prefijo) - 1;
    if (!digest || strncmp(digest, prefijo, largo_prefijo) != 0 ||
            strlen(digest) != largo_prefijo + 2 * SHA256_DIGEST_LEN)
    {
        return 0;
    }

    size_t largo = 0;
    char *datos = app_leer_archivo_completo(ruta, &largo);
    if (!datos)
    {
        return 0;
    }
    unsigned char hash[SHA256_DIGEST_LEN];
    sha256((const unsigned char *)datos, largo, hash);
    free(datos);

    const char *esperado = digest + largo_prefijo;
    for (int i = 0; i < SHA256_DIGEST_LEN; i++)
    {
        char hex[3];
        snprintf(hex, sizeof(hex), "%02x", hash[i]);
        if (tolower((unsigned char)esperado[2 * i]) != hex[0] ||
                tolower((unsigned char)esperado[2 * i + 1]) != hex[1])
        {
            return 0;
        }
    }
    return 1;
}

#ifdef _WIN32
int app_ruta_temporal(char *ruta, size_t tam)
{
    char directorio[MAX_PATH];
    char generada[MAX_PATH];
    DWORD largo;

    if (!ruta || tam == 0)
    {
        return 0;
    }
    ruta[0] = '\0';
    largo = GetTempPathA(MAX_PATH, directorio);
    if (largo == 0 || largo >= MAX_PATH || GetTempFileNameA(directorio, "mfc", 0, generada) == 0)
    {
        return 0;
    }
    if (strlen(generada) >= tam)
    {
        remove(generada);
        return 0;
    }
    strncpy_s(ruta, tam, generada, tam - 1);
    return 1;
}

/* Agrega @p arg a la linea de comandos con las reglas de comillas de
 * CommandLineToArgvW: las barras previas a una comilla se duplican. */
static int app_proceso_agregar_arg(char *linea, size_t tam, size_t *pos, const char *arg)
{
    size_t i = *pos;
    int requiere = (arg[0] == '\0') || strpbrk(arg, " \t\"") != NULL;

#define APP_PROC_PUT(c)              \
    do                               \
    {                                \
        if (i + 1 >= tam)            \
        {                            \
            return 0;                \
        }                            \
        linea[i++] = (char)(c);      \
    } while (0)

    if (i > 0)
    {
        APP_PROC_PUT(' ');
    }
    if (!requiere)
    {
        for (const char *p = arg; *p; p++)
        {
            APP_PROC_PUT(*p);
        }
    }
    else
    {
        size_t barras = 0;

        APP_PROC_PUT('"');
        for (const char *p = arg; *p; p++)
        {
            if (*p == '\\')
            {
                barras++;
                continue;
            }
            if (*p == '"')
            {
                barras = barras * 2 + 1;
            }
            while (barras > 0)
            {
                APP_PROC_PUT('\\');
                barras--;
            }
            APP_PROC_PUT(*p);
        }
        barras *= 2;
        while (barras > 0)
        {
            APP_PROC_PUT('\\');
            barras--;
        }
        APP_PROC_PUT('"');
    }
#undef APP_PROC_PUT
    linea[i] = '\0';
    *pos = i;
    return 1;
}

int app_proceso_iniciar(const char *const argv[], AppProceso *p)
{
    char linea[4096];
    size_t pos = 0;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;

    if (!p)
    {
        return 0;
    }
    memset(p, 0, sizeof(*p));
    p->codigo_salida = -1;
    if (!argv || !argv[0] || argv[0][0] == '\0')
    {
        return 0;
    }
    linea[0] = '\0';
    for (int i = 0; argv[i]; i++)
    {
        if (!app_proceso_agregar_arg(linea, sizeof(linea), &pos, argv[i]))
        {
            return 0;
        }
    }

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));
    /* CREATE_NO_WINDOW: el hijo no hereda la consola, asi no escribe en el menu. */
    if (!CreateProcessA(NULL, linea, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
    {
        return 0;
    }
    CloseHandle(pi.hThread);
    p->handle = pi.hProcess;
    p->pid = (long)pi.dwProcessId;
    p->activo = 1;
    return 1;
}

int app_proceso_estado(AppProceso *p, int *codigo_salida)
{
    DWORD espera;
    DWORD codigo = 0;

    if (!p)
    {
        return -1;
    }
    if (!p->activo)
    {
        if (codigo_salida)
        {
            *codigo_salida = p->codigo_salida;
        }
        return p->handle == NULL && p->pid != 0 ? 1 : -1;
    }
    espera = WaitForSingleObject((HANDLE)p->handle, 0);
    if (espera == WAIT_TIMEOUT)
    {
        return 0;
    }
    if (espera != WAIT_OBJECT_0 || !GetExitCodeProcess((HANDLE)p->handle, &codigo))
    {
        CloseHandle((HANDLE)p->handle);
        p->handle = NULL;
        p->pid = 0;
        p->activo = 0;
        return -1;
    }
    CloseHandle((HANDLE)p->handle);
    p->handle = NULL;
    p->activo = 0;
    p->codigo_salida = (int)codigo;
    if (codigo_salida)
    {
        *codigo_salida = p->codigo_salida;
    }
    return 1;
}

void app_proceso_terminar(AppProceso *p)
{
    if (!p)
    {
        return;
    }
    if (p->activo && p->handle)
    {
        TerminateProcess((HANDLE)p->handle, 1);
        WaitForSingleObject((HANDLE)p->handle, 2000);
        CloseHandle((HANDLE)p->handle);
    }
    p->handle = NULL;
    p->pid = 0;
    p->activo = 0;
}
#else
int app_ruta_temporal(char *ruta, size_t tam)
{
    int descriptor;

    if (!ruta || tam == 0)
    {
        return 0;
    }
    if (snprintf(ruta, tam, "%s/mifutbol_tmp_XXXXXX", P_tmpdir) >= (int)tam)
    {
        ruta[0] = '\0';
        return 0;
    }
    descriptor = mkstemp(ruta);
    if (descriptor < 0)
    {
        ruta[0] = '\0';
        return 0;
    }
    close(descriptor);
    return 1;
}

int app_proceso_iniciar(const char *const argv[], AppProceso *p)
{
    posix_spawn_file_actions_t acciones;
    pid_t pid = (pid_t)0;
    int lanzado;

    if (!p)
    {
        return 0;
    }
    memset(p, 0, sizeof(*p));
    p->codigo_salida = -1;
    if (!argv || !argv[0] || argv[0][0] == '\0')
    {
        return 0;
    }
    if (posix_spawn_file_actions_init(&acciones) != 0)
    {
        return 0;
    }
    /* El hijo no escribe en la consola: stdout y stderr van a /dev/null. */
    if (posix_spawn_file_actions_addopen(&acciones, STDOUT_FILENO, "/dev/null", O_WRONLY, 0) != 0 ||
            posix_spawn_file_actions_addopen(&acciones, STDERR_FILENO, "/dev/null", O_WRONLY, 0) !=
            0)
    {
        posix_spawn_file_actions_destroy(&acciones);
        return 0;
    }
    lanzado = posix_spawnp(&pid, argv[0], &acciones, NULL, (char *const *)argv, environ);
    posix_spawn_file_actions_destroy(&acciones);
    if (lanzado != 0)
    {
        return 0;
    }
    p->pid = (long)pid;
    p->activo = 1;
    return 1;
}

int app_proceso_estado(AppProceso *p, int *codigo_salida)
{
    int espera = 0;
    pid_t r;

    if (!p)
    {
        return -1;
    }
    if (!p->activo)
    {
        if (codigo_salida)
        {
            *codigo_salida = p->codigo_salida;
        }
        return p->pid != 0 ? 1 : -1;
    }
    r = waitpid((pid_t)p->pid, &espera, WNOHANG);
    if (r == 0)
    {
        return 0;
    }
    p->activo = 0;
    if (r < 0)
    {
        p->pid = 0;
        return -1;
    }
    p->codigo_salida = WIFEXITED(espera) ? WEXITSTATUS(espera) : -1;
    if (codigo_salida)
    {
        *codigo_salida = p->codigo_salida;
    }
    return 1;
}

void app_proceso_terminar(AppProceso *p)
{
    int espera = 0;

    if (!p)
    {
        return;
    }
    if (p->activo && p->pid > 0)
    {
        kill((pid_t)p->pid, SIGTERM);
        waitpid((pid_t)p->pid, &espera, 0);
    }
    p->pid = 0;
    p->activo = 0;
}
#endif

int app_open_with_default_app(const char *path)
{
    if (!path || path[0] == '\0' || !app_validate_file_exists(path))
    {
        return 0;
    }

#ifdef _WIN32
    HINSTANCE h = ShellExecuteA(NULL, "open", path, NULL, NULL, SW_SHOWNORMAL);
    return (INT_PTR)h > 32;
#else
    const char *commands[] = {"xdg-open", "gio", NULL};
    for (int i = 0; commands[i] != NULL; i++)
    {
        if (app_open_with_command(commands[i], path))
        {
            return 1;
        }
    }
    return 0;
#endif
}

void app_build_path(char *dest, size_t size, const char *dir, const char *file_name)
{
    if (!dest || size == 0)
    {
        return;
    }

    if (!dir)
    {
        dir = "";
    }

    if (!file_name)
    {
        file_name = "";
    }

    char full[2048];
#ifdef _WIN32
    snprintf(full, sizeof(full), "%s\\%s", dir, file_name);
#else
    snprintf(full, sizeof(full), "%s/%s", dir, file_name);
#endif
    full[sizeof(full) - 1] = '\0';
    strncpy_s(dest, size, full, size - 1);
}

/* Archivo al que le falto un JSON por no haber memoria. */
static const FILE *g_archivo_incompleto = NULL;

void app_escribir_json(FILE *archivo, char *json)
{
    if (json)
    {
        fputs(json, archivo);
    }
    else
    {
        g_archivo_incompleto = archivo;
    }
    free(json);
}

int app_fclose_escritura(FILE *archivo)
{
    if (!archivo)
    {
        return 0;
    }
    /* fclose vacia el buffer: un disco lleno puede aparecer recien ahi. */
    int ok = !ferror(archivo) && archivo != g_archivo_incompleto;
    g_archivo_incompleto = NULL;
    return (fclose(archivo) == 0) && ok;
}

int app_reemplazar_archivo(const char *origen, const char *destino)
{
    if (!origen || !destino)
    {
        return 0;
    }
#ifdef _WIN32
    /* Un antivirus o el indexador pueden tener abierto el archivo un instante. */
    const DWORD espera_ms = 50;
    DWORD error = ERROR_SUCCESS;
    for (int reintentos = 5; ; reintentos--)
    {
        if (MoveFileExA(origen, destino, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        {
            return 1;
        }
        error = GetLastError();
        if (reintentos == 0 || (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION))
        {
            break;
        }
        Sleep(espera_ms);
    }
    char detalle[64];
    snprintf(detalle, sizeof(detalle), "No se pudo reemplazar un archivo: error %lu", error);
    app_log_event("ARCHIVO", detalle);
    return 0;
#else
    return rename(origen, destino) == 0;
#endif
}

/* Las rutas de los llamadores caben en 1024 bytes; se suma ".tmp". */
static int ruta_temporal(char (*temporal)[1024 + 8], const char *ruta)
{
    return ruta && snprintf(*temporal, sizeof(*temporal), "%s.tmp", ruta) < (int)sizeof(*temporal);
}

int app_escribir_archivo_atomico(const char *ruta, const char *datos, size_t largo)
{
    char temporal[1024 + 8];
    FILE *archivo = NULL;
    if ((!datos && largo) || !ruta_temporal(&temporal, ruta) ||
            fopen_s(&archivo, temporal, "wb") != 0 || !archivo)
    {
        return 0;
    }
    int ok = largo == 0 || fwrite(datos, 1, largo, archivo) == largo;
    ok = app_fclose_escritura(archivo) && ok;
    ok = ok && app_reemplazar_archivo(temporal, ruta);
    if (!ok)
    {
        remove(temporal);
    }
    return ok;
}

int app_copy_binary_file(const char *source_path, const char *dest_path)
{
    char temporal[1024 + 8];
    if (!source_path || !ruta_temporal(&temporal, dest_path))
    {
        return 0;
    }

    FILE *src = NULL;
    FILE *dst = NULL;
    if (fopen_s(&src, source_path, "rb") != 0 || !src)
    {
        return 0;
    }
    if (fopen_s(&dst, temporal, "wb") != 0 || !dst)
    {
        fclose(src);
        return 0;
    }

    char buffer[8192];
    int ok = 1;
    size_t bytes = fread(buffer, 1, sizeof(buffer), src);
    while (ok && bytes > 0)
    {
        ok = fwrite(buffer, 1, bytes, dst) == bytes;
        bytes = fread(buffer, 1, sizeof(buffer), src);
    }
    ok = ok && !ferror(src);
    fclose(src);
    /* El temporal se cierra siempre; el destino solo se toca si la copia llego entera. */
    ok = app_fclose_escritura(dst) && ok;
    ok = ok && app_reemplazar_archivo(temporal, dest_path);
    if (!ok)
    {
        remove(temporal);
    }
    return ok;
}

int app_get_file_name_from_path(const char *path, char *nombre, size_t size)
{
    if (!path || !nombre || size == 0)
    {
        return 0;
    }

    const char *last_slash = strrchr(path, '/');
    const char *last_backslash = strrchr(path, '\\');
    const char *base = path;

    if (last_slash && last_backslash)
    {
        base = (last_slash > last_backslash) ? last_slash + 1 : last_backslash + 1;
    }
    else if (last_slash)
    {
        base = last_slash + 1;
    }
    else if (last_backslash)
    {
        base = last_backslash + 1;
    }

    return strncpy_s(nombre, size, base, _TRUNCATE) == 0;
}

void mostrar_alerta_operacion(const char *entidad, const char *operacion, const char *nombre_item)
{
    char log_msg[512];
    const char *entidad_safe = entidad ? entidad : "Entidad";
    const char *operacion_safe = operacion ? operacion : "Procesada";

    printf("\n");
    printf("========================================\n");
    ui_exito("   OPERACION EXITOSA\n");
    printf("========================================\n\n");

    printf("  Entidad  : %s\n", entidad_safe);
    printf("  Operacion: %s\n", operacion_safe);

    if (nombre_item && nombre_item[0] != '\0')
    {
        printf("  Detalle  : %s\n", nombre_item);
    }

    printf("\n========================================\n");

    if (nombre_item && nombre_item[0] != '\0')
    {
        snprintf(log_msg, sizeof(log_msg), "%s %s: %.200s", entidad_safe, operacion_safe,
                 nombre_item);
    }
    else
    {
        snprintf(log_msg, sizeof(log_msg), "%s %s exitosamente", entidad_safe, operacion_safe);
    }

    app_log_event("OPERACION", log_msg);
    pause_console();
}

char *utils_file_read_to_buffer(const char *path, long *out_size)
{
    if (!path)
    {
        if (out_size)
        {
            *out_size = 0;
        }
        return NULL;
    }
    FILE *f;
    errno_t err = fopen_s(&f, path, "rb");
    if (err != 0 || f == NULL)
    {
        if (out_size)
        {
            *out_size = 0;
        }
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len <= 0)
    {
        fclose(f);
        if (out_size)
        {
            *out_size = 0;
        }
        return NULL;
    }
    char *buf = (char *)malloc((size_t)len + 1);
    if (!buf)
    {
        fclose(f);
        if (out_size)
        {
            *out_size = 0;
        }
        return NULL;
    }
    size_t read = fread(buf, 1, (size_t)len, f);
    fclose(f);
    buf[read] = '\0';
    if (out_size)
    {
        *out_size = (long)read;
    }
    return buf;
}

int app_is_path_safe_for_shell(const char *path)
{
    if (!path || path[0] == '\0')
    {
        return 0;
    }

    if (safe_strnlen(path, 4097) > 4096)
    {
        return 0;
    }

    const char *forbidden = "`$|;&><`";
    size_t forbidden_len = safe_strnlen(forbidden, 16);
    for (size_t i = 0; i < forbidden_len; i++)
    {
        if (strchr(path, forbidden[i]) != NULL)
        {
            return 0;
        }
    }

    if (strstr(path, "..") != NULL)
    {
        return 0;
    }

    return 1;
}

int app_validate_file_exists(const char *path)
{
    if (!path || path[0] == '\0')
    {
        return 0;
    }

#ifdef _WIN32
    return _access_s(path, 0) == 0;
#else
    return access(path, F_OK) == 0;
#endif
}

int app_get_file_extension(const char *filename, char *ext, size_t size)
{
    if (!filename || !ext || size == 0)
    {
        return 0;
    }

    const char *dot = strrchr(filename, '.');
    if (!dot || dot == filename)
    {
        return 0;
    }

    strncpy_s(ext, size, dot + 1, _TRUNCATE);
    return 1;
}

int app_optimize_image_file(const char *input_path, const char *output_path)
{
    if (!input_path || !output_path)
    {
        return 0;
    }

    return app_copy_binary_file(input_path, output_path);
}

int app_select_existing_file(char *ruta, size_t size, [[maybe_unused]] const char *prompt,
                             const char *windows_filter, const char *windows_userprofile_subdir)
{
    if (!ruta || size == 0)
    {
        return 0;
    }

#ifdef _WIN32
    char file_buffer[MAX_PATH] = {0};
    char initial_dir[MAX_PATH] = {0};

    if (windows_userprofile_subdir &&
            utils_get_env_var_copy("USERPROFILE", initial_dir, sizeof(initial_dir)))
    {
        strcat_s(initial_dir, sizeof(initial_dir), windows_userprofile_subdir);
    }

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFile = file_buffer;
    ofn.nMaxFile = (DWORD)sizeof(file_buffer);
    ofn.lpstrFilter = windows_filter;
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrInitialDir = initial_dir[0] ? initial_dir : NULL;

    if (!GetOpenFileNameA(&ofn))
    {
        return 0;
    }

    if (strncpy_s(ruta, size, file_buffer, _TRUNCATE) != 0)
    {
        return 0;
    }

    trim_whitespace(ruta);
    if (!app_validate_file_exists(ruta))
    {
        return 0;
    }
    return ruta[0] != '\0';
#else
    /* input_string() no acepta '/' ni '_': con ella no se podia escribir ninguna ruta. */
    ui_printf("%s", prompt);
    app_leer_linea(ruta, (int)size);
    trim_whitespace(ruta);
    return app_is_path_safe_for_shell(ruta) && app_validate_file_exists(ruta);
#endif
}

static int appSeleccionarArchivoImagen(char *ruta, size_t size)
{
    static const char filter[] =
        "Imagenes "
        "(*.jpg;*.jpeg;*.png;*.bmp;*.webp)\0*.jpg;*.jpeg;*.png;*.bmp;*.webp\0"
        "Todos los archivos (*.*)\0*.*\0";

    return app_select_existing_file(ruta, size, "Ruta de la imagen: ", filter, "\\Pictures");
}

int app_seleccionar_y_copiar_imagen(const char *config_file, const char *prefijo, char *ruta_out,
                                    size_t ruta_size)
{
    if (!config_file || !ruta_out || ruta_size == 0)
    {
        return 0;
    }

    char origen[1024] = {0};
    if (!appSeleccionarArchivoImagen(origen, sizeof(origen)))
    {
        return 0;
    }

    char nombre_archivo[256] = {0};
    if (!app_get_file_extension(origen, nombre_archivo, sizeof(nombre_archivo)))
    {
        snprintf(nombre_archivo, sizeof(nombre_archivo), "img");
    }

    char timestamp_str[64];
    get_timestamp(timestamp_str, sizeof(timestamp_str));

    char dest_nombre[350];
    const char *pref = prefijo ? prefijo : "imagen";
    snprintf(dest_nombre, sizeof(dest_nombre), "%s_%s.%s", pref, timestamp_str, nombre_archivo);

    const char *app_dir = get_images_dir();
    if (!app_dir)
    {
        return 0;
    }

    char dest_ruta[600];
    app_build_path(dest_ruta, sizeof(dest_ruta), app_dir, dest_nombre);

    if (!app_copy_binary_file(origen, dest_ruta))
    {
        return 0;
    }

    snprintf(ruta_out, ruta_size, "imagenes/%s", dest_nombre);

    FILE *f = NULL;
    if (fopen_s(&f, config_file, "w") == 0 && f)
    {
        fprintf(f, "%s", dest_nombre);
        fclose(f);
    }

    return 1;
}

int app_cargar_imagen_entidad(int id, const char *tabla, const char *config_file)
{
    if (!tabla || !config_file)
    {
        return 0;
    }

    char origen[1024] = {0};
    if (!appSeleccionarArchivoImagen(origen, sizeof(origen)))
    {
        return 0;
    }

    char nombre_archivo[256] = {0};
    if (!app_get_file_extension(origen, nombre_archivo, sizeof(nombre_archivo)))
    {
        snprintf(nombre_archivo, sizeof(nombre_archivo), "png");
    }

    char timestamp_str[64];
    get_timestamp(timestamp_str, sizeof(timestamp_str));

    char dest_nombre[350];
    snprintf(dest_nombre, sizeof(dest_nombre), "%s_%d_%s.%s", tabla, id, timestamp_str,
             nombre_archivo);

    const char *app_dir = get_images_dir();
    if (!app_dir)
    {
        return 0;
    }

    char dest_ruta[600];
    app_build_path(dest_ruta, sizeof(dest_ruta), app_dir, dest_nombre);

    if (!app_copy_binary_file(origen, dest_ruta))
    {
        return 0;
    }

    char rel_path[400];
    snprintf(rel_path, sizeof(rel_path), "imagenes/%s", dest_nombre);

    char sql[512];
    snprintf(sql, sizeof(sql), "UPDATE %s SET imagen_ruta = ? WHERE id = ?", tabla);

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }

    sqlite3_bind_text(stmt, 1, rel_path, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 2, id);
    int result = sqlite3_step(stmt) == SQLITE_DONE;
    db_stmt_release(stmt);

    return result;
}

void format_double_en_us(double val, char *buf, size_t size, int precision)
{
    const char *saved = setlocale(LC_NUMERIC, NULL);
    char saved_buf[64] = "";
    if (saved)
    {
        strncpy_s(saved_buf, sizeof(saved_buf), saved, _TRUNCATE);
        saved_buf[sizeof(saved_buf) - 1] = '\0';
    }
    setlocale(LC_NUMERIC, "C");
    snprintf(buf, size, "%.*f", precision, val);
    if (saved_buf[0])
    {
        setlocale(LC_NUMERIC, saved_buf);
    }
}

void format_double_es(double val, char *buf, size_t size, int precision)
{
    format_double_en_us(val, buf, size, precision);
    for (size_t i = 0; buf[i] != '\0' && i < size; i++)
    {
        if (buf[i] == '.')
        {
            buf[i] = ',';
            break;
        }
    }
}
