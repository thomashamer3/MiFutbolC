/*
 * Consola de Windows simulada: en los tests la salida va a un archivo, asi que lo
 * que la app hace solo con una consola de verdad (colores, letra, limpiar) no
 * correria nunca. Con activa en 0 responde el sistema.
 */
#ifndef MOCK_CONSOLA_H
#define MOCK_CONSOLA_H

#ifdef _WIN32
#include <windows.h> // NOSONAR: Windows no distingue mayusculas

typedef struct
{
    int activa;
    DWORD modo;          /* GetConsoleMode / SetConsoleMode */
    UINT cp_salida;
    UINT cp_entrada;
    CONSOLE_SCREEN_BUFFER_INFO pantalla;
    CONSOLE_FONT_INFOEX letra;
    WORD color;          /* ultimo SetConsoleTextAttribute */
    DWORD borradas;      /* celdas que se limpiaron */
    int llamadas;
    int fallar_en;       /* la llamada numero n a la pantalla o la letra falla; 0: ninguna */
} MockConsola;

extern MockConsola mock_consola;

/* Consola de 100x30 con un historial de 300 lineas, UTF-8 y letra TrueType. */
void mock_consola_iniciar(void);

#endif
#endif
