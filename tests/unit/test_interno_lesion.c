/* lesion.c por dentro: estados raros, entrada cortada, nombre del jugador y cambios que no se guardan. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>

/* La entrada cerrada justo despues de la ultima respuesta. */
static int g_cortada;

static int falso_feof(FILE *f)
{
    return g_cortada ? 1 : feof(f);
}

#undef feof // NOSONAR: en algunos compiladores es una macro
#define feof falso_feof
#include "../../lesion.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef feof

static int g_res;
static const char *g_estado;

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
    g_cortada = 0;
    current_lesion_id = 1;
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(3, 1, '2026-01-01 10:00', 0, 0, 1)");
}

void tearDown(void)
{
    mock_base_fallar_sql(NULL);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void una_lesion(void)
{
    entorno_sql("INSERT INTO lesion(id, jugador, tipo, descripcion, fecha, camiseta_id, estado) "
                "VALUES(1, 'Ana', 'Esguince', 'Tobillo', '2026-01-02 09:00', 1, 'ACTIVA')");
}

static const char *lesion(const char *columna)
{
    char sql[120];
    snprintf(sql, sizeof(sql), "SELECT IFNULL(%s, 'nulo') FROM lesion WHERE id = 1", columna);
    return entorno_texto(sql);
}

static void test_un_estado_vacio_se_lee_como_activa(void)
{
    TEST_ASSERT_EQUAL_STRING("Activa", texto_estado_lesion(NULL));
    TEST_ASSERT_EQUAL_STRING("Activa", texto_estado_lesion(""));
    TEST_ASSERT_EQUAL_STRING("Mejorando", texto_estado_lesion("MEJORANDO"));
    TEST_ASSERT_EQUAL_STRING("RARO", texto_estado_lesion("RARO"));
    TEST_ASSERT_NULL(estado_por_opcion(0));
    TEST_ASSERT_NULL(estado_por_opcion(6));
    TEST_ASSERT_EQUAL_INT(ESTILO_ERROR, estilo_de_lesion(NULL));
    TEST_ASSERT_EQUAL_INT(ESTILO_ERROR, estilo_de_lesion("ACTIVA"));
    TEST_ASSERT_EQUAL_INT(ESTILO_ERROR, estilo_de_lesion("RECAIDA"));
    TEST_ASSERT_EQUAL_INT(ESTILO_EXITO, estilo_de_lesion("RECUPERADO"));
    TEST_ASSERT_EQUAL_INT(ESTILO_AVISO, estilo_de_lesion("MEJORANDO"));
}

static void columna(void)
{
    sqlite3_stmt *stmt = NULL;
    char a[16];
    char b[16];
    char c[16];
    if (preparar_stmt("SELECT NULL, '', 'algo'", &stmt) && sqlite3_step(stmt) == SQLITE_ROW)
    {
        copiar_columna(stmt, 0, a, sizeof(a), "nada");
        copiar_columna(stmt, 1, b, sizeof(b), "nada");
        copiar_columna(stmt, 2, c, sizeof(c), "nada");
        g_res = !strcmp(a, "nada") && !strcmp(b, "nada") && !strcmp(c, "algo");
    }
    sqlite3_finalize(stmt);
}

static void test_una_columna_sin_dato_usa_el_texto_por_defecto(void)
{
    g_res = 0;
    mono_guion(columna, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
}

static void update_int(void)
{
    g_res = ejecutar_update_int("UPDATE lesion SET camiseta_id=? WHERE id=?", 1, current_lesion_id);
}

static void test_un_cambio_que_no_se_guarda_se_informa(void)
{
    una_lesion();
    current_lesion_id = 9;
    mono_guion(update_int, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No se pudo guardar el cambio: la lesion no existe"));
    current_lesion_id = 1;
    entorno_sql("CREATE TEMP TRIGGER no BEFORE UPDATE ON lesion "
                "BEGIN SELECT RAISE(ABORT, 'prohibido'); END");
    mono_guion(update_int, "\n");
    entorno_sql("DROP TRIGGER no");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No se pudo guardar el cambio: prohibido"));
    mock_base_fallar_sql("UPDATE lesion");
    mono_guion(update_int, "\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No se pudo guardar el cambio:"));
    mono_guion(update_int, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
}

static void estado_obligatorio(void)
{
    g_estado = solicitar_estado_lesion("> ", 0);
}

static void test_cero_o_menos_uno_escritos_no_cortan_el_alta(void)
{
    mono_guion(estado_obligatorio, "0\n-1\n2\n");
    TEST_ASSERT_EQUAL_STRING("EN TRATAMIENTO", g_estado);
    mono_guion(estado_obligatorio, "");
    TEST_ASSERT_NULL(g_estado);
}

/* Los listados de camisetas y partidos se cierran con 0. */
#define ALTA "Desgarro\nGemelo\n0\n1\n"

static void comprobar_alta(const char *jugador, const char *partido)
{
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM lesion"));
    TEST_ASSERT_EQUAL_STRING(jugador, lesion("jugador"));
    TEST_ASSERT_EQUAL_STRING(partido, lesion("partido_id"));
}

static void test_alta_con_el_nombre_del_usuario(void)
{
    TEST_ASSERT_EQUAL_INT(1, set_user_name("Ana"));
    mono_guion(crear_lesion, ALTA "S\n0\n3\n1\n\n");
    comprobar_alta("Ana", "3");
}

static void test_alta_sin_usuario(void)
{
    entorno_sql("DELETE FROM usuario");
    mono_guion(crear_lesion, ALTA "n\n1\n\n");
    comprobar_alta("Usuario Desconocido", "nulo");
}

static void test_si_no_se_prepara_el_alta_no_guarda_nada(void)
{
    mock_base_fallar_sql("INSERT INTO lesion");
    TEST_ASSERT_EQUAL_INT(1, set_user_name("Ana"));
    mono_guion(crear_lesion, ALTA "n\n1\n");
    entorno_sql("DELETE FROM usuario");
    mono_guion(crear_lesion, ALTA "n\n1\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM lesion"));
    TEST_ASSERT_FALSE(contiene("Creada"));
}

static void test_si_la_entrada_se_corta_no_se_crea(void)
{
    g_cortada = 1;
    mono_guion(crear_lesion, ALTA "n\n1\n");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM lesion"));
    TEST_ASSERT_FALSE(contiene("Creada"));
    g_cortada = 0;
    mono_guion(crear_lesion, ALTA "n\n");
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM lesion"));
}

static void test_asociar_y_quitar_un_partido(void)
{
    una_lesion();
    mono_guion(modificar_partido_lesion, "s\n0\n3\n\n");
    TEST_ASSERT_EQUAL_STRING("3", lesion("partido_id"));
    TEST_ASSERT_TRUE(contiene("Asociada a partido ID: 3"));
    mock_base_fallar_sql("UPDATE lesion SET partido_id");
    mono_guion(modificar_partido_lesion, "n\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_STRING("3", lesion("partido_id"));
    TEST_ASSERT_TRUE(contiene("No se pudo guardar el cambio"));
    mono_guion(modificar_partido_lesion, "0\n");
    TEST_ASSERT_EQUAL_STRING("3", lesion("partido_id"));
    mono_guion(modificar_partido_lesion, "");
    TEST_ASSERT_EQUAL_STRING("3", lesion("partido_id"));
    mono_guion(modificar_partido_lesion, "n\n\n");
    TEST_ASSERT_EQUAL_STRING("nulo", lesion("partido_id"));
    /* Sin partido asociado, Enter no asocia ninguno. */
    mono_guion(modificar_partido_lesion, "\n\n");
    TEST_ASSERT_EQUAL_STRING("nulo", lesion("partido_id"));
    mono_guion(modificar_partido_lesion, "S\n0\n3\n\n");
    TEST_ASSERT_EQUAL_STRING("3", lesion("partido_id"));
}

static void test_si_no_se_prepara_modificar_todo_no_cambia_nada(void)
{
    una_lesion();
    mock_base_fallar_sql("UPDATE lesion SET tipo");
    mono_guion(modificar_todo_lesion, "Otro\nRodilla\n03/02/2026 10:00\n1\n2\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE(contiene("No se pudo guardar el cambio"));
    TEST_ASSERT_EQUAL_STRING("Esguince", lesion("tipo"));
    mono_guion(modificar_todo_lesion, "Otro\nRodilla\n03/02/2026 10:00\n1\n2\n\n");
    TEST_ASSERT_EQUAL_STRING("Otro", lesion("tipo"));
    TEST_ASSERT_EQUAL_STRING("EN TRATAMIENTO", lesion("estado"));
}

static void test_cero_al_elegir_la_lesion_a_actualizar(void)
{
    una_lesion();
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(actualizar_estados_lesiones, "s\n0\n0\n"));
    TEST_ASSERT_FALSE(contiene("Estados disponibles"));
    TEST_ASSERT_FALSE(contiene("no existe"));
    TEST_ASSERT_EQUAL_STRING("ACTIVA", lesion("estado"));
}

/* Solo S y N cambian algo: Enter borraba la asociacion. */
static void test_una_respuesta_que_no_es_si_ni_no_deja_el_partido(void)
{
    static const char *const respuestas[] = {"\n\n", "x\n\n", "0\n"};
    una_lesion();
    current_lesion_id = 1;
    entorno_sql("UPDATE lesion SET partido_id = 1");
    for (int i = 0; i < 3; i++)
    {
        mono_guion(modificar_partido_lesion, respuestas[i]);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("1", lesion("partido_id"), respuestas[i]);
        TEST_ASSERT_FALSE(contiene("Eliminada"));
    }
    mono_guion(modificar_partido_lesion, "n\n\n");
    TEST_ASSERT_EQUAL_STRING("nulo", lesion("partido_id"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_lesion"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_un_estado_vacio_se_lee_como_activa);
    RUN_TEST(test_una_columna_sin_dato_usa_el_texto_por_defecto);
    RUN_TEST(test_un_cambio_que_no_se_guarda_se_informa);
    RUN_TEST(test_cero_o_menos_uno_escritos_no_cortan_el_alta);
    RUN_TEST(test_alta_con_el_nombre_del_usuario);
    RUN_TEST(test_alta_sin_usuario);
    RUN_TEST(test_si_no_se_prepara_el_alta_no_guarda_nada);
    RUN_TEST(test_si_la_entrada_se_corta_no_se_crea);
    RUN_TEST(test_asociar_y_quitar_un_partido);
    RUN_TEST(test_si_no_se_prepara_modificar_todo_no_cambia_nada);
    RUN_TEST(test_cero_al_elegir_la_lesion_a_actualizar);
    RUN_TEST(test_una_respuesta_que_no_es_si_ni_no_deja_el_partido);
    entorno_cerrar();
    return UNITY_END();
}
