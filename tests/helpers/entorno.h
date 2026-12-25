/*
 * Entorno aislado para los tests de tests/<suite>/: cada uno trabaja dentro de
 * "<build>/sandbox/<nombre>", con su propia base y sin lanzar programas.
 */
#ifndef ENTORNO_H
#define ENTORNO_H

#include "unity/unity.h"
#include "db.h"
#include "mocks/mock_sistema.h"
#include <stddef.h>

/* Entra al sandbox @p nombre y abre una base nueva. Devuelve 0 si fallo. */
int entorno_abrir(const char *nombre);

/* Borra la base y la crea otra vez (para setUp). */
int entorno_base_limpia(void);

/* Cierra y borra la base, los -wal/-shm, el log y la copia de inicio. */
void entorno_cerrar(void);

/* Cierra y vuelve a abrir la base que este en el disco, con sus migraciones. */
int entorno_reabrir(void);

/* Ruta de la base del test. */
const char *entorno_ruta_db(void);

/* Inserta @p filas en cada tabla, con valores segun el tipo y el nombre de la
 * columna. Es generico: una tabla nueva queda cubierta sin tocar nada. */
int entorno_sembrar(int filas);

/* Ejecuta SQL y falla el test si da error. */
void entorno_sql(const char *sql);

/* Primer entero o texto de una consulta (-1 / "" si no hay filas). */
long long entorno_entero(const char *sql);
const char *entorno_texto(const char *sql);

/* Lo que debe cumplirse despues de cualquier accion: sin sentencias SQLite
 * abiertas, sin transaccion abierta y sin descriptores de archivo perdidos.
 * Devuelve 1 si se cumple; si no, explica en @p motivo. */
int entorno_invariantes(char *motivo, size_t tam);

/* Toma como normales los descriptores abiertos en este momento. */
void entorno_fijar_descriptores(void);

/* PRAGMA integrity_check. */
int entorno_base_integra(void);

/* Si @p texto contiene alguna de las partes, separadas por '|'. */
int entorno_contiene_alguna(const char *texto, const char *partes);

/* Crea un archivo con ese contenido. */
void entorno_escribir(const char *ruta, const void *datos, size_t largo);

/* Lee el archivo entero (hay que liberarlo); NULL si no existe. */
char *entorno_leer(const char *ruta, size_t *largo);

#endif
