/* ranking_amigos.c por dentro: datos vacios, cambios que la base rechaza y limites del ranking. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "../../ranking_amigos.c" // NOSONAR: es la forma de llegar a sus funciones static

static int g_res;
static int g_campo;

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static void amigo(int id, const char *nombre, const char *posicion, int goles, int partidos)
{
    char sql[300];
    snprintf(sql, sizeof(sql),
             "INSERT INTO amigo(id, nombre, posicion, goles_total, asistencias_total, "
             "partidos_total, mejor_rendimiento, notas) VALUES(%d, '%s', '%s', %d, 0, %d, 0, 'n')",
             id, nombre, posicion, goles, partidos);
    entorno_sql(sql);
}

static void partido_sin_goles(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(1, 1, '2026-01-02 10:00', 0, 2, 1)");
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_listar_marca_la_posicion_vacia(void)
{
    amigo(1, "Ana", "", 1, 1);
    amigo(2, "Beto", "Arco", 1, 1);
    mono_guion(listar_amigos_simple, "");
    TEST_ASSERT_TRUE(contiene(" 1 - Ana                  -"));
    TEST_ASSERT_TRUE(contiene(" 2 - Beto                 Arco"));
    mono_guion(listar_amigos, "\n");
    TEST_ASSERT_TRUE(contiene("1    Ana                  -               1"));
    TEST_ASSERT_TRUE(contiene("2    Beto                 Arco            1"));
}

static void test_listar_un_amigo_sin_nombre_de_una_base_vieja(void)
{
    entorno_sql("CREATE TEMP TABLE amigo(id INTEGER, nombre TEXT, posicion TEXT, "
                "goles_total INTEGER, asistencias_total INTEGER, partidos_total INTEGER);"
                "INSERT INTO amigo(id) VALUES(3)");
    mono_guion(listar_amigos_simple, "");
    TEST_ASSERT_TRUE(contiene(" 3 - (sin nombre)"));
    mono_guion(listar_amigos, "\n");
    TEST_ASSERT_TRUE(contiene("3    -                    -"));
}

static void cambiar_texto(void)
{
    g_res = modificar_amigo_string(1, "Ana", g_campo);
}

static void test_un_nombre_vacio_o_un_campo_que_no_es_texto_no_cambian_nada(void)
{
    amigo(1, "Ana", "Arco", 1, 1);
    g_campo = 1;
    g_res = 9;
    mono_guion(cambiar_texto, "   \n\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("El nombre no puede estar vacio."));
    g_campo = 3;
    g_res = 9;
    mono_guion(cambiar_texto, "x\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    TEST_ASSERT_EQUAL_STRING("Ana|Arco", entorno_texto("SELECT nombre||'|'||posicion FROM amigo"));
    /* La posicion si puede quedar vacia. */
    g_campo = 2;
    mono_guion(cambiar_texto, "\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("", entorno_texto("SELECT posicion FROM amigo"));
}

static void test_cambiar_las_notas(void)
{
    amigo(1, "Ana", "Arco", 1, 1);
    mono_guion(modificar_amigo, "1\n7\nzurda\n\n");
    TEST_ASSERT_TRUE(contiene("Modificado"));
    TEST_ASSERT_EQUAL_STRING("zurda", entorno_texto("SELECT notas FROM amigo"));
}

static void notas(void)
{
    g_res = modificar_amigo_numerico(1, "Ana", 7);
}

