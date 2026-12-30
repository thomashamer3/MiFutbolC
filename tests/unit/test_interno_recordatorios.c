/* recordatorios.c por dentro: JSON incompleto, guardados que fallan, fechas limite y agenda. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"
#include "utils.h"
#include "export_partidos_helpers.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static size_t falso_fread(void *destino, size_t tam, size_t n, FILE *f)
{
    return FALLA(fread) ? 0 : fread(destino, tam, n, f);
}

static void *falso_realloc(void *p, size_t tam)
{
    return FALLA(realloc) ? NULL : realloc(p, tam);
}

static int falso_escribir_atomico(const char *ruta, const void *datos, size_t largo)
{
    return FALLA(app_escribir_archivo_atomico) ? 0 : app_escribir_archivo_atomico(ruta, datos, largo);
}

static errno_t falso_localtime_s(struct tm *t, const time_t *cuando)
{
    return FALLA(localtime_s) ? 1 : localtime_s(t, cuando);
}

/* Cual llamada a mktime falla (1 = la proxima). */
static int g_mktime;

static time_t falso_mktime(struct tm *t)
{
    if (FALLA(mktime))
    {
        g_mktime--;
        if (g_mktime == 0)
        {
            return (time_t)-1;
        }
    }
    return mktime(t);
}

static int falso_input_int_rango(const char *msg, int min, int max)
{
    return FALLA(input_int_rango) ? 0 : input_int_rango(msg, min, max);
}

/* Una fila de partido con todas las columnas en NULL, como en una base danada. */
static sqlite3_stmt *falso_prepare_partido_query(const char *orden)
{
    if (!FALLA(prepare_partido_query))
    {
        return prepare_partido_query(orden);
    }
    sqlite3_stmt *stmt = NULL;
    sqlite3_prepare_v2(db, "SELECT NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL", -1,
                       &stmt, NULL);
    return stmt;
}

#define fread falso_fread
#define realloc falso_realloc
#define app_escribir_archivo_atomico falso_escribir_atomico
#define localtime_s falso_localtime_s
#define mktime falso_mktime
#define input_int_rango falso_input_int_rango
#define prepare_partido_query falso_prepare_partido_query
#include "../../recordatorios.c"
#undef fread
#undef realloc
#undef localtime_s
#undef mktime

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static void guardado(const char *json)
{
    entorno_escribir(recordatorios_ruta(), json, strlen(json));
}

/* El archivo de recordatorios es exactamente @p esperado. */
static void quedo(const char *esperado)
{
    char *texto = entorno_leer(recordatorios_ruta(), NULL);
    TEST_ASSERT_NOT_NULL(texto);
    TEST_ASSERT_EQUAL_STRING(esperado, texto);
    free(texto);
}

static void fecha_hace(int dias, char *out, size_t tam)
{
    time_t t = time(NULL) - (time_t)dias * 86400;
    struct tm tm;
    localtime_s(&tm, &t);
    strftime(out, tam, "%Y-%m-%d %H:%M", &tm);
}

#define UNO "[{\"id\":1,\"fecha\":\"2030-01-02 10:00\",\"nota\":\"n\",\"tematica\":\"Torneos\"," \
    "\"periodicidad\":0,\"fecha_fin\":\"\"}]"

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    remove(recordatorios_ruta());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_memoria_fallar(0, 0);
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_largo_con_tope(void)
{
    TEST_ASSERT_EQUAL_UINT(0, safe_strlen_s(NULL, 5));
    TEST_ASSERT_EQUAL_UINT(2, safe_strlen_s("abc", 2));
    TEST_ASSERT_EQUAL_UINT(3, safe_strlen_s("abc", 9));
}

static void test_una_lectura_vacia_no_deja_basura(void)
{
    guardado(UNO);
    g_falla = "fread";
    char *texto = read_text_file(recordatorios_ruta());
    TEST_ASSERT_NOT_NULL(texto);
    TEST_ASSERT_EQUAL_STRING("", texto);
    free(texto);
}

