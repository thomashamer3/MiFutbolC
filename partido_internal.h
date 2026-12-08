#ifndef PARTIDO_INTERNAL_H
#define PARTIDO_INTERNAL_H

/* Ayudas compartidas por los archivos partido_*.c. No es API publica. */

#include "db.h"
#include "utils.h"

static inline int preparar_stmt(const char *sql, sqlite3_stmt **stmt)
{
    return db_prepare_stmt(stmt, sql);
}

static inline const char *stmt_text_or_default(sqlite3_stmt *stmt, int columna,
        const char *fallback)
{
    const unsigned char *valor = sqlite3_column_text(stmt, columna);
    return valor ? (const char *)valor : fallback;
}

/* partido_simulador.c */
void simular_partido_guardados(void);

/* partido_tags.c */
void menu_marcar_favorito_partido(void);
void menu_gestion_tags_partido(void);

#endif /* PARTIDO_INTERNAL_H */
