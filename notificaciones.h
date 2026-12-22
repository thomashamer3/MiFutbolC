#ifndef NOTIFICACIONES_H
#define NOTIFICACIONES_H

#include <stddef.h>

void menu_notificaciones(void);

/**
 * Texto de estado de un cumpleaños ("HOY!", "En N dias", "Pasado") en @p estado.
 * Devuelve 0 si @p fecha no es "aaaa-mm-dd" completa o no cae en @p mes_actual.
 */
int notificaciones_estado_cumpleanos(const char *fecha, int mes_actual, int dia_actual,
                                     char *estado, size_t tam);

#endif
