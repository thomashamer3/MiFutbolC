/*
 * import.c - Pruebas de importacion desde JSON, sincronizacion de partidos
 * pendientes, marcador de auto-sync e importacion completa ("todo") via menu.
 * Cubre: importar_camisetas_json, importar_partidos_json,
 * importar_partidos_desde_ruta, sincronizacion_automatica_activa,
 * alternar_sincronizacion_automatica, sincronizar_partidos_pendientes,
 * importar_estadisticas_json y menu_importar (opcion 5, importar todo JSON).
 *
 * SOSPECHA: insertar_lesion: inserta en la tabla lesion sin la columna
 * camiseta_id, que el esquema declara NOT NULL y sin default, por lo que
 * toda importacion de lesiones falla y ademas informa "ya existe".
 */

#include "import.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void ruta_import(const char *nombre, char *buf, size_t tam)
{
    snprintf(buf, tam, "%s/%s", get_import_dir(), nombre);
}

static void escribir_import(const char *nombre, const char *contenido)
{
    char ruta[1024];
    ruta_import(nombre, ruta, sizeof(ruta));
    entorno_escribir(ruta, contenido, strlen(contenido));
}

static void borrar_import(const char *nombre)
{
    char ruta[1024];
    ruta_import(nombre, ruta, sizeof(ruta));
    remove(ruta);
}

/* Consulta un entero de un partido a partir del nombre de la cancha. */
static int partido_int(const char *cancha, const char *columna)
{
    char sql[300];
    snprintf(sql, sizeof(sql),
             "SELECT %s FROM partido WHERE cancha_id = (SELECT id FROM cancha WHERE nombre = '%s')",
             columna, cancha);
    return (int)entorno_entero(sql);
}

/* Consulta un texto de un partido a partir del nombre de la cancha. */
static const char *partido_txt(const char *cancha, const char *columna)
{
    char sql[300];
    snprintf(sql, sizeof(sql),
             "SELECT %s FROM partido WHERE cancha_id = (SELECT id FROM cancha WHERE nombre = '%s')",
             columna, cancha);
    return entorno_texto(sql);
}

/* ===================== JSON: CAMISETAS ===================== */

static void test_camisetas_json_importa_validas_y_omite_invalidas(void)
{
    escribir_import("camisetas.json",
                    "["
                    "{\"id\":1,\"nombre\":\"Azul\"},"
                    "{\"id\":2,\"nombre\":\"Roja\"},"
                    "{\"id\":1,\"nombre\":\"Repetida\"},"
                    "{\"id\":\"tres\",\"nombre\":\"Mala\"},"
                    "{\"id\":4}"
                    "]");

    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(importar_camisetas_json, ""));

    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM camiseta"));
    TEST_ASSERT_EQUAL_STRING("Azul", entorno_texto("SELECT nombre FROM camiseta WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Roja", entorno_texto("SELECT nombre FROM camiseta WHERE id = 2"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id = 4"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT sorteada FROM camiseta WHERE id = 1"));
    TEST_ASSERT_TRUE(strstr(mono_salida(), "2 items importados") != NULL);
}

static void test_camisetas_json_sin_archivo_no_inserta(void)
{
    borrar_import("camisetas.json");

    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(importar_camisetas_json, ""));

    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta"));
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No se pudo abrir") != NULL);
}

static void test_camisetas_json_invalido_o_no_array_no_inserta(void)
{
    escribir_import("camisetas.json", "{ esto no es json");
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(importar_camisetas_json, ""));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta"));
    TEST_ASSERT_TRUE(strstr(mono_salida(), "invalido") != NULL);

    escribir_import("camisetas.json", "{\"id\":1,\"nombre\":\"Azul\"}");
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(importar_camisetas_json, ""));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta"));
    TEST_ASSERT_TRUE(strstr(mono_salida(), "debe ser un array") != NULL);
}

/* ===================== JSON: PARTIDOS ===================== */

