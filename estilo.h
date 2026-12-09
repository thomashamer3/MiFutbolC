/**
 * @file estilo.h
 * @brief Colores ANSI, simbolos y barras de progreso para la consola
 *
 * Si la salida no es una consola, si existe NO_COLOR o si los colores estan
 * apagados en Ajustes, estilo() y estilo_fin() devuelven "" y el texto queda
 * igual que sin estilos. Los codigos no ocupan lugar en pantalla pero printf
 * los cuenta: alinear el texto primero y poner el color alrededor.
 */
#ifndef ESTILO_H
#define ESTILO_H

#include <stddef.h>

typedef enum
{
    ESTILO_TITULO,
    ESTILO_ACENTO,
    ESTILO_EXITO,
    ESTILO_ERROR,
    ESTILO_AVISO,
    ESTILO_TENUE,
    ESTILO_ORO,
    ESTILO_PLATA,
    ESTILO_BRONCE,
    ESTILO_DESTACADO, /**< El mejor de un listado. */
    ESTILO_NORMAL, /**< Sin color propio. */
    ESTILO_TOTAL
} Estilo;

/**
 * Color de titulos, marcos, numeros de opcion y barras (Ajustes > Accesibilidad).
 * El valor se guarda como numero en settings.acento: los colores nuevos van al
 * final, antes de ACENTO_TOTAL. Reordenar cambia el color ya guardado.
 */
typedef enum
{
    ACENTO_CELESTE,
    ACENTO_AZUL,
    ACENTO_VIOLETA,
    ACENTO_VERDE,
    ACENTO_AMARILLO,
    ACENTO_BLANCO,
    ACENTO_TOTAL
} Acento;

/** Fija el color de ESTILO_TITULO y ESTILO_ACENTO. Fuera de rango vuelve a celeste. */
void estilo_fijar_acento(int acento);

/** Deja la consola en UTF-8 con ANSI habilitado y la restaura al salir. */
void estilo_iniciar(void);

/** Vuelve a habilitar ANSI: un programa externo puede haberlo apagado. */
void estilo_habilitar_ansi(void);

/** Preferencia del usuario (Ajustes): 1 con colores, 0 sin colores. */
void estilo_fijar_colores(int activos);

int estilo_colores_activos(void);

/**
 * @brief Color de base del tema, al que vuelve estilo_fin().
 * @param sgr Parametros SGR ("0" o "0;37;44").
 * @param con_fondo 1 si el tema pinta el fondo: los colores van sobre negro.
 */
void estilo_fijar_base(const char *sgr, int con_fondo);

const char *estilo(Estilo e);
const char *estilo_fin(void);

/** Columnas que ocupa un texto UTF-8 sin emojis (strlen cuenta bytes). */
int texto_columnas(const char *texto);

/** 1 si la consola muestra bloques y marcos Unicode (en Windows: UTF-8 y fuente TrueType). */
int consola_soporta_unicode(void);

/** 1 si ademas muestra emojis y simbolos raros (Windows Terminal, VS Code, Linux). */
int consola_soporta_emoji(void);

/** Estilo del resultado de un partido (1 victoria, 2 empate, 3 derrota). */
Estilo estilo_de_resultado(int resultado);

/** Estilo del puesto en un ranking (1 oro, 2 plata, 3 bronce). */
Estilo estilo_de_puesto(int puesto);

/** Estilo de un avance hacia una meta: 100% exito, algo aviso, nada tenue. */
Estilo estilo_de_avance(double porcentaje);

/** printf con simbolo y color. Sin consola escriben solo el texto. */
#if defined(__GNUC__) && !defined(__clang__) && defined(__MINGW32__)
#define ESTILO_PRINTF __attribute__((format(gnu_printf, 1, 2)))
#elif defined(__GNUC__)
#define ESTILO_PRINTF __attribute__((format(printf, 1, 2)))
#else
#define ESTILO_PRINTF
#endif

void ui_exito(const char *fmt, ...) ESTILO_PRINTF;
void ui_error(const char *fmt, ...) ESTILO_PRINTF;
void ui_aviso(const char *fmt, ...) ESTILO_PRINTF;

/** Arma "[####------]" (o con bloques) en @p salida, sin color ni salto de linea. */
void barra_armar(char *salida, size_t tam, double porcentaje, int ancho);

/** Imprime "barra  NN%" con color y salto de linea. El porcentaje puede pasar de 100. */
void barra_imprimir(double porcentaje, int ancho, Estilo e);

/**
 * @brief Barra de una tarea larga, redibujada en la misma linea.
 *
 * Solo se dibuja en una consola con ANSI. Nada debe imprimirse hasta
 * progreso_fin(), que borra la linea.
 */
void progreso_actualizar(const char *etiqueta, long actual, long total);
void progreso_fin(void);

/** Paso de una tarea que imprime sus propios mensajes: una linea por paso. */
void progreso_paso(const char *etiqueta, int paso, int total);

#ifdef UNIT_TEST
/** Fuerza colores y Unicode en las pruebas (-1 vuelve a la deteccion). */
void estilo_test_forzar(int colores, int unicode);
#endif

#endif
