/*
 * Pruebas de recordatorios.c a traves de menu_recordatorios().
 * Cubre: listar (periodicidad, fecha fin, vacio), agregar (una vez, diaria con
 * fecha fin, id siguiente), editar (nota, nota vacia, fecha, tematica,
 * cancelar, id inexistente, sin registros), eliminar (confirmado, cancelado,
 * inexistente), filtrar por tematica, exportar/importar JSON (fusion, archivo
 * invalido, array vacio), agenda (futuro/pasado/vacia) y verificacion de
 * recurrentes diarios y semanales.
 * Los tests de export/import usan rutas RELATIVAS cortas: las rutas absolutas
 * largas del sandbox no llegan intactas por input_string/mono (buffer interno).
 * SOSPECHA: recordatorios.c usa STORAGE_PATH relativo ("Importaciones/...") en
 *   lugar de get_import_dir(); los tests crean "Importaciones" en el CWD.
 * SOSPECHA: import_recordatorios: con opcion 1 (Reemplazar) no retorna y sigue
 *   al merge, duplicando los recordatorios importados.
 * SOSPECHA: avanzar_recurrencia: muta r->fecha y suma avanzar*(intento+1); una
 *   recurrencia diaria de hace 2 dias no genera la de hoy.
 * SOSPECHA: agregar_mes_a_fecha: no normaliza fin de mes (31/01 -> 02/31).
 * SOSPECHA: input_string/mono no preservan rutas absolutas largas (>~128).
 */
#include "unity/unity.h"
#include "recordatorios.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "db.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined(_WIN32)
#include <direct.h>
#define CREAR_UN_DIR(ruta) ((void)_mkdir(ruta))
#else
#include <sys/stat.h>
#define CREAR_UN_DIR(ruta) ((void)mkdir((ruta), 0777))
#endif

static const char *STORAGE = "Importaciones/recordatorios.json";

static void crear_dir_recursivo(const char *path)
{
    if (!path || path[0] == '\0')
    {
        return;
    }
    char tmp[600];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(tmp))
    {
        return;
    }
    memcpy(tmp, path, len + 1);
    for (char *p = tmp + 1; *p != '\0'; p++)
    {
        if (*p == '/' || *p == '\\')
        {
            char saved = *p;
            *p = '\0';
            CREAR_UN_DIR(tmp);
            *p = saved;
        }
    }
    CREAR_UN_DIR(tmp);
}

static void asegurar_dir_import(void)
{
    CREAR_UN_DIR("Importaciones");
}

static void escribir_storage(const char *json)
{
    asegurar_dir_import();
    entorno_escribir(STORAGE, json, strlen(json));
}

static void limpiar_storage(void)
{
    /* Contenido que no es JSON: load_reminders devuelve NULL y cuenta 0. */
    escribir_storage("x");
}

static char *leer_texto(const char *ruta)
{
    size_t len = 0;
    char *raw = entorno_leer(ruta, &len);
    if (!raw)
    {
        return NULL;
    }
    char *out = (char *)malloc(len + 1);
    if (!out)
    {
        free(raw);
        return NULL;
    }
    memcpy(out, raw, len);
    out[len] = '\0';
    free(raw);
    return out;
}

static char *leer_storage(void)
{
    return leer_texto(STORAGE);
}

static int contar(const char *texto, const char *aguja)
{
    int n = 0;
    size_t la = strlen(aguja);
    const char *p = texto;
    if (la == 0)
    {
        return 0;
    }
    while ((p = strstr(p, aguja)) != NULL)
    {
        n++;
        p += la;
    }
    return n;
}

static void correr_menu(const char *lineas)
{
    (void)mono_guion(menu_recordatorios, lineas);
}

static void assert_salida_contiene(const char *texto)
{
    const char *s = mono_salida();
    TEST_ASSERT_NOT_NULL(s);
    TEST_ASSERT_TRUE_MESSAGE(strstr(s, texto) != NULL, texto);
}

static void assert_salida_no_contiene(const char *texto)
{
    const char *s = mono_salida();
    TEST_ASSERT_NOT_NULL(s);
    TEST_ASSERT_TRUE_MESSAGE(strstr(s, texto) == NULL, texto);
}