static void test_partidos_json_importa_campos_y_convierte_fecha(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Azul')");
    escribir_import("partidos.json",
                    "["
                    "{\"cancha\":\"Cancha A\",\"fecha\":\"2024-03-15\",\"goles\":2,"
                    "\"asistencias\":1,\"camiseta\":\"Azul\",\"resultado\":1,\"clima\":2,"
                    "\"dia\":3,\"rendimiento_general\":8,\"cansancio\":4,\"estado_animo\":7,"
                    "\"comentario_personal\":\"Bien\"},"
                    "{\"cancha\":\"Cancha B\",\"fecha\":\"10/04/2023\",\"goles\":0,"
                    "\"asistencias\":0,\"camiseta\":\"Azul\",\"resultado\":2}"
                    "]");

    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(importar_partidos_json, ""));

    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM partido"));

    TEST_ASSERT_EQUAL_INT(2, partido_int("Cancha A", "goles"));
    TEST_ASSERT_EQUAL_INT(1, partido_int("Cancha A", "asistencias"));
    TEST_ASSERT_EQUAL_INT(1, partido_int("Cancha A", "resultado"));
    TEST_ASSERT_EQUAL_INT(2, partido_int("Cancha A", "clima"));
    TEST_ASSERT_EQUAL_INT(3, partido_int("Cancha A", "dia"));
    TEST_ASSERT_EQUAL_INT(8, partido_int("Cancha A", "rendimiento_general"));
    TEST_ASSERT_EQUAL_INT(4, partido_int("Cancha A", "cansancio"));
    TEST_ASSERT_EQUAL_INT(7, partido_int("Cancha A", "estado_animo"));
    TEST_ASSERT_EQUAL_STRING("Bien", partido_txt("Cancha A", "comentario_personal"));
    TEST_ASSERT_EQUAL_STRING("2024-03-15", partido_txt("Cancha A", "fecha_hora"));
    TEST_ASSERT_EQUAL_STRING("2024-03", partido_txt("Cancha A", "mes_anio"));

    /* dd/mm/aaaa se guarda como aaaa-mm-dd */
    TEST_ASSERT_EQUAL_STRING("2023-04-10", partido_txt("Cancha B", "fecha_hora"));
    TEST_ASSERT_EQUAL_STRING("2023-04", partido_txt("Cancha B", "mes_anio"));
    TEST_ASSERT_EQUAL_INT(0, partido_int("Cancha B", "goles"));
    TEST_ASSERT_EQUAL_INT(2, partido_int("Cancha B", "resultado"));
    TEST_ASSERT_EQUAL_INT(0, partido_int("Cancha B", "clima"));
    TEST_ASSERT_EQUAL_STRING("", partido_txt("Cancha B", "comentario_personal"));

    TEST_ASSERT_TRUE(strstr(mono_salida(), "2 partidos importados") != NULL);
}

static void test_partidos_json_omite_duplicados_y_camiseta_inexistente(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Azul')");
    escribir_import("partidos.json",
                    "["
                    "{\"cancha\":\"C1\",\"fecha\":\"2024-01-02\",\"goles\":1,"
                    "\"asistencias\":0,\"camiseta\":\"Azul\"},"
                    "{\"cancha\":\"C1\",\"fecha\":\"2024-01-02\",\"goles\":5,"
                    "\"asistencias\":5,\"camiseta\":\"Azul\"},"
                    "{\"cancha\":\"C1\",\"fecha\":\"02/01/2024\",\"goles\":9,"
                    "\"asistencias\":9,\"camiseta\":\"Azul\"},"
                    "{\"cancha\":\"C2\",\"fecha\":\"2024-02-03\",\"goles\":2,"
                    "\"asistencias\":2,\"camiseta\":\"Verde\"},"
                    "{\"cancha\":\"C3\",\"goles\":1,\"asistencias\":0,\"camiseta\":\"Azul\"}"
                    "]");

    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(importar_partidos_json, ""));

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(1, partido_int("C1", "goles"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
                          "SELECT COUNT(*) FROM partido WHERE cancha_id = "
                          "(SELECT id FROM cancha WHERE nombre = 'C2')"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
                          "SELECT COUNT(*) FROM partido WHERE cancha_id = "
                          "(SELECT id FROM cancha WHERE nombre = 'C3')"));
}

/* ===================== IMPORTAR PARTIDOS DESDE RUTA ===================== */

static void test_partidos_desde_ruta_rechaza_entradas_invalidas(void)
{
    TEST_ASSERT_EQUAL_INT(-1, importar_partidos_desde_ruta(NULL));
    TEST_ASSERT_EQUAL_INT(-1, importar_partidos_desde_ruta(""));

    char ruta[1024];
    ruta_import("no_existe.json", ruta, sizeof(ruta));
    remove(ruta);
    TEST_ASSERT_EQUAL_INT(-1, importar_partidos_desde_ruta(ruta));

    ruta_import("ruta_invalida.json", ruta, sizeof(ruta));
    entorno_escribir(ruta, "{ roto", strlen("{ roto"));
    TEST_ASSERT_EQUAL_INT(-1, importar_partidos_desde_ruta(ruta));

    ruta_import("ruta_objeto.json", ruta, sizeof(ruta));
    entorno_escribir(ruta, "{\"a\":1}", strlen("{\"a\":1}"));
    TEST_ASSERT_EQUAL_INT(-1, importar_partidos_desde_ruta(ruta));

    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
}

