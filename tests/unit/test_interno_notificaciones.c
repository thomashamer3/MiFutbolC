/* notificaciones.c por dentro: listados con datos, consultas que fallan y torneos por vencer. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"

#include <sqlite3.h>
#include <stdio.h>
#include <string.h>

/* column_text solo devuelve NULL para una fila con datos si SQLite se queda sin memoria. */
static const unsigned char *falso_column_text(sqlite3_stmt *stmt, int col)
{
    return FALLA(sqlite3_column_text) && col == 1 ? NULL : sqlite3_column_text(stmt, col);
}

#define sqlite3_column_text falso_column_text
#include "../../notificaciones.c"

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar_sql(NULL);
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_no_leidas_muestra_solo_las_pendientes(void)
{
    entorno_sql("INSERT INTO notificacion (tipo, mensaje, leida, fecha) VALUES "
                "('torneo', 'ya vista', 1, '2024-01-01'), ('lesion', 'pendiente', 0, '2024-02-02')");
    mono_guion(listar_no_leidas, "\n");
    TEST_ASSERT_TRUE(contiene("2. [lesion] pendiente"));
    TEST_ASSERT_TRUE(contiene("Fecha: 2024-02-02"));
    TEST_ASSERT_FALSE(contiene("ya vista"));
    TEST_ASSERT_FALSE(contiene("notificaciones no leidas"));

    mono_guion(listar_todas, "\n");
    TEST_ASSERT_TRUE(contiene("1. [torneo] LEIDA"));
    TEST_ASSERT_TRUE(contiene("2. [lesion] NO LEIDA"));
}

static void test_lesiones_de_los_ultimos_siete_dias(void)
{
    entorno_sql("INSERT INTO lesion (jugador, tipo, descripcion, fecha) VALUES "
                "('Ana', 't', 'esguince', date('now', 'localtime', '-7 days')), "
                "('Beto', 't', 'vieja', date('now', 'localtime', '-8 days'))");
    mono_guion(alertas_lesiones, "\n");
    TEST_ASSERT_TRUE(contiene("Ana: esguince"));
    TEST_ASSERT_FALSE(contiene("Beto"));
    TEST_ASSERT_FALSE(contiene("lesiones recientes."));
}

/* Un torneo vence cuando termina la temporada a la que esta asociado. */
static void test_torneos_que_vencen_en_treinta_dias(void)
{
    static const char *const casos[][2] = {{"Limite", "+30 days"}, {"Hoy", "+0 days"},
        {"Lejos", "+31 days"}, {"Ayer", "-1 days"}};
    mono_guion(torneos_por_vencer, "\n");
    TEST_ASSERT_TRUE(contiene("torneos por vencer"));

    for (int i = 0; i < 4; i++)
    {
        char sql[700];
        snprintf(sql, sizeof(sql),
                 "INSERT INTO torneo(id, nombre, tiene_equipo_fijo, cantidad_equipos, tipo_torneo, "
                 "formato_torneo) VALUES(%d, '%s', 0, 2, 1, 1);"
                 "INSERT INTO temporada(id, nombre, anio, fecha_inicio, fecha_fin) "
                 "VALUES(%d, 'T', 2025, '2025-01-01', date('now', 'localtime', '%s'));"
                 "INSERT INTO torneo_temporada(torneo_id, temporada_id) VALUES(%d, %d)",
                 i + 1, casos[i][0], i + 11, casos[i][1], i + 1, i + 11);
        entorno_sql(sql);
    }
    mono_guion(torneos_por_vencer, "\n");
    TEST_ASSERT_TRUE(contiene("Hoy - Vence: "));
    TEST_ASSERT_TRUE(contiene("Limite - Vence: "));
    TEST_ASSERT_FALSE(contiene("Lejos"));
    TEST_ASSERT_FALSE(contiene("Ayer"));
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Hoy") < strstr(mono_salida(), "Limite"));
}

static void test_una_lesion_sin_jugador_se_muestra_con_un_signo(void)
{
    entorno_sql("DROP TABLE lesion");
    entorno_sql("CREATE TABLE lesion (jugador, descripcion, fecha)");
    entorno_sql("INSERT INTO lesion VALUES (NULL, 'golpe', date('now', 'localtime'))");
    mono_guion(alertas_lesiones, "\n");
    TEST_ASSERT_TRUE(contiene("?: golpe"));
}

static void test_un_cumpleanos_sin_texto_se_saltea(void)
{
    entorno_sql("INSERT INTO equipo (id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES (1, 'E', 0, 0, 1)");
    entorno_sql("INSERT INTO jugador (equipo_id, nombre, numero, posicion, es_capitan, "
                "fecha_nacimiento) VALUES (1, 'Ana', 1, 0, 0, date('now', 'localtime'))");
    mono_guion(cumpleanos_jugadores, "\n");
    TEST_ASSERT_TRUE(contiene("Ana: "));
    g_falla = "sqlite3_column_text";
    mono_guion(cumpleanos_jugadores, "\n");
    TEST_ASSERT_TRUE(contiene("No hay cumpleanos este mes"));
}

static void test_cumpleanos_sin_consulta(void)
{
    mock_base_fallar_sql("fecha_nacimiento IS NOT NULL");
    mono_guion(cumpleanos_jugadores, "\n");
    TEST_ASSERT_TRUE(contiene("jugadores con fecha de nacimiento"));
}

int main(void)
{
    if (!entorno_abrir("interno_notificaciones"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_no_leidas_muestra_solo_las_pendientes);
    RUN_TEST(test_lesiones_de_los_ultimos_siete_dias);
    RUN_TEST(test_torneos_que_vencen_en_treinta_dias);
    RUN_TEST(test_una_lesion_sin_jugador_se_muestra_con_un_signo);
    RUN_TEST(test_un_cumpleanos_sin_texto_se_saltea);
    RUN_TEST(test_cumpleanos_sin_consulta);
    entorno_cerrar();
    return UNITY_END();
}
