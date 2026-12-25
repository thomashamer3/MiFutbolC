/**
 * @file partido.h
 * @brief Declaraciones de funciones para la gestión de partidos en MiFutbolC
 *
 * Este archivo contiene las declaraciones de las funciones relacionadas con
 * la gestión de partidos de fútbol, incluyendo creación, listado, modificación
 * y eliminación de registros de partidos.
 */

#ifndef PARTIDO_H
#define PARTIDO_H

/**
 * @brief Muestra el menú principal de gestión de partidos
 *
 * Presenta un menú interactivo con opciones para crear, listar, modificar
 * y eliminar partidos. Utiliza la función ejecutar_menu para manejar
 * la navegación del menú y delega las operaciones a las funciones correspondientes.
 */
void menu_partidos(void);

/**
 * @brief Crea un nuevo partido en la base de datos
 *
 * Solicita al usuario los datos del partido (cancha, goles, asistencias, camiseta)
 * y lo inserta en la tabla 'partido'. Obtiene la fecha y hora actual automáticamente.
 * Verifica que la camiseta seleccionada exista antes de insertar.
 * Utiliza el ID más pequeño disponible para reutilizar IDs eliminados.
 */
void crear_partido(void);

/**
 * @brief Muestra un listado de todos los partidos registrados
 *
 * Consulta la base de datos y muestra en pantalla todos los partidos
 * con sus respectivos datos: ID, cancha, fecha/hora, goles, asistencias
 * y nombre de la camiseta utilizada. Realiza un JOIN con la tabla camiseta
 * para obtener el nombre de la camiseta.
 *
 * @note Si no hay partidos registrados, muestra un mensaje informativo
 */
void listar_partidos(void);

/**
 * @brief Permite eliminar un partido existente
 *
 * Muestra la lista de partidos disponibles, solicita el ID a eliminar,
 * verifica que exista y solicita confirmación antes de proceder con
 * la eliminación del registro de la base de datos.
 */
void eliminar_partido(void);

/**
 * @brief Permite modificar los datos de un partido existente
 *
 * Muestra la lista de partidos disponibles, solicita el ID a modificar,
 * verifica que exista y permite cambiar todos los campos del partido:
 * cancha, goles, asistencias y camiseta utilizada.
 * Verifica que la camiseta especificada exista antes de actualizar.
 */
void modificar_partido(void);

/**
 * @brief Permite buscar partidos según diferentes criterios
 *
 * Presenta un submenú con opciones para buscar partidos por:
 * - Camiseta utilizada
 * - Número de goles
 * - Número de asistencias
 * - Cancha donde se jugó
 */
void buscar_partidos(void);

/**
 * @brief Obtiene datos climáticos para partidos históricos sin temperatura
 *
 * Recorre todos los partidos con temperatura_c IS NULL y cuya cancha tenga
 * coordenadas, consulta la API Open-Meteo y guarda los datos en la DB.
 */
void obtener_clima_partidos_historicos(void);

/**
 * @brief Interpreta la fecha_hora de un partido ("AAAA-MM-DD HH:MM" o "DD/MM/AAAA").
 *
 * Sin hora explicita deja 12:00.
 *
 * @return 1 si la fecha es valida, 0 si no.
 */
int partido_parsear_fecha_hora(const char *fecha, int *anio, int *mes, int *dia, int *hora,
                               int *minuto);

/**
 * @brief Devuelve el id para un partido nuevo.
 *
 * Los IDs de partido son estables (no se renumeran por fecha) y nunca se
 * reutilizan: el valor es mayor que cualquier id existente o borrado, para que
 * un partido nuevo no herede referencias de uno eliminado.
 */
long long partido_siguiente_id(void);

/**
 * @brief Limpia las filas que dependen de los partidos donde @p columna = @p valor.
 *
 * Borra las filas que son del partido (partido_meta, partido_tag,
 * carrera_partido_hito, quimica_jugador_estadistica) y desvincula las
 * entidades propias (lesion y bienestar_sesion_mental a NULL, media a 0,
 * equipo a -1). Las tablas que no existen se saltean. Debe llamarse antes del
 * DELETE de partido y en la misma transaccion.
 *
 * @param columna "id", "cancha_id" o "camiseta_id"; cualquier otra se rechaza.
 * @return 1 si todo se aplico, 0 ante error.
 */
int partido_borrar_dependencias_por(const char *columna, long long valor);

/** @brief Igual que partido_borrar_dependencias_por("id", partido_id). */
int partido_borrar_dependencias(long long partido_id);

/**
 * @brief Borra un partido y sus dependencias en una transaccion (SAVEPOINT).
 * @return 1 si el partido existia y se borro, 0 si no.
 */
