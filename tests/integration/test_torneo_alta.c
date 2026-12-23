/*
 * Cobertura de la gestion de torneos en torneo.c: alta (crear_torneo y la
 * seleccion de tipo/formato por cantidad de equipos en todos los rangos),
 * listado con equipos asociados, modificacion (nombre, cantidad, equipo fijo,
 * tipo/formato, asociar y agregar equipos por nombre), eliminacion en cascada,
 * asociar_equipos_torneo (cancelar y duplicado), mostrar_torneo y los nombres
 * legibles de tipo/formato.
 *
 * Nota: mostrar_alerta_operacion() consume una linea (pausa), por eso los
 * guiones incluyen una linea vacia entre el guardado y la siguiente pregunta.
 *
 * SOSPECHA: crear_torneo/input_torneo_data: permite crear un torneo con nombre
 * vacio y lo persiste, mientras que agregar_equipo_nombre_torneo si rechaza el
 * nombre vacio.
 * SOSPECHA: agregar_equipos_nombres_torneo: no verifica duplicados, por lo que
 * deja cargar dos equipos con el mismo nombre en un mismo torneo.
 */
#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "torneo.h"
#include <stdio.h>
#include <string.h>

static Torneo g_torneo_mostrar;

static void insertar_equipo(int id, const char *nombre)
{
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores) "
             "VALUES (%d, '%s', 1, 1, 5);",
             id, nombre);
    entorno_sql(sql);
}

static void insertar_torneo(int id, const char *nombre, int cantidad, int tipo, int formato)
{
    char sql[512];
    snprintf(sql, sizeof(sql),
             "INSERT INTO torneo (id, nombre, tiene_equipo_fijo, equipo_fijo_id, "
             "cantidad_equipos, tipo_torneo, formato_torneo) VALUES (%d, '%s', 0, -1, %d, %d, %d);",
             id, nombre, cantidad, tipo, formato);
    entorno_sql(sql);
}

static void afirmar_salida_contiene(const char *texto)
{
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(out);
    TEST_ASSERT_NOT_NULL(strstr(out, texto));
}

static void w_asociar_torneo_1(void)
{
    asociar_equipos_torneo(1);
}

