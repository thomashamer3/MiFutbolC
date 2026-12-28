/* calendario.c por dentro: fechas limite, pantallas con y sin Unicode y fallos del sistema. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"

#include "estilo.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

static int g_unicode;

static int falso_consola_soporta_unicode(void)
{
    return g_unicode;
}

static int falso_consola_soporta_emoji(void)
{
    return g_unicode;
}

static errno_t falso_localtime_s(struct tm *destino, const time_t *instante)
{
    return FALLA(localtime_s) ? 1 : localtime_s(destino, instante);
}

#define consola_soporta_unicode falso_consola_soporta_unicode
#define consola_soporta_emoji falso_consola_soporta_emoji
#define localtime_s falso_localtime_s
#include "../../calendario.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef consola_soporta_unicode
#undef consola_soporta_emoji
#undef localtime_s

void setUp(void)
{
    g_falla = NULL;
    g_unicode = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static void partido(const char *fecha)
{
    char sql[300];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
             "VALUES(1, '%s', 2, 1, 1)", fecha);
    entorno_sql(sql);
}

static void movimiento(const char *fecha, int tipo)
{
    char sql[300];
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento(fecha, tipo, categoria, descripcion, monto) "
             "VALUES('%s', %d, 0, 'cuota%d', 150)", fecha, tipo, tipo);
    entorno_sql(sql);
}

static void test_febrero_en_anios_bisiestos(void)
{
    TEST_ASSERT_EQUAL_INT(29, dias_en_mes(2, 2024));
    TEST_ASSERT_EQUAL_INT(29, dias_en_mes(2, 2000));
    TEST_ASSERT_EQUAL_INT(28, dias_en_mes(2, 2100));
    TEST_ASSERT_EQUAL_INT(28, dias_en_mes(2, 2023));
    TEST_ASSERT_EQUAL_INT(31, dias_en_mes(12, 2024));
}

static void test_un_prefijo_vacio_no_toca_memoria_ajena(void)
{
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_TRUE(preparar_stmt("SELECT ?1, ?2", &stmt));
    enlazar_prefijo(stmt, "");
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    TEST_ASSERT_EQUAL_STRING("", (const char *)sqlite3_column_text(stmt, 1));
    sqlite3_reset(stmt);
    enlazar_prefijo(stmt, "2025-03");
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    TEST_ASSERT_EQUAL_STRING("2025-04", (const char *)sqlite3_column_text(stmt, 1));
    sqlite3_finalize(stmt);
}

static void test_solo_cuentan_los_dias_del_1_al_31(void)
{
    partido("2025-03-00 10:00");
    partido("2025-03-01 10:00");
    partido("2025-03-31 10:00");
    partido("2025-03-32 10:00");
    movimiento("2025-03-00", 0);
    movimiento("2025-03-02", 0);
    movimiento("2025-03-31", 1);
    movimiento("2025-03-32", 1);
    EventosMes e = cargar_eventos_mes(3, 2025);
    TEST_ASSERT_EQUAL_HEX32(0x40000001U, e.dias_partido);
    TEST_ASSERT_EQUAL_HEX32(0x40000002U, e.dias_finanza);
    TEST_ASSERT_EQUAL_CHAR('P', obtener_icono_dia(31, &e));
    TEST_ASSERT_EQUAL_CHAR('$', obtener_icono_dia(2, &e));
    TEST_ASSERT_EQUAL_CHAR(' ', obtener_icono_dia(3, &e));
}

static void marzo(void)
{
    mostrar_calendario_mes(3, 2025);
}

static void test_el_mes_se_dibuja_con_o_sin_unicode(void)
{
    movimiento("2025-03-05", 0);
    mono_guion(marzo, "");
    TEST_ASSERT_TRUE(contiene("  5$ "));
    TEST_ASSERT_TRUE(contiene("+----"));
    TEST_ASSERT_FALSE(contiene("║"));
    g_unicode = 1;
    mono_guion(marzo, "");
    TEST_ASSERT_TRUE(contiene("╔═"));
    TEST_ASSERT_TRUE(contiene("╠═"));
    TEST_ASSERT_TRUE(contiene("╟─"));
    TEST_ASSERT_TRUE(contiene("╚═"));
    TEST_ASSERT_TRUE(contiene("║"));
    TEST_ASSERT_FALSE(contiene("+----"));
}

static void dia_cinco(void)
{
    mostrar_eventos_dia(5, 3, 2025);
}

static void test_los_eventos_del_dia_muestran_partidos_e_importes(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte')");
    partido("2025-03-05 18:30");
    movimiento("2025-03-05", 0);
    movimiento("2025-03-05", 1);
    mono_guion(dia_cinco, "\n");
    TEST_ASSERT_TRUE(contiene("18:30 - Norte | Goles: 2, Asistencias: 1"));
    TEST_ASSERT_TRUE(contiene("$150 - cuota0"));
    TEST_ASSERT_TRUE(contiene("$150 - cuota1"));
    TEST_ASSERT_TRUE(contiene(get_text("calendario_ingreso")));
    TEST_ASSERT_TRUE(contiene(get_text("calendario_gasto")));
    TEST_ASSERT_TRUE(contiene("$ "));
    TEST_ASSERT_TRUE(contiene("--------"));
    g_unicode = 1;
    mono_guion(dia_cinco, "\n");
    TEST_ASSERT_TRUE(contiene("⚽ "));
    TEST_ASSERT_TRUE(contiene("💰 "));
    TEST_ASSERT_TRUE(contiene("────"));
    TEST_ASSERT_FALSE(contiene(get_text("calendario_sin_eventos")));
}

static void test_si_la_base_no_responde_no_hay_eventos(void)
{
    partido("2025-03-05 18:30");
    movimiento("2025-03-05", 0);
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(0, mostrar_eventos_partidos("2025-03-05"));
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(0, mostrar_eventos_finanzas("2025-03-05"));
}

static int g_mes;
static int g_anio;

static void ver_dia(void)
{
    ver_eventos_mes_actual(2, 2025);
}

static void test_solo_se_abren_dias_del_mes(void)
{
    mono_guion(ver_dia, "0\n\n");
    TEST_ASSERT_TRUE(contiene(get_text("calendario_dia_invalido")));
    mono_guion(ver_dia, "29\n\n");
    TEST_ASSERT_TRUE(contiene(get_text("calendario_dia_invalido")));
    mono_guion(ver_dia, "28\n\n");
    TEST_ASSERT_TRUE(contiene("28/02/2025"));
    mono_guion(ver_dia, "1\n\n");
    TEST_ASSERT_TRUE(contiene("01/02/2025"));
}

static void test_sin_reloj_no_se_cambia_de_mes_ni_se_abre_el_menu(void)
{
    g_mes = 7;
    g_anio = 1999;
    g_falla = "localtime_s";
    volver_a_hoy(&g_mes, &g_anio);
    TEST_ASSERT_EQUAL_INT(7, g_mes);
    TEST_ASSERT_EQUAL_INT(1999, g_anio);
    mono_guion(menu_calendario, "0\n");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
}

int main(void)
{
    if (!entorno_abrir("interno_calendario"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_febrero_en_anios_bisiestos);
    RUN_TEST(test_un_prefijo_vacio_no_toca_memoria_ajena);
    RUN_TEST(test_solo_cuentan_los_dias_del_1_al_31);
    RUN_TEST(test_el_mes_se_dibuja_con_o_sin_unicode);
    RUN_TEST(test_los_eventos_del_dia_muestran_partidos_e_importes);
    RUN_TEST(test_si_la_base_no_responde_no_hay_eventos);
    RUN_TEST(test_solo_se_abren_dias_del_mes);
    RUN_TEST(test_sin_reloj_no_se_cambia_de_mes_ni_se_abre_el_menu);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