static void test_campos_ausentes_o_de_otro_tipo_toman_su_valor_inicial(void)
{
    guardado("[{},{\"id\":\"9\",\"fecha\":1,\"nota\":2,\"tematica\":3,\"periodicidad\":\"2\","
             "\"fecha_fin\":4},7]");
    int n = 0;
    Reminder *arr = load_reminders(&n);
    TEST_ASSERT_EQUAL_INT(3, n);
    for (int i = 0; i < n; i++)
    {
        TEST_ASSERT_EQUAL_INT(i + 1, (int)arr[i].id);
        TEST_ASSERT_EQUAL_STRING("", arr[i].fecha);
        TEST_ASSERT_EQUAL_STRING("", arr[i].nota);
        TEST_ASSERT_EQUAL_STRING("", arr[i].tematica);
        TEST_ASSERT_EQUAL_STRING("", arr[i].fecha_fin);
        TEST_ASSERT_EQUAL_INT(PERIODICIDAD_UNA_VEZ, arr[i].periodicidad);
    }
    free(arr);
}

static void test_un_archivo_que_no_es_una_lista_no_se_carga(void)
{
    int n = 7;
    TEST_ASSERT_NULL(load_reminders_from_path(NULL, &n));
    TEST_ASSERT_NULL(load_reminders_from_path("x", NULL));
    TEST_ASSERT_EQUAL_INT(7, n);
    static const char *const malos[] = {"{}", "esto no es JSON"};
    for (int i = 0; i < 2; i++)
    {
        guardado(malos[i]);
        TEST_ASSERT_NULL(load_reminders(&n));
        TEST_ASSERT_EQUAL_INT(-1, n);
    }
}

static void test_sin_memoria_no_se_reescribe_el_archivo(void)
{
    Reminder r = {.id = 2, .fecha = "f", .nota = "n", .tematica = "t", .fecha_fin = ""};
    guardado(UNO);
    TEST_ASSERT_EQUAL_INT(0, save_reminders(NULL, 1));
    quedo(UNO);
    int fallos = 0;
    for (int n = 1; n < 60; n++)
    {
        mock_memoria_fallar(n, 0);
        int ok = save_reminders(&r, 1);
        mock_memoria_fallar(0, 0);
        if (ok)
        {
            break;
        }
        fallos++;
        quedo(UNO);
    }
    TEST_ASSERT_GREATER_THAN_INT(8, fallos);
    quedo("[{\"id\":2,\"fecha\":\"f\",\"nota\":\"n\",\"tematica\":\"t\",\"periodicidad\":0,"
          "\"fecha_fin\":\"\"}]");
}

static void test_el_id_nuevo_sigue_al_mayor(void)
{
    Reminder arr[2] = {{.id = 5}, {.id = 3}};
    TEST_ASSERT_EQUAL_INT(6, (int)obtener_siguiente_id_local(arr, 2));
}

static char g_tema[MAX_TEMATICA];

static void pedir_tema(void)
{
    elegir_tematica(g_tema, sizeof(g_tema));
}

static void test_una_tematica_fuera_de_la_lista_es_general(void)
{
    g_falla = "input_int_rango";
    mono_guion(pedir_tema, "");
    TEST_ASSERT_EQUAL_STRING("General", g_tema);
}

static void agregar(void)
{
    agregar_recordatorio();
}

