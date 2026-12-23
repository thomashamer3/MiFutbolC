/*
 * Cubre la importacion desde TXT, CSV y HTML: camisetas, partidos,
 * estadisticas, sincronizacion de partidos.json y los ganchos de prueba.
 * SOSPECHA: insertar_lesion: omite camiseta_id (NOT NULL y sin default), por lo
 *   que INSERT OR IGNORE descarta toda lesion y la importacion inserta 0 filas.
 * SOSPECHA: parse_estadistica_line (TXT): %[^|] captura el espacio previo al '|',
 *   asi "Nombre | G:..." busca la camiseta con espacio final y la omite.
 */

#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "import.h"
#include <stdio.h>
#include <string.h>

static void escribir_import(const char *nombre, const char *contenido)
{
    char ruta[1024];
    snprintf(ruta, sizeof(ruta), "%s/%s", get_import_dir(), nombre);
    entorno_escribir(ruta, contenido, strlen(contenido));
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

static void test_camisetas_txt_importa_y_omite_duplicados(void)
{
    escribir_import("camisetas.txt",
                    "id - nombre\n"
                    "1 - Roja\n"
                    "2 - Azul\n"
                    "1 - Repetida\n");
    importar_camisetas_txt();

    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM camiseta") == 2);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM camiseta WHERE id=1"), "Roja") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM camiseta WHERE id=2"), "Azul") == 0);
}

static void test_camisetas_csv_importa_y_salta_linea_invalida(void)
{
    escribir_import("camisetas.csv",
                    "id,nombre\n"
                    "5,Verde\n"
                    "linea invalida\n"
                    "6,Negra\n");
    importar_camisetas_csv();

    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM camiseta") == 2);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM camiseta WHERE id=5"), "Verde") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM camiseta WHERE id=6"), "Negra") == 0);
}

static void test_parse_camiseta_hook_txt_y_csv(void)
{
    int id = 0;
    char nombre[64];
    memset(nombre, 0, sizeof(nombre));

    TEST_ASSERT_EQUAL_INT(1, import_test_parse_camiseta("9 - Boca", 0, &id, nombre, (int)sizeof(nombre)));
    TEST_ASSERT_EQUAL_INT(9, id);
    TEST_ASSERT_TRUE(strcmp(nombre, "Boca") == 0);

    TEST_ASSERT_EQUAL_INT(0, import_test_parse_camiseta("sin guion", 0, &id, nombre, (int)sizeof(nombre)));

    TEST_ASSERT_EQUAL_INT(1, import_test_parse_camiseta("12, River", 1, &id, nombre, (int)sizeof(nombre)));
    TEST_ASSERT_EQUAL_INT(12, id);
    TEST_ASSERT_TRUE(strcmp(nombre, "River") == 0);

    TEST_ASSERT_EQUAL_INT(0, import_test_parse_camiseta("12", 1, &id, nombre, (int)sizeof(nombre)));
}

static void test_partidos_txt_importa_y_convierte_fecha(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1,'Roja')");
    escribir_import("partidos.txt",
                    "encabezado\n"
                    "El Campo | 15/03/2024 | G:2 A:1 | Roja | Res:VICTORIA Cli:Despejado Dia:Noche RG:8 Can:6 EA:7 | Buen partido\n");
    importar_partidos_txt();

    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM partido") == 1);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT fecha_hora FROM partido"), "2024-03-15") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT mes_anio FROM partido"), "2024-03") == 0);
    TEST_ASSERT_TRUE(entorno_entero("SELECT goles FROM partido") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT asistencias FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT resultado FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT clima FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT dia FROM partido") == 3);
    TEST_ASSERT_TRUE(entorno_entero("SELECT rendimiento_general FROM partido") == 8);
    TEST_ASSERT_TRUE(entorno_entero("SELECT cansancio FROM partido") == 6);
    TEST_ASSERT_TRUE(entorno_entero("SELECT estado_animo FROM partido") == 7);
    TEST_ASSERT_TRUE(entorno_entero("SELECT camiseta_id FROM partido") == 1);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT comentario_personal FROM partido"), "Buen partido") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM cancha WHERE id=(SELECT cancha_id FROM partido)"), "El Campo") == 0);
}

