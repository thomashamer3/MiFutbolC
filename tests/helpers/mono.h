/*
 * "Mono" determinista: contesta lo que la app pide por teclado mirando el texto
 * que acaba de mostrar, y recorre los menus ejecutando todas sus acciones. Con
 * la misma semilla se repite exactamente la misma corrida.
 */
#ifndef MONO_H
#define MONO_H

typedef enum
{
    MONO_VALIDO,  /* respuestas razonables para cada pregunta */
    MONO_MIXTO,   /* una de cada cuatro es basura */
    MONO_HOSTIL,  /* mayoria de basura: vacios, numeros enormes, comillas... */
    MONO_EOF      /* la entrada esta cerrada desde el principio */
} MonoModo;

typedef enum
{
    MONO_OK,       /* la accion volvio */
    MONO_SALIO,    /* la accion llamo a exit() */
    MONO_ATASCADO  /* siguio leyendo sin parar con la entrada cerrada */
} MonoFin;

/* Se llama despues de cada accion de menu ejecutada, y una vez con @p camino NULL
 * antes de empezar. */
typedef void (*MonoAviso)(const char *camino, MonoFin fin);

/* Ejecuta @p accion contestando hasta @p respuestas veces; despues, EOF. Los
 * menus que abra se recorren enteros. @p aviso puede ser NULL. */
MonoFin mono_correr(const char *nombre, void (*accion)(void), MonoModo modo, unsigned semilla,
                    int respuestas, MonoAviso aviso);

/* Lo que mostro la ultima accion (vale hasta la proxima corrida). */
const char *mono_salida(void);

/* Lo que mostro la accion que se acaba de ejecutar: solo dentro de un MonoAviso. Hay
 * que liberarlo. */
char *mono_salida_accion(void);

/* Contesta estas lineas en orden (separadas por \n) y despues EOF. */
MonoFin mono_guion(void (*accion)(void), const char *lineas);

/* Olvida que acciones ya se recorrieron. */
void mono_olvidar_visitados(void);

/* Cuantas acciones distintas se ejecutaron desde mono_olvidar_visitados(). */
int mono_acciones(void);

/* La accion numero @p i de esas, y el camino de menus hasta ella (puede ser NULL). */
void (*mono_accion(int i, const char **camino))(void);

#endif