static void assert_storage_igual(const char *esperado)
{
    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_EQUAL_STRING(esperado, t);
        free(t);
    }
}

static void fecha_relativa(int dias, char *out, int tam)
{
    time_t ahora = time(NULL);
    struct tm tm;
    (void)localtime_s(&tm, &ahora);
    tm.tm_hour = 12;
    tm.tm_min = 0;
    tm.tm_sec = 0;
    tm.tm_isdst = -1;
    time_t t = mktime(&tm);
    t += (time_t)dias * 86400;
    (void)localtime_s(&tm, &t);
    snprintf(out, (size_t)tam, "%04d-%02d-%02d 12:00",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
}

static const char *JSON_UNO =
    "[{\"id\":1,\"fecha\":\"2030-01-01 10:00\",\"nota\":\"Vieja\",\"tematica\":\"Partidos\",\"periodicidad\":0,\"fecha_fin\":\"\"}]";

static const char *JSON_DOS =
    "[{\"id\":1,\"fecha\":\"2030-01-01 10:00\",\"nota\":\"Uno\",\"tematica\":\"Partidos\",\"periodicidad\":0,\"fecha_fin\":\"\"},"
    "{\"id\":2,\"fecha\":\"2030-02-02 09:30\",\"nota\":\"Dos\",\"tematica\":\"Canchas\",\"periodicidad\":0,\"fecha_fin\":\"\"}]";

static void test_listar_muestra_periodicidad_y_fecha_fin(void)
{
    const char *json =
        "[{\"id\":1,\"fecha\":\"2030-01-01 10:00\",\"nota\":\"Primera nota\",\"tematica\":\"Partidos\",\"periodicidad\":0,\"fecha_fin\":\"\"},"
        "{\"id\":2,\"fecha\":\"2030-02-02 09:30\",\"nota\":\"Segunda nota\",\"tematica\":\"Canchas\",\"periodicidad\":2,\"fecha_fin\":\"2030-03-01 09:30\"}]";
    escribir_storage(json);
    correr_menu("1\n\n0\n");
    assert_salida_contiene("[1] Partidos - 2030-01-01 10:00");
    assert_salida_contiene("[2] Canchas (Semanal) - 2030-02-02 09:30");
    assert_salida_contiene("    Hasta: 2030-03-01 09:30");
    assert_salida_contiene("    Primera nota");
    assert_salida_contiene("    Segunda nota");
}

static void test_listar_sin_registros_no_muestra_items(void)
{
    limpiar_storage();
    correr_menu("1\n\n0\n");
    assert_salida_no_contiene("----------------------------------------");
    assert_storage_igual("x");
}

static void test_agregar_una_vez_guarda_json(void)
{
    limpiar_storage();
    correr_menu("2\n15/03/2030 10:00\nNota nueva\n1\n0\n\n0\n");
    assert_salida_contiene("Recordatorio agregado.");
    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_EQUAL_INT(1, contar(t, "\"id\":"));
        TEST_ASSERT_TRUE(strstr(t, "\"id\":1") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"nota\":\"Nota nueva\"") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"tematica\":\"Partidos\"") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"periodicidad\":0") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"fecha_fin\":\"\"") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "2030") != NULL);
        free(t);
    }
}

static void test_agregar_diaria_pide_fecha_fin(void)
{
    limpiar_storage();
    correr_menu("2\n15/03/2030 10:00\nNota diaria\n2\n1\n16/03/2030 10:00\n\n0\n");
    assert_salida_contiene("Recordatorio agregado.");
    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_TRUE(strstr(t, "\"tematica\":\"Canchas\"") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"periodicidad\":1") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"fecha_fin\":\"\"") == NULL);
        TEST_ASSERT_TRUE(strstr(t, "2030") != NULL);
        free(t);
    }
}

static void test_agregar_usa_siguiente_id_libre(void)
{
    escribir_storage("[{\"id\":5,\"fecha\":\"2030-01-01 10:00\",\"nota\":\"Existente\",\"tematica\":\"Partidos\",\"periodicidad\":0,\"fecha_fin\":\"\"}]");
    correr_menu("2\n15/03/2030 10:00\nNueva\n1\n0\n\n0\n");
    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_EQUAL_INT(2, contar(t, "\"id\":"));
        TEST_ASSERT_TRUE(strstr(t, "\"id\":5") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"id\":6") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"nota\":\"Nueva\"") != NULL);
        free(t);
    }
}

