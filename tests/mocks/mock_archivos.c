#include "mock_archivos.h"

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#else
#include <sys/stat.h>
#endif

static long g_cuenta;
static long g_fallar_en;
static int g_fallar_todas;
static Puntos *g_puntos;

static int toca_fallar(void *donde)
{
    g_cuenta++;
    if (g_puntos)
    {
        puntos_anotar(g_puntos, (uintptr_t)donde, g_cuenta);
    }
    if (g_fallar_en > 0 &&
            (g_cuenta == g_fallar_en || (g_fallar_todas && g_cuenta > g_fallar_en)))
    {
        errno = EACCES;
        return 1;
    }
    return 0;
}

#define TOCA_FALLAR() toca_fallar(__builtin_return_address(0))

FILE *__real_fopen(const char *ruta, const char *modo);
long __real_ftell(FILE *f);
size_t __real_fread(void *p, size_t tam, size_t n, FILE *f);
size_t __real_fwrite(const void *p, size_t tam, size_t n, FILE *f);
int __real_remove(const char *ruta);
int __real_rename(const char *vieja, const char *nueva);

FILE *__wrap_fopen(const char *ruta, const char *modo)
{
    return TOCA_FALLAR() ? NULL : __real_fopen(ruta, modo);
}

long __wrap_ftell(FILE *f)
{
    return TOCA_FALLAR() ? -1 : __real_ftell(f);
}

size_t __wrap_fread(void *p, size_t tam, size_t n, FILE *f)
{
    if (TOCA_FALLAR())
    {
        (void)fputc('x', f); /* en un archivo abierto para leer deja anotado el error */
        return 0;
    }
    return __real_fread(p, tam, n, f);
}

/* Lo que va a la pantalla tambien pasa por fwrite: eso no falla. */
size_t __wrap_fwrite(const void *p, size_t tam, size_t n, FILE *f)
{
    return f != stdout && f != stderr && TOCA_FALLAR() ? 0 : __real_fwrite(p, tam, n, f);
}

int __wrap_remove(const char *ruta)
{
    return TOCA_FALLAR() ? -1 : __real_remove(ruta);
}

int __wrap_rename(const char *vieja, const char *nueva)
{
    return TOCA_FALLAR() ? -1 : __real_rename(vieja, nueva);
}

#ifdef _WIN32
int __real__mkdir(const char *ruta);

int __wrap__mkdir(const char *ruta)
{
    return TOCA_FALLAR() ? -1 : __real__mkdir(ruta);
}

errno_t __real__localtime64_s(struct tm *fecha, const __time64_t *segundos);

errno_t __wrap__localtime64_s(struct tm *fecha, const __time64_t *segundos)
{
    return TOCA_FALLAR() ? EINVAL : __real__localtime64_s(fecha, segundos);
}

/* fopen_s y MoveFileEx vienen de una DLL: --wrap no llega, se reemplaza el puntero. */
static errno_t __cdecl mock_fopen_s(FILE **f, const char *ruta, const char *modo)
{
    typedef errno_t(__cdecl *FopenS)(FILE **, const char *, const char *);
    static FopenS real;
    if (!real)
    {
        HMODULE crt = GetModuleHandleA("ucrtbase.dll");
        real = (FopenS)(void *)GetProcAddress(crt ? crt : GetModuleHandleA("msvcrt.dll"), "fopen_s");
    }
    if (TOCA_FALLAR())
    {
        *f = NULL;
        return EACCES;
    }
    return real(f, ruta, modo);
}
void *__imp_fopen_s = (void *)&mock_fopen_s;
#else
/* Con _FORTIFY_SOURCE, glibc llama a esta en lugar de fread si no puede probar que entra. */
size_t __real___fread_chk(void *p, size_t lugar, size_t tam, size_t n, FILE *f);

size_t __wrap___fread_chk(void *p, size_t lugar, size_t tam, size_t n, FILE *f)
{
    if (TOCA_FALLAR())
    {
        (void)fputc('x', f);
        return 0;
    }
    return __real___fread_chk(p, lugar, tam, n, f);
}

int __real_mkdir(const char *ruta, mode_t modo);

int __wrap_mkdir(const char *ruta, mode_t modo)
{
    return TOCA_FALLAR() ? -1 : __real_mkdir(ruta, modo);
}
#endif

void mock_archivos_fallar(long n, int todas)
{
    g_cuenta = 0;
    g_fallar_en = n;
    g_fallar_todas = todas;
}

void mock_archivos_anotar(Puntos *p)
{
    g_puntos = p;
}

long mock_archivos_llamadas(void)
{
    return g_cuenta;
}
