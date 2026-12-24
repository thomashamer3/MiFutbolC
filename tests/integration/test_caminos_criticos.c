/*
 * Caminos que la matriz de cobertura mostro sin ejecutar y que al usuario le
 * importan: recuperar datos, la contrasena, el clima ya jugado y las repeticiones
 * mensuales.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "backup.h"
#include "calendario.h"
#include "carrera.h"
#include "db.h"
#include "db_integridad.h"
#include "menu.h"
#include "partido.h"
#include "recordatorios.h"
#include "settings.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void setUp(void)
{
    mock_sistema_reiniciar();
    TEST_ASSERT_TRUE(entorno_base_limpia());
    settings_get()->mode = MODE_ADVANCED;
    entorno_sql("INSERT INTO cancha(id, nombre, latitud, longitud) VALUES(1, 'Norte', -34.6, -58.4)");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
}

void tearDown(void)
{
    char motivo[256] = "";
    mock_base_fallar_sql(NULL);
    mock_sistema_reiniciar();
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void muestra(const char *texto)
{
    if (!strstr(mono_salida(), texto))
    {
        fprintf(stderr, "%s\n", mono_salida());
        TEST_FAIL_MESSAGE(texto);
    }
}

static void agregar_partido(int id, const char *fecha)
{
    char sql[300];
    snprintf(sql, sizeof(sql), "INSERT INTO partido(id, cancha_id, camiseta_id, fecha_hora, goles, asistencias) "
             "VALUES(%d, 1, 1, '%s', 2, 1)", id, fecha);
    entorno_sql(sql);
}

/* ---- Recuperar datos ---- */

static void test_importar_una_base_de_otro_equipo(void)
{
    char ruta[1200];
    char guion[1300];
    app_build_path(ruta, sizeof(ruta), mock_sandbox(), "otra.db");
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(2, 'Del telefono')");
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(ruta));
    entorno_sql("DELETE FROM camiseta WHERE id = 2");

    /* Si dice que no, o el archivo no existe, la base queda como estaba. */
    snprintf(guion, sizeof(guion), "6\n%s\nn\n\n0\n", ruta);
    mono_guion(menu_backup_restore, guion);
    muestra("Importacion cancelada");
    mono_guion(menu_backup_restore, "6\nno_existe.db\n\n0\n");
    muestra("el archivo no existe");
    mono_guion(menu_backup_restore, "6\n\n\n0\n");
    muestra("Importacion cancelada");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM camiseta"));

    snprintf(guion, sizeof(guion), "6\n%s\ns\n\n0\n", ruta);
    mono_guion(menu_backup_restore, guion);
    muestra("importada correctamente");
    TEST_ASSERT_TRUE(entorno_reabrir());
    TEST_ASSERT_EQUAL_STRING("Del telefono", entorno_texto("SELECT nombre FROM camiseta WHERE id = 2"));

    /* Un archivo que no es una base se rechaza sin perder nada. */
    entorno_escribir(ruta, "esto no es una base", 19);
    mono_guion(menu_backup_restore, guion);
    muestra("no se pudo copiar la base externa");
    TEST_ASSERT_TRUE(entorno_reabrir());
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT COUNT(*) FROM camiseta"));
    remove(ruta);
}

/* La opcion de Importar toma siempre mifutbol.db de la carpeta de importaciones. */
static void test_importar_la_base_de_la_carpeta(void)
{
    char ruta[1200];
    app_build_path(ruta, sizeof(ruta), get_import_dir(), "mifutbol.db");
    remove(ruta);
    mono_guion(importar_base_datos, "\n");
    muestra("No se encontro el archivo");

    entorno_escribir(ruta, "esto no es una base", 19);
    mono_guion(importar_base_datos, "\n");
    muestra("no fue modificada");
    TEST_ASSERT_EQUAL_STRING("Roja", entorno_texto("SELECT nombre FROM camiseta"));
    remove(ruta);

    entorno_sql("UPDATE camiseta SET nombre = 'De la copia'");
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, db_backup_a_archivo(ruta));
    entorno_sql("UPDATE camiseta SET nombre = 'Roja'");
    mono_guion(importar_base_datos, "\n");
    muestra("importada correctamente");
    remove(ruta);
    TEST_ASSERT_TRUE(entorno_reabrir());
    TEST_ASSERT_EQUAL_STRING("De la copia", entorno_texto("SELECT nombre FROM camiseta"));
}