static void test_editar_solo_nota(void)
{
    escribir_storage(JSON_UNO);
    correr_menu("3\n1\n3\nNueva nota\n\n0\n");
    assert_salida_contiene("Recordatorio actualizado.");
    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_TRUE(strstr(t, "\"nota\":\"Nueva nota\"") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"nota\":\"Vieja\"") == NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"tematica\":\"Partidos\"") != NULL);
        free(t);
    }
}

static void test_editar_nota_vacia_conserva_anterior(void)
{
    escribir_storage(JSON_UNO);
    correr_menu("3\n1\n3\n\n\n0\n");
    assert_salida_contiene("Recordatorio actualizado.");
    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_TRUE(strstr(t, "\"nota\":\"Vieja\"") != NULL);
        free(t);
    }
}

static void test_editar_fecha_cambia_solo_fecha(void)
{
    escribir_storage(JSON_UNO);
    correr_menu("3\n1\n2\n20/04/2031 14:45\n\n0\n");
    assert_salida_contiene("Recordatorio actualizado.");
    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_TRUE(strstr(t, "2031") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "14:45") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "2030-01-01") == NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"nota\":\"Vieja\"") != NULL);
        free(t);
    }
}

static void test_editar_tematica_personalizada(void)
{
    escribir_storage(JSON_UNO);
    correr_menu("3\n1\n4\n7\nMi Tema\n\n0\n");
    assert_salida_contiene("Recordatorio actualizado.");
    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_TRUE(strstr(t, "\"tematica\":\"Mi Tema\"") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "Partidos") == NULL);
        free(t);
    }
}

static void test_editar_cancelar_no_modifica(void)
{
    escribir_storage(JSON_UNO);
    correr_menu("3\n1\n5\n\n0\n");
    assert_salida_contiene("Edicion cancelada.");
    assert_storage_igual(JSON_UNO);
}

static void test_editar_id_inexistente_no_modifica(void)
{
    escribir_storage(JSON_UNO);
    correr_menu("3\n99\n\n0\n");
    assert_salida_no_contiene("Recordatorio actualizado.");
    assert_storage_igual(JSON_UNO);
}

static void test_editar_sin_registros_no_hace_nada(void)
{
    limpiar_storage();
    correr_menu("3\n\n0\n");
    assert_salida_no_contiene("Recordatorio actualizado.");
    assert_storage_igual("x");
}

static void test_eliminar_confirmado_borra_solo_ese_id(void)
{
    escribir_storage(JSON_DOS);
    correr_menu("4\n1\ns\n\n0\n");
    assert_salida_contiene("Recordatorio eliminado.");
    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_EQUAL_INT(1, contar(t, "\"id\":"));
        TEST_ASSERT_TRUE(strstr(t, "\"id\":2") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"id\":1") == NULL);
        free(t);
    }
}

static void test_eliminar_cancelado_conserva_ambos(void)
{
    escribir_storage(JSON_DOS);
    correr_menu("4\n1\nn\n\n0\n");
    assert_storage_igual(JSON_DOS);
}

static void test_eliminar_id_inexistente_no_modifica(void)
{
    escribir_storage(JSON_DOS);
    correr_menu("4\n42\n\n0\n");
    assert_storage_igual(JSON_DOS);
}

static void test_filtrar_por_tematica_case_insensitive(void)
{
    const char *json =
        "[{\"id\":1,\"fecha\":\"2030-01-01 10:00\",\"nota\":\"NotaRoja\",\"tematica\":\"Partidos\",\"periodicidad\":0,\"fecha_fin\":\"\"},"
        "{\"id\":2,\"fecha\":\"2030-01-02 10:00\",\"nota\":\"NotaAzul\",\"tematica\":\"partidos\",\"periodicidad\":0,\"fecha_fin\":\"\"},"
        "{\"id\":3,\"fecha\":\"2030-01-03 10:00\",\"nota\":\"NotaVerde\",\"tematica\":\"Canchas\",\"periodicidad\":0,\"fecha_fin\":\"\"}]";
    escribir_storage(json);
    correr_menu("5\nPARTIDOS\n\n0\n");
    assert_salida_contiene("Recordatorios con temática: PARTIDOS");
    assert_salida_contiene("[1] Partidos");
    assert_salida_contiene("[2] partidos");
    assert_salida_contiene("NotaRoja");
    assert_salida_contiene("NotaAzul");
    assert_salida_no_contiene("NotaVerde");
}

