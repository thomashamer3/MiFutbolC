/*
 * Estres: muchos datos, muchas repeticiones y textos largos. No mide tiempos
 * (eso es de performance/): comprueba que cada recorrido termina bien.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "menu.h"
#include "partido.h"
#include "undo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PARTIDOS 20000

static int g_problemas;

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

static void sembrar_partidos(int cuantos)
{
    char sql[900];
    entorno_sql("INSERT OR IGNORE INTO cancha(id, nombre) VALUES(1, 'Norte')");
    entorno_sql("WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 50) "
                "INSERT OR IGNORE INTO camiseta(id, nombre) SELECT i, 'Camiseta ' || i FROM n");
    snprintf(sql, sizeof(sql),
             "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < %d) "
             "INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, mes_anio, goles, asistencias, "
             "resultado, rendimiento_general, cansancio, estado_animo, clima, dia) "
             "SELECT i, 1, 1 + i %% 50, date('2000-01-01', '+' || (i %% 9000) || ' days') || ' 20:00', "
             "substr(date('2000-01-01', '+' || (i %% 9000) || ' days'), 1, 7), i %% 6, i %% 4, "
             "1 + i %% 3, 1 + i %% 10, 1 + i %% 10, 1 + i %% 10, 1 + i %% 6, 1 + i %% 3 FROM n", cuantos);
    entorno_sql(sql);
}

static void despues_de_accion(const char *camino, MonoFin fin)
{
    char motivo[512];
    if (camino && (fin == MONO_ATASCADO || !entorno_invariantes(motivo, sizeof(motivo))))
    {
        g_problemas++;
        fprintf(stderr, "%s: %s\n", camino, fin == MONO_ATASCADO ? "no termina" : motivo);
    }
    if (!db)
    {
        if (!entorno_base_limpia())
        {
            fprintf(stderr, "%s: no se pudo recrear la base: %s\n", camino ? camino : "inicio", db ? sqlite3_errmsg(db) : "sin conexion");
            abort();
        }
        sembrar_partidos(PARTIDOS);
    }
    entorno_fijar_descriptores();
}

static void menu_principal(void)
{
    ejecutar_menu("MENU PRINCIPAL", menu_get_items(), menu_get_item_count());
}

static void test_todos_los_menus_con_muchos_partidos(void)
{
    sembrar_partidos(PARTIDOS);
    g_problemas = 0;
    mono_olvidar_visitados();
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_correr("Principal", menu_principal, MONO_VALIDO, 5, 25,
                          despues_de_accion));
    TEST_ASSERT_GREATER_THAN_INT(250, mono_acciones());
    TEST_ASSERT_TRUE(entorno_base_integra());
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_problemas, "ver el detalle arriba");
}

static void test_abrir_y_cerrar_doscientas_veces(void)
{
    char motivo[256] = "";
    sembrar_partidos(100);
    entorno_fijar_descriptores();
    for (int i = 0; i < 200; i++)
    {
        db_close();
        TEST_ASSERT_TRUE(db_init());
    }
    TEST_ASSERT_EQUAL_INT(100, entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_cien_mil_cambios_y_rollback(void)
{
    sembrar_partidos(1000);
    entorno_sql("BEGIN");
    for (int i = 0; i < 100; i++)
    {
        entorno_sql("UPDATE partido SET goles = goles + 1");
    }
    entorno_sql("ROLLBACK");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT goles FROM partido WHERE id = 1"));
    TEST_ASSERT_TRUE(entorno_base_integra());
}

static void test_historial_de_deshacer_no_crece_sin_fin(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    for (int i = 0; i < 2000; i++)
    {
        undo_registrar(UNDO_UPDATE, "camiseta", 1, "cambio", "{\"nombre\":\"Azul\"}", NULL);
    }
    mono_guion(undo_mostrar_historial, "\n");
    TEST_ASSERT_LESS_THAN_INT(100000, (int)strlen(mono_salida()));
    undo_limpiar();
}

static void test_textos_de_un_mega_en_la_base(void)
{
    sembrar_partidos(3);
    entorno_sql("UPDATE partido SET comentario_personal = printf('%.*c', 1000000, 'x')");
    entorno_sql("UPDATE camiseta SET nombre = printf('%.*c', 100000, 'y') || id");
    g_problemas = 0;
    mono_olvidar_visitados();
    mono_correr("Principal", menu_principal, MONO_VALIDO, 9, 12, despues_de_accion);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_problemas, "ver el detalle arriba");
    TEST_ASSERT_TRUE(entorno_base_integra());
}

int main(void)
{
    if (!entorno_abrir("carga"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_abrir_y_cerrar_doscientas_veces);
    RUN_TEST(test_cien_mil_cambios_y_rollback);
    RUN_TEST(test_historial_de_deshacer_no_crece_sin_fin);
    RUN_TEST(test_textos_de_un_mega_en_la_base);
    RUN_TEST(test_todos_los_menus_con_muchos_partidos);
    entorno_cerrar();
    return UNITY_END();
}
