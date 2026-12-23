/*
 * partido_tags.c: favoritos y etiquetas (tags) de partidos.
 * Cubre: marcar/desmarcar favorito, listado de solo favoritos, alta y baja de
 * etiquetas por partido, listado de etiquetas de un partido, listado filtrado
 * por etiqueta y de todos los partidos con tags, etiquetas vacias, duplicados,
 * cancelaciones, ids inexistentes y opciones invalidas.
 * Verifica lo observable en partido_meta, partido_tag y la salida de consola.
 *
 * SOSPECHA: partido_agregar_tag: con INSERT OR IGNORE devuelve 1 aunque la
 *   etiqueta ya exista (sqlite3_step da SQLITE_DONE), asi que nunca informa el
 *   duplicado como error.
 * SOSPECHA: partido_quitar_tag: devuelve 1 aunque no haya borrado ninguna fila
 *   (sqlite3_step da SQLITE_DONE con 0 cambios), asi que nunca avisa
 *   "Etiqueta no encontrada.".
 * SOSPECHA: partido_prompt_tag_input: una etiqueta ingresada como "  Final  "
 *   no queda guardada exactamente como "Final" (la fila conserva espacios), asi
 *   que luego no coincide al filtrar o quitar por "Final". No se prueba el
 *   recorte exacto con espacios alrededor.
 */

#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "partido_internal.h"
#include <string.h>

static void sembrar_un_partido(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Roja')");
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha Uno')");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES (1, 1, '2024-03-15 18:00', 2, 1, 1)");
}

static void sembrar_dos_partidos(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Roja')");
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha Uno')");
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (2, 'Cancha Dos')");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES (1, 1, '2024-03-15 18:00', 2, 1, 1)");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES (2, 2, '2024-03-20 20:00', 0, 0, 1)");
}

static void crear_tabla_tags(void)
{
    entorno_sql("CREATE TABLE IF NOT EXISTS partido_tag (id INTEGER PRIMARY KEY AUTOINCREMENT, "
                "partido_id INTEGER NOT NULL, tag TEXT NOT NULL, UNIQUE(partido_id, tag))");
}

static void debe_contener(const char *texto)
{
    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_NOT_NULL(strstr(salida, texto));
}