static void test_filtrar_sin_coincidencias(void)
{
    escribir_storage(JSON_UNO);
    correr_menu("5\nTorneos\n\n0\n");
    assert_salida_contiene("No se encontraron recordatorios con esa temática.");
    assert_salida_no_contiene("[1]");
}

static void test_exportar_a_ruta_indicada(void)
{
    escribir_storage("[{\"id\":1,\"fecha\":\"2030-01-01 10:00\",\"nota\":\"ParaExportar\",\"tematica\":\"Partidos\",\"periodicidad\":0,\"fecha_fin\":\"\"}]");
    /* Ruta relativa corta: no se trunca al pasar por input_string. */
    crear_dir_recursivo("Exportaciones");
    const char *ruta = "Exportaciones/exp_rec.json";
    entorno_escribir(ruta, "OLD", 3);

    correr_menu("6\nExportaciones/exp_rec.json\n\n0\n");
    assert_salida_contiene("Recordatorios exportados a Exportaciones/exp_rec.json");
}

static void test_exportar_sin_registros_no_escribe(void)
{
    limpiar_storage();
    crear_dir_recursivo("Exportaciones");
    const char *ruta = "Exportaciones/exp_rec_vacio.json";
    /* Sin registros, export_recordatorios retorna antes de leer la ruta:
       el guion solo consume la linea de pausa. */
    correr_menu("6\n\n0\n");
    assert_salida_no_contiene("exportados");
    char *exp = leer_texto(ruta);
    TEST_ASSERT_NULL(exp);
    free(exp);
}

static void test_importar_fusion_asigna_ids_nuevos(void)
{
    escribir_storage("[{\"id\":5,\"fecha\":\"2030-01-01 10:00\",\"nota\":\"Existente\",\"tematica\":\"Partidos\",\"periodicidad\":0,\"fecha_fin\":\"\"}]");
    asegurar_dir_import();
    const char *imp =
        "[{\"id\":10,\"fecha\":\"2030-05-05 10:00\",\"nota\":\"ImpUno\",\"tematica\":\"Canchas\",\"periodicidad\":0,\"fecha_fin\":\"\"},"
        "{\"id\":20,\"fecha\":\"2030-06-06 10:00\",\"nota\":\"ImpDos\",\"tematica\":\"Torneos\",\"periodicidad\":0,\"fecha_fin\":\"\"}]";
    const char *ruta_imp = "Importaciones/imp_dos.json";
    entorno_escribir(ruta_imp, imp, strlen(imp));
    char *chk = leer_texto(ruta_imp);
    TEST_ASSERT_NOT_NULL(chk);
    free(chk);

    correr_menu("7\nImportaciones/imp_dos.json\n2\n\n0\n");
    assert_salida_contiene("Importación completada (fusionado).");

    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_EQUAL_INT(3, contar(t, "\"id\":"));
        TEST_ASSERT_TRUE(strstr(t, "\"id\":5") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"id\":6") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"id\":7") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"nota\":\"Existente\"") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"nota\":\"ImpUno\"") != NULL);
        TEST_ASSERT_TRUE(strstr(t, "\"nota\":\"ImpDos\"") != NULL);
        free(t);
    }
}

static void test_importar_archivo_invalido_no_cambia_storage(void)
{
    escribir_storage(JSON_UNO);
    asegurar_dir_import();
    const char *ruta_imp = "Importaciones/imp_malo.json";
    entorno_escribir(ruta_imp, "no es json", 10);
    char *chk = leer_texto(ruta_imp);
    TEST_ASSERT_NOT_NULL(chk);
    free(chk);

    correr_menu("7\nImportaciones/imp_malo.json\n\n0\n");
    assert_salida_no_contiene("Importación completada");
    assert_storage_igual(JSON_UNO);
}

