#include "entorno.h"
#include "mono.h"

#include "compat_port.h"
#include "menu.h"
#include "utils.h"
#include <ctype.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#define fd_dup _dup
#define fd_dup2 _dup2
#define fd_close _close
#define fd_fileno _fileno
#define DISPOSITIVO_NULO "NUL"
#else
#include <termios.h>
#include <unistd.h>
#define fd_dup dup
#define fd_dup2 dup2
#define fd_close close
#define fd_fileno fileno
#define DISPOSITIVO_NULO "/dev/null"
#endif

#define SALIDA "mono_salida.txt"
#define LECTURAS_TRAS_EOF 300
#define MAX_VISITADOS 2000

char *__real_fgets(char *buf, int n, FILE *f);
int __real_getchar(void);
void __real_ejecutar_menu(const char *titulo, const MenuItem *items, int cantidad);
[[noreturn]] void __real_exit(int codigo);

static struct
{
    int activo;
    MonoModo modo;
    unsigned azar;
    int quedan;
    int tras_eof;
    const char *guion;
    char linea[600]; /* respuesta a medio leer por getchar/_getch */
    size_t pos;
    jmp_buf *salto;
    MonoAviso aviso;
    char camino[1024];
    long desde; /* donde empieza en SALIDA lo de la accion actual */
} g;

/* Lo que lee el mono no cuenta como una lectura de la app (ver mock_archivos). */
FILE *__real_fopen(const char *ruta, const char *modo);
long __real_ftell(FILE *f);
size_t __real_fread(void *p, size_t tam, size_t n, FILE *f);
char *__real_malloc(size_t n);
#define fopen __real_fopen
#define ftell __real_ftell
#define fread __real_fread

