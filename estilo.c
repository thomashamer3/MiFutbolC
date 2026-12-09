#include "estilo.h"
#include <locale.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#ifndef TMPF_TRUETYPE
#define TMPF_TRUETYPE 0x04
#endif
#else
#include <unistd.h>
#endif

#define BARRA_ANCHO_MAX 60

typedef struct
{
    const char *normal;
    const char *sobre_negro; /* Para temas con fondo: verde sobre verde no se lee. */
} EstiloCodigos;

/* Titulo y acento salen del color elegido en Ajustes (ver estilo_fijar_acento). */
static const EstiloCodigos CODIGOS[ESTILO_TOTAL] =
{
    [ESTILO_EXITO] = {"\033[32m", "\033[0;40;92m"},
    [ESTILO_ERROR] = {"\033[1;31m", "\033[0;40;91m"},
    [ESTILO_AVISO] = {"\033[33m", "\033[0;40;93m"},
    [ESTILO_TENUE] = {"\033[2m", ""},
    [ESTILO_ORO] = {"\033[1;33m", "\033[0;40;1;93m"},
    [ESTILO_PLATA] = {"\033[1;37m", "\033[0;40;1;97m"},
    [ESTILO_BRONCE] = {"\033[33m", "\033[0;40;33m"},
    [ESTILO_DESTACADO] = {"\033[1;35m", "\033[0;40;1;95m"},
    [ESTILO_NORMAL] = {"", ""}
};

static int g_colores = 1;
static int g_con_fondo = 0;
static char g_base[32] = "\033[0m";
/* [0] normal, [1] sobre negro. Arranca en celeste. */
static char g_titulo[2][16] = {"\033[1;36m", "\033[0;40;1;96m"};
static char g_acento[2][16] = {"\033[36m", "\033[0;40;96m"};
static int g_progreso_visible = 0;

#ifdef UNIT_TEST
static int g_forzar_colores = -1;
static int g_forzar_unicode = -1;

void estilo_test_forzar(int colores, int unicode)
{
    g_forzar_colores = colores;
    g_forzar_unicode = unicode;
}
#endif

#ifdef _WIN32
static int g_iniciado = 0;
static DWORD g_modo_original = 0;
static UINT g_cp_salida_original = 0;
static UINT g_cp_entrada_original = 0;

/* El handle real de stdout: los tests lo redirigen con _dup2. */
static int modo_consola(HANDLE *h, DWORD *modo)
{
    intptr_t os = _get_osfhandle(_fileno(stdout));
    if (os == -1 || os == -2)
    {
        return 0;
    }
    *h = (HANDLE)os;
    return GetConsoleMode(*h, modo) != 0;
}

static void restaurar_consola(void)
{
    HANDLE h;
    DWORD modo;
    if (modo_consola(&h, &modo))
    {
        if (modo & ENABLE_VIRTUAL_TERMINAL_PROCESSING)
        {
            fputs("\033[0m", stdout);
            fflush(stdout);
        }
        SetConsoleMode(h, g_modo_original);
    }
    SetConsoleOutputCP(g_cp_salida_original);
    SetConsoleCP(g_cp_entrada_original);
}
#else
static void restaurar_consola(void)
{
    if (isatty(STDOUT_FILENO))
    {
        fputs("\033[0m", stdout);
    }
}
#endif

