#include "mock_memoria.h"

#include "sqlite3.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void *__real_malloc(size_t n);
void *__real_calloc(size_t n, size_t m);
void *__real_realloc(void *p, size_t n);
char *__real_strdup(const char *texto);
void __real_free(void *p);

/* Tabla abierta de tamano fijo: anotar no puede reservar memoria. */
#define TABLA (1u << 18)
#define BORRADO ((void *)1)

typedef struct
{
    void *p;
    size_t bytes;
    void *donde;
} Bloque;

static Bloque g_tabla[TABLA];
static int g_vigilar;
static long g_cuenta;
static long g_fallar_en;
static int g_fallar_todas;
static Puntos *g_puntos;

static size_t hash_puntero(const void *p)
{
    return (size_t)(((uintptr_t)p >> 4) * 2654435761u) & (TABLA - 1);
}

static void anotar(void *p, size_t bytes, void *donde)
{
    if (!g_vigilar || !p)
    {
        return;
    }
    size_t i = hash_puntero(p);
    for (size_t k = 0; k < TABLA; k++, i = (i + 1) & (TABLA - 1))
    {
        if (!g_tabla[i].p || g_tabla[i].p == BORRADO)
        {
            g_tabla[i] = (Bloque) {p, bytes, donde};
            return;
        }
    }
}

static void olvidar(const void *p)
{
    if (!g_vigilar || !p)
    {
        return;
    }
    size_t i = hash_puntero(p);
    for (size_t k = 0; k < TABLA && g_tabla[i].p; k++, i = (i + 1) & (TABLA - 1))
    {
        if (g_tabla[i].p == p)
        {
            g_tabla[i].p = BORRADO;
            return;
        }
    }
}

static int toca_fallar(void *donde)
{
    g_cuenta++;
    if (g_puntos)
    {
        puntos_anotar(g_puntos, (uintptr_t)donde, g_cuenta);
    }
    return g_fallar_en > 0 &&
           (g_cuenta == g_fallar_en || (g_fallar_todas && g_cuenta > g_fallar_en));
}

void *__wrap_malloc(size_t n)
{
    if (toca_fallar(__builtin_return_address(0)))
    {
        return NULL;
    }
    void *p = __real_malloc(n);
    anotar(p, n, __builtin_return_address(0));
    return p;
}

void *__wrap_calloc(size_t n, size_t m)
{
    if (toca_fallar(__builtin_return_address(0)))
    {
        return NULL;
    }
    void *p = __real_calloc(n, m);
    anotar(p, n * m, __builtin_return_address(0));
    return p;
}

void *__wrap_realloc(void *viejo, size_t n)
{
    if (toca_fallar(__builtin_return_address(0)))
    {
        return NULL;
    }
    /* Se olvida antes: despues del realloc el puntero viejo ya no se puede usar. */
    olvidar(viejo);
    void *p = __real_realloc(viejo, n);
    anotar(p, n, __builtin_return_address(0));
    return p;
}

char *__wrap_strdup(const char *texto)
{
    if (toca_fallar(__builtin_return_address(0)))
    {
        return NULL;
    }
    char *p = __real_strdup(texto);
    anotar(p, strlen(texto) + 1, __builtin_return_address(0));
    return p;
}

void __wrap_free(void *p)
{
    olvidar(p);
    __real_free(p);
}

/* Reservador de SQLite: el tamano va en una cabecera de 16 bytes. */
static void *sq_malloc(int n)
{
    size_t *p = __real_malloc((size_t)n + 16);
    if (!p)
    {
        return NULL;
    }
    *p = (size_t)n;
    return (char *)p + 16;
}

static void sq_free(void *p)
{
    __real_free((char *)p - 16);
}

static int sq_size(void *p)
{
    return p ? (int)*(size_t *)(void *)((char *)p - 16) : 0;
}

static void *sq_realloc(void *viejo, int n)
{
    size_t *p = __real_realloc((char *)viejo - 16, (size_t)n + 16);
    if (!p)
    {
        return NULL;
    }
    *p = (size_t)n;
    return (char *)p + 16;
}

static int sq_roundup(int n)
{
    return (n + 7) & ~7;
}

static int sq_init([[maybe_unused]] void *ctx)
{
    return SQLITE_OK;
}

static void sq_shutdown([[maybe_unused]] void *ctx)
{
    /* No hay nada que cerrar. */
}

void mock_memoria_iniciar(void)
{
    static const sqlite3_mem_methods metodos = {sq_malloc,  sq_free, sq_realloc,  sq_size,
                                                sq_roundup, sq_init, sq_shutdown, NULL
                                               };
    sqlite3_shutdown();
    sqlite3_config(SQLITE_CONFIG_MALLOC, &metodos);
    sqlite3_initialize();
}

void mock_memoria_fallar(long n, int todas)
{
    g_cuenta = 0;
    g_fallar_en = n;
    g_fallar_todas = todas;
}

void mock_memoria_anotar(Puntos *p)
{
    g_puntos = p;
}

long mock_memoria_reservas(void)
{
    return g_cuenta;
}

void mock_memoria_vigilar(int activo)
{
    memset(g_tabla, 0, sizeof(g_tabla));
    g_vigilar = activo;
}

void mock_memoria_listar(void (*ver)(size_t bytes, void *donde, void *ctx), void *ctx)
{
    for (size_t i = 0; i < TABLA; i++)
    {
        if (g_tabla[i].p && g_tabla[i].p != BORRADO)
        {
            ver(g_tabla[i].bytes, g_tabla[i].donde, ctx);
        }
    }
}

long mock_memoria_vivos(size_t *bytes, void **donde)
{
    long n = 0;
    size_t total = 0;
    for (size_t i = 0; i < TABLA; i++)
    {
        if (g_tabla[i].p && g_tabla[i].p != BORRADO)
        {
            if (n == 0 && donde)
            {
                *donde = g_tabla[i].donde;
            }
            n++;
            total += g_tabla[i].bytes;
        }
    }
    if (bytes)
    {
        *bytes = total;
    }
    return n;
}