int partido_eliminar_por_id(long long partido_id);

/** @brief Hay tablas que se crean recien al usarse. */
int partido_tabla_existe(const char *tabla);

/**
 * @brief Igual que partido_eliminar_por_id y, si @p borrar_gasto, tambien borra la
 *        transaccion de cancha del partido en financiamiento, en un mismo SAVEPOINT.
 * @return 1 si se borro el partido (y el gasto pedido); 0 si no, sin cambios.
 */
int partido_eliminar_con_transaccion(long long partido_id, int borrar_gasto);

/**
 * @brief Borra con partido_eliminar_con_transaccion cada partido donde @p columna = @p valor.
 *
 * Si uno falla, los anteriores ya quedaron borrados: el llamador lo corre dentro
 * de su SAVEPOINT y hace ROLLBACK TO. Sin partidos devuelve 1.
 * @param columna "id", "cancha_id" o "camiseta_id".
 * @return 1 si se borraron todos; 0 ante error (motivo en partido_error_eliminar).
 */
int partido_eliminar_todos_por(const char *columna, long long valor, int borrar_gasto);

/**
 * @brief Si algun partido con @p columna = @p valor tiene gasto de cancha en Finanzas,
 *        pregunta una vez si se borran (por defecto no).
 * @return 1 borrar, 0 conservar o no hay gastos, -1 si no se pudieron buscar.
 */
int partido_preguntar_borrar_gastos_por(const char *columna, long long valor);

/** @brief Motivo del ultimo borrado de partido fallido (leido antes del ROLLBACK). */
const char *partido_error_eliminar(void);

/**
 * @brief Diferencia de gol con el signo que corresponde al resultado.
 *
 * Victoria (1) da +|diferencia|, derrota (3) da -|diferencia| y cualquier otro
 * resultado (empate) da 0.
 */
int partido_diferencia_con_signo(int resultado, int diferencia);

/**
 * @brief Id de la transaccion de cancha (GASTO, CANCHAS) del partido en financiamiento.
 *
 * Reconoce "(N |..." y los respaldos "Partido ID: N" y "Partido ID: N (...)".
 * @return el id, 0 si no tiene, -1 ante error de base de datos.
 */
long long partido_buscar_transaccion(long long partido_id);

/**
 * @brief Deja la transaccion de cancha del partido (financiamiento) acorde al precio.
 *
 * Si existe y @p precio > 0 actualiza el monto; si no existe y @p precio > 0 la
 * crea; si existe y @p precio es 0 la borra.
 * @return 1 si quedo sincronizada, 0 ante error.
 */
int partido_sincronizar_transaccion(long long partido_id, int precio);

/**
 * @brief Vuelve a pedir el clima real del partido tras cambiar fecha o cancha.
 *
 * Solo si la cancha del partido tiene coordenadas: limpia temperatura_c,
 * apparent_temp_c, precip_mm, wind_kmh, weather_code y clima_json y lo encola
 * en el clima diferido. Sin coordenadas no toca nada. No mira el modo.
 * @return 1 si lo reencolo, 0 si no.
 */
int partido_reencolar_clima(long long partido_id);

#ifdef UNIT_TEST
/* Ganchos de prueba de "Modificar Partido" (logica sin interaccion). */
/** @brief UPDATE partido SET campo=valor con chequeo; 1 si guardo la fila. */
int partido_test_actualizar_int(long long partido_id, const char *campo, int valor);
/** @brief Guarda el resultado y reajusta el signo de diferencia_gol. */
int partido_test_guardar_resultado(long long partido_id, int resultado);
/** @brief crear_transaccion_partido: 1 si creo la transaccion (0 si ya existia). */
int partido_test_crear_transaccion(long long partido_id, int precio);
/** @brief pedir_entero_en_rango / pedir_entero_minimo de los flujos de crear. */
int partido_test_pedir_entero_en_rango(int min, int max);
int partido_test_pedir_entero_minimo(int minimo);
#endif

/**
 * @brief Muestra el submenu de ultimos partidos
 *
 * Presenta un menu con opciones para ver:
 * - Ultimo partido jugado
 * - Ultima victoria
 * - Ultima derrota
 * - Ultimo empate
 * - Ultimo partido con goles
 * - Ultimo partido con asistencias
 */
void menu_ultimo(void);

/**
 * @brief Resultados de los ultimos partidos, del mas reciente al mas viejo
 *
 * No cuenta los entrenamientos. Devuelve cuantos guardo en @p resultados.
 */
int partido_racha_reciente(int *resultados, int maximo);

#endif
