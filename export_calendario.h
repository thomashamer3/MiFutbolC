/**
 * @file export_calendario.h
 * @brief Funciones para exportar eventos del calendario
 */

#ifndef EXPORT_CALENDARIO_H
#define EXPORT_CALENDARIO_H

/**
 * @brief Exporta el calendario a los cuatro formatos cargando los eventos una sola vez
 *
 * Los cuatro archivos comparten una unica lectura de recordatorios.json y una
 * unica consulta a la tabla partido.
 */
void exportar_calendario_all(void);

#endif /* EXPORT_CALENDARIO_H */
