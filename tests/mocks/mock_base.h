/*
 * SQLite bajo control del test (con -Wl,--wrap): hace fallar una de las llamadas
 * que hace la app, como si otro programa tuviera la base tomada. Lo que SQLite
 * hace por dentro no pasa por aca.
 */
#ifndef MOCK_BASE_H
#define MOCK_BASE_H

#include "puntos.h"

/* La llamada numero @p n desde ahora (1 = la proxima) devuelve SQLITE_BUSY; 0
 * desactiva. Con @p todas en 1 tambien fallan las siguientes. Los ROLLBACK nunca
 * fallan: en SQLite tampoco lo hacen por un bloqueo. */
void mock_base_fallar(long n, int todas);

/* Fallan todas las llamadas cuyo SQL contiene @p texto; NULL desactiva. */
void mock_base_fallar_sql(const char *texto);

/* Llamadas hechas desde el ultimo mock_base_fallar(). */
long mock_base_llamadas(void);

/* Anota en @p p los lugares donde se puede hacer fallar una llamada; NULL deja de anotar. */
void mock_base_anotar(Puntos *p);

#endif