static void test_partidos_txt_omite_camiseta_inexistente_y_duplicado(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1,'Roja')");
    escribir_import("partidos.txt",
                    "encabezado\n"
                    "Cancha A | 2024-02-20 | G:1 A:1 | Roja | Res:EMPATE Cli:Lluvia Dia:Tarde RG:5 Can:5 EA:5 | ok\n"
                    "Cancha A | 2024-02-20 | G:9 A:9 | Roja | Res:VICTORIA Cli:Calor Dia:Noche RG:9 Can:9 EA:9 | dup\n"
                    "Cancha A | 2024-02-21 | G:1 A:1 | Otra | Res:EMPATE Cli:Lluvia Dia:Tarde RG:5 Can:5 EA:5 | no\n");
    importar_partidos_txt();

    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT goles FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT resultado FROM partido") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT clima FROM partido") == 3);
    TEST_ASSERT_TRUE(entorno_entero("SELECT dia FROM partido") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM cancha") == 1);
}

static void test_partidos_csv_importa_campos(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1,'Roja')");
    escribir_import("partidos.csv",
                    "encabezado\n"
                    "Estadio Sur,2024-04-05,3,2,Roja,VICTORIA,Despejado,Noche,9,4,8,Gran partido\n");
    importar_partidos_csv();

    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM partido") == 1);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT fecha_hora FROM partido"), "2024-04-05") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT mes_anio FROM partido"), "2024-04") == 0);
    TEST_ASSERT_TRUE(entorno_entero("SELECT goles FROM partido") == 3);
    TEST_ASSERT_TRUE(entorno_entero("SELECT asistencias FROM partido") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT resultado FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT clima FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT dia FROM partido") == 3);
    TEST_ASSERT_TRUE(entorno_entero("SELECT rendimiento_general FROM partido") == 9);
    TEST_ASSERT_TRUE(entorno_entero("SELECT cansancio FROM partido") == 4);
    TEST_ASSERT_TRUE(entorno_entero("SELECT estado_animo FROM partido") == 8);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT comentario_personal FROM partido"), "Gran partido") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM cancha WHERE id=(SELECT cancha_id FROM partido)"), "Estadio Sur") == 0);
}

static void test_hook_partidos_csv_desde_ruta(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1,'Roja')");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(2,'Azul')");

    char ruta[1024];
    snprintf(ruta, sizeof(ruta), "%s/%s", get_import_dir(), "hook_partidos.csv");
    const char *contenido =
        "encabezado\n"
        "C1,2024-01-01,1,0,Roja,VICTORIA,Despejado,Dia,5,5,5,a\n"
        "C1,2024-01-02,2,1,Azul,DERROTA,Calor,Tarde,6,6,6,b\n"
        "basura\n";
    entorno_escribir(ruta, contenido, strlen(contenido));

    TEST_ASSERT_EQUAL_INT(2, import_test_partidos_csv_desde_ruta(ruta));
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM partido") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT goles FROM partido WHERE camiseta_id=2") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT resultado FROM partido WHERE camiseta_id=2") == 3);
    TEST_ASSERT_TRUE(entorno_entero("SELECT clima FROM partido WHERE camiseta_id=2") == 8);
    TEST_ASSERT_TRUE(entorno_entero("SELECT dia FROM partido WHERE camiseta_id=2") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM cancha WHERE nombre='C1'") == 1);
}

static void test_hook_partidos_txt_desde_ruta(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1,'Roja')");

    char ruta[1024];
    snprintf(ruta, sizeof(ruta), "%s/%s", get_import_dir(), "hook_partidos.txt");
    const char *contenido =
        "encabezado\n"
        "C2 | 2024-06-07 | G:0 A:0 | Roja | Res:EMPATE Cli:Nublado Dia:Dia RG:1 Can:2 EA:3 | empate\n"
        "linea basura sin formato\n";
    entorno_escribir(ruta, contenido, strlen(contenido));

    TEST_ASSERT_EQUAL_INT(1, import_test_partidos_txt_desde_ruta(ruta));
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT resultado FROM partido") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT clima FROM partido") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT dia FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT rendimiento_general FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT cansancio FROM partido") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT estado_animo FROM partido") == 3);

    TEST_ASSERT_EQUAL_INT(-1, import_test_partidos_txt_desde_ruta("/ruta/que/no/existe_xyz.txt"));
}

