/**
 * @file estadisticas_anio.h
 * @brief API de análisis estadístico anual de rendimiento deportivo
 *
 * Define interfaz para consultas de agregación temporal por año,
 * implementando JOINs SQL y funciones de agrupamiento para métricas
 * longitudinales de partidos y camisetas.
 */

#ifndef ESTADISTICAS_ANIO_H
#define ESTADISTICAS_ANIO_H

/**
 * @brief Pantalla para ver y comparar años
 *
 * Muestra una tabla con los totales de cada año (el más nuevo primero) y
 * permite ver los partidos por camiseta de un año o comparar dos años con el
 * mismo cálculo del Resumen Anual (resumen_general_calcular_anio()).
 */
void mostrar_estadisticas_por_anio(void);

#endif /* ESTADISTICAS_ANIO_H */