static void test_las_notas_que_no_se_pueden_guardar(void)
{
    amigo(1, "Ana", "Arco", 1, 1);
    mock_base_fallar_sql("UPDATE amigo");
    g_res = 9;
    mono_guion(notas, "zurda\n\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("Error al modificar el amigo."));
    mock_base_fallar_sql(NULL);
    entorno_sql("CREATE TEMP TRIGGER no_cambiar BEFORE UPDATE ON amigo "
                "BEGIN SELECT RAISE(ABORT, 'no'); END");
    g_res = 9;
    mono_guion(notas, "zurda\n\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("Error al modificar el amigo."));
    TEST_ASSERT_FALSE(contiene("Modificado"));
    TEST_ASSERT_EQUAL_STRING("n", entorno_texto("SELECT notas FROM amigo"));
}

static void numero_desconocido(void)
{
    g_res = amigo_actualizar_numerico(1, "Ana", 8);
}

static void test_un_campo_numerico_que_no_existe(void)
{
    amigo(1, "Ana", "Arco", 4, 1);
    g_res = 9;
    mono_guion(numero_desconocido, "5\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    TEST_ASSERT_EQUAL_INT(4, entorno_entero("SELECT goles_total FROM amigo"));
}

static void test_un_numero_de_campo_fuera_del_menu_no_pregunta_mas(void)
{
    amigo(1, "Ana", "Arco", 4, 1);
    const char *guiones[] = {"1\n8\nx\n", "1\n0\nx\n"};
    for (int i = 0; i < 2; i++)
    {
        mono_guion(modificar_amigo, guiones[i]);
        TEST_ASSERT_TRUE(contiene("7) Notas"));
        TEST_ASSERT_FALSE(contiene("Nuevo"));
        TEST_ASSERT_FALSE(contiene("Nuevas"));
    }
}

static void test_no_se_cargan_mas_amigos_que_los_que_entran(void)
{
    amigo(1, "Ana", "Arco", 1, 1);
    amigo(2, "Beto", "Ala", 9, 1);
    AmigoTemp lista[2];
    memset(lista, 0, sizeof(lista));
    int total = -1;
    cargar_amigos(lista, &total, 1);
    TEST_ASSERT_EQUAL_INT(1, total);
    TEST_ASSERT_EQUAL_STRING("Beto", lista[0].nombre);
    TEST_ASSERT_EQUAL_STRING("", lista[1].nombre);
}

static void test_con_partidos_sin_goles_el_usuario_aparece_en_el_ranking(void)
{
    amigo(1, "Ana", "Arco", 0, 0);
    partido_sin_goles();
    mono_guion(mostrar_ranking, "\n");
    TEST_ASSERT_TRUE(contiene("Yo (usuario local)"));
    TEST_ASSERT_TRUE(contiene("Ana"));
}

static void test_comparar_con_un_amigo_sin_partidos_ni_posicion(void)
{
    amigo(1, "Ana", "", 3, 0);
    mono_guion(comparar_con_amigo, "1\n\n");
    TEST_ASSERT_TRUE(contiene("Posicion del amigo: No registrada"));
    TEST_ASSERT_TRUE(contiene("Rendimiento promedio   0.0             0.0"));
}

/* Con partidos pero sin goles decia que no habia partidos. */
static void test_sin_amigos_ni_goles_el_usuario_aparece_igual(void)
{
    mono_guion(mostrar_ranking, "\n");
    TEST_ASSERT_TRUE(contiene("amigos ni partidos para rankear"));
    partido_sin_goles();
    mono_guion(mostrar_ranking, "\n");
    TEST_ASSERT_TRUE(contiene("Yo (usuario local)"));
    TEST_ASSERT_FALSE(contiene("para rankear"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_ranking_amigos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_listar_marca_la_posicion_vacia);
    RUN_TEST(test_listar_un_amigo_sin_nombre_de_una_base_vieja);
    RUN_TEST(test_un_nombre_vacio_o_un_campo_que_no_es_texto_no_cambian_nada);
    RUN_TEST(test_cambiar_las_notas);
    RUN_TEST(test_las_notas_que_no_se_pueden_guardar);
    RUN_TEST(test_un_campo_numerico_que_no_existe);
    RUN_TEST(test_un_numero_de_campo_fuera_del_menu_no_pregunta_mas);
    RUN_TEST(test_no_se_cargan_mas_amigos_que_los_que_entran);
    RUN_TEST(test_con_partidos_sin_goles_el_usuario_aparece_en_el_ranking);
    RUN_TEST(test_comparar_con_un_amigo_sin_partidos_ni_posicion);
    RUN_TEST(test_sin_amigos_ni_goles_el_usuario_aparece_igual);
    entorno_cerrar();
    return UNITY_END();
}
