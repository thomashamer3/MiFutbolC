/*
 * Lugares distintos donde se puede hacer fallar una accion. Un listado hace la
 * misma llamada una vez por fila: alcanza con probar las dos primeras.
 */
#ifndef PUNTOS_H
#define PUNTOS_H

#include <stdint.h>

#define PUNTOS_MAX 4000

typedef struct
{
    int total;
    long n[PUNTOS_MAX]; /* numero de llamada, como lo piden los mock_*_fallar() */
    uintptr_t clave[PUNTOS_MAX];
} Puntos;

/* Anota la llamada @p n si @p clave aparecio menos de dos veces. */
static inline void puntos_anotar(Puntos *p, uintptr_t clave, long n)
{
    int veces = 0;
    for (int i = 0; i < p->total; i++)
    {
        veces += p->clave[i] == clave;
    }
    if (veces < 2 && p->total < PUNTOS_MAX)
    {
        p->clave[p->total] = clave;
        p->n[p->total++] = n;
    }
}

#endif