static void test_estadisticas_csv_crea_e_ignora_duplicados(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1,'Roja')");
    escribir_import("estadisticas.csv",
                    "encabezado\n"
                    "Roja,5,2,10,6,2,2\n"
                    "Roja,1,1,1,1,1,1\n"
                    "Verde,1,1,1,1,1,1\n");
    importar_estadisticas_csv();

    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM estadistica") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT camiseta_id FROM estadistica") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT goles FROM estadistica") == 5);
    TEST_ASSERT_TRUE(entorno_entero("SELECT asistencias FROM estadistica") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT partidos FROM estadistica") == 10);
    TEST_ASSERT_TRUE(entorno_entero("SELECT victorias FROM estadistica") == 6);
    TEST_ASSERT_TRUE(entorno_entero("SELECT empates FROM estadistica") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT derrotas FROM estadistica") == 2);
}

static void test_estadisticas_txt_importa(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1,'Roja')");
    /* Sin espacio antes del '|' por la SOSPECHA de parse_estadistica_line. */
    escribir_import("estadisticas.txt",
                    "encabezado\n"
                    "Roja| G:5 A:2 P:10 V:6 E:2 D:2\n");
    importar_estadisticas_txt();

    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM estadistica") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT goles FROM estadistica") == 5);
    TEST_ASSERT_TRUE(entorno_entero("SELECT asistencias FROM estadistica") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT partidos FROM estadistica") == 10);
    TEST_ASSERT_TRUE(entorno_entero("SELECT victorias FROM estadistica") == 6);
    TEST_ASSERT_TRUE(entorno_entero("SELECT empates FROM estadistica") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT derrotas FROM estadistica") == 2);
}

static void test_estadisticas_html_importa_y_omite_desconocida(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1,'Roja')");
    escribir_import("estadisticas.html",
                    "<tr><td>Roja</td><td>5</td><td>2</td><td>10</td><td>6</td><td>2</td><td>2</td></tr>\n"
                    "<tr><td>Roja</td><td>1</td><td>1</td><td>1</td><td>1</td><td>1</td><td>1</td></tr>\n"
                    "<tr><td>Verde</td><td>1</td><td>1</td><td>1</td><td>1</td><td>1</td><td>1</td></tr>\n");
    importar_estadisticas_html();

    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM estadistica") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT goles FROM estadistica") == 5);
    TEST_ASSERT_TRUE(entorno_entero("SELECT partidos FROM estadistica") == 10);
}

static void test_partidos_html_importa_y_omite_duplicado(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1,'Roja')");
    escribir_import("partidos.html",
                    "<tr><td>Cancha H</td><td>2024-07-08</td><td>4</td><td>1</td><td>Roja</td><td>VICTORIA</td><td>Ventoso</td><td>Noche</td><td>9</td><td>3</td><td>8</td><td>Bueno</td></tr>\n"
                    "<tr><td>Cancha H</td><td>2024-07-08</td><td>4</td><td>1</td><td>Roja</td><td>VICTORIA</td><td>Ventoso</td><td>Noche</td><td>9</td><td>3</td><td>8</td><td>Bueno</td></tr>\n");
    importar_partidos_html();

    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM partido") == 1);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT fecha_hora FROM partido"), "2024-07-08") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT mes_anio FROM partido"), "2024-07") == 0);
    TEST_ASSERT_TRUE(entorno_entero("SELECT goles FROM partido") == 4);
    TEST_ASSERT_TRUE(entorno_entero("SELECT asistencias FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT resultado FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT clima FROM partido") == 4);
    TEST_ASSERT_TRUE(entorno_entero("SELECT dia FROM partido") == 3);
    TEST_ASSERT_TRUE(entorno_entero("SELECT rendimiento_general FROM partido") == 9);
    TEST_ASSERT_TRUE(entorno_entero("SELECT cansancio FROM partido") == 3);
    TEST_ASSERT_TRUE(entorno_entero("SELECT estado_animo FROM partido") == 8);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT comentario_personal FROM partido"), "Bueno") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM cancha WHERE id=(SELECT cancha_id FROM partido)"), "Cancha H") == 0);
}

