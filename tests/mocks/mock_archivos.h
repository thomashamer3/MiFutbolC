/*
 * Archivos y reloj bajo control del test: hace fallar una de las llamadas que hace
 * la app para abrir, medir, leer, borrar o mover un archivo, o para leer la fecha,
 * como con el disco lleno o un archivo tomado por otro programa.
 */
#ifndef MOCK_ARCHIVOS_H
#define MOCK_ARCHIVOS_H

#include "puntos.h"

/* La llamada numero @p n desde ahora (1 = la proxima) falla; 0 desactiva. Con @p todas
 * en 1 tambien fallan las siguientes. */
void mock_archivos_fallar(long n, int todas);

/* Anota en @p p los lugares donde se puede hacer fallar una llamada; NULL deja de anotar. */
void mock_archivos_anotar(Puntos *p);

/* Llamadas hechas desde el ultimo mock_archivos_fallar(). */
long mock_archivos_llamadas(void);

#endif
