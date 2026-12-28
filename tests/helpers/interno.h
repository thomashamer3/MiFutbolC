/*
 * Para los test_interno_<modulo>.c: incluyen el .c del modulo entero, asi llegan a sus
 * funciones static y pueden cambiar, con macros, lo que le pide al sistema:
 *
 *     static BOOL falso_Algo(...) { return FALLA(Algo) ? FALSE : Algo(...); }
 *     #define Algo falso_Algo
 *     #include "../../modulo.c"
 *
 * El enlazador usa esta copia del modulo y no la de la biblioteca.
 */
#ifndef INTERNO_H
#define INTERNO_H

#include <string.h>

/* Nombre de la funcion que tiene que fallar; NULL: ninguna. */
static const char *g_falla;

#define FALLA(funcion) (g_falla && strcmp(g_falla, #funcion) == 0)

#endif