static void test_recurrente_con_y_sin_fecha_de_fin(void)
{
    /* Enter deja la repeticion sin fin; antes ponia la fecha de hoy. */
    mono_guion(agregar, "01/01/2030 10:00\ncero\n1\n1\n\n");
    int n = 0;
    Reminder *arr = load_reminders(&n);
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_STRING("", arr[0].fecha_fin);
    free(arr);
    remove(recordatorios_ruta());
    /* La entrada se corta antes de la fecha de fin: queda sin fin. */
    mono_guion(agregar, "01/01/2030 10:00\nuno\n1\n1\n");
    mono_guion(agregar, "01/01/2030 10:00\ndos\n1\n1\nmanana\n31/12/2030 10:00\n");
    TEST_ASSERT_TRUE(contiene("Fecha invalida"));
    arr = load_reminders(&n);
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_STRING("", arr[0].fecha_fin);
    TEST_ASSERT_EQUAL_STRING("2030-12-31 10:00", arr[1].fecha_fin);
    TEST_ASSERT_EQUAL_INT(PERIODICIDAD_DIARIO, arr[1].periodicidad);
    free(arr);
}

static void test_editar_sin_recordatorio_o_sin_tema(void)
{
    editar_fecha_recordatorio(NULL);
    editar_nota_recordatorio(NULL);
    editar_tematica_recordatorio(NULL);
    guardado(UNO);
    /* Solo tematica, "Otra" y sin escribir nada: conserva la anterior. */
    mono_guion(editar_recordatorio, "1\n4\n7\n\n");
    quedo(UNO);
    TEST_ASSERT_TRUE(contiene("Recordatorio actualizado"));
}

static void test_editar_o_borrar_una_lista_vacia(void)
{
    guardado("[]");
    mono_guion(editar_recordatorio, "1\n1\n");
    TEST_ASSERT_FALSE(contiene("Ingrese ID"));
    mono_guion(eliminar_recordatorio, "1\ns\n");
    TEST_ASSERT_FALSE(contiene("Ingrese ID"));
    quedo("[]");
}

static void test_cada_opcion_de_edicion_pide_solo_lo_suyo(void)
{
    static const struct
    {
        const char *teclas;
        int fecha;
        int nota;
        int tema;
    } casos[] = {{"1\n2\n\n", 1, 0, 0}, {"1\n3\n\n", 0, 1, 0}, {"1\n4\n1\n", 0, 0, 1},
                 {"1\n1\n\n\n1\n", 1, 1, 1}};
    for (int i = 0; i < 4; i++)
    {
        guardado(UNO);
        mono_guion(editar_recordatorio, casos[i].teclas);
        TEST_ASSERT_EQUAL_INT(casos[i].fecha, contiene("Nueva fecha"));
        TEST_ASSERT_EQUAL_INT(casos[i].nota, contiene("Nueva nota"));
        TEST_ASSERT_EQUAL_INT(casos[i].tema, contiene("Elija temática"));
    }
}

static void test_si_no_se_puede_guardar_se_avisa_y_queda_igual(void)
{
    guardado(UNO);
    g_falla = "app_escribir_archivo_atomico";
    mono_guion(editar_recordatorio, "1\n3\notra\n");
    TEST_ASSERT_FALSE(contiene("Recordatorio actualizado"));
    TEST_ASSERT_TRUE(contiene("actualizar"));
    mono_guion(eliminar_recordatorio, "1\ns\n");
    TEST_ASSERT_FALSE(contiene("Recordatorio eliminado"));
    TEST_ASSERT_TRUE(contiene("eliminar"));
    mono_guion(export_recordatorios, "salida.json\n");
    TEST_ASSERT_FALSE(contiene("exportados a"));
    TEST_ASSERT_TRUE(contiene("exportar"));

    entorno_escribir("entrada.json", UNO, strlen(UNO));
    mono_guion(import_recordatorios, "entrada.json\n1\n");
    TEST_ASSERT_FALSE(contiene("completada"));
    TEST_ASSERT_TRUE(contiene("guardar"));
    mono_guion(import_recordatorios, "entrada.json\n2\n");
    TEST_ASSERT_FALSE(contiene("completada"));
    TEST_ASSERT_TRUE(contiene("importar"));
    quedo(UNO);
}