static void no_debe_contener(const char *texto)
{
    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(salida);
    TEST_ASSERT_NULL(strstr(salida, texto));
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

static void test_favorito_marcar_desmarcar(void)
{
    sembrar_dos_partidos();

    mono_guion(menu_marcar_favorito_partido, "1\n1\n\n0\n");

    TEST_ASSERT_EQUAL_INT64(1, entorno_entero(
                                "SELECT favorito FROM partido_meta WHERE partido_id = 1"));
    TEST_ASSERT_EQUAL_INT64(1, entorno_entero("SELECT COUNT(*) FROM partido_meta"));
    debe_contener("Partido marcado como favorito.");
    debe_contener("1 | Cancha Uno");

    /* Segundo toque sobre el mismo partido: vuelve a 0 y la fila sigue siendo una. */
    mono_guion(menu_marcar_favorito_partido, "1\n1\n\n0\n");

    TEST_ASSERT_EQUAL_INT64(0, entorno_entero(
                                "SELECT favorito FROM partido_meta WHERE partido_id = 1"));
    TEST_ASSERT_EQUAL_INT64(1, entorno_entero("SELECT COUNT(*) FROM partido_meta"));
    debe_contener("Partido desmarcado como favorito.");
}

static void test_favorito_lista_solo_favoritos(void)
{
    sembrar_dos_partidos();
    entorno_sql("INSERT INTO partido_meta (partido_id, favorito) VALUES (1, 1)");
    entorno_sql("INSERT INTO partido_meta (partido_id, favorito) VALUES (2, 0)");

    mono_guion(menu_marcar_favorito_partido, "2\n\n0\n");

    debe_contener("--- Partidos favoritos ---");
    debe_contener("1 | Cancha Uno");
    no_debe_contener("Cancha Dos");
}

static void test_favorito_lista_vacia(void)
{
    mono_guion(menu_marcar_favorito_partido, "2\n\n0\n");

    debe_contener("--- Partidos favoritos ---");
    debe_contener("No hay partidos favoritos.");
}

static void test_favorito_cancelar_y_id_inexistente(void)
{
    sembrar_dos_partidos();

    /* 1: opcion, 0: cancela sin pausa, 1: opcion, 99: id inexistente + pausa, 0: salir. */
    mono_guion(menu_marcar_favorito_partido, "1\n0\n1\n99\n\n0\n");

    debe_contener("Partido no encontrado.");
    TEST_ASSERT_EQUAL_INT64(0, entorno_entero("SELECT COUNT(*) FROM partido_meta"));
}

static void test_tags_agregar_y_listar(void)
{
    sembrar_un_partido();

    /* menu 1, id 1, agregar "Final", agregar "Amistoso", volver, salir. */
    mono_guion(menu_gestion_tags_partido, "1\n1\n1\nFinal\n\n1\nAmistoso\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT64(2, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1"));
    TEST_ASSERT_EQUAL_INT64(1, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1 AND tag = 'Final'"));
    TEST_ASSERT_EQUAL_INT64(1, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1 AND tag = 'Amistoso'"));
    debe_contener("Etiqueta añadida.");
    debe_contener("Partido ID: 1");
    debe_contener("Etiquetas: Amistoso, Final");
}

static void test_tags_duplicada_no_inserta(void)
{
    sembrar_un_partido();

    /* Agrega "Final" dos veces: solo debe quedar una fila. */
    mono_guion(menu_gestion_tags_partido, "1\n1\n1\nFinal\n\n1\nFinal\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT64(1, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1"));
    TEST_ASSERT_EQUAL_INT64(1, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1 AND tag = 'Final'"));
}

static void test_tags_vacia_y_con_espacios(void)
{
    sembrar_un_partido();

    /* 1) Solo espacios: se rechaza y no deja filas. */
    mono_guion(menu_gestion_tags_partido, "1\n1\n1\n   \n\n0\n0\n");

    debe_contener("Etiqueta vacia.");
    TEST_ASSERT_EQUAL_INT64(0, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1"));

    /* 2) Con espacios alrededor: se guarda una sola fila que contiene "Final". */
    mono_guion(menu_gestion_tags_partido, "1\n1\n1\n  Final  \n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT64(1, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1"));
    const char *guardada = entorno_texto("SELECT tag FROM partido_tag WHERE partido_id = 1");
    TEST_ASSERT_NOT_NULL(strstr(guardada, "Final"));

    /* 3) Sin espacios: el texto guardado es exactamente "Final". */
    entorno_sql("DELETE FROM partido_tag");
    mono_guion(menu_gestion_tags_partido, "1\n1\n1\nFinal\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT64(1, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1 AND tag = 'Final'"));
}

static void test_tags_quitar_existente_y_vacia(void)
{
    sembrar_un_partido();
    crear_tabla_tags();
    entorno_sql("INSERT INTO partido_tag (partido_id, tag) VALUES (1, 'Final')");
    entorno_sql("INSERT INTO partido_tag (partido_id, tag) VALUES (1, 'Amistoso')");

    /* Quita "Final"; luego intenta quitar con etiqueta vacia. */
    mono_guion(menu_gestion_tags_partido, "1\n1\n2\nFinal\n\n2\n\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT64(0, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1 AND tag = 'Final'"));
    TEST_ASSERT_EQUAL_INT64(1, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1 AND tag = 'Amistoso'"));
    TEST_ASSERT_EQUAL_INT64(1, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1"));
    debe_contener("Etiqueta eliminada.");
    debe_contener("Etiqueta vacía.");
}

static void test_tags_listar_por_etiqueta_y_todas(void)
{
    sembrar_dos_partidos();
    crear_tabla_tags();
    entorno_sql("INSERT INTO partido_tag (partido_id, tag) VALUES (1, 'Final')");
    entorno_sql("INSERT INTO partido_tag (partido_id, tag) VALUES (1, 'Amistoso')");
    entorno_sql("INSERT INTO partido_tag (partido_id, tag) VALUES (2, 'Amistoso')");

    /* Filtra por "Final": solo el partido 1. */
    mono_guion(menu_gestion_tags_partido, "2\nFinal\n\n0\n");

    debe_contener("1 | Cancha Uno");
    no_debe_contener("Cancha Dos");

    /* Deja vacia la etiqueta: lista todos los partidos que tienen tags. */
    mono_guion(menu_gestion_tags_partido, "2\n\n\n0\n");

    debe_contener("1 | Cancha Uno");
    debe_contener("2 | Cancha Dos");
    debe_contener("Final");
    debe_contener("Amistoso");
}

static void test_tags_listar_sin_resultados(void)
{
    sembrar_dos_partidos();

    /* Primero filtro por una etiqueta inexistente, despues listado general sin tags. */
    mono_guion(menu_gestion_tags_partido, "2\nFinal\n\n2\n\n\n0\n");

    debe_contener("No hay partidos con la etiqueta 'Final'.");
    debe_contener("No hay partidos con etiquetas.");
    TEST_ASSERT_EQUAL_INT64(0, entorno_entero("SELECT COUNT(*) FROM partido_tag"));
}

static void test_tags_aisladas_por_partido(void)
{
    sembrar_dos_partidos();
    crear_tabla_tags();
    entorno_sql("INSERT INTO partido_tag (partido_id, tag) VALUES (1, 'Final')");

    /* Entra a las etiquetas del partido 2: no debe ver las del 1. */
    mono_guion(menu_gestion_tags_partido, "1\n2\n0\n0\n");

    debe_contener("Partido ID: 2");
    debe_contener("Etiquetas:");
    no_debe_contener("Final");
    TEST_ASSERT_EQUAL_INT64(0, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 2"));
    TEST_ASSERT_EQUAL_INT64(1, entorno_entero(
                                "SELECT COUNT(*) FROM partido_tag WHERE partido_id = 1"));
}

static void test_gestion_cancelar_e_id_inexistente(void)
{
    sembrar_dos_partidos();

    /* Cancela con 0 y luego pide un id que no existe (pausa) antes de salir. */
    mono_guion(menu_gestion_tags_partido, "1\n0\n1\n42\n\n0\n");

    debe_contener("--- Partidos disponibles ---");
    debe_contener("Partido no encontrado.");
    no_debe_contener("Partido ID:");
}

static void test_gestion_sin_partidos(void)
{
    /* Sin partidos: cancelar el pedido de id no crea ni toca etiquetas. */
    mono_guion(menu_gestion_tags_partido, "1\n0\n0\n");

    debe_contener("No hay partidos registrados.");
    no_debe_contener("Partido ID:");
}

static void test_opciones_invalidas(void)
{
    sembrar_un_partido();

    mono_guion(menu_marcar_favorito_partido, "9\n\n0\n");
    debe_contener("Opcion no reconocida.");
    TEST_ASSERT_EQUAL_INT64(0, entorno_entero("SELECT COUNT(*) FROM partido_meta"));

    mono_guion(menu_gestion_tags_partido, "9\n\n0\n");
    debe_contener("Opcion invalida.");

    /* Opcion invalida dentro del submenu de etiquetas del partido. */
    mono_guion(menu_gestion_tags_partido, "1\n1\n9\n\n0\n0\n");
    debe_contener("Partido ID: 1");
    debe_contener("Opcion invalida.");
    TEST_ASSERT_EQUAL_INT64(0, entorno_entero("SELECT COUNT(*) FROM partido_tag"));
}

int main(void)
{
    if (!entorno_abrir("partido_tags_flujos"))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_favorito_marcar_desmarcar);
    RUN_TEST(test_favorito_lista_solo_favoritos);
    RUN_TEST(test_favorito_lista_vacia);
    RUN_TEST(test_favorito_cancelar_y_id_inexistente);
    RUN_TEST(test_tags_agregar_y_listar);
    RUN_TEST(test_tags_duplicada_no_inserta);
    RUN_TEST(test_tags_vacia_y_con_espacios);
    RUN_TEST(test_tags_quitar_existente_y_vacia);
    RUN_TEST(test_tags_listar_por_etiqueta_y_todas);
    RUN_TEST(test_tags_listar_sin_resultados);
    RUN_TEST(test_tags_aisladas_por_partido);
    RUN_TEST(test_gestion_cancelar_e_id_inexistente);
    RUN_TEST(test_gestion_sin_partidos);
    RUN_TEST(test_opciones_invalidas);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
