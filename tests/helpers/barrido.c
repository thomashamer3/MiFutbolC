#include "barrido.h"

#include "entorno.h"
#include "mocks/mock_archivos.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"
#include <stdio.h>
#include <string.h>

static int revisar(const Barrido *b, const char *falla, long n, MonoFin fin)
{
    char motivo[512] = "";
    if (fin == MONO_ATASCADO)
    {
        snprintf(motivo, sizeof(motivo), "no termina");
    }
    /* Hay tablas que se crean al usarlas: si eso fallo, no estan. */
    else if (entorno_invariantes(motivo, sizeof(motivo)) || strstr(motivo, "no such table") ||
             strstr(motivo, "no such column: tutorial_completed") ||
             (b->tolerar && strstr(motivo, b->tolerar)))
    {
        return 0;
    }
    fprintf(stderr, "%s (semilla %u, %s %ld): %s\n", b->nombre, b->semilla, falla, n, motivo);
    return 1;
}

static MonoFin correr(const Barrido *b)
{
    if (b->guion)
    {
        return mono_guion(b->accion, b->guion);
    }
    return mono_correr("Barrido", b->accion, b->semilla % 2 ? MONO_VALIDO : MONO_MIXTO,
                       b->semilla, b->respuestas, NULL);
}

static int barrer_puntos(const Barrido *b, const char *falla, const Puntos *puntos, int desde,
                         void (*fallar)(long, int))
{
    int problemas = 0;
    for (int i = desde; i < puntos->total; i++)
    {
        for (int todas = 0; todas < 2; todas++)
        {
            b->preparar();
            fallar(puntos->n[i], todas);
            MonoFin fin = correr(b);
            fallar(0, 0);
            problemas += revisar(b, falla, puntos->n[i], fin);
            if (b->despues)
            {
                b->despues();
            }
        }
    }
    return problemas;
}

int barrer(const Barrido *b, BarridoPuntos *p)
{
    int consultas = p->consultas.total;
    int reservas = p->reservas.total;
    int archivos = p->archivos.total;

    b->preparar();
    mock_base_fallar(0, 0);
    mock_memoria_fallar(0, 0);
    mock_archivos_fallar(0, 0);
    mock_base_anotar(&p->consultas);
    mock_memoria_anotar(&p->reservas);
    mock_archivos_anotar(&p->archivos);
    MonoFin fin = correr(b);
    mock_base_anotar(NULL);
    mock_memoria_anotar(NULL);
    mock_archivos_anotar(NULL);
    int problemas = revisar(b, "sin fallas", 0, fin);
    if (b->despues)
    {
        b->despues();
    }
    return problemas +
           barrer_puntos(b, "consulta", &p->consultas, consultas, mock_base_fallar) +
           barrer_puntos(b, "reserva", &p->reservas, reservas, mock_memoria_fallar) +
           barrer_puntos(b, "archivo", &p->archivos, archivos, mock_archivos_fallar);
}
