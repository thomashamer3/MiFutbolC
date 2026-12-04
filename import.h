/**
 * @file import.h
 * @brief Declaraciones de funciones para importar datos en MiFutbolC
 *
 * Este archivo contiene las declaraciones de las funciones de importación
 * que permiten cargar los datos del sistema desde archivos en diferentes formatos.
 * Las funciones están organizadas por tipo de dato y formato de archivo.
 */

#ifndef IMPORT_H
#define IMPORT_H

/** @name Funciones de importación de camisetas */
/** @{ */

/**
 * @brief Importa camisetas desde archivo JSON
 *
 * Lee el archivo JSON de camisetas y las inserta en la base de datos.
 */
void importar_camisetas_json(void);

/** @} */

/** @name Funciones de importación de partidos */
/** @{ */

/**
 * @brief Importa partidos desde archivo JSON
 *
 * Lee el archivo JSON de partidos y los inserta en la base de datos.
 */
void importar_partidos_json(void);

/**
 * @brief Importa partidos desde una ruta arbitraria de `partidos.json`.
 *
 * Devuelve la cantidad importada o -1 si el archivo/JSON es invalido.
 */
int importar_partidos_desde_ruta(const char *ruta);

/** @brief Indica si la auto-sincronizacion al iniciar esta activa. */
int sincronizacion_automatica_activa(void);

/** @brief Activa o desactiva la auto-sincronizacion al iniciar. */
void alternar_sincronizacion_automatica(void);

/**
 * @brief Importa `Importaciones/partidos.json` si la auto-sync esta activa.
 *
 * Devuelve la cantidad importada (0 si no habia nada pendiente).
 */
int sincronizar_partidos_pendientes(void);

/**
 * @brief Importa lesiones desde archivo JSON
 *
 * Lee el archivo JSON de lesiones y las inserta en la base de datos.
 */
void importar_lesiones_json(void);

/**
 * @brief Importa estadísticas desde archivo JSON
 *
 * Lee el archivo JSON de estadísticas y las procesa.
 */
void importar_estadisticas_json(void);

/** @} */

/** @name Funciones de importación desde TXT */
/** @{ */

/**
 * @brief Importa camisetas desde archivo TXT
 *
 * Lee el archivo TXT de camisetas y las inserta en la base de datos.
 */
void importar_camisetas_txt(void);

/**
 * @brief Importa partidos desde archivo TXT
 *
 * Lee el archivo TXT de partidos y los inserta en la base de datos.
 */
void importar_partidos_txt(void);

/**
 * @brief Importa lesiones desde archivo TXT
 *
 * Lee el archivo TXT de lesiones y las inserta en la base de datos.
 */
void importar_lesiones_txt(void);

/**
 * @brief Importa estadísticas desde archivo TXT
 *
 * Lee el archivo TXT de estadísticas y las procesa.
 */
void importar_estadisticas_txt(void);

/** @} */

/** @name Funciones de importación desde CSV */
/** @{ */

/**
 * @brief Importa camisetas desde archivo CSV
 *
 * Lee el archivo CSV de camisetas y las inserta en la base de datos.
 */
void importar_camisetas_csv(void);

/**
 * @brief Importa partidos desde archivo CSV
 *
 * Lee el archivo CSV de partidos y los inserta en la base de datos.
 */
void importar_partidos_csv(void);

/**
 * @brief Importa lesiones desde archivo CSV
 *
 * Lee el archivo CSV de lesiones y las inserta en la base de datos.
 */
void importar_lesiones_csv(void);

/**
 * @brief Importa estadísticas desde archivo CSV
 *
 * Lee el archivo CSV de estadísticas y las procesa.
 */
void importar_estadisticas_csv(void);

/** @} */

/** @name Funciones de importación desde HTML */
/** @{ */

/**
 * @brief Importa camisetas desde archivo HTML
 *
 * Lee el archivo HTML de camisetas y las inserta en la base de datos.
 */
void importar_camisetas_html(void);

/**
 * @brief Importa partidos desde archivo HTML
 *
 * Lee el archivo HTML de partidos y los inserta en la base de datos.
 */
void importar_partidos_html(void);

/**
 * @brief Importa lesiones desde archivo HTML
 *
 * Lee el archivo HTML de lesiones y las inserta en la base de datos.
 */
void importar_lesiones_html(void);

/**
 * @brief Importa estadísticas desde archivo HTML
 *
 * Lee el archivo HTML de estadísticas y las procesa.
 */
void importar_estadisticas_html(void);

/**
 * @brief Muestra el menú principal de importación
 *
 * Esta función muestra un menú interactivo que permite al usuario
 * seleccionar qué tipo de datos desea importar y desde qué formato.
 * Proporciona acceso a todas las funciones de importación disponibles.
 */
void menu_importar(void);

#ifdef UNIT_TEST
/* Ganchos de prueba: importan partidos desde una ruta completa (con
 * encabezado), sin pasar por la carpeta de importaciones del usuario.
 * Devuelven la cantidad importada o -1 si no se pudo abrir el archivo. */
int import_test_partidos_csv_desde_ruta(const char *ruta);
int import_test_partidos_txt_desde_ruta(const char *ruta);
/* Parsea una linea de camisetas (TXT o CSV). Devuelve 1 si es valida. */
int import_test_parse_camiseta(const char *line, int es_csv, int *id, char *nombre,
                               int nombre_size);
#endif

#endif