static void test_importar_reemplazando(void)
{
    guardado("[{\"id\":9}]");
    entorno_escribir("entrada.json", UNO, strlen(UNO));
    mono_guion(import_recordatorios, "entrada.json\n1\n");
    TEST_ASSERT_TRUE(contiene("(reemplazado)"));
    quedo(UNO);
}

static void test_sin_memoria_para_las_repeticiones_no_toca_el_archivo(void)
{
    guardado(UNO);
    int n = 0;
    mock_memoria_fallar(1000, 0);
    free(load_reminders(&n));
    long lectura = mock_memoria_reservas();
    mock_memoria_fallar(lectura + 1, 0);
    mono_guion(verificar_recordatorios_recurrentes, "\n");
    mock_memoria_fallar(0, 0);
    TEST_ASSERT_TRUE(contiene("memoria"));
    quedo(UNO);
}

static void test_filtrar_muestra_cada_cuanto_se_repite(void)
{
    guardado("[{\"id\":1,\"tematica\":\"Torneos\",\"periodicidad\":2}]");
    mono_guion(filtrar_por_tematica, "torneos\n");
    TEST_ASSERT_TRUE(contiene("Torneos (Semanal)"));
}

static void test_fusionar_numera_despues_del_mayor(void)
{
    Reminder nuevo = {.id = 1, .nota = "z"};
    int n = 0;
    /* Sin archivo previo quedan solo los importados. */
    TEST_ASSERT_TRUE(merge_and_save_reminders(&nuevo, 1));
    guardado("[{\"id\":9},{\"id\":4}]");
    TEST_ASSERT_TRUE(merge_and_save_reminders(&nuevo, 1));
    Reminder *arr = load_reminders(&n);
    TEST_ASSERT_EQUAL_INT(3, n);
    TEST_ASSERT_EQUAL_INT(10, (int)arr[2].id);
    free(arr);
}

static void test_fusionar_sin_memoria_no_pierde_nada(void)
{
    Reminder nuevo = {.id = 1};
    guardado(UNO);
    int fallos = 0;
    mock_memoria_fallar(1000, 0);
    int n = 0;
    free(load_reminders(&n));
    long lectura = mock_memoria_reservas();
    /* La reserva siguiente a la lectura es la del arreglo fusionado. */
    mock_memoria_fallar(lectura + 1, 0);
    fallos += !merge_and_save_reminders(&nuevo, 1);
    mock_memoria_fallar(0, 0);
    TEST_ASSERT_EQUAL_INT(1, fallos);
    quedo(UNO);
}

static void test_sin_reloj_ninguna_fecha_es_hoy(void)
{
    struct tm tm = {.tm_year = 70, .tm_mday = 2};
    g_falla = "localtime_s";
    TEST_ASSERT_EQUAL_INT(0, fecha_coincide_con_hoy(&tm));
    TEST_ASSERT_EQUAL_INT(0, fecha_previo_o_hoy(&tm));
}