/* ---- Imagenes ---- */

static int g_imagen;

static void elegir_imagen(void)
{
    g_imagen = app_cargar_imagen_entidad(1, "camiseta", "sin_uso.txt");
}

/* En Windows la ruta sale del dialogo; en Linux se escribe. */
static void elegir(const char *ruta)
{
    char guion[1300];
    snprintf(guion, sizeof(guion), "%s\n", ruta);
    mock_sistema.dialogo = ruta;
    mono_guion(elegir_imagen, guion);
}

static void test_elegir_la_imagen_de_una_camiseta(void)
{
    static const char datos[] = "\x89PNG\r\n\x1a\n\0con ceros\0y saltos\r\n";
    char ruta[1200];
    char copia[1200];
    size_t largo = 0;
    app_build_path(ruta, sizeof(ruta), mock_sandbox(), "escudo.png");

    remove(ruta);
    elegir(ruta);
    TEST_ASSERT_FALSE(g_imagen);
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COALESCE(imagen_ruta, '') = '' FROM camiseta"));

    entorno_escribir(ruta, datos, sizeof(datos));
    elegir(ruta);
    remove(ruta);
    TEST_ASSERT_TRUE(g_imagen);
    const char *guardada = entorno_texto("SELECT imagen_ruta FROM camiseta");
    TEST_ASSERT_EQUAL_INT(0, strncmp(guardada, "imagenes/camiseta_1_", 20));
    TEST_ASSERT_EQUAL_STRING(".png", guardada + strlen(guardada) - 4);
    app_build_path(copia, sizeof(copia), get_images_dir(), guardada + strlen("imagenes/"));
    char *leido = entorno_leer(copia, &largo);
    TEST_ASSERT_NOT_NULL_MESSAGE(leido, copia);
    TEST_ASSERT_EQUAL_INT(sizeof(datos), largo);
    TEST_ASSERT_EQUAL_INT(0, memcmp(datos, leido, sizeof(datos)));
    free(leido);
    remove(copia);
}

/* Un indice que no coincide con su tabla, como tras un corte de luz. */
static void test_reparar_un_indice_danado(void)
{
    entorno_sql("CREATE TABLE rota(a INTEGER)");
    entorno_sql("CREATE INDEX rota_a ON rota(a) WHERE a > 100");
    entorno_sql("INSERT INTO rota VALUES(1), (2), (3)");
    entorno_sql("PRAGMA writable_schema = ON");
    entorno_sql("UPDATE sqlite_master SET sql = 'CREATE INDEX rota_a ON rota(a)' WHERE name = 'rota_a'");
    entorno_sql("PRAGMA writable_schema = OFF");
    TEST_ASSERT_TRUE(entorno_reabrir());
    TEST_ASSERT_FALSE(entorno_base_integra());

    mono_guion(verificar_integridad_bd, "\n\n");
    muestra("rota_a");
    mono_guion(reparar_bd, "s\ns\n\n\n");
    muestra("REINDEX soluciono");
    TEST_ASSERT_TRUE(entorno_base_integra());
    TEST_ASSERT_EQUAL_INT(3, entorno_entero("SELECT COUNT(*) FROM rota"));
    mono_guion(reparar_bd, "s\ns\n\n\n");
    muestra("No se encontraron errores");
}

/* ---- Contrasena ---- */

