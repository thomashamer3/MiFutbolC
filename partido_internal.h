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

[[nodiscard]] static inline int preparar_stmt(const char *sql, sqlite3_stmt **stmt)
{
    return db_prepare_stmt(stmt, sql);
}

static inline const char *stmt_text_or_default(sqlite3_stmt *stmt, int columna,
        const char *fallback)
{
    const unsigned char *valor = sqlite3_column_text(stmt, columna);
    return valor ? (const char *)valor : fallback;
}

typedef struct
{
    int goles_equipo;
    int goles_rival;
    int tarjeta;
    int goles_en_contra;
    int diferencia_gol;
} DatosPartidoFormalMarcador;

typedef struct
{
    int dolor_fisico;
    int arbitraje_score;
    int estado_cancha;
    int temperatura_registrada;
    double temperatura_c;
    char condicion_cancha[60];
    char arbitraje[60];
} DatosPartidoFormalContexto;

typedef struct
{
    char lo_mejor[300];
    char que_mejorar[300];
    char tags[300];
    char eventos_clave[300];
} DatosPartidoFormalNotas;

typedef struct
{
    int tecnico;
    int fisico;
    int mental;
} DatosPartidoFormalRating;

typedef struct
{
    char rival_nombre[100];
    char tipo_rival[40];
    char formato_partido[24];
    char posicion_jugada[40];
    int minutos_jugados;
    int intensidad;
    DatosPartidoFormalMarcador marcador;
    DatosPartidoFormalContexto contexto;
    DatosPartidoFormalNotas notas;
    DatosPartidoFormalRating rating;
} DatosPartidoFormal;

typedef struct
{
    int cancha_id;
    int goles;
    int asistencias;
    int camiseta;
    int botin;
    int resultado;
    int rendimiento_general;
    int cansancio;
    int estado_animo;
    char comentario_personal[256];
    int clima;
    int dia;
    int precio;
    int tipo_partido;
    char goles_detalle[512];
    char asistencias_detalle[512];
    int atajaste_todo_el_partido;
    DatosPartidoFormal formal;
} DatosPartido;

/* partido.c */
int mostrar_partidos_desde_stmt(sqlite3_stmt *stmt);

/* partido_simulador.c */
void simular_partido_guardados(void);

/* partido_tags.c */
void menu_marcar_favorito_partido(void);
void menu_gestion_tags_partido(void);

/* partido.c: pedidos y textos que comparte Modificar Partido */
void listar_canchas_disponibles(void);
void listar_camisetas_disponibles(void);
void listar_entidades_disponibles(const char *tabla, const char *titulo);
int entidad_esta_activa(const char *tabla, int id);
int solicitar_fecha_hora_partido(char *fecha, size_t fecha_size);
int calcular_dia_desde_fecha_hora(const char *fecha_hora, int *dia_out);
void mostrar_opciones_clima_partido(void);
void mostrar_opciones_dia_partido(void);
void mostrar_opciones_dolor_fisico_partido(void);
void mostrar_opciones_estado_cancha_partido(void);
void mostrar_opciones_tarjeta_partido(void);
void mostrar_opciones_arbitraje_partido(void);
const char *estado_cancha_to_text(int estado_cancha);
const char *arbitraje_score_to_text(int arbitraje_score);
int solicitar_futbol_partido(char *buffer, int size, int permitir_cancelar);
void pedir_detalle_evento(int cantidad_objetivo, int es_asistencia, char *buffer,
                          size_t buffer_size);
const char *wmo_code_to_text(int code);

#endif /* PARTIDO_INTERNAL_H */
