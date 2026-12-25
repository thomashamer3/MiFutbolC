/* partido_modificar_flujos
 * Cubre partido_modificar.c: partido_diferencia_con_signo, los ganchos de
 * prueba de UPDATE/resultado, y los flujos de modificacion accesibles desde
 * el menu de modificar_partido (submenus de Rendimiento/Estado y Detalle
 * Ampliado incluidos). Cubre cancelar con 0, id inexistente, base vacia y
 * temperatura valida/vacia/invalida.
 */

#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "partido.h"
#include <stdio.h>
#include <string.h>

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

static void insertar_cancha(int id, const char *nombre, int activa)
{
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO cancha (id, nombre, activa) VALUES (%d, '%s', %d)",
             id, nombre, activa);
    entorno_sql(sql);
}

static void insertar_camiseta(int id, const char *nombre, int activa)
{
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO camiseta (id, nombre, activa) VALUES (%d, '%s', %d)",
             id, nombre, activa);
    entorno_sql(sql);
}

/* Partido base: id=1, goles=2, resultado=3 (derrota), diff=-5, clima=3. */
static void insertar_partido_base(void)
{
    insertar_cancha(1, "C1", 1);
    insertar_camiseta(1, "Cam1", 1);
    entorno_sql(
        "INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
        "resultado, diferencia_gol, clima, dia, precio, comentario_personal, "
        "goles_detalle, asistencias_detalle) "
        "VALUES (1, 1, '2024-01-15 20:00', 2, 1, 1, 3, -5, 3, 2, 1000, 'ini', '', '')");
}

/* ---------- Funciones publicas / ganchos de prueba ---------- */

static void test_diferencia_con_signo(void)
{
    TEST_ASSERT_EQUAL_INT(3, partido_diferencia_con_signo(1, 3));
    TEST_ASSERT_EQUAL_INT(3, partido_diferencia_con_signo(1, -3));
    TEST_ASSERT_EQUAL_INT(-4, partido_diferencia_con_signo(3, 4));
    TEST_ASSERT_EQUAL_INT(-4, partido_diferencia_con_signo(3, -4));
    TEST_ASSERT_EQUAL_INT(0, partido_diferencia_con_signo(2, 5));
    TEST_ASSERT_EQUAL_INT(0, partido_diferencia_con_signo(2, -7));
    TEST_ASSERT_EQUAL_INT(0, partido_diferencia_con_signo(0, 5));
}

static void test_actualizar_int_guarda_campo(void)
{
    insertar_partido_base();
    TEST_ASSERT_EQUAL_INT(1, partido_test_actualizar_int(1, "goles", 7));
    TEST_ASSERT_EQUAL_INT(7, entorno_entero("SELECT goles FROM partido WHERE id=1"));
}

static void test_actualizar_int_id_inexistente(void)
{
    insertar_partido_base();
    TEST_ASSERT_EQUAL_INT(0, partido_test_actualizar_int(999, "goles", 7));
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT goles FROM partido WHERE id=1"));
}