static void test_partidos_desde_ruta_importa_y_cuenta(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Azul')");
    char ruta[1024];
    ruta_import("sincro_valida.json", ruta, sizeof(ruta));
    const char *json =
        "["
        "{\"cancha\":\"R1\",\"fecha\":\"2024-06-01\",\"goles\":3,\"asistencias\":2,"
        "\"camiseta\":\"Azul\",\"resultado\":1},"
        "{\"cancha\":\"R2\",\"fecha\":\"2024-06-08\",\"goles\":0,\"asistencias\":0,"
        "\"camiseta\":\"Azul\",\"resultado\":3}"
        "]";
    entorno_escribir(ruta, json, strlen(json));

    TEST_ASSERT_EQUAL_INT(2, importar_partidos_desde_ruta(ruta));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(3, partido_int("R1", "goles"));
    TEST_ASSERT_EQUAL_INT(2, partido_int("R1", "asistencias"));
    TEST_ASSERT_EQUAL_INT(3, partido_int("R2", "resultado"));

    char motivo[256];
    TEST_ASSERT_TRUE(entorno_invariantes(motivo, sizeof(motivo)));
}

/* ===================== AUTO-SYNC ===================== */

static void test_auto_sync_alternar_crea_y_borra_marcador(void)
{
    char marcador[1024];
    ruta_import(".sync_partidos_auto", marcador, sizeof(marcador));
    remove(marcador);

    TEST_ASSERT_EQUAL_INT(0, sincronizacion_automatica_activa());

    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(alternar_sincronizacion_automatica, "\n"));
    TEST_ASSERT_EQUAL_INT(1, sincronizacion_automatica_activa());
    TEST_ASSERT_TRUE(strstr(mono_salida(), "ACTIVADA") != NULL);

    /* El marcador se crea con fopen "w" (modo texto): en Windows el \n se
     * traduce a \r\n. Verificamos el contenido "activo" y que termine en
     * salto de linea, sin atarnos al terminador de plataforma. */
    size_t largo = 0;
    char *contenido = entorno_leer(marcador, &largo);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_TRUE(largo >= 7);
    TEST_ASSERT_EQUAL_MEMORY("activo", contenido, 6);
    TEST_ASSERT_TRUE(contenido[largo - 1] == '\n');
    free(contenido);

    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(alternar_sincronizacion_automatica, "\n"));
    TEST_ASSERT_EQUAL_INT(0, sincronizacion_automatica_activa());
    TEST_ASSERT_TRUE(strstr(mono_salida(), "DESACTIVADA") != NULL);
    TEST_ASSERT_NULL(entorno_leer(marcador, &largo));
}

static void test_sincronizar_pendientes_inactivo_no_importa(void)
{
    char marcador[1024];
    ruta_import(".sync_partidos_auto", marcador, sizeof(marcador));
    remove(marcador);

    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Azul')");
    escribir_import("partidos.json",
                    "[{\"cancha\":\"P1\",\"fecha\":\"2024-07-01\",\"goles\":4,"
                    "\"asistencias\":1,\"camiseta\":\"Azul\"}]");

    TEST_ASSERT_EQUAL_INT(0, sincronizar_partidos_pendientes());
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM partido"));

    /* El archivo pendiente no se toca si la auto-sync esta apagada */
    char ruta[1024];
    ruta_import("partidos.json", ruta, sizeof(ruta));
    size_t largo = 0;
    char *contenido = entorno_leer(ruta, &largo);
    TEST_ASSERT_NOT_NULL(contenido);
    free(contenido);
}

static void test_sincronizar_pendientes_activo_importa_y_mueve(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Azul')");
    char marcador[1024];
    ruta_import(".sync_partidos_auto", marcador, sizeof(marcador));
    entorno_escribir(marcador, "activo\n", strlen("activo\n"));

    escribir_import("partidos.json",
                    "[{\"cancha\":\"P2\",\"fecha\":\"2024-08-05\",\"goles\":2,"
                    "\"asistencias\":3,\"camiseta\":\"Azul\",\"resultado\":1}]");

    TEST_ASSERT_EQUAL_INT(1, sincronizar_partidos_pendientes());
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(2, partido_int("P2", "goles"));
    TEST_ASSERT_EQUAL_INT(3, partido_int("P2", "asistencias"));
    TEST_ASSERT_EQUAL_STRING("2024-08", partido_txt("P2", "mes_anio"));

    /* El pendiente se movio (o se borro), no queda en su ruta original */
    char ruta[1024];
    ruta_import("partidos.json", ruta, sizeof(ruta));
    size_t largo = 0;
    TEST_ASSERT_NULL(entorno_leer(ruta, &largo));

    /* Segunda llamada: no hay nada pendiente, no duplica */
    TEST_ASSERT_EQUAL_INT(0, sincronizar_partidos_pendientes());
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido"));

    remove(marcador);

    char motivo[256];
    TEST_ASSERT_TRUE(entorno_invariantes(motivo, sizeof(motivo)));
}

/* ===================== JSON: ESTADISTICAS ===================== */

