#ifndef PARTIDO_INTERNAL_H
#define PARTIDO_INTERNAL_H

/* Ayudas compartidas por los archivos partido_*.c. No es API publica. */

#include "db.h"
#include "utils.h"

#define PARTIDO_SELECT_COLUMNS                                                                     \
    "SELECT p.id, can.nombre, fecha_hora, goles, asistencias, c.nombre, "                          \
    "resultado, rendimiento_general, cansancio, estado_animo, "                                    \
    "comentario_personal, clima, dia, precio, "                                                    \
    "IFNULL(p.tipo_partido, 1), IFNULL(p.rival_nombre, ''), "                                      \
    "IFNULL(p.tipo_rival, ''), IFNULL(p.posicion_jugada, ''), "                                    \
    "IFNULL(p.minutos_jugados, 0), IFNULL(p.intensidad, 0), "                                      \
    "IFNULL(p.esfuerzo_percibido, 0), IFNULL(p.condicion_cancha, ''), "                            \
    "IFNULL(p.arbitraje, ''), IFNULL(p.eventos_clave, ''), "                                       \
    "IFNULL(p.rating_tecnico, 0), IFNULL(p.rating_fisico, 0), "                                    \
    "IFNULL(p.rating_mental, 0), "                                                                 \
    "IFNULL(p.estado_cancha, 0), IFNULL(p.goles_equipo, -1), "                                     \
    "IFNULL(p.goles_rival, -1), IFNULL(p.formato_partido, ''), "                                   \
    "IFNULL(p.tarjeta, 1), IFNULL(p.goles_en_contra, 0), "                                         \
    "IFNULL(p.dolor_fisico, 0), p.temperatura_c, "                                                 \
    "IFNULL(p.arbitraje_score, 0), IFNULL(p.lo_mejor, ''), "                                       \
    "IFNULL(p.que_mejorar, ''), IFNULL(p.tags, ''), "                                              \
    "IFNULL(p.goles_detalle, ''), IFNULL(p.asistencias_detalle, ''), "                             \
    "p.atajaste_todo_el_partido, "                                                                 \
    "p.precip_mm, p.wind_kmh, p.weather_code, IFNULL(p.clima_json, ''), "                          \
    "p.apparent_temp_c, b.nombre, p.botin_id, IFNULL(p.diferencia_gol, 0) "                \
    "FROM partido p JOIN camiseta c ON p.camiseta_id = c.id "                                      \
    "JOIN cancha can ON p.cancha_id = can.id "                                                     \
    "LEFT JOIN botin b ON p.botin_id = b.id"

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

/* partido.c */
int mostrar_partidos_desde_stmt(sqlite3_stmt *stmt);

/* partido_simulador.c */
void simular_partido_guardados(void);

/* partido_tags.c */
void menu_marcar_favorito_partido(void);
void menu_gestion_tags_partido(void);

#endif /* PARTIDO_INTERNAL_H */