static void test_guardar_resultado_ajusta_signo(void)
{
    insertar_partido_base();
    /* Dejamos la fila con resultado=2 y diff=7 para ver el reajuste. */
    entorno_sql("UPDATE partido SET resultado=2, diferencia_gol=7 WHERE id=1");
    TEST_ASSERT_EQUAL_INT(1, partido_test_guardar_resultado(1, 3));
    TEST_ASSERT_EQUAL_INT(3, entorno_entero("SELECT resultado FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(-7, entorno_entero("SELECT diferencia_gol FROM partido WHERE id=1"));
}

/* ---------- Flujos de entrada al menu modificar_partido ---------- */

static void test_modificar_partido_cancela_con_cero(void)
{
    insertar_partido_base();
    /* id=0 no cambia nada. */
    MonoFin fin = mono_guion(modificar_partido, "0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT goles FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("ini",
                             entorno_texto("SELECT comentario_personal FROM partido WHERE id=1"));
}

static void test_modificar_partido_id_inexistente(void)
{
    insertar_partido_base();
    MonoFin fin = mono_guion(modificar_partido, "999\n\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    const char *out = mono_salida();
    TEST_ASSERT_TRUE(strstr(out, "El Partido no Existe") != NULL);
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT goles FROM partido WHERE id=1"));
}

static void test_modificar_partido_sin_registros_no_pide_id(void)
{
    /* Sin partidos no se pide el ID a modificar. */
    MonoFin fin = mono_guion(modificar_partido, "\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    const char *out = mono_salida();
    TEST_ASSERT_TRUE(strstr(out, "ID Partido a Modificar") == NULL);
}

/* ---------- Modificaciones directas desde el menu principal ---------- */

static void test_modificar_clima_por_menu(void)
{
    insertar_partido_base();
    /* Opcion 8 = Clima. Actual 3, nuevo 5. */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n8\n5\n\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(5, entorno_entero("SELECT clima FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT goles FROM partido WHERE id=1"));
}

static void test_modificar_goles_por_menu(void)
{
    insertar_partido_base();
    /* Opcion 3 = Goles. Actual 2, nuevo 5. Sin detalle no confirma. */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n3\n5\n\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(5, entorno_entero("SELECT goles FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("",
                             entorno_texto("SELECT goles_detalle FROM partido WHERE id=1"));
}

static void test_modificar_resultado_por_menu(void)
{
    insertar_partido_base();
    /* Opcion 5 = Resultado. Actual 3 (diff -5). Nuevo 1 -> diff esperado +5. */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n5\n1\n\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT resultado FROM partido WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(5, entorno_entero("SELECT diferencia_gol FROM partido WHERE id=1"));
}

static void test_modificar_comentario_por_menu(void)
{
    insertar_partido_base();
    /* Opcion 10 = Comentario. */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n10\nnuevo comentario\n\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_STRING(
        "nuevo comentario",
        entorno_texto("SELECT comentario_personal FROM partido WHERE id=1"));
}

static void test_modificar_cancha_cancelar(void)
{
    insertar_partido_base();
    /* Opcion 1 = Cancha, entrada 0 = cancelar sin cambios. */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n1\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT cancha_id FROM partido WHERE id=1"));
}

static void test_modificar_camiseta_cambia(void)
{
    insertar_partido_base();
    insertar_camiseta(2, "Cam2", 1);
    /* Opcion 7 = Camiseta, nueva = 2. */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n7\n2\n\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT camiseta_id FROM partido WHERE id=1"));
}

/* ---------- Submenu Rendimiento y Estado (opcion 12) ---------- */

static void test_modificar_rendimiento_via_submenu(void)
{
    insertar_partido_base();
    /* 12 -> 1 (Rendimiento General) -> 8. */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n12\n1\n8\n\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(8,
                          entorno_entero("SELECT rendimiento_general FROM partido WHERE id=1"));
}

/* ---------- Submenu Detalle Ampliado (opcion 13) ---------- */

static void test_modificar_tags_via_submenu(void)
{
    insertar_partido_base();
    /* 13 -> 17 (Tags) -> "abc,def". */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n13\n17\nabc,def\n\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_STRING("abc,def", entorno_texto("SELECT tags FROM partido WHERE id=1"));
}

static void test_modificar_estado_cancha_via_submenu(void)
{
    insertar_partido_base();
    /* 13 -> 5 (Estado de Cancha) -> 2. */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n13\n5\n2\n\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT estado_cancha FROM partido WHERE id=1"));
    TEST_ASSERT_TRUE(
        strlen(entorno_texto("SELECT condicion_cancha FROM partido WHERE id=1")) > 0);
}

static void test_modificar_temperatura_valor(void)
{
    insertar_partido_base();
    /* 13 -> 11 (Temperatura) -> 22.5. */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n13\n11\n22.5\n\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    long long ok = entorno_entero(
        "SELECT CASE WHEN ABS(temperatura_c - 22.5) < 0.001 THEN 1 ELSE 0 END "
        "FROM partido WHERE id=1");
    TEST_ASSERT_EQUAL_INT(1, (int)ok);
}

static void test_modificar_temperatura_vacio_limpia(void)
{
    insertar_partido_base();
    entorno_sql("UPDATE partido SET temperatura_c=15.0 WHERE id=1");
    /* 13 -> 11 -> linea vacia = deja NULL. */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n13\n11\n\n\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    long long es_null = entorno_entero(
        "SELECT CASE WHEN temperatura_c IS NULL THEN 1 ELSE 0 END FROM partido WHERE id=1");
    TEST_ASSERT_EQUAL_INT(1, (int)es_null);
}

static void test_modificar_temperatura_invalido(void)
{
    insertar_partido_base();
    entorno_sql("UPDATE partido SET temperatura_c=15.0 WHERE id=1");
    /* 13 -> 11 -> "abc" = invalido, no debe cambiar el valor guardado. */
    MonoFin fin = mono_guion(modificar_partido, "0\n1\n\n13\n11\nabc\n\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(MONO_OK, fin);
    const char *out = mono_salida();
    TEST_ASSERT_TRUE(strstr(out, "Temperatura invalida") != NULL);
    long long ok = entorno_entero(
        "SELECT CASE WHEN ABS(temperatura_c - 15.0) < 0.001 THEN 1 ELSE 0 END "
        "FROM partido WHERE id=1");
    TEST_ASSERT_EQUAL_INT(1, (int)ok);
}

int main(void)
{
    if (!entorno_abrir("partido_modificar_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_diferencia_con_signo);
    RUN_TEST(test_actualizar_int_guarda_campo);
    RUN_TEST(test_actualizar_int_id_inexistente);
    RUN_TEST(test_guardar_resultado_ajusta_signo);
    RUN_TEST(test_modificar_partido_cancela_con_cero);
    RUN_TEST(test_modificar_partido_id_inexistente);
    RUN_TEST(test_modificar_partido_sin_registros_no_pide_id);
    RUN_TEST(test_modificar_clima_por_menu);
    RUN_TEST(test_modificar_goles_por_menu);
    RUN_TEST(test_modificar_resultado_por_menu);
    RUN_TEST(test_modificar_comentario_por_menu);
    RUN_TEST(test_modificar_cancha_cancelar);
    RUN_TEST(test_modificar_camiseta_cambia);
    RUN_TEST(test_modificar_rendimiento_via_submenu);
    RUN_TEST(test_modificar_tags_via_submenu);
    RUN_TEST(test_modificar_estado_cancha_via_submenu);
    RUN_TEST(test_modificar_temperatura_valor);
    RUN_TEST(test_modificar_temperatura_vacio_limpia);
    RUN_TEST(test_modificar_temperatura_invalido);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