static void w_mostrar_torneo(void)
{
    mostrar_torneo(&g_torneo_mostrar);
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

/* ---------- crear_torneo: seleccion de tipo/formato por cantidad ---------- */

static void test_crear_torneo_4_6_opcion_1_ida_y_vuelta_round_robin(void)
{
    mono_guion(crear_torneo, "Liga Test\nno\n4\n1\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM torneo;"));
    TEST_ASSERT_EQUAL_STRING("Liga Test", entorno_texto("SELECT nombre FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(4, (int)entorno_entero("SELECT cantidad_equipos FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tiene_equipo_fijo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(-1, (int)entorno_entero("SELECT equipo_fijo_id FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_crear_torneo_4_6_opcion_2_grupos_con_final(void)
{
    /* cantidad 6: MINI_GRUPO_CON_FINAL(1), GRUPOS_Y_ELIMINACION(3) */
    mono_guion(crear_torneo, "Mini Grupo\nno\n6\n2\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(6, (int)entorno_entero("SELECT cantidad_equipos FROM torneo WHERE id = 1;"));
}

static void test_crear_torneo_7_12_opcion_1_default_solo_ida(void)
{
    /* La opcion 1 no toca los defaults: SOLO_IDA(1) y LIGA_SIMPLE(2) */
    mono_guion(crear_torneo, "Liga Ocho\nno\n8\n1\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_crear_torneo_7_12_opcion_2_liga_doble(void)
{
    /* cantidad 10: LIGA_DOBLE(3), IDA_Y_VUELTA(0) */
    mono_guion(crear_torneo, "Liga Doble\nno\n10\n2\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_crear_torneo_7_12_opcion_3_grupos_con_final(void)
{
    /* cantidad 7 (limite inferior): GRUPOS_CON_FINAL(4), GRUPOS_Y_ELIMINACION(3) */
    mono_guion(crear_torneo, "Grupos Siete\nno\n7\n3\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(4, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_crear_torneo_7_12_opcion_4_copa_simple(void)
{
    /* cantidad 12 (limite superior): COPA_SIMPLE(5), ELIMINACION_DIRECTA(2) */
    mono_guion(crear_torneo, "Copa Doce\nno\n12\n4\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(5, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_crear_torneo_13_20_opcion_1_default_grupos_eliminacion(void)
{
    /* opcion 1 no cambia: GRUPOS_ELIMINACION(6), GRUPOS_Y_ELIMINACION(3) */
    mono_guion(crear_torneo, "Grupos Trece\nno\n13\n1\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(6, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_crear_torneo_13_20_opcion_2_copa_repechaje(void)
{
    /* cantidad 20 (limite superior): COPA_REPECHAJE(7), ELIMINACION_DIRECTA(2) */
    mono_guion(crear_torneo, "Repechaje\nno\n20\n2\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(7, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_crear_torneo_13_20_opcion_3_liga_grande(void)
{
    /* LIGA_GRANDE(8), IDA_Y_VUELTA(0) */
    mono_guion(crear_torneo, "Liga Grande\nno\n16\n3\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(8, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_crear_torneo_21_opcion_1_multiples_grupos(void)
{
    /* cantidad 21 (limite inferior): MULTIPLES_GRUPOS(9), GRUPOS_Y_ELIMINACION(3) */
    mono_guion(crear_torneo, "Multiples\nno\n21\n1\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(9, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_crear_torneo_21_opcion_2_eliminacion_fases(void)
{
    /* ELIMINACION_FASES(10), ELIMINACION_DIRECTA(2) */
    mono_guion(crear_torneo, "Fases\nno\n30\n2\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(10, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_crear_torneo_cantidad_menor_a_4_no_pide_formato(void)
{
    /* cantidad 3: no hay menu de formato; defaults ROUND_ROBIN(0) / IDA_Y_VUELTA(0) */
    mono_guion(crear_torneo, "Tres\nno\n3\n\n0\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM torneo;"));
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT cantidad_equipos FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
    afirmar_salida_contiene("no valida");
}

static void test_crear_torneo_agrega_equipos_por_nombre(void)
{
    /* opc_eq=1: Alpha, Beta y linea vacia para terminar; luego las dos pausas */
    mono_guion(crear_torneo, "Torneo Nombres\nno\n4\n1\n\n1\nAlpha\nBeta\n\n\n\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo_nombre WHERE torneo_id = 1;"));
    TEST_ASSERT_EQUAL_STRING("Alpha", entorno_texto("SELECT nombre FROM equipo_torneo_nombre WHERE torneo_id = 1 ORDER BY id LIMIT 1;"));
    TEST_ASSERT_EQUAL_STRING("Beta", entorno_texto("SELECT nombre FROM equipo_torneo_nombre WHERE torneo_id = 1 ORDER BY id DESC LIMIT 1;"));
}

static void test_crear_torneo_asocia_equipo_guardado(void)
{
    insertar_equipo(1, "Rojo");
    /* opc_eq=2, id del equipo 1, pausa del alert de asociado y pausa final */
    mono_guion(crear_torneo, "Con Equipo\nno\n4\n1\n\n2\n1\n\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo WHERE torneo_id = 1 AND equipo_id = 1;"));
}

/* ---------- listar_torneos ---------- */

static void test_listar_torneos_muestra_datos_y_equipos_asociados(void)
{
    insertar_torneo(1, "Liga Alfa", 4, 1, 2);
    insertar_torneo(2, "Liga Beta", 8, 2, 5);
    insertar_equipo(1, "Rojo");
    entorno_sql("INSERT INTO equipo_torneo (torneo_id, equipo_id) VALUES (1, 1);");
    entorno_sql("INSERT INTO equipo_torneo_nombre (torneo_id, nombre) VALUES (1, 'Verde');");
    entorno_sql("INSERT INTO equipo_torneo_nombre (torneo_id, nombre) VALUES (1, 'Azul');");

    mono_guion(listar_torneos, "\n");

    afirmar_salida_contiene("1. Liga Alfa");
    afirmar_salida_contiene("2. Liga Beta");
    afirmar_salida_contiene("Tipo de torneo: Solo Ida");
    afirmar_salida_contiene("Formato de torneo: Liga simple");
    afirmar_salida_contiene("Tipo de torneo: Eliminacion Directa");
    afirmar_salida_contiene("Formato de torneo: Copa simple");
    afirmar_salida_contiene("=== EQUIPOS ASOCIADOS ===");
    /* La salida usa CRLF: verificar linea por linea, no con "\n" embebido */
    afirmar_salida_contiene("1. Rojo");
    afirmar_salida_contiene("2. Verde");
    afirmar_salida_contiene("3. Azul");
}

/* ---------- modificar_torneo ---------- */

static void test_modificar_torneo_cambia_nombre(void)
{
    insertar_torneo(1, "Viejo", 4, 0, 0);
    /* opcion 1 + nuevo nombre + pausa del alert + pausa final */
    mono_guion(modificar_torneo, "1\n1\nNuevo Nombre\n\n\n");
    TEST_ASSERT_EQUAL_STRING("Nuevo Nombre", entorno_texto("SELECT nombre FROM torneo WHERE id = 1;"));
}

static void test_modificar_torneo_cancelar_con_cero_no_cambia_nada(void)
{
    insertar_torneo(1, "Viejo", 4, 0, 0);
    mono_guion(modificar_torneo, "0\n");
    TEST_ASSERT_EQUAL_STRING("Viejo", entorno_texto("SELECT nombre FROM torneo WHERE id = 1;"));
}

static void test_modificar_torneo_id_inexistente(void)
{
    insertar_torneo(1, "Viejo", 4, 0, 0);
    mono_guion(modificar_torneo, "99\n\n");
    afirmar_salida_contiene("ID de torneo invalido");
    TEST_ASSERT_EQUAL_STRING("Viejo", entorno_texto("SELECT nombre FROM torneo WHERE id = 1;"));
}

static void test_modificar_torneo_cantidad_equipos_valida(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    mono_guion(modificar_torneo, "1\n3\n10\n\n");
    TEST_ASSERT_EQUAL_INT(10, (int)entorno_entero("SELECT cantidad_equipos FROM torneo WHERE id = 1;"));
}

static void test_modificar_torneo_cantidad_equipos_invalida(void)
{
    /* cantidad 1 < 2: se rechaza y queda 4 */
    insertar_torneo(1, "Base", 4, 0, 0);
    mono_guion(modificar_torneo, "1\n3\n1\n\n");
    TEST_ASSERT_EQUAL_INT(4, (int)entorno_entero("SELECT cantidad_equipos FROM torneo WHERE id = 1;"));
    afirmar_salida_contiene("minima de equipos es 2");
}

static void test_modificar_torneo_equipo_fijo_asignar(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    insertar_equipo(1, "Rojo");
    insertar_equipo(2, "Azul");
    mono_guion(modificar_torneo, "1\n2\nsi\n2\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT tiene_equipo_fijo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT equipo_fijo_id FROM torneo WHERE id = 1;"));
}

static void test_modificar_torneo_equipo_fijo_quitar(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    entorno_sql("UPDATE torneo SET tiene_equipo_fijo = 1, equipo_fijo_id = 1 WHERE id = 1;");
    mono_guion(modificar_torneo, "1\n2\nno\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tiene_equipo_fijo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(-1, (int)entorno_entero("SELECT equipo_fijo_id FROM torneo WHERE id = 1;"));
}

static void test_modificar_torneo_equipo_fijo_cancelado(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    insertar_equipo(1, "Rojo");
    mono_guion(modificar_torneo, "1\n2\nsi\n0\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tiene_equipo_fijo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(-1, (int)entorno_entero("SELECT equipo_fijo_id FROM torneo WHERE id = 1;"));
}

static void test_modificar_tipo_formato_cantidad_4_opcion_2(void)
{
    /* 4 equipos, opcion 2: MINI_GRUPO_CON_FINAL(1), GRUPOS_Y_ELIMINACION(3) */
    insertar_torneo(1, "Base", 4, 0, 0);
    mono_guion(modificar_torneo, "1\n4\n2\n\n\n");
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_modificar_tipo_formato_cantidad_10_opcion_4(void)
{
    /* 10 equipos, opcion 4: COPA_SIMPLE(5), ELIMINACION_DIRECTA(2) */
    insertar_torneo(1, "Base", 10, 0, 0);
    mono_guion(modificar_torneo, "1\n4\n4\n\n\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(5, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_modificar_tipo_formato_cantidad_15_opcion_1(void)
{
    /* 13-20, opcion 1: GRUPOS_ELIMINACION(6), GRUPOS_Y_ELIMINACION(3) */
    insertar_torneo(1, "Base", 15, 0, 0);
    mono_guion(modificar_torneo, "1\n4\n1\n\n\n");
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(6, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_modificar_tipo_formato_cantidad_15_opcion_2(void)
{
    /* 13-20, opcion 2: COPA_REPECHAJE(7), ELIMINACION_DIRECTA(2) */
    insertar_torneo(1, "Base", 15, 0, 0);
    mono_guion(modificar_torneo, "1\n4\n2\n\n\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(7, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_modificar_tipo_formato_cantidad_25_opcion_2(void)
{
    /* 21+, opcion 2: ELIMINACION_FASES(10), ELIMINACION_DIRECTA(2) */
    insertar_torneo(1, "Base", 25, 0, 0);
    mono_guion(modificar_torneo, "1\n4\n2\n\n\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(10, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
}

static void test_modificar_tipo_formato_cantidad_invalida_no_cambia(void)
{
    /* cantidad 3: no se actualiza; queda tipo 1 / formato 2 */
    insertar_torneo(1, "Base", 3, 1, 2);
    mono_guion(modificar_torneo, "1\n4\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
    afirmar_salida_contiene("No se actualizara el formato");
}

static void test_modificar_torneo_asociar_equipo_guardado(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    insertar_equipo(1, "Rojo");
    mono_guion(modificar_torneo, "1\n5\n1\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo WHERE torneo_id = 1 AND equipo_id = 1;"));
}

static void test_modificar_torneo_agregar_equipos_por_nombre(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    mono_guion(modificar_torneo, "1\n6\nX\nY\n\n\n\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo_nombre WHERE torneo_id = 1;"));
    TEST_ASSERT_EQUAL_STRING("X", entorno_texto("SELECT nombre FROM equipo_torneo_nombre WHERE torneo_id = 1 ORDER BY id LIMIT 1;"));
    TEST_ASSERT_EQUAL_STRING("Y", entorno_texto("SELECT nombre FROM equipo_torneo_nombre WHERE torneo_id = 1 ORDER BY id DESC LIMIT 1;"));
}

static void test_modificar_torneo_agregar_un_equipo_por_nombre(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    mono_guion(modificar_torneo, "1\n7\nNuevo\n\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo_nombre WHERE torneo_id = 1 AND nombre = 'Nuevo';"));
}

static void test_modificar_torneo_agregar_nombre_duplicado_se_rechaza(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    entorno_sql("INSERT INTO equipo_torneo_nombre (torneo_id, nombre) VALUES (1, 'Repetido');");
    mono_guion(modificar_torneo, "1\n7\nRepetido\n\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo_nombre WHERE torneo_id = 1;"));
    afirmar_salida_contiene("Ya existe un equipo");
}

static void test_modificar_torneo_agregar_nombre_vacio_se_rechaza(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    mono_guion(modificar_torneo, "1\n7\n\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo_nombre WHERE torneo_id = 1;"));
    afirmar_salida_contiene("El nombre no puede estar vacio");
}

static void test_modificar_torneo_opcion_invalida(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    mono_guion(modificar_torneo, "1\n9\n\n");
    afirmar_salida_contiene("Opcion invalida");
    TEST_ASSERT_EQUAL_STRING("Base", entorno_texto("SELECT nombre FROM torneo WHERE id = 1;"));
}

/* ---------- eliminar_torneo ---------- */

static void test_eliminar_torneo_confirma_y_borra_datos_asociados(void)
{
    insertar_torneo(1, "A Borrar", 4, 0, 0);
    insertar_torneo(2, "Queda", 4, 0, 0);
    insertar_equipo(1, "Rojo");
    insertar_equipo(2, "Azul");
    entorno_sql("INSERT INTO equipo_torneo (torneo_id, equipo_id) VALUES (1, 1);");
    entorno_sql("INSERT INTO equipo_torneo_nombre (torneo_id, nombre) VALUES (1, 'Verde');");
    entorno_sql("INSERT INTO partido_torneo (torneo_id, equipo1_id, equipo2_id, fase) "
                "VALUES (1, 1, 2, 'Fase de Grupos');");
    entorno_sql("INSERT INTO equipo_historial (equipo_id, torneo_id, posicion_final) VALUES (1, 1, 1);");
    entorno_sql("INSERT INTO equipo_torneo_estadisticas (torneo_id, equipo_id, puntos) VALUES (1, 1, 3);");

    mono_guion(eliminar_torneo, "1\nsi\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM torneo;"));
    TEST_ASSERT_EQUAL_STRING("Queda", entorno_texto("SELECT nombre FROM torneo WHERE id = 2;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo_nombre;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido_torneo;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo_historial;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo_estadisticas;"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM equipo;"));
}

static void test_eliminar_torneo_cancelar_no_borra(void)
{
    insertar_torneo(1, "Queda", 4, 0, 0);
    mono_guion(eliminar_torneo, "1\nno\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM torneo WHERE id = 1;"));
    afirmar_salida_contiene("cancelada");
}

static void test_eliminar_torneo_id_inexistente(void)
{
    insertar_torneo(1, "Queda", 4, 0, 0);
    mono_guion(eliminar_torneo, "99\n\n");
    afirmar_salida_contiene("ID de torneo invalido");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM torneo WHERE id = 1;"));
}

static void test_eliminar_torneo_cancelar_con_cero(void)
{
    insertar_torneo(1, "Queda", 4, 0, 0);
    mono_guion(eliminar_torneo, "0\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM torneo WHERE id = 1;"));
}

/* ---------- asociar_equipos_torneo ---------- */

static void test_asociar_equipos_torneo_rechaza_duplicado(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    insertar_equipo(1, "Rojo");
    entorno_sql("INSERT INTO equipo_torneo (torneo_id, equipo_id) VALUES (1, 1);");
    mono_guion(w_asociar_torneo_1, "1\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo WHERE torneo_id = 1 AND equipo_id = 1;"));
    afirmar_salida_contiene("ya esta asociado");
}

static void test_asociar_equipos_torneo_cancelar_con_cero(void)
{
    insertar_torneo(1, "Base", 4, 0, 0);
    insertar_equipo(1, "Rojo");
    mono_guion(w_asociar_torneo_1, "0\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM equipo_torneo WHERE torneo_id = 1;"));
}

/* ---------- mostrar_torneo y nombres de enums ---------- */

static void test_mostrar_torneo_muestra_todos_los_campos(void)
{
    memset(&g_torneo_mostrar, 0, sizeof(g_torneo_mostrar));
    snprintf(g_torneo_mostrar.nombre, sizeof(g_torneo_mostrar.nombre), "%s", "Copa Verano");
    g_torneo_mostrar.tiene_equipo_fijo = 1;
    g_torneo_mostrar.equipo_fijo_id = 3;
    g_torneo_mostrar.cantidad_equipos = 8;
    g_torneo_mostrar.tipo_torneo = GRUPOS_Y_ELIMINACION;
    g_torneo_mostrar.formato_torneo = GRUPOS_CON_FINAL;

    mono_guion(w_mostrar_torneo, "\n");

    afirmar_salida_contiene("Nombre: Copa Verano");
    afirmar_salida_contiene("Tiene equipo fijo: Si");
    afirmar_salida_contiene("Equipo fijo ID: 3");
    afirmar_salida_contiene("Cantidad de equipos: 8");
    afirmar_salida_contiene("Tipo de torneo: Grupos y Eliminacion");
    afirmar_salida_contiene("Formato de torneo: Grupos + final");
}

static void test_nombres_de_tipo_y_formato_incluyen_desconocido(void)
{
    TEST_ASSERT_EQUAL_STRING("Ida y Vuelta", get_nombre_tipo_torneo(IDA_Y_VUELTA));
    TEST_ASSERT_EQUAL_STRING("Desconocido", get_nombre_tipo_torneo(TIPO_TORNEO_INVALIDO));
    TEST_ASSERT_EQUAL_STRING("Eliminacion directa por fases",
                             get_nombre_formato_torneo(ELIMINACION_FASES));
    TEST_ASSERT_EQUAL_STRING("Round-robin (sistema liga)", get_nombre_formato_torneo(ROUND_ROBIN));
    TEST_ASSERT_EQUAL_STRING("Desconocido", get_nombre_formato_torneo(FORMATO_TORNEO_INVALIDO));
    /* indice 11: justo fuera del arreglo de 11 formatos */
    TEST_ASSERT_EQUAL_STRING("Desconocido", get_nombre_formato_torneo((FormatoTorneos)11));
}

/* ---------- menu_torneos ---------- */

static void test_menu_torneos_crea_y_vuelve(void)
{
    /* 1 = Crear Torneo; datos; alerta; opc_eq; pausa; 0 = Volver */
    mono_guion(menu_torneos, "1\nTorneo Menu\nno\n4\n2\n\n0\n\n0\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM torneo;"));
    TEST_ASSERT_EQUAL_STRING("Torneo Menu", entorno_texto("SELECT nombre FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT tipo_torneo FROM torneo WHERE id = 1;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT formato_torneo FROM torneo WHERE id = 1;"));
    afirmar_salida_contiene("Crear Torneo");
}

int main(void)
{
    if (!entorno_abrir("torneo_alta"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_crear_torneo_4_6_opcion_1_ida_y_vuelta_round_robin);
    RUN_TEST(test_crear_torneo_4_6_opcion_2_grupos_con_final);
    RUN_TEST(test_crear_torneo_7_12_opcion_1_default_solo_ida);
    RUN_TEST(test_crear_torneo_7_12_opcion_2_liga_doble);
    RUN_TEST(test_crear_torneo_7_12_opcion_3_grupos_con_final);
    RUN_TEST(test_crear_torneo_7_12_opcion_4_copa_simple);
    RUN_TEST(test_crear_torneo_13_20_opcion_1_default_grupos_eliminacion);
    RUN_TEST(test_crear_torneo_13_20_opcion_2_copa_repechaje);
    RUN_TEST(test_crear_torneo_13_20_opcion_3_liga_grande);
    RUN_TEST(test_crear_torneo_21_opcion_1_multiples_grupos);
    RUN_TEST(test_crear_torneo_21_opcion_2_eliminacion_fases);
    RUN_TEST(test_crear_torneo_cantidad_menor_a_4_no_pide_formato);
    RUN_TEST(test_crear_torneo_agrega_equipos_por_nombre);
    RUN_TEST(test_crear_torneo_asocia_equipo_guardado);
    RUN_TEST(test_listar_torneos_muestra_datos_y_equipos_asociados);
    RUN_TEST(test_modificar_torneo_cambia_nombre);
    RUN_TEST(test_modificar_torneo_cancelar_con_cero_no_cambia_nada);
    RUN_TEST(test_modificar_torneo_id_inexistente);
    RUN_TEST(test_modificar_torneo_cantidad_equipos_valida);
    RUN_TEST(test_modificar_torneo_cantidad_equipos_invalida);
    RUN_TEST(test_modificar_torneo_equipo_fijo_asignar);
    RUN_TEST(test_modificar_torneo_equipo_fijo_quitar);
    RUN_TEST(test_modificar_torneo_equipo_fijo_cancelado);
    RUN_TEST(test_modificar_tipo_formato_cantidad_4_opcion_2);
    RUN_TEST(test_modificar_tipo_formato_cantidad_10_opcion_4);
    RUN_TEST(test_modificar_tipo_formato_cantidad_15_opcion_1);
    RUN_TEST(test_modificar_tipo_formato_cantidad_15_opcion_2);
    RUN_TEST(test_modificar_tipo_formato_cantidad_25_opcion_2);
    RUN_TEST(test_modificar_tipo_formato_cantidad_invalida_no_cambia);
    RUN_TEST(test_modificar_torneo_asociar_equipo_guardado);
    RUN_TEST(test_modificar_torneo_agregar_equipos_por_nombre);
    RUN_TEST(test_modificar_torneo_agregar_un_equipo_por_nombre);
    RUN_TEST(test_modificar_torneo_agregar_nombre_duplicado_se_rechaza);
    RUN_TEST(test_modificar_torneo_agregar_nombre_vacio_se_rechaza);
    RUN_TEST(test_modificar_torneo_opcion_invalida);
    RUN_TEST(test_eliminar_torneo_confirma_y_borra_datos_asociados);
    RUN_TEST(test_eliminar_torneo_cancelar_no_borra);
    RUN_TEST(test_eliminar_torneo_id_inexistente);
    RUN_TEST(test_eliminar_torneo_cancelar_con_cero);
    RUN_TEST(test_asociar_equipos_torneo_rechaza_duplicado);
    RUN_TEST(test_asociar_equipos_torneo_cancelar_con_cero);
    RUN_TEST(test_mostrar_torneo_muestra_todos_los_campos);
    RUN_TEST(test_nombres_de_tipo_y_formato_incluyen_desconocido);
    RUN_TEST(test_menu_torneos_crea_y_vuelve);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
