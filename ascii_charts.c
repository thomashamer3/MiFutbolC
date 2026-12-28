/**
 * @file ascii_charts.c
 * @brief Implementación de funciones para dibujar gráficos ASCII en consola
 *
 * Este módulo proporciona visualización gráfica de datos directamente en la
 * terminal usando caracteres ASCII y Unicode, sin dependencias externas.
 */

#include "ascii_charts.h"
#include "compat_port.h"
#include "utils.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define MAX_CHART_WIDTH 200
#define MAX_CHART_HEIGHT 50
#define MAX_SPARKLINE 200
#define MAX_LABEL 40

/* ---------------------------------------------------------------
 * Helpers internos
 * --------------------------------------------------------------- */

/**
 * @brief Obtiene el carácter de bloque Unicode para sparkline
 * @param level Nivel 0..7
 * @return Cadena con el carácter Unicode
 */
static const char *sparkline_char(int level)
{
    static const char *blocks[] = {"\xE2\x96\x81", "\xE2\x96\x82", "\xE2\x96\x83",
                                   "\xE2\x96\x84", "\xE2\x96\x85", "\xE2\x96\x86",
                                   "\xE2\x96\x87", "\xE2\x96\x88"
                                  };
    if (level < 0)
    {
        level = 0;
    }
    if (level > 7)
    {
        level = 7;
    }
    return blocks[level];
}

/**
 * @brief Redondea un double a entero (mitad hacia arriba)
 */
static int round_to_int(double value)
{
    return (int)(value + 0.5);
}

/* Un color por fila para distinguirlas; la etiqueta siempre esta escrita. */
static Estilo estilo_de_serie(int indice)
{
    static const Estilo series[] = {ESTILO_ACENTO, ESTILO_EXITO, ESTILO_AVISO, ESTILO_ERROR,
                                    ESTILO_PLATA
                                   };
    return series[indice % (int)(sizeof(series) / sizeof(series[0]))];
}

/**
 * @brief Imprime una línea horizontal de caracteres
 */
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
static void print_line_char(char character, int length)
{
    for (int i = 0; i < length; i++)
// NOLINTEND(bugprone-easily-swappable-parameters)
    {
        ui_putchar(character);
    }
}

/**
 * @brief Elige el carácter de conexión para un punto en un gráfico de líneas
 * @param rows  Arreglo con la fila de cada columna
 * @param col     Columna actual
 * @param width Ancho total
 * @return Carácter a dibujar
 */
static char caracter_conexion_medio(int cur, int left, int right)
{
    if (cur > left && cur > right)
    {
        return '+';
    }
    if (cur > left)
    {
        return '\\';
    }
    if (cur > right)
    {
        return '/';
    }
    if (cur < left && cur < right)
    {
        return '+';
    }
    if (cur < left)
    {
        return '/';
    }
    if (cur < right)
    {
        return '\\';
    }
    return '-';
}

static char elegir_caracter_linea(const int *rows, int col, int width)
{
    if (width <= 1)
    {
        return '-';
    }

    if (col > 0 && col < width - 1)
    {
        return caracter_conexion_medio(rows[col], rows[col - 1], rows[col + 1]);
    }

    if (col == 0)
    {
        if (rows[col] < rows[col + 1])
        {
            return '\\';
        }
        if (rows[col] > rows[col + 1])
        {
            return '/';
        }
        return '-';
    }

    if (rows[col] > rows[col - 1])
    {
        return '\\';
    }
    if (rows[col] < rows[col - 1])
    {
        return '/';
    }
    return '-';
}

/* ---------------------------------------------------------------
 * chart_min / chart_max
 * --------------------------------------------------------------- */

double chart_min(const double *values, int count)
{
    if (!values || count <= 0)
    {
        return 0.0;
    }
    double result = values[0];
    for (int i = 1; i < count; i++)
    {
        if (values[i] < result)
        {
            result = values[i];
        }
    }
    return result;
}

double chart_max(const double *values, int count)
{
    if (!values || count <= 0)
    {
        return 0.0;
    }
    double result = values[0];
    for (int i = 1; i < count; i++)
    {
        if (values[i] > result)
        {
            result = values[i];
        }
    }
    return result;
}

/* ---------------------------------------------------------------
 * Gráfico de barras horizontal
 * --------------------------------------------------------------- */