/* SALIDA desde el byte @p desde hasta el final; NULL si no se puede leer. */
static char *leer_salida(long desde, long *fin)
{
    fflush(stdout);
    FILE *f = fopen(SALIDA, "rb"); // NOSONAR: igual que en leer_pregunta
    if (!f)
    {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long largo = ftell(f);
    if (fin)
    {
        *fin = largo;
    }
    size_t tam = largo > desde ? (size_t)(largo - desde) : 0;
    char *texto = calloc(1, tam + 1);
    fseek(f, desde, SEEK_SET);
    if (texto && fread(texto, 1, tam, f) != tam)
    {
        texto[0] = '\0';
    }
    fclose(f);
    return texto;
}

char *mono_salida_accion(void)
{
    return leer_salida(g.desde, NULL);
}

static void (*g_visitados[MAX_VISITADOS])(void);
static char g_caminos[MAX_VISITADOS][160];
static int g_total_visitados;
static char *g_texto_salida;

static unsigned azar(unsigned tope)
{
    g.azar = g.azar * 1103515245u + 12345u;
    return (g.azar >> 16) % tope;
}

/* Lo ultimo que se mostro, en minusculas. */
static void leer_pregunta(char *out, size_t tam)
{
    out[0] = '\0';
    fflush(stdout);
    /* fopen y no fopen_s: en Windows fopen_s abre en exclusiva y stdout todavia
     * tiene el archivo abierto. */
    FILE *f = fopen(SALIDA, "rb"); // NOSONAR
    if (!f)
    {
        return;
    }
    fseek(f, 0, SEEK_END);
    long largo = ftell(f);
    long desde = largo > (long)tam - 1 ? largo - ((long)tam - 1) : 0;
    fseek(f, desde, SEEK_SET);
    size_t n = fread(out, 1, tam - 1, f);
    fclose(f);
    out[n] = '\0';
    for (size_t i = 0; i < n; i++)
    {
        out[i] = (char)tolower((unsigned char)out[i]);
    }
    const char *ultima = strrchr(out, '\n');
    if (ultima && ultima[1] != '\0')
    {
        memmove(out, ultima + 1, strlen(ultima + 1) + 1);
    }
}

static void respuesta_hostil(char *out, size_t tam)
{
    static const char *const basura[] =
    {
        "", "-1", "0", "99999", "2147483647", "2147483648", "-2147483648", "abc", "1 2 3",
        "'; DROP TABLE partido; --", "%s%n%x", "../../etc/passwd", "31/02/2025", "2025-13-45",
        "99:99", "1e400", "nan", "   ", "\t", "<b>&\"'", "\xC3\xB1\xC3\xA1", "\xFF\xFE", "s", "n",
        "1.5", "+", "00000000000000000001", "S/N"
    };
    if (azar(12) == 0)
    {
        size_t largo = 200 + azar(300);
        memset(out, 'A', largo);
        out[largo] = '\0';
        return;
    }
    snprintf(out, tam, "%s", basura[azar(sizeof(basura) / sizeof(basura[0]))]);
}

/* Devuelve 0 si la pregunta no pide una fecha. */
static int respuesta_fecha(const char *p, char *out, size_t tam)
{
    static const char *const fechas[] = {"15/03/2025", "01/12/2024", "28/02/2023", "29/02/2024"};

    if (entorno_contiene_alguna(p, "yyyy-mm-dd|aaaa-mm-dd"))
    {
        snprintf(out, tam, "2025-03-15%s", strstr(p, "hh") ? " 18:30" : "");
    }
    else if (entorno_contiene_alguna(p, "yyyy-mm|aaaa-mm"))
    {
        snprintf(out, tam, "2025-03");
    }
    else if (entorno_contiene_alguna(p, "mm/yyyy|mm/aaaa"))
    {
        snprintf(out, tam, "03/2025");
    }
    else if (entorno_contiene_alguna(p, "fecha|dd/mm"))
    {
        snprintf(out, tam, "%s%s", fechas[azar(4)],
                 entorno_contiene_alguna(p, "hora|hh") ? " 18:30" : "");
    }
    else
    {
        return 0;
    }
    return 1;
}

static void respuesta_valida(const char *p, char *out, size_t tam)
{
    /* Texto fijo y, si hay tope, un numero desde @c base. Gana la primera que coincide. */
    static const struct
    {
        const char *partes;
        const char *texto;
        unsigned base;
        unsigned tope;
    } reglas[] =
    {
        {"hh:mm|hora", "18:30", 0, 0},
        {"precio|monto|costo|presupuesto|limite|valor", "", 100, 5000},
        {"anio|a\xC3\xB1o", "", 2023, 3},
        {"contrase", "clave1234", 0, 0},
        {"nombre|descrip|coment|nota|texto|jugador:|marca|modelo|rival|titulo|tag|etiqueta", "Dato ", 0, 50}
    };

    if (entorno_contiene_alguna(p, "enter para|press enter"))
    {
        out[0] = '\0';
        return;
    }
    if (entorno_contiene_alguna(p, "s/n|y/n"))
    {
        snprintf(out, tam, "%s", azar(4) ? "s" : "n");
        return;
    }
    if (respuesta_fecha(p, out, tam))
    {
        return;
    }
    for (size_t i = 0; i < sizeof(reglas) / sizeof(reglas[0]); i++)
    {
        if (entorno_contiene_alguna(p, reglas[i].partes))
        {
            int n = snprintf(out, tam, "%s", reglas[i].texto);
            if (reglas[i].tope)
            {
                snprintf(out + n, tam - (size_t)n, "%u", reglas[i].base + azar(reglas[i].tope));
            }
            return;
        }
    }
    snprintf(out, tam, "%u", azar(9) ? 1 + azar(6) : azar(25));
}

/* Con MONO_TRAZA muestra cada pregunta con la respuesta que recibe. */
static void trazar(const char *respuesta)
{
    if (!getenv("MONO_TRAZA")) // NOSONAR: estandar; el aviso es solo de MSVC
    {
        return;
    }
    char pregunta[80];
    leer_pregunta(pregunta, sizeof(pregunta));
    for (char *p = pregunta; *p; p++)
    {
        *p = (char)(*p == '\n' || *p == '\r' ? '/' : *p);
    }
    fprintf(stderr, "    %s => \"%s\"\n", pregunta, respuesta);
}

/* Devuelve la proxima respuesta, o NULL si la entrada ya esta cerrada. */
static const char *proxima_respuesta(void)
{
    static char out[600];

    if (g.guion)
    {
        if (*g.guion == '\0')
        {
            g.quedan = 0;
        }
        else
        {
            size_t largo = strcspn(g.guion, "\n");
            snprintf(out, sizeof(out), "%.*s", (int)largo, g.guion);
            g.guion += largo + (g.guion[largo] == '\n');
            trazar(out);
            return out;
        }
    }
    if (g.quedan <= 0)
    {
        if (++g.tras_eof > LECTURAS_TRAS_EOF)
        {
            longjmp(*g.salto, MONO_ATASCADO + 1);
        }
        return NULL;
    }
    g.quedan--;

    if (g.modo == MONO_HOSTIL ? azar(10) != 0 : (g.modo == MONO_MIXTO && azar(4) == 0))
    {
        respuesta_hostil(out, sizeof(out));
    }
    else
    {
        char pregunta[400];
        leer_pregunta(pregunta, sizeof(pregunta));
        respuesta_valida(pregunta, out, sizeof(out));
    }
    return out;
}

static char *leer_linea(char *buf, int n, FILE *f)
{
    if (!g.linea[g.pos])
    {
        const char *r = proxima_respuesta();
        if (!r)
        {
            /* stdin apunta al dispositivo nulo: deja feof(stdin) en verdadero. */
            return __real_fgets(buf, n, f);
        }
        snprintf(g.linea, sizeof(g.linea), "%s\n", r);
        g.pos = 0;
    }
    /* Como fgets: si no entra, el resto queda para la proxima lectura. */
    int i = 0;
    while (i < n - 1 && g.linea[g.pos])
    {
        buf[i++] = g.linea[g.pos++];
        if (buf[i - 1] == '\n')
        {
            break;
        }
    }
    buf[i] = '\0';
    return buf;
}

char *__wrap_fgets(char *buf, int n, FILE *f)
{
    return g.activo && f == stdin && n > 1 ? leer_linea(buf, n, f) : __real_fgets(buf, n, f);
}

int __wrap_getchar(void)
{
    char c[2];
    if (!g.activo)
    {
        return __real_getchar();
    }
    return leer_linea(c, 2, stdin) ? (unsigned char)c[0] : EOF;
}

#ifdef _WIN32
typedef int(__cdecl *GetchFn)(void);

/* conio.h importa _getch de la DLL: --wrap no llega, se reemplaza el puntero. */
static int __cdecl mock_getch(void)
{
    char c[2];
    if (!g.activo)
    {
        HMODULE crt = GetModuleHandleA("ucrtbase.dll");
        GetchFn real = (GetchFn)(void *)GetProcAddress(crt ? crt : GetModuleHandleA("msvcrt.dll"),
                       "_getch");
        return real ? real() : EOF;
    }
    /* Sin consola, _getch devuelve EOF para siempre. */
    return leer_linea(c, 2, stdin) ? (unsigned char)c[0] : EOF;
}
void *__imp__getch = (void *)&mock_getch;
#else
int __real_getc(FILE *f);

/* Con optimizacion, glibc convierte getchar() en getc(stdin). */
int __wrap_getc(FILE *f)
{
    return g.activo && f == stdin ? __wrap_getchar() : __real_getc(f);
}

char *__real___fgets_chk(char *buf, size_t tam, int n, FILE *f);

/* Y con _FORTIFY_SOURCE, fgets() en __fgets_chk(). */
char *__wrap___fgets_chk(char *buf, size_t tam, int n, FILE *f)
{
    return g.activo && f == stdin && n > 1 ? leer_linea(buf, n, f)
           : __real___fgets_chk(buf, tam, n, f);
}

int __real_tcgetattr(int fd, void *t);

/* La lectura de contrasenas pide una terminal: se le dice que la hay. */
int __wrap_tcgetattr(int fd, void *t)
{
    if (!g.activo)
    {
        return __real_tcgetattr(fd, t);
    }
    memset(t, 0, sizeof(struct termios));
    return 0;
}
#endif

[[noreturn]] void __wrap_exit(int codigo)
{
    if (g.activo && g.salto)
    {
        longjmp(*g.salto, MONO_SALIO + 1);
    }
    __real_exit(codigo);
}

static int visitar(void (*accion)(void))
{
    for (int i = 0; i < g_total_visitados; i++)
    {
        if (g_visitados[i] == accion)
        {
            return 0;
        }
    }
    if (g_total_visitados < MAX_VISITADOS)
    {
        g_visitados[g_total_visitados++] = accion;
    }
    return 1;
}

void mono_olvidar_visitados(void)
{
    g_total_visitados = 0;
}

int mono_acciones(void)
{
    return g_total_visitados;
}

void (*mono_accion(int i, const char **camino))(void)
{
    if (camino)
    {
        *camino = g_caminos[i];
    }
    return g_visitados[i];
}

/* Una accion con su propio punto de retorno y su propia cuota de respuestas. */
static MonoFin ejecutar_accion(void (*accion)(void), int respuestas)
{
    jmp_buf aqui;
    jmp_buf *anterior = g.salto;
    volatile MonoFin fin = MONO_OK; // NOSONAR: se cambia entre setjmp y longjmp

    g.quedan = g.modo == MONO_EOF ? 0 : respuestas;
    g.tras_eof = 0;
    g.linea[0] = '\0';
    g.pos = 0;
    clearerr(stdin);
    app_test_reiniciar_eof();

    int salto = setjmp(aqui);
    if (salto == 0)
    {
        g.salto = &aqui;
        accion();
    }
    else
    {
        fin = (MonoFin)(salto - 1);
    }
    g.salto = anterior;
    return fin;
}

static int g_respuestas;

/* En lugar de mostrar el menu, ejecuta cada una de sus opciones una vez. */
void __wrap_ejecutar_menu(const char *titulo, const MenuItem *items, int cantidad)
{
    if (!g.activo || g.guion)
    {
        __real_ejecutar_menu(titulo, items, cantidad);
        return;
    }
    size_t largo = strlen(g.camino);
    for (int i = 0; i < cantidad; i++)
    {
        if (!items[i].accion || !visitar(items[i].accion))
        {
            continue;
        }
        snprintf(g.camino + largo, sizeof(g.camino) - largo, " > %s", items[i].texto);
        snprintf(g_caminos[g_total_visitados - 1], sizeof(g_caminos[0]), "%.159s", g.camino);
        if (getenv("MONO_TRAZA")) // NOSONAR: solo para depurar
        {
            fprintf(stderr, "> %s\n", g.camino);
        }
        MonoFin fin = ejecutar_accion(items[i].accion, g_respuestas);
        if (g.aviso)
        {
            g.aviso(g.camino, fin);
            free(leer_salida(g.desde, &g.desde));
        }
        g.camino[largo] = '\0';
    }
    /* Y el menu de verdad, sin opciones: dibuja, rechaza dos entradas y sale con EOF. */
    g.quedan = g.modo == MONO_EOF ? 0 : 2;
    g.tras_eof = 0;
    __real_ejecutar_menu(titulo, items, 0);
}

static MonoFin correr(const char *nombre, void (*accion)(void), int respuestas)
{
    fflush(stdout);
    int entrada = fd_dup(fd_fileno(stdin));
    int salida = fd_dup(fd_fileno(stdout));
    if (!freopen(DISPOSITIVO_NULO, "r", stdin) || !freopen(SALIDA, "w", stdout)) // NOSONAR: estandar; el aviso es solo de MSVC
    {
        fprintf(stderr, "mono: no se pudo redirigir la consola\n");
        abort();
    }
    snprintf(g.camino, sizeof(g.camino), "%s", nombre);
    g_respuestas = respuestas;
    if (g.aviso)
    {
        g.aviso(NULL, MONO_OK); /* consola ya redirigida, todavia sin acciones */
    }
    g.activo = 1;
    MonoFin fin = ejecutar_accion(accion, respuestas);
    g.activo = 0;

    fflush(stdout);
    fd_dup2(salida, fd_fileno(stdout));
    fd_dup2(entrada, fd_fileno(stdin));
    fd_close(salida);
    fd_close(entrada);
    clearerr(stdin);
    clearerr(stdout);

    free(g_texto_salida);
    g_texto_salida = leer_salida(0, NULL);
    return fin;
}

MonoFin mono_correr(const char *nombre, void (*accion)(void), MonoModo modo, unsigned semilla,
                    int respuestas, MonoAviso aviso)
{
    memset(&g, 0, sizeof(g));
    g.modo = modo;
    g.azar = semilla;
    g.aviso = aviso;
    return correr(nombre, accion, respuestas);
}

MonoFin mono_guion(void (*accion)(void), const char *lineas)
{
    memset(&g, 0, sizeof(g));
    g.modo = MONO_VALIDO;
    g.guion = lineas;
    return correr("guion", accion, 1);
}

const char *mono_salida(void)
{
    return g_texto_salida ? g_texto_salida : "";
}