static void test_sumar_dias_y_meses(void)
{
    char out[MAX_FECHA] = "x";
    TEST_ASSERT_EQUAL_INT(0, agregar_dias_a_fecha("sin fecha", 1, out, sizeof(out)));
    TEST_ASSERT_EQUAL_INT(0, agregar_meses_a_fecha("sin fecha", 1, out, sizeof(out)));
    g_falla = "mktime";
    g_mktime = 1;
    TEST_ASSERT_EQUAL_INT(0, agregar_dias_a_fecha("2024-01-31 10:00", 1, out, sizeof(out)));
    for (int cual = 1; cual <= 2; cual++)
    {
        g_mktime = cual;
        TEST_ASSERT_EQUAL_INT(0, agregar_meses_a_fecha("2024-01-31 10:00", 1, out, sizeof(out)));
    }
    g_falla = "localtime_s";
    TEST_ASSERT_EQUAL_INT(0, agregar_dias_a_fecha("2024-01-31 10:00", 1, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("x", out);
    g_falla = NULL;
    TEST_ASSERT_EQUAL_INT(1, agregar_meses_a_fecha("2024-01-31 10:00", 1, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("2024-02-29 10:00", out);
}

static void test_textos_vacios_y_periodicidad_desconocida(void)
{
    TEST_ASSERT_TRUE(fecha_str_vacia_o_nula(NULL));
    TEST_ASSERT_TRUE(fecha_str_vacia_o_nula(""));
    TEST_ASSERT_FALSE(fecha_str_vacia_o_nula("a"));
    TEST_ASSERT_EQUAL_INT(1, periodicidad_a_dias(PERIODICIDAD_DIARIO));
    TEST_ASSERT_EQUAL_INT(30, periodicidad_a_dias(PERIODICIDAD_MENSUAL));
    TEST_ASSERT_EQUAL_INT(0, periodicidad_a_dias(PERIODICIDAD_UNA_VEZ));
    TEST_ASSERT_EQUAL_INT(0, periodicidad_a_dias(9));
    TEST_ASSERT_EQUAL_INT(0, fecha_str_es_hoy("sin fecha"));
    Reminder r = {.fecha = "sin fecha", .fecha_fin = "2020-01-01"};
    TEST_ASSERT_EQUAL_INT(0, reminder_expirado(&r));
}

static void test_una_repeticion_que_no_se_puede_calcular_se_abandona(void)
{
    Reminder r = {.fecha = "sin fecha", .periodicidad = PERIODICIDAD_DIARIO};
    char out[MAX_FECHA] = "";
    TEST_ASSERT_EQUAL_INT(0, repeticion_de_hoy(&r, 1, out, sizeof(out)));
    r.periodicidad = PERIODICIDAD_MENSUAL;
    TEST_ASSERT_EQUAL_INT(0, repeticion_de_hoy(&r, 30, out, sizeof(out)));
    /* Una fecha que no entra en el destino queda ilegible. */
    r.periodicidad = PERIODICIDAD_DIARIO;
    fecha_hace(2, r.fecha, sizeof(r.fecha));
    TEST_ASSERT_EQUAL_INT(0, repeticion_de_hoy(&r, 1, out, 3));
}

static void test_agrandar_el_arreglo(void)
{
    int capacidad = INT_MAX;
    Reminder *arr = NULL;
    TEST_ASSERT_EQUAL_INT(0, expand_array_if_full(&arr, INT_MAX, &capacidad));
    TEST_ASSERT_EQUAL_INT(INT_MAX, capacidad);
    capacidad = 2;
    g_falla = "realloc";
    TEST_ASSERT_EQUAL_INT(0, expand_array_if_full(&arr, 2, &capacidad));
    TEST_ASSERT_EQUAL_INT(2, capacidad);
    g_falla = NULL;
    TEST_ASSERT_EQUAL_INT(1, expand_array_if_full(&arr, 2, &capacidad));
    TEST_ASSERT_EQUAL_INT(4, capacidad);
    free(arr);
}

static void diarios_de_ayer(int cuantos, int periodicidad)
{
    char ayer[MAX_FECHA];
    Reminder arr[32] = {0};
    fecha_hace(1, ayer, sizeof(ayer));
    for (int i = 0; i < cuantos; i++)
    {
        arr[i].id = i + 1;
        arr[i].periodicidad = periodicidad;
        snprintf(arr[i].fecha, MAX_FECHA, "%s", ayer);
    }
    TEST_ASSERT_TRUE(save_reminders(arr, cuantos));
}

static int cuantos_hay(void)
{
    int n = 0;
    free(load_reminders(&n));
    return n;
}

static void test_una_periodicidad_desconocida_no_genera_nada(void)
{
    diarios_de_ayer(1, 5);
    mono_guion(verificar_recordatorios_recurrentes, "\n");
    TEST_ASSERT_TRUE(contiene("No hay recordatorios recurrentes pendientes"));
    TEST_ASSERT_EQUAL_INT(1, cuantos_hay());
}

static void test_sin_memoria_para_mas_repeticiones_guarda_las_hechas(void)
{
    diarios_de_ayer(17, PERIODICIDAD_DIARIO);
    g_falla = "realloc";
    mono_guion(verificar_recordatorios_recurrentes, "\n\n");
    TEST_ASSERT_TRUE(contiene("Se generaron 16"));
    TEST_ASSERT_EQUAL_INT(33, cuantos_hay());
}

static void test_repeticiones_que_no_se_pueden_guardar_se_avisan(void)
{
    diarios_de_ayer(1, PERIODICIDAD_DIARIO);
    g_falla = "app_escribir_archivo_atomico";
    mono_guion(verificar_recordatorios_recurrentes, "\n\n");
    TEST_ASSERT_TRUE(contiene("guardar"));
    TEST_ASSERT_EQUAL_INT(1, cuantos_hay());
}

static void test_leer_fechas_de_los_dos_formatos(void)
{
    static const struct
    {
        const char *texto;
        int hora;
        int minuto;
    } casos[] = {{"2024-03-05", 0, 0},       {"2024-03-05 07", 7, 0},  {"2024-03-05 07:09", 7, 9},
                 {"05/03/2024", 0, 0},       {"05/03/2024 07", 7, 0},  {"05/03/2024 07:09", 7, 9}};
    struct tm t;
    TEST_ASSERT_EQUAL_INT(0, parse_storage_datetime_to_tm(NULL, &t));
    TEST_ASSERT_EQUAL_INT(0, parse_storage_datetime_to_tm("2024-03-05", NULL));
    for (int i = 0; i < 6; i++)
    {
        TEST_ASSERT_EQUAL_INT(1, parse_storage_datetime_to_tm(casos[i].texto, &t));
        TEST_ASSERT_EQUAL_INT_MESSAGE(124, t.tm_year, casos[i].texto);
        TEST_ASSERT_EQUAL_INT_MESSAGE(2, t.tm_mon, casos[i].texto);
        TEST_ASSERT_EQUAL_INT_MESSAGE(5, t.tm_mday, casos[i].texto);
        TEST_ASSERT_EQUAL_INT_MESSAGE(casos[i].hora, t.tm_hour, casos[i].texto);
        TEST_ASSERT_EQUAL_INT_MESSAGE(casos[i].minuto, t.tm_min, casos[i].texto);
    }
}

static void test_una_agenda_que_no_puede_crecer_lo_dice(void)
{
    AgendaItem *items = NULL;
    AgendaItem item = {0};
    size_t topes[] = {SIZE_MAX, SIZE_MAX / 4};
    for (int i = 0; i < 2; i++)
    {
        size_t cap = topes[i];
        size_t n = topes[i];
        TEST_ASSERT_EQUAL_INT(0, append_agenda_item(&items, &cap, &n, &item));
        TEST_ASSERT_NULL(items);
        TEST_ASSERT_EQUAL_UINT(topes[i], n);
    }
    guardado(UNO);
    size_t cap = SIZE_MAX;
    size_t n = SIZE_MAX;
    TEST_ASSERT_EQUAL_INT(0, add_reminders_to_items(&items, &cap, &n));

    diarios_de_ayer(17, PERIODICIDAD_UNA_VEZ);
    g_falla = "realloc";
    mono_guion(mostrar_agenda, "\n");
    TEST_ASSERT_TRUE(contiene("memoria"));
    TEST_ASSERT_FALSE(contiene("=== Agenda"));
}

static void test_un_partido_sin_datos_se_muestra_con_valores_neutros(void)
{
    AgendaItem *items = NULL;
    size_t cap = 0;
    size_t n = 0;
    g_falla = "prepare_partido_query";
    TEST_ASSERT_EQUAL_INT(1, add_partidos_to_items(&items, &cap, &n));
    TEST_ASSERT_EQUAL_UINT(1, n);
    TEST_ASSERT_NOT_NULL(items);
    TEST_ASSERT_EQUAL_STRING("Cancha - ", items[0].titulo);
    TEST_ASSERT_EQUAL_STRING("Resultado:  ", items[0].detalle);
    TEST_ASSERT_EQUAL_STRING("", items[0].fechastr);
    TEST_ASSERT_EQUAL_INT(0, (int)items[0].ts);
    free(items);
}

/* Agregar o unir sobre un archivo ilegible guardaba solo lo nuevo. */
static void test_un_archivo_ilegible_no_se_pisa(void)
{
    Reminder nuevo = {.id = 1, .nota = "z"};
    guardado("[{\"id\":1");
    mono_guion(agregar, "01/01/2030 10:00\nuno\n1\n0\n");
    TEST_ASSERT_TRUE(contiene("No se pudo leer"));
    TEST_ASSERT_FALSE(contiene("Recordatorio agregado"));
    quedo("[{\"id\":1");
    TEST_ASSERT_FALSE(merge_and_save_reminders(&nuevo, 1));
    quedo("[{\"id\":1");
    /* Un archivo vacio no tiene nada que perder. */
    guardado("");
    TEST_ASSERT_TRUE(merge_and_save_reminders(&nuevo, 1));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_recordatorios"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_largo_con_tope);
    RUN_TEST(test_una_lectura_vacia_no_deja_basura);
    RUN_TEST(test_campos_ausentes_o_de_otro_tipo_toman_su_valor_inicial);
    RUN_TEST(test_un_archivo_que_no_es_una_lista_no_se_carga);
    RUN_TEST(test_sin_memoria_no_se_reescribe_el_archivo);
    RUN_TEST(test_el_id_nuevo_sigue_al_mayor);
    RUN_TEST(test_una_tematica_fuera_de_la_lista_es_general);
    RUN_TEST(test_recurrente_con_y_sin_fecha_de_fin);
    RUN_TEST(test_editar_sin_recordatorio_o_sin_tema);
    RUN_TEST(test_editar_o_borrar_una_lista_vacia);
    RUN_TEST(test_cada_opcion_de_edicion_pide_solo_lo_suyo);
    RUN_TEST(test_si_no_se_puede_guardar_se_avisa_y_queda_igual);
    RUN_TEST(test_importar_reemplazando);
    RUN_TEST(test_sin_memoria_para_las_repeticiones_no_toca_el_archivo);
    RUN_TEST(test_filtrar_muestra_cada_cuanto_se_repite);
    RUN_TEST(test_fusionar_numera_despues_del_mayor);
    RUN_TEST(test_fusionar_sin_memoria_no_pierde_nada);
    RUN_TEST(test_sin_reloj_ninguna_fecha_es_hoy);
    RUN_TEST(test_sumar_dias_y_meses);
    RUN_TEST(test_textos_vacios_y_periodicidad_desconocida);
    RUN_TEST(test_una_repeticion_que_no_se_puede_calcular_se_abandona);
    RUN_TEST(test_agrandar_el_arreglo);
    RUN_TEST(test_una_periodicidad_desconocida_no_genera_nada);
    RUN_TEST(test_sin_memoria_para_mas_repeticiones_guarda_las_hechas);
    RUN_TEST(test_repeticiones_que_no_se_pueden_guardar_se_avisan);
    RUN_TEST(test_leer_fechas_de_los_dos_formatos);
    RUN_TEST(test_una_agenda_que_no_puede_crecer_lo_dice);
    RUN_TEST(test_un_partido_sin_datos_se_muestra_con_valores_neutros);
    RUN_TEST(test_un_archivo_ilegible_no_se_pisa);
    entorno_cerrar();
    return UNITY_END();
}