static void test_importar_array_vacio_no_cambia_storage(void)
{
    escribir_storage(JSON_UNO);
    asegurar_dir_import();
    const char *ruta_imp = "Importaciones/imp_vacio.json";
    entorno_escribir(ruta_imp, "[]", 2);
    char *chk = leer_texto(ruta_imp);
    TEST_ASSERT_NOT_NULL(chk);
    free(chk);

    correr_menu("7\nImportaciones/imp_vacio.json\n\n0\n");
    assert_salida_no_contiene("Importación completada");
    assert_storage_igual(JSON_UNO);
}

static void test_agenda_lista_futuro_y_pasado(void)
{
    const char *json =
        "[{\"id\":1,\"fecha\":\"2099-01-01 10:00\",\"nota\":\"NotaFutura\",\"tematica\":\"FuturoTema\",\"periodicidad\":0,\"fecha_fin\":\"\"},"
        "{\"id\":2,\"fecha\":\"2000-01-01 10:00\",\"nota\":\"NotaPasada\",\"tematica\":\"PasadoTema\",\"periodicidad\":0,\"fecha_fin\":\"\"}]";
    escribir_storage(json);
    correr_menu("8\n\n0\n");
    assert_salida_contiene("=== Agenda: Próximos eventos ===");
    assert_salida_contiene("2099-01-01 10:00 | Recordatorio - FuturoTema");
    assert_salida_contiene("    NotaFutura");
    assert_salida_contiene("=== Agenda: Eventos pasados ===");
    assert_salida_contiene("2000-01-01 10:00 | Recordatorio - PasadoTema");
    assert_salida_contiene("    NotaPasada");
}

static void test_agenda_vacia(void)
{
    limpiar_storage();
    correr_menu("8\n\n0\n");
    assert_salida_contiene("No hay entradas en la agenda.");
    assert_storage_igual("x");
}

static void test_recurrente_diario_ayer_genera_hoy(void)
{
    char ayer[64];
    char hoy[64];
    fecha_relativa(-1, ayer, sizeof(ayer));
    fecha_relativa(0, hoy, sizeof(hoy));
    char json[512];
    snprintf(json, sizeof(json),
             "[{\"id\":1,\"fecha\":\"%s\",\"nota\":\"Rec\",\"tematica\":\"Partidos\",\"periodicidad\":1,\"fecha_fin\":\"\"}]",
             ayer);
    escribir_storage(json);
    correr_menu("9\n\n0\n");
    assert_salida_contiene("Se generaron 1 recordatorio(s) recurrente(s) para hoy.");
    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_EQUAL_INT(2, contar(t, "\"id\":"));
        TEST_ASSERT_TRUE(strstr(t, "\"id\":2") != NULL);
        TEST_ASSERT_TRUE(strstr(t, ayer) != NULL);
        char pref[128];
        snprintf(pref, sizeof(pref), "\"fecha\":\"%.10s", hoy);
        TEST_ASSERT_TRUE(strstr(t, pref) != NULL);
        TEST_ASSERT_EQUAL_INT(2, contar(t, "\"nota\":\"Rec\""));
        free(t);
    }
}

static void test_recurrente_semanal_hace_siete_dias(void)
{
    char hace7[64];
    char hoy[64];
    fecha_relativa(-7, hace7, sizeof(hace7));
    fecha_relativa(0, hoy, sizeof(hoy));
    char json[512];
    snprintf(json, sizeof(json),
             "[{\"id\":1,\"fecha\":\"%s\",\"nota\":\"Sem\",\"tematica\":\"Canchas\",\"periodicidad\":2,\"fecha_fin\":\"\"}]",
             hace7);
    escribir_storage(json);
    correr_menu("9\n\n0\n");
    assert_salida_contiene("Se generaron 1 recordatorio(s) recurrente(s) para hoy.");
    char *t = leer_storage();
    TEST_ASSERT_NOT_NULL(t);
    if (t)
    {
        TEST_ASSERT_EQUAL_INT(2, contar(t, "\"id\":"));
        TEST_ASSERT_TRUE(strstr(t, "\"id\":2") != NULL);
        char pref[128];
        snprintf(pref, sizeof(pref), "\"fecha\":\"%.10s", hoy);
        TEST_ASSERT_TRUE(strstr(t, pref) != NULL);
        free(t);
    }
}