void estilo_habilitar_ansi(void)
{
#ifdef _WIN32
    HANDLE h;
    DWORD modo;
    if (modo_consola(&h, &modo) && !(modo & ENABLE_VIRTUAL_TERMINAL_PROCESSING))
    {
        SetConsoleMode(h, modo | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif
}

void estilo_iniciar(void)
{
    setlocale(LC_ALL, "");
    setlocale(LC_NUMERIC, "C");
#ifdef _WIN32
    /* Con el locale del sistema (1252) el CRT vuelve a traducir los bytes UTF-8
     * al escribir en la consola y se ven mal aunque la consola este en UTF-8. */
    setlocale(LC_CTYPE, "C");

    if (!g_iniciado)
    {
        HANDLE h;
        g_iniciado = 1;
        g_cp_salida_original = GetConsoleOutputCP();
        g_cp_entrada_original = GetConsoleCP();
        if (!modo_consola(&h, &g_modo_original))
        {
            g_modo_original = 0;
        }
        else
        {
            atexit(restaurar_consola);
        }
    }
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#else
    atexit(restaurar_consola);
#endif
    estilo_habilitar_ansi();
}

void estilo_fijar_colores(int activos)
{
    g_colores = activos != 0;
}

int estilo_colores_activos(void)
{
#ifdef UNIT_TEST
    if (g_forzar_colores >= 0)
    {
        return g_forzar_colores;
    }
#endif
    const char *no_color = getenv("NO_COLOR"); // NOSONAR: solo lectura
    if (!g_colores || (no_color && no_color[0] != '\0'))
    {
        return 0;
    }
#ifdef _WIN32
    HANDLE h;
    DWORD modo;
    return modo_consola(&h, &modo) && (modo & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
    const char *term = getenv("TERM");
    return isatty(STDOUT_FILENO) && term && strcmp(term, "dumb") != 0;
#endif
}

void estilo_fijar_base(const char *sgr, int con_fondo)
{
    snprintf(g_base, sizeof(g_base), "\033[%sm", sgr ? sgr : "0");
    g_con_fondo = con_fondo != 0;
}

void estilo_fijar_acento(int acento)
{
    /* Codigo SGR normal y brillante: el azul oscuro casi no se lee sobre negro. */
    static const int SGR[ACENTO_TOTAL][2] =
    {
        [ACENTO_CELESTE] = {36, 96},
        [ACENTO_AZUL] = {94, 94},
        [ACENTO_VIOLETA] = {35, 95},
        [ACENTO_VERDE] = {32, 92},
        [ACENTO_AMARILLO] = {33, 93},
        [ACENTO_BLANCO] = {37, 97}
    };
    const int *sgr = SGR[acento >= 0 && acento < ACENTO_TOTAL ? acento : ACENTO_CELESTE];
    snprintf(g_titulo[0], sizeof(g_titulo[0]), "\033[1;%dm", sgr[0]);
    snprintf(g_titulo[1], sizeof(g_titulo[1]), "\033[0;40;1;%dm", sgr[1]);
    snprintf(g_acento[0], sizeof(g_acento[0]), "\033[%dm", sgr[0]);
    snprintf(g_acento[1], sizeof(g_acento[1]), "\033[0;40;%dm", sgr[1]);
}

const char *estilo(Estilo e)
{
    if ((int)e < 0 || e >= ESTILO_TOTAL || !estilo_colores_activos())
    {
        return "";
    }
    if (e == ESTILO_TITULO)
    {
        return g_titulo[g_con_fondo];
    }
    if (e == ESTILO_ACENTO)
    {
        return g_acento[g_con_fondo];
    }
    return g_con_fondo ? CODIGOS[e].sobre_negro : CODIGOS[e].normal;
}

const char *estilo_fin(void)
{
    return estilo_colores_activos() ? g_base : "";
}

int texto_columnas(const char *texto)
{
    int columnas = 0;
    for (; texto && *texto; texto++)
    {
        if (((unsigned char)*texto & 0xC0) != 0x80)
        {
            columnas++;
        }
    }
    return columnas;
}

static int terminal_moderna(void)
{
    const char *programa = getenv("TERM_PROGRAM"); // NOSONAR
    return getenv("WT_SESSION") != NULL || (programa && strcmp(programa, "vscode") == 0); // NOSONAR
}

int consola_soporta_unicode(void)
{
#ifdef UNIT_TEST
    if (g_forzar_unicode >= 0)
    {
        return g_forzar_unicode;
    }
#endif
#ifdef _WIN32
    HANDLE h;
    DWORD modo;
    CONSOLE_FONT_INFOEX fuente;

    if (!modo_consola(&h, &modo) || GetConsoleOutputCP() != CP_UTF8)
    {
        return 0;
    }
    if (terminal_moderna())
    {
        return 1;
    }
    /* Las fuentes de mapa de bits de la consola clasica no tienen estos simbolos. */
    memset(&fuente, 0, sizeof(fuente));
    fuente.cbSize = sizeof(fuente);
    return GetCurrentConsoleFontEx(h, FALSE, &fuente) && (fuente.FontFamily & TMPF_TRUETYPE) != 0;
#else
    return 1;
#endif
}

int consola_soporta_emoji(void)
{
#ifdef _WIN32
    return consola_soporta_unicode() && terminal_moderna();
#else
    return consola_soporta_unicode();
#endif
}

Estilo estilo_de_resultado(int resultado)
{
    switch (resultado)
    {
    case 1:
        return ESTILO_EXITO;
    case 2:
        return ESTILO_AVISO;
    case 3:
        return ESTILO_ERROR;
    default:
        return ESTILO_NORMAL;
    }
}

Estilo estilo_de_puesto(int puesto)
{
    static const Estilo podio[] = {ESTILO_ORO, ESTILO_PLATA, ESTILO_BRONCE};
    return puesto >= 1 && puesto <= 3 ? podio[puesto - 1] : ESTILO_NORMAL;
}

Estilo estilo_de_avance(double porcentaje)
{
    if (porcentaje >= 100.0)
    {
        return ESTILO_EXITO;
    }
    return porcentaje > 0.0 ? ESTILO_AVISO : ESTILO_TENUE;
}

/* La sangria y los saltos iniciales y finales quedan fuera del color. */
static void imprimir_mensaje(Estilo e, const char *simbolo, const char *simbolo_emoji,
                             const char *simbolo_ascii, const char *fmt, va_list args)
{
    char fijo[1024];
    char *texto = fijo;
    va_list copia;

    va_copy(copia, args);
    int largo = vsnprintf(fijo, sizeof(fijo), fmt, args); // NOSONAR: el atributo format revisa cada llamada
    if (largo >= (int)sizeof(fijo))
    {
        char *grande = malloc((size_t)largo + 1);
        if (grande)
        {
            vsnprintf(grande, (size_t)largo + 1, fmt, copia); // NOSONAR
            texto = grande;
        }
    }
    va_end(copia);
    if (largo < 0)
    {
        return;
    }

    if (!estilo_colores_activos())
    {
        fputs(texto, stdout);
    }
    else
    {
        size_t inicio = strspn(texto, "\n ");
        size_t fin = strlen(texto);
        while (fin > inicio && (texto[fin - 1] == '\n' || texto[fin - 1] == ' '))
        {
            fin--;
        }
        if (consola_soporta_emoji())
        {
            simbolo = simbolo_emoji;
        }
        else if (!consola_soporta_unicode())
        {
            simbolo = simbolo_ascii;
        }
        printf("%.*s%s%s %.*s%s%s", (int)inicio, texto, estilo(e), simbolo, (int)(fin - inicio),
               texto + inicio, estilo_fin(), texto + fin);
    }

    if (texto != fijo)
    {
        free(texto);
    }
}

#define DEFINIR_MENSAJE(nombre, tipo, simbolo, emoji, ascii)                                       \
    void nombre(const char *fmt, ...)                                                              \
    {                                                                                              \
        va_list args;                                                                              \
        va_start(args, fmt);                                                                       \
        imprimir_mensaje(tipo, simbolo, emoji, ascii, fmt, args);                                  \
        va_end(args);                                                                              \
    }

/* Raiz, por y admiracion estan en Consolas; los otros solo en terminales modernas. */
DEFINIR_MENSAJE(ui_exito, ESTILO_EXITO, "\xE2\x88\x9A", "\xE2\x9C\x94", "+")
DEFINIR_MENSAJE(ui_error, ESTILO_ERROR, "\xC3\x97", "\xE2\x9C\x96", "x")
DEFINIR_MENSAJE(ui_aviso, ESTILO_AVISO, "!", "\xE2\x9A\xA0", "!")

void barra_armar(char *salida, size_t tam, double porcentaje, int ancho)
{
    if (!salida || tam == 0)
    {
        return;
    }
    if (ancho < 1)
    {
        ancho = 1;
    }
    if (ancho > BARRA_ANCHO_MAX)
    {
        ancho = BARRA_ANCHO_MAX;
    }
    /* La comparacion negada tambien descarta NaN. */
    if (!(porcentaje > 0.0))
    {
        porcentaje = 0.0;
    }
    int llenos = porcentaje >= 100.0 ? ancho : (int)(porcentaje / 100.0 * ancho);
    int unicode = consola_soporta_unicode();
    size_t pos = 0;

    salida[0] = '\0';
    for (int i = -1; i <= ancho; i++)
    {
        const char *parte;
        if (i < 0 || i == ancho)
        {
            parte = i < 0 ? "[" : "]";
        }
        else if (i < llenos)
        {
            parte = unicode ? "\xE2\x96\x88" : "#";
        }
        else
        {
            parte = unicode ? "\xE2\x96\x91" : "-";
        }
        size_t largo = strlen(parte);
        if (pos + largo >= tam)
        {
            return;
        }
        memcpy(salida + pos, parte, largo + 1);
        pos += largo;
    }
}

void barra_imprimir(double porcentaje, int ancho, Estilo e)
{
    char barra[BARRA_ANCHO_MAX * 3 + 3];
    barra_armar(barra, sizeof(barra), porcentaje, ancho);
    printf("%s%s%s %3.0f%%\n", estilo(e), barra, estilo_fin(), porcentaje);
}

static double porcentaje_de(long actual, long total)
{
    return total > 0 ? (double)actual * 100.0 / (double)total : 0.0;
}

void progreso_actualizar(const char *etiqueta, long actual, long total)
{
    char barra[BARRA_ANCHO_MAX * 3 + 3];

    if (!estilo_colores_activos())
    {
        return;
    }
    barra_armar(barra, sizeof(barra), porcentaje_de(actual, total), 30);
    printf("\r\033[2K%s%s%s %3.0f%% %.40s", estilo(ESTILO_ACENTO), barra, estilo_fin(),
           porcentaje_de(actual, total), etiqueta ? etiqueta : "");
    fflush(stdout);
    g_progreso_visible = 1;
}

void progreso_fin(void)
{
    if (g_progreso_visible)
    {
        fputs("\r\033[2K", stdout);
        fflush(stdout);
        g_progreso_visible = 0;
    }
}

void progreso_paso(const char *etiqueta, int paso, int total)
{
    char barra[BARRA_ANCHO_MAX * 3 + 3];
    barra_armar(barra, sizeof(barra), porcentaje_de(paso - 1, total), 20);
    printf("%s%s%s (%d/%d) %s\n", estilo(ESTILO_ACENTO), barra, estilo_fin(), paso, total,
           etiqueta ? etiqueta : "");
    fflush(stdout);
}