static void test_camisetas_html_importa_y_omite_duplicado(void)
{
    escribir_import("camisetas.html",
                    "<tr><td>10</td><td>Celeste</td><td>3</td><td>1</td></tr>\n"
                    "<tr><td>10</td><td>Otra</td><td>0</td><td>0</td></tr>\n"
                    "<tr><td>11</td><td>Blanca</td><td>0</td><td>0</td></tr>\n");
    importar_camisetas_html();

    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM camiseta") == 2);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM camiseta WHERE id=10"), "Celeste") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM camiseta WHERE id=11"), "Blanca") == 0);
}

static void test_importar_solo_encabezado_no_inserta(void)
{
    escribir_import("camisetas.txt", "id - nombre\n");
    importar_camisetas_txt();
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM camiseta") == 0);

    escribir_import("estadisticas.csv", "encabezado\n");
    importar_estadisticas_csv();
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM estadistica") == 0);
}

static void test_sincronizar_partidos_pendientes(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1,'Roja')");

    mono_guion(alternar_sincronizacion_automatica, "\n");
    TEST_ASSERT_TRUE(sincronizacion_automatica_activa() == 1);

    char ruta[1024];
    snprintf(ruta, sizeof(ruta), "%s/%s", get_import_dir(), "partidos.json");
    const char *json =
        "[{\"cancha\":\"Cancha Sync\",\"fecha\":\"2024-05-01\",\"goles\":2,"
        "\"asistencias\":1,\"camiseta\":\"Roja\",\"resultado\":1,\"clima\":2,"
        "\"dia\":3,\"rendimiento_general\":7,\"cansancio\":4,\"estado_animo\":9,"
        "\"comentario_personal\":\"Bien\"}]";
    entorno_escribir(ruta, json, strlen(json));

    TEST_ASSERT_EQUAL_INT(1, sincronizar_partidos_pendientes());
    TEST_ASSERT_TRUE(entorno_entero("SELECT COUNT(*) FROM partido") == 1);
    TEST_ASSERT_TRUE(entorno_entero("SELECT goles FROM partido") == 2);
    TEST_ASSERT_TRUE(entorno_entero("SELECT cansancio FROM partido") == 4);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT mes_anio FROM partido"), "2024-05") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT comentario_personal FROM partido"), "Bien") == 0);

    size_t largo = 0;
    TEST_ASSERT_TRUE(entorno_leer(ruta, &largo) == NULL);

    mono_guion(alternar_sincronizacion_automatica, "\n");
    TEST_ASSERT_TRUE(sincronizacion_automatica_activa() == 0);
}

int main(void)
{
    if (!entorno_abrir("import_texto"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_camisetas_txt_importa_y_omite_duplicados);
    RUN_TEST(test_camisetas_csv_importa_y_salta_linea_invalida);
    RUN_TEST(test_parse_camiseta_hook_txt_y_csv);
    RUN_TEST(test_partidos_txt_importa_y_convierte_fecha);
    RUN_TEST(test_partidos_txt_omite_camiseta_inexistente_y_duplicado);
    RUN_TEST(test_partidos_csv_importa_campos);
    RUN_TEST(test_hook_partidos_csv_desde_ruta);
    RUN_TEST(test_hook_partidos_txt_desde_ruta);
    RUN_TEST(test_estadisticas_csv_crea_e_ignora_duplicados);
    RUN_TEST(test_estadisticas_txt_importa);
    RUN_TEST(test_estadisticas_html_importa_y_omite_desconocida);
    RUN_TEST(test_partidos_html_importa_y_omite_duplicado);
    RUN_TEST(test_camisetas_html_importa_y_omite_duplicado);
    RUN_TEST(test_importar_solo_encabezado_no_inserta);
    RUN_TEST(test_sincronizar_partidos_pendientes);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