void dibujar_grafico_barras(const double *values, const char **labels,
                            int count, const char *title, int max_width)
{
    if (!values || !labels || count <= 0 || !title || max_width <= 0)
    {
        return;
    }
    if (max_width > MAX_CHART_WIDTH)
    {
        max_width = MAX_CHART_WIDTH;
    }

    int usar_unicode = consola_soporta_unicode();
    const char *bar_char = usar_unicode ? "\xE2\x96\x88" : "#";

    ui_printf("\n%s%s%s\n\n", estilo(ESTILO_TITULO), title, estilo_fin());

    double min_val = chart_min(values, count);
    double max_val = chart_max(values, count);
    double range = max_val - min_val;

    for (int i = 0; i < count; i++)
    {
        int bar_len = 0;
        if (range > 0.0)
        {
            double ratio = (values[i] - min_val) / range;
            bar_len = round_to_int(ratio * max_width);
        }
        else
        {
            bar_len = max_width / 2;
        }

        if (bar_len < 0)
        {
            bar_len = 0;
        }
        if (bar_len > max_width)
        {
            bar_len = max_width;
        }

        /* Etiqueta truncada */
        char label_buf[MAX_LABEL];
        snprintf(label_buf, sizeof(label_buf), "%s", labels[i] ? labels[i] : "");

        ui_printf(" %-*s | ", MAX_LABEL - 4, label_buf);

        ui_printf("%s", estilo(estilo_de_serie(i)));
        for (int j = 0; j < bar_len; j++)
        {
            ui_printf("%s", bar_char);
        }

        ui_printf("%s %.2f\n", estilo_fin(), values[i]);
    }

    ui_printf("\n");
}

/**
 * @brief Interpola valores en columnas para el gráfico de líneas
 * @param rows    Arreglo de salida (filas para cada columna)
 * @param values  Datos originales
 * @param count   Número de datos originales
 * @param width   Ancho del gráfico en columnas
 * @param height  Alto del gráfico en filas
 * @param max_val Valor máximo del rango
 * @param range   Rango (max_val - min_val)
 */
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
static void calcular_rows_grafico_lineas(int *rows, const double *values,
        int count, int width, int height,
        double max_val, double range)
{
    for (int col = 0; col < width; col++)
    {
        double interpol_pos = (count > 1 && width > 1) ? (double)col / (width - 1) * (count - 1) : 0.0;
        int idx = (int)interpol_pos;
        double frac = interpol_pos - idx;

        if (idx >= count - 1)
        {
            idx = count - 1;
            frac = 0.0;
        }

        double val = values[idx];
        if (count > 1 && idx < count - 1)
        {
            val = values[idx] * (1.0 - frac) + values[idx + 1] * frac;
        }

        int row = round_to_int((max_val - val) / range * (height - 1));
        if (row < 0)
        {
            row = 0;
        }
        if (row >= height)
        {
            row = height - 1;
        }
        rows[col] = row;
    }
}
// NOLINTEND(bugprone-easily-swappable-parameters)

/**
 * @brief Configuración de fila para gráfico de líneas
 */
typedef struct
{
    const int *rows;
    int width;
    int height;
    int count;
    int label_w;
    const char *label_max;
    const char *label_min;
} LineChartRowConfig;

/**
 * @brief Imprime una fila del gráfico de líneas
 */
static void imprimir_fila_grafico_lineas(int row, const LineChartRowConfig *cfg)
{
    char line[MAX_CHART_WIDTH + 1];
    memset(line, ' ', cfg->width);
    line[cfg->width] = '\0';

    for (int col = 0; col < cfg->width; col++)
    {
        if (cfg->rows[col] == row)
        {
            line[col] = elegir_caracter_linea(cfg->rows, col, cfg->width);
        }
    }

    for (int i = 0; i < cfg->count; i++)
    {
        int col;
        if (cfg->count > 1)
        {
            col = round_to_int((double)i / (cfg->count - 1) * (cfg->width - 1));
        }
        else
        {
            col = 0;
        }

        if (col >= 0 && col < cfg->width && cfg->rows[col] == row)
        {
            line[col] = '*';
        }
    }

    const char *ylabel = "";
    if (row == 0)
    {
        ylabel = cfg->label_max;
    }
    else if (row == cfg->height - 1)
    {
        ylabel = cfg->label_min;
    }

    ui_printf(" %*s | %s", cfg->label_w, ylabel, estilo(ESTILO_ACENTO));
    for (int col = 0; col < cfg->width; col++)
    {
        ui_putchar(line[col]);
    }
    ui_printf("%s\n", estilo_fin());
}

/* ---------------------------------------------------------------
 * Gráfico de líneas
 * --------------------------------------------------------------- */

