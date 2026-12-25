/*
 * Ejecutor sin motor de fuzzing: repite los archivos que se le pasan (o todos
 * los de una carpeta) y, con "-azar=N", agrega N mutaciones de ellos. La semilla
 * es fija, asi que una falla se repite siempre. Con AFL++ se usa con "@@".
 */
#include "fuzz.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define MAX_ENTRADAS 4000
#define MAX_LARGO 65536

static uint8_t *g_datos[MAX_ENTRADAS];
static size_t g_largos[MAX_ENTRADAS];
static int g_total;
static uint32_t g_azar = 20261223;

static uint32_t azar(uint32_t tope)
{
    g_azar ^= g_azar << 13;
    g_azar ^= g_azar >> 17;
    g_azar ^= g_azar << 5;
    return g_azar % tope;
}

static void cargar(const char *ruta)
{
    struct stat st;
    if (stat(ruta, &st) != 0)
    {
        fprintf(stderr, "no existe: %s\n", ruta);
        exit(2);
    }
    if (S_ISDIR(st.st_mode))
    {
        DIR *d = opendir(ruta);
        struct dirent const *e;
        while (d && (e = readdir(d)) != NULL)
        {
            char hijo[1200];
            if (e->d_name[0] != '.')
            {
                snprintf(hijo, sizeof(hijo), "%s/%s", ruta, e->d_name);
                cargar(hijo);
            }
        }
        if (d)
        {
            closedir(d);
        }
        return;
    }
    FILE *f = fopen(ruta, "rb"); // NOSONAR: corpus del repositorio
    if (!f || g_total == MAX_ENTRADAS)
    {
        fprintf(stderr, "no se pudo leer: %s\n", ruta);
        exit(2);
    }
    uint8_t *datos = malloc(MAX_LARGO);
    g_largos[g_total] = datos ? fread(datos, 1, MAX_LARGO, f) : 0;
    g_datos[g_total++] = datos;
    fclose(f);
}

/* Unas pocas mutaciones clasicas: bits, valores limite, borrar, repetir y mezclar. */
static size_t mutar(uint8_t *b, size_t n)
{
    static const char *const trozos[] = {"\"", "{", "[", "}", ",", ":", "null", "-1", "1e999",
                                         "2147483648", "%s", "\\u0000", "\xFF", "|", "'", "<td>"
                                        };
    for (uint32_t k = 1 + azar(6); k > 0; k--)
    {
        size_t i = n ? azar((uint32_t)n) : 0;
        switch (azar(6))
        {
        case 0:
            if (n)
            {
                b[i] ^= (uint8_t)(1u << azar(8));
            }
            break;
        case 1:
            if (n)
            {
                b[i] = (uint8_t)azar(256);
            }
            break;
        case 2:
        {
            size_t corte = n ? azar((uint32_t)(n - i) + 1) : 0;
            memmove(b + i, b + i + corte, n - i - corte);
            n -= corte;
            break;
        }
        case 3:
        {
            size_t largo = n ? azar((uint32_t)(n - i) + 1) : 0;
            if (n + largo < MAX_LARGO)
            {
                memmove(b + i + largo, b + i, n - i);
                n += largo;
            }
            break;
        }
        case 4:
        {
            const char *t = trozos[azar(sizeof(trozos) / sizeof(trozos[0]))];
            size_t largo = strlen(t);
            if (n + largo < MAX_LARGO)
            {
                memmove(b + i + largo, b + i, n - i);
                memcpy(b + i, t, largo);
                n += largo;
            }
            break;
        }
        default:
            n = i;
            break;
        }
    }
    return n;
}

int main(int argc, char **argv)
{
    long mutaciones = 0;
    LLVMFuzzerInitialize(&argc, &argv);
    for (int i = 1; i < argc; i++)
    {
        if (strncmp(argv[i], "-azar=", 6) == 0)
        {
            mutaciones = strtol(argv[i] + 6, NULL, 10);
        }
        else
        {
            cargar(argv[i]);
        }
    }
    if (g_total == 0)
    {
        fprintf(stderr, "uso: fuzz_x [-azar=N] archivo|carpeta...\n");
        return 2;
    }
    for (int i = 0; i < g_total; i++)
    {
        LLVMFuzzerTestOneInput(g_datos[i], g_largos[i]);
    }
    static uint8_t b[MAX_LARGO];
    for (long m = 0; m < mutaciones; m++)
    {
        int i = (int)azar((uint32_t)g_total);
        memcpy(b, g_datos[i], g_largos[i]);
        size_t n = mutar(b, g_largos[i]);
        /* Si falla, la entrada queda en el sandbox lista para el corpus. */
        FILE *f = fopen("ultima_entrada.bin", "wb"); // NOSONAR: archivo del sandbox
        if (f)
        {
            fwrite(b, 1, n, f);
            fclose(f);
        }
        LLVMFuzzerTestOneInput(b, n);
    }
    fprintf(stderr, "%d entradas del corpus y %ld mutaciones, sin fallas\n", g_total, mutaciones);
    return 0;
}