static void test_estadisticas_json_importa_y_omite_duplicadas_o_sin_camiseta(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Azul')");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(2, 'Roja')");
    escribir_import("estadisticas.json",
                    "["
                    "{\"camiseta\":\"Azul\",\"goles\":5,\"asistencias\":3,\"partidos\":10,"
                    "\"victorias\":6,\"empates\":2,\"derrotas\":2},"
                    "{\"camiseta\":\"Azul\",\"goles\":9,\"asistencias\":9,\"partidos\":9},"
                    "{\"camiseta\":\"Verde\",\"goles\":1,\"asistencias\":1,\"partidos\":1},"
                    "{\"camiseta\":\"Roja\",\"goles\":1,\"asistencias\":2,\"partidos\":3}"
                    "]");

    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(importar_estadisticas_json, ""));

    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM estadistica"));

    TEST_ASSERT_EQUAL_INT(5, (int)entorno_entero("SELECT goles FROM estadistica WHERE camiseta_id = 1"));
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT asistencias FROM estadistica WHERE camiseta_id = 1"));
    TEST_ASSERT_EQUAL_INT(10, (int)entorno_entero("SELECT partidos FROM estadistica WHERE camiseta_id = 1"));
    TEST_ASSERT_EQUAL_INT(6, (int)entorno_entero("SELECT victorias FROM estadistica WHERE camiseta_id = 1"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT empates FROM estadistica WHERE camiseta_id = 1"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT derrotas FROM estadistica WHERE camiseta_id = 1"));

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT goles FROM estadistica WHERE camiseta_id = 2"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT asistencias FROM estadistica WHERE camiseta_id = 2"));
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT partidos FROM estadistica WHERE camiseta_id = 2"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT victorias FROM estadistica WHERE camiseta_id = 2"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT empates FROM estadistica WHERE camiseta_id = 2"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT derrotas FROM estadistica WHERE camiseta_id = 2"));
}

static void test_estadisticas_json_sin_archivo_no_inserta(void)
{
    borrar_import("estadisticas.json");

    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(importar_estadisticas_json, ""));

    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM estadistica"));
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No se pudo abrir") != NULL);
}

/* ===================== IMPORTAR TODO DESDE MENU ===================== */

static void test_menu_importar_todo_json_rapido_importa_las_entidades(void)
{
    borrar_import("lesiones.json");
    escribir_import("camisetas.json", "[{\"id\":7,\"nombre\":\"Negra\"}]");
    escribir_import("partidos.json",
                    "[{\"cancha\":\"M1\",\"fecha\":\"2024-09-10\",\"goles\":1,"
                    "\"asistencias\":1,\"camiseta\":\"Negra\",\"resultado\":1}]");
    escribir_import("estadisticas.json",
                    "[{\"camiseta\":\"Negra\",\"goles\":4,\"asistencias\":2,"
                    "\"partidos\":6,\"victorias\":3,\"empates\":1,\"derrotas\":2}]");

    /* Opcion 5: importar todo (JSON). El "" responde el pause_console final. */
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(menu_importar, "5\n\n0\n"));

    TEST_ASSERT_EQUAL_STRING("Negra", entorno_texto("SELECT nombre FROM camiseta WHERE id = 7"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(1, partido_int("M1", "goles"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM estadistica WHERE camiseta_id = 7"));
    TEST_ASSERT_EQUAL_INT(4, (int)entorno_entero("SELECT goles FROM estadistica WHERE camiseta_id = 7"));

    TEST_ASSERT_TRUE(strstr(mono_salida(), "Importando todo") != NULL);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Importacion de todo completada.") != NULL);
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

int main(void)
{
    if (!entorno_abrir("import_json"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_camisetas_json_importa_validas_y_omite_invalidas);
    RUN_TEST(test_camisetas_json_sin_archivo_no_inserta);
    RUN_TEST(test_camisetas_json_invalido_o_no_array_no_inserta);
    RUN_TEST(test_partidos_json_importa_campos_y_convierte_fecha);
    RUN_TEST(test_partidos_json_omite_duplicados_y_camiseta_inexistente);
    RUN_TEST(test_partidos_desde_ruta_rechaza_entradas_invalidas);
    RUN_TEST(test_partidos_desde_ruta_importa_y_cuenta);
    RUN_TEST(test_auto_sync_alternar_crea_y_borra_marcador);
    RUN_TEST(test_sincronizar_pendientes_inactivo_no_importa);
    RUN_TEST(test_sincronizar_pendientes_activo_importa_y_mueve);
    RUN_TEST(test_estadisticas_json_importa_y_omite_duplicadas_o_sin_camiseta);
    RUN_TEST(test_estadisticas_json_sin_archivo_no_inserta);
    RUN_TEST(test_menu_importar_todo_json_rapido_importa_las_entidades);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
