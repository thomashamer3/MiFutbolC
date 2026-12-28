/* progresion.c por dentro: registrar, ver con su tope de semanas y listar con datos que faltan. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"

#include "../../progresion.c" // NOSONAR: es la forma de llegar a sus funciones static

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    entorno_sql("INSERT INTO equipo(id, nombre, tipo, tipo_futbol, num_jugadores) "
                "VALUES(1, 'E', 0, 0, 1);"
                "INSERT INTO jugador(id, equipo_id, nombre, numero, posicion, es_capitan) "
                "VALUES(1, 1, 'Beto', 9, 0, 0);"
                "INSERT INTO entrenamiento_plan(id, nombre, descripcion) VALUES(1, 'Fuerza', 'x')");
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_registrar_guarda_cada_atributo(void)
{
    mono_guion(registrar_progresion, "1\n1\n2\n10\n20\n30\n40\n50\n");
    TEST_ASSERT_TRUE(contiene("Progresion registrada."));
    TEST_ASSERT_EQUAL_STRING("1,1,2,10,20,30,40,50",
                             entorno_texto("SELECT jugador_id||','||plan_id||','||semana||','||"
                                           "ataque||','||defensa||','||resistencia||','||"
                                           "velocidad||','||tecnica FROM progresion_jugador"));
}

static void semanas(int cantidad)
{
    char sql[300];
    snprintf(sql, sizeof(sql),
             "WITH RECURSIVE s(n) AS (SELECT 1 UNION ALL SELECT n + 1 FROM s WHERE n < %d) "
             "INSERT INTO progresion_jugador(jugador_id, semana, ataque, defensa, resistencia, "
             "velocidad, tecnica) SELECT 1, n, 10, 20, 30, 40, 50 FROM s",
             cantidad);
    entorno_sql(sql);
}

static void test_ver_una_semana_sin_evolucion(void)
{
    semanas(1);
    mono_guion(ver_progresion_jugador, "1\n\n");
    TEST_ASSERT_TRUE(contiene("Semana 1:"));
    TEST_ASSERT_TRUE(contiene("Ataque: 10  Defensa: 20  Resistencia: 30  Velocidad: 40  Tecnica: 50"));
    TEST_ASSERT_TRUE(contiene("Promedio por atributo:"));
    TEST_ASSERT_FALSE(contiene("Evolucion Ataque"));
}

static void test_ver_dos_semanas_dibuja_la_evolucion(void)
{
    semanas(2);
    mono_guion(ver_progresion_jugador, "1\n\n");
    TEST_ASSERT_TRUE(contiene("Semana 2:"));
    TEST_ASSERT_TRUE(contiene("--- Evolucion Ataque ---"));
}

static void test_solo_se_muestran_256_semanas(void)
{
    semanas(257);
    mono_guion(ver_progresion_jugador, "1\n\n");
    TEST_ASSERT_TRUE(contiene("Semana 256:"));
    TEST_ASSERT_FALSE(contiene("Semana 257:"));
}

static void test_listar_muestra_lo_que_falta_con_un_signo(void)
{
    semanas(1);
    mono_guion(listar_progresiones, "\n");
    TEST_ASSERT_TRUE(contiene("Jugador: Beto | Plan: ? | Semana: 1 | Ataque: 10"));
    /* Una base vieja puede tener el progreso de un jugador que ya no esta. */
    entorno_sql("PRAGMA foreign_keys = OFF;"
                "UPDATE progresion_jugador SET jugador_id = 99, plan_id = 1;"
                "PRAGMA foreign_keys = ON");
    mono_guion(listar_progresiones, "\n");
    TEST_ASSERT_TRUE(contiene("Jugador: ? | Plan: Fuerza"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_progresion"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_registrar_guarda_cada_atributo);
    RUN_TEST(test_ver_una_semana_sin_evolucion);
    RUN_TEST(test_ver_dos_semanas_dibuja_la_evolucion);
    RUN_TEST(test_solo_se_muestran_256_semanas);
    RUN_TEST(test_listar_muestra_lo_que_falta_con_un_signo);
    entorno_cerrar();
    return UNITY_END();
}
