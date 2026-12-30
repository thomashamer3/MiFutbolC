/*
 * Repite una accion haciendo fallar, de a una, cada consulta, cada reserva de memoria
 * y cada uso de un archivo distinto que hace. Despues de cada falla la app tiene que
 * seguir en pie: sin repetir sin fin, sin sentencias, transacciones ni archivos abiertos.
 */
#ifndef BARRIDO_H
#define BARRIDO_H

#include "mono.h"
#include "mocks/puntos.h"

typedef struct
{
    const char *nombre;
    void (*accion)(void);
    /* Vuelve al estado del principio: se llama antes de cada repeticion. */
    void (*preparar)(void);
    /* Las respuestas en orden, o NULL para que conteste el mono. */
    const char *guion;
    unsigned semilla;
    int respuestas;
    /* Se llama despues de cada repeticion, ya sin fallas; puede ser NULL. */
    void (*despues)(void);
    /* Parte de un aviso que en esta accion es normal; puede ser NULL. */
    const char *tolerar;
} Barrido;

typedef struct
{
    Puntos consultas;
    Puntos reservas;
    Puntos archivos;
} BarridoPuntos;

/* Devuelve cuantos problemas hubo (el detalle sale por stderr). Lo que ya esta en
 * @p puntos no se repite: sirve para barrer la misma accion con otras respuestas. */
int barrer(const Barrido *b, BarridoPuntos *puntos);

#endif