static void test_contrasena_al_iniciar(void)
{
    mono_guion(configurar_password_inicial_opcional, "n\n");
    muestra("Contrasena omitida");
    mono_guion(configurar_password_inicial_opcional, "s\nsolominusculas\n");
    muestra("mayuscula");
    mono_guion(configurar_password_inicial_opcional, "s\nClave1234\nOtra1234\n");
    muestra("no coinciden");
    TEST_ASSERT_FALSE(user_has_password());
}

/* ---- Clima de partidos ya jugados ---- */

static void test_clima_de_partidos_jugados(void)
{
#ifndef _WIN32
    TEST_IGNORE_MESSAGE("la respuesta de curl solo se simula en Windows");
#endif
    /* Cada dato vale lo que la hora: el promedio del dia es 11,5. */
    char datos[2000] = "{\"hourly\":{\"time\":[";
    static const char *campos[] = {"temperature_2m", "apparent_temperature", "precipitation", "weather_code",
                                   "wind_speed_10m"
                                  };
    for (int h = 0; h < 24; h++)
    {
        size_t n = strlen(datos);
        snprintf(datos + n, sizeof(datos) - n, "%s\"2024-05-10T%02d:00\"", h ? "," : "", h);
    }
    for (int c = 0; c < 5; c++)
    {
        for (int h = 0; h < 24; h++)
        {
            char valor[60];
            snprintf(valor, sizeof(valor), h ? ",%d" : "", h);
            if (h == 0)
            {
                snprintf(valor, sizeof(valor), "],\"%s\":[0", campos[c]);
            }
            strcat_s(datos, sizeof(datos), valor);
        }
    }
    strcat_s(datos, sizeof(datos), "]}}");
    entorno_escribir("respuesta.json", datos, strlen(datos));
    agregar_partido(1, "2024-05-10 20:00");
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(2, 'Sin ubicar')");
    agregar_partido(2, "2024-05-10 20:00");
    entorno_sql("UPDATE partido SET cancha_id = 2 WHERE id = 2");
    agregar_partido(3, "sin fecha");

    mock_sistema.bloquear = 0;
    mock_sistema.en_lugar = "cmd.exe /c type respuesta.json";
    mono_guion(obtener_clima_partidos_historicos, "\n\n");
    muestra("1/3 partidos actualizados");
    muestra("Partido ID 2: la cancha no tiene coordenadas");
    muestra("Partido ID 3: la fecha no es valida");
    muestra("Partidos sin clima (ID): 2, 3");
    TEST_ASSERT_EQUAL_STRING("11.5", entorno_texto("SELECT temperatura_c FROM partido WHERE id = 1"));

    /* Si el servicio no contesta, no se inventa un clima. */
    entorno_sql("DELETE FROM partido WHERE id > 1");
    entorno_sql("UPDATE partido SET temperatura_c = NULL");
    mock_sistema.en_lugar = "cmd.exe /c exit 7";
    mono_guion(obtener_clima_partidos_historicos, "\n\n");
    muestra("0/1 partidos actualizados");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT temperatura_c IS NULL FROM partido"));
    remove("respuesta.json");
}

/* ---- Recordatorios mensuales ---- */