void dibujar_grafico_lineas(const double *values, int count, const char *title,
                            int width, int height)
{
    if (!values || count <= 0 || !title || width <= 0 || height <= 0)
    {
        return;
    }
    if (width > MAX_CHART_WIDTH)
    {
        width = MAX_CHART_WIDTH;
    }
    if (height > MAX_CHART_HEIGHT)
    {
        height = MAX_CHART_HEIGHT;
    }

    /* Escalar a 1 columna si hay un solo punto */
    if (count == 1)
    {
        width = 1;
    }

    double min_val = chart_min(values, count);
    double max_val = chart_max(values, count);

    if (min_val == max_val)
    {
        if (max_val == 0.0)
        {
            min_val = -1.0;
            max_val = 1.0;
        }
        else
        {
            double margen = fabs(max_val) * 0.1;
            min_val -= margen;
            max_val += margen;
        }
    }
    double range = max_val - min_val;

    /* Interpolar valores para cada columna */
    int rows[MAX_CHART_WIDTH];

    calcular_rows_grafico_lineas(rows, values, count, width, height, max_val, range);

    ui_printf("\n%s%s%s\n\n", estilo(ESTILO_TITULO), title, estilo_fin());

    /* Etiqueta del eje Y (máximo) */
    char label_max[16];
    char label_min[16];
    snprintf(label_max, sizeof(label_max), "%.1f", max_val);
    snprintf(label_min, sizeof(label_min), "%.1f", min_val);
    int label_w = (int)strnlen_s(label_max, (size_t)-1);
    if ((int)strnlen_s(label_min, (size_t)-1) > label_w)
    {
        label_w = (int)strnlen_s(label_min, (size_t)-1);
    }

    /* Imprimir fila por fila, de arriba a abajo */
    LineChartRowConfig lcfg =
    {
        .rows = rows,
        .width = width,
        .height = height,
        .count = count,
        .label_w = label_w,
        .label_max = label_max,
        .label_min = label_min
    };
    for (int row = 0; row < height; row++)
    {
        imprimir_fila_grafico_lineas(row, &lcfg);
    }

    /* Eje X */
    ui_printf(" %*s +", label_w, "");
    print_line_char('-', width);
    ui_printf("\n");
    ui_printf(" %*s   0", label_w, "");
    if (count > 1)
    {
        ui_printf("%*d", width - 1, count - 1);
    }
    ui_printf("\n\n");
}

/**
 * @brief Configuración de fila para histograma
 */
typedef struct
{
    int bins;
    double min_val;
    double bin_width;
    const int *freq;
    int max_freq;
    int bar_max;
    const char *bar_char;
} HistogramRowConfig;

/* ---------------------------------------------------------------
 * Histograma
 * --------------------------------------------------------------- */

/* ---------------------------------------------------------------
 * Gráfico de pastel
 * --------------------------------------------------------------- */

// NOLINTEND(bugprone-easily-swappable-parameters)

/* ---------------------------------------------------------------
 * Minigráfico (sparkline)
 * --------------------------------------------------------------- */

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
static void dibujar_sparkline_sin_variacion(int width, int usar_unicode)
{
    for (int i = 0; i < width; i++)
    {
        if (usar_unicode)
        {
            ui_printf("%s", sparkline_char(4));
        }
        else
        {
            ui_putchar('~');
        }
    }
    ui_printf("\n");
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters)
static void dibujar_sparkline_interpolar(const double *values, int count,
        int width, int usar_unicode)
{
    double min_val = chart_min(values, count);
    double max_val = chart_max(values, count);
    double range = max_val - min_val;

    for (int col = 0; col < width; col++)
    {
        double interpol_pos = (count > 1 && width > 1) ? (double)col / (width - 1) * (count - 1) : 0.0;
        int idx = (int)interpol_pos;
        double frac = interpol_pos - idx;

        double val;
        if (idx >= count - 1)
        {
            val = values[count - 1];
        }
        else
        {
            val = values[idx] * (1.0 - frac) + values[idx + 1] * frac;
        }

        int lvl = round_to_int((val - min_val) / range * 7.0);
        if (lvl < 0)
        {
            lvl = 0;
        }
        if (lvl > 7)
        {
            lvl = 7;
        }

        if (usar_unicode)
        {
            ui_printf("%s", sparkline_char(lvl));
        }
        else
        {
            static const char ascii_levels[] = "_.,-=+*#";
            ui_putchar(ascii_levels[lvl]);
        }
    }
    ui_printf("\n");
}
// NOLINTEND(bugprone-easily-swappable-parameters)

void dibujar_minigrafico(const double *values, int count, int width)
{
    if (!values || count <= 0 || width <= 0)
    {
        return;
    }
    if (width > MAX_SPARKLINE)
    {
        width = MAX_SPARKLINE;
    }

    /* Consolas no tiene los bloques bajos (U+2581 a U+2587). */
    int usar_unicode = consola_soporta_emoji();

    double min_val = chart_min(values, count);
    double max_val = chart_max(values, count);

    ui_printf("%s", estilo(ESTILO_ACENTO));
    if (max_val - min_val == 0.0)
    {
        dibujar_sparkline_sin_variacion(width, usar_unicode);
    }
    else
    {
        dibujar_sparkline_interpolar(values, count, width, usar_unicode);
    }
    ui_printf("%s", estilo_fin());
}
