/*
 * Memoria bajo control del test (con -Wl,--wrap): hace fallar una reserva
 * elegida y cuenta los bloques que quedaron sin liberar, con quien los pidio.
 * SQLite usa su propio reservador (ver mock_memoria_iniciar) para que su cache
 * no aparezca como fuga de la app.
 */
#ifndef MOCK_MEMORIA_H
#define MOCK_MEMORIA_H

#include "puntos.h"
#include <stddef.h>

/* Antes de abrir la base: separa las reservas de SQLite de las de la app. */
void mock_memoria_iniciar(void);

/* La reserva numero @p n desde ahora (1 = la proxima) devuelve NULL; 0 desactiva.
 * Con @p todas en 1 tambien fallan las siguientes. */
void mock_memoria_fallar(long n, int todas);

/* Reservas hechas desde el ultimo mock_memoria_fallar(). */
long mock_memoria_reservas(void);

/* Anota en @p p los lugares donde se puede hacer fallar una reserva; NULL deja de anotar. */
void mock_memoria_anotar(Puntos *p);

/* Empieza a anotar bloques; lo reservado antes no cuenta. */
void mock_memoria_vigilar(int activo);

/* Bloques anotados que siguen vivos; escribe en @p donde la direccion del primero. */
long mock_memoria_vivos(size_t *bytes, void **donde);

/* Recorre los bloques vivos. */
void mock_memoria_listar(void (*ver)(size_t bytes, void *donde, void *ctx), void *ctx);

#endif