static void test_recordatorio_mensual_se_repite_el_mismo_dia(void)
{
    char ruta[1200];
    char json[400];
    char esperada[40];
    time_t ahora = time(NULL);
    struct tm hoy;
    (void)localtime_s(&hoy, &ahora);
    app_build_path(ruta, sizeof(ruta), get_data_dir(), "recordatorios.json");
    snprintf(esperada, sizeof(esperada), "\"%04d-%02d-%02d 08:30\"", hoy.tm_year + 1900, hoy.tm_mon + 1, hoy.tm_mday);

    /* Enero tiene 31 dias: cualquier dia de hoy existe en ese mes. */
    for (int corrido = 0; corrido <= 1; corrido++)
    {
        int dia = corrido ? hoy.tm_mday % 27 + 1 : hoy.tm_mday;
        snprintf(json, sizeof(json), "[{\"id\":1,\"fecha\":\"2024-01-%02d 08:30\",\"nota\":\"Cuota\","
                 "\"tematica\":\"Pagos\",\"periodicidad\":3,\"fecha_fin\":\"\"}]", dia);
        entorno_escribir(ruta, json, strlen(json));
        mono_guion(menu_recordatorios, "9\n\n\n0\n");
        size_t largo = 0;
        char *texto = entorno_leer(ruta, &largo);
        TEST_ASSERT_NOT_NULL(texto);
        char *copia = calloc(largo + 1, 1);
        TEST_ASSERT_NOT_NULL(copia);
        memcpy(copia, texto, largo);
        int esta = strstr(copia, esperada) != NULL;
        free(texto);
        free(copia);
        TEST_ASSERT_EQUAL_INT_MESSAGE(!corrido, esta, json);
    }
    remove(ruta);
}

/* ---- Pantallas ---- */

static void test_calendario_cambia_de_mes(void)
{
    time_t ahora = time(NULL);
    struct tm hoy;
    (void)localtime_s(&hoy, &ahora);
    char anio[8];
    /* Doce meses para adelante es el mismo mes del anio que viene. */
    mono_guion(menu_calendario, "n\nn\nn\nn\nn\nn\nn\nn\nn\nn\nn\nn\n0\n");
    snprintf(anio, sizeof(anio), "%d", hoy.tm_year + 1901);
    muestra(anio);
    mono_guion(menu_calendario, "p\np\np\np\np\np\np\np\np\np\np\np\n0\n");
    snprintf(anio, sizeof(anio), "%d", hoy.tm_year + 1899);
    muestra(anio);
    mono_guion(menu_calendario, "p\nh\nv\n99\n\nv\n1\n\n0\n");
    muestra(get_text("calendario_dia_invalido"));
}

static void test_tipos_de_hito(void)
{
    static const char *tipos[] = {"Memorable", "Triste", "Debut", "Clasico", "Lesion importante", "Mejor partido"};
    char guion[40];
    agregar_partido(1, "2024-05-10 20:00");
    for (int i = 0; i < 6; i++)
    {
        snprintf(guion, sizeof(guion), "4\n1\n1\n%d\nNota\n\n0\n0\n", i + 1);
        mono_guion(menu_carrera_futbolistica, guion);
        TEST_ASSERT_EQUAL_STRING(tipos[i], entorno_texto("SELECT tipo_hito FROM carrera_partido_hito"));
    }
    mono_guion(menu_carrera_futbolistica, "4\n1\n1\n7\nDespedida\nNota\n\n0\n0\n");
    TEST_ASSERT_EQUAL_STRING("Despedida", entorno_texto("SELECT tipo_hito FROM carrera_partido_hito"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM carrera_partido_hito"));
}

static void test_arranque_de_la_aplicacion(void)
{
    mono_guion(initialize_application, "\n");
    TEST_ASSERT_NOT_NULL(db);
    set_user_name("Ana");
    mono_guion(handle_user_name, "\n");
    muestra("Ana");
}

int main(void)
{
    if (!entorno_abrir("caminos_criticos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_importar_una_base_de_otro_equipo);
    RUN_TEST(test_importar_la_base_de_la_carpeta);
    RUN_TEST(test_elegir_la_imagen_de_una_camiseta);
    RUN_TEST(test_reparar_un_indice_danado);
    RUN_TEST(test_contrasena_al_iniciar);
    RUN_TEST(test_clima_de_partidos_jugados);
    RUN_TEST(test_recordatorio_mensual_se_repite_el_mismo_dia);
    RUN_TEST(test_calendario_cambia_de_mes);
    RUN_TEST(test_tipos_de_hito);
    RUN_TEST(test_arranque_de_la_aplicacion);
    entorno_cerrar();
    return UNITY_END();
}