static void test_recurrente_no_genera_cuando_no_corresponde(void)
{
    char ayer[64];
    char hoy[64];
    char futuro[64];
    char hace3[64];
    char hace5[64];
    fecha_relativa(-1, ayer, sizeof(ayer));
    fecha_relativa(0, hoy, sizeof(hoy));
    fecha_relativa(2, futuro, sizeof(futuro));
    fecha_relativa(-3, hace3, sizeof(hace3));
    fecha_relativa(-5, hace5, sizeof(hace5));
    char json[1024];
    snprintf(json, sizeof(json),
             "[{\"id\":1,\"fecha\":\"%s\",\"nota\":\"A\",\"tematica\":\"T\",\"periodicidad\":0,\"fecha_fin\":\"\"},"
             "{\"id\":2,\"fecha\":\"%s\",\"nota\":\"B\",\"tematica\":\"T\",\"periodicidad\":1,\"fecha_fin\":\"\"},"
             "{\"id\":3,\"fecha\":\"%s\",\"nota\":\"C\",\"tematica\":\"T\",\"periodicidad\":1,\"fecha_fin\":\"\"},"
             "{\"id\":4,\"fecha\":\"%s\",\"nota\":\"D\",\"tematica\":\"T\",\"periodicidad\":1,\"fecha_fin\":\"%s\"}]",
             ayer, hoy, futuro, hace3, hace5);
    escribir_storage(json);
    correr_menu("9\n\n0\n");
    assert_salida_contiene("No hay recordatorios recurrentes pendientes para hoy.");
    assert_storage_igual(json);
}

static void test_recurrente_sin_registros_no_hace_nada(void)
{
    limpiar_storage();
    correr_menu("9\n\n0\n");
    assert_salida_no_contiene("Se generaron");
    assert_storage_igual("x");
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
    if (!entorno_abrir("recordatorios_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_listar_muestra_periodicidad_y_fecha_fin);
    RUN_TEST(test_listar_sin_registros_no_muestra_items);
    RUN_TEST(test_agregar_una_vez_guarda_json);
    RUN_TEST(test_agregar_diaria_pide_fecha_fin);
    RUN_TEST(test_agregar_usa_siguiente_id_libre);
    RUN_TEST(test_editar_solo_nota);
    RUN_TEST(test_editar_nota_vacia_conserva_anterior);
    RUN_TEST(test_editar_fecha_cambia_solo_fecha);
    RUN_TEST(test_editar_tematica_personalizada);
    RUN_TEST(test_editar_cancelar_no_modifica);
    RUN_TEST(test_editar_id_inexistente_no_modifica);
    RUN_TEST(test_editar_sin_registros_no_hace_nada);
    RUN_TEST(test_eliminar_confirmado_borra_solo_ese_id);
    RUN_TEST(test_eliminar_cancelado_conserva_ambos);
    RUN_TEST(test_eliminar_id_inexistente_no_modifica);
    RUN_TEST(test_filtrar_por_tematica_case_insensitive);
    RUN_TEST(test_filtrar_sin_coincidencias);
    RUN_TEST(test_exportar_a_ruta_indicada);
    RUN_TEST(test_exportar_sin_registros_no_escribe);
    RUN_TEST(test_importar_fusion_asigna_ids_nuevos);
    RUN_TEST(test_importar_archivo_invalido_no_cambia_storage);
    RUN_TEST(test_importar_array_vacio_no_cambia_storage);
    RUN_TEST(test_agenda_lista_futuro_y_pasado);
    RUN_TEST(test_agenda_vacia);
    RUN_TEST(test_recurrente_diario_ayer_genera_hoy);
    RUN_TEST(test_recurrente_semanal_hace_siete_dias);
    RUN_TEST(test_recurrente_no_genera_cuando_no_corresponde);
    RUN_TEST(test_recurrente_sin_registros_no_hace_nada);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
