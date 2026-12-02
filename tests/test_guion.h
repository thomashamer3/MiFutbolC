/*
 * Correr un menu interactivo con un guion: stdin lee de un archivo y stdout va
 * a otro. Lo comparten los tests de Modificar y Eliminar. Incluir despues de
 * test_db_fixture.h.
 */
#ifndef TEST_GUION_H
#define TEST_GUION_H

#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#define fd_dup _dup
#define fd_dup2 _dup2
#define fd_close _close
#define fd_fileno _fileno
#else
#include <unistd.h>
#define fd_dup dup
#define fd_dup2 dup2
#define fd_close close
#define fd_fileno fileno
#endif

static char g_entrada_path[1024];
static char g_salida_path[1024];

/* Corre @p accion con stdin leyendo @p guion y stdout a un archivo; devuelve la
 * salida (malloc). test_partido_modificar.c tiene su propia version con sobrante. */
static inline char *correr_con_guion(void (*accion)(void), const char *guion)
{
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, g_entrada_path, "wb"));
    fputs(guion, f);
    fclose(f);

    fflush(stdout);
    int stdin_guardado = fd_dup(fd_fileno(stdin));
    int stdout_guardado = fd_dup(fd_fileno(stdout));
    TEST_ASSERT_TRUE(stdin_guardado >= 0 && stdout_guardado >= 0);
    int redirigido = freopen(g_entrada_path, "r", stdin) != NULL && // NOSONAR: redirige stdin, freopen_s no aplica
                     freopen(g_salida_path, "w", stdout) != NULL; // NOSONAR
    if (redirigido)
    {
        accion();
    }
    fflush(stdout);
    fd_dup2(stdout_guardado, fd_fileno(stdout));
    fd_dup2(stdin_guardado, fd_fileno(stdin));
    fd_close(stdout_guardado);
    fd_close(stdin_guardado);
    clearerr(stdin);
    clearerr(stdout);
    remove(g_entrada_path);

    TEST_ASSERT_TRUE(redirigido);
    return leer_y_borrar(g_salida_path, NULL);
}

/* Perfil de prueba y rutas del guion y de la salida. Devuelve 0 si fallo. */
static inline int guion_iniciar(const char *perfil)
{
    if (!fixture_iniciar(perfil, g_entrada_path, sizeof(g_entrada_path), "_entrada.txt"))
    {
        return 0;
    }
    snprintf(g_salida_path, sizeof(g_salida_path), "%s" TEST_SEP "%s_salida.txt", get_data_dir(),
             perfil);
    return 1;
}

#endif
