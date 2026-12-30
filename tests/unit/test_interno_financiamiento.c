/* financiamiento.c por dentro: categorias, partidos sin datos, presupuesto con la base ocupada y
 * exportacion de campos vacios. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "utils.h"

static const char *falso_get_export_dir(void)
{
    return FALLA(get_export_dir) ? NULL : get_export_dir();
}

#define get_export_dir falso_get_export_dir
/* El menu de presupuestos de verdad solo se compila sin UNIT_TEST. */
#undef UNIT_TEST // NOSONAR: compila la version de la app, sin los ganchos de prueba
#include "../../financiamiento.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef get_export_dir

static TransaccionFinanciera g_t;
static int g_res;
static int g_a;

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

static void sembrar_partido(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja');"
                "INSERT INTO cancha(id, nombre) VALUES(1, 'Norte');"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id) "
                "VALUES(5, 1, '2026-01-02 10:00', 2, 1, 1)");
}

static void presupuesto_del_mes(int total, int limite, int alertas)
{
    char mes[8];
    char sql[300];
    obtener_mes_anio_actual(mes);
    snprintf(sql, sizeof(sql),
             "INSERT INTO presupuesto_mensual(mes_anio, presupuesto_total, limite_gasto, "
             "alertas_habilitadas, fecha_creacion, fecha_modificacion) "
             "VALUES('%s', %d, %d, %d, 'x', 'x')",
             mes, total, limite, alertas);
    entorno_sql(sql);
}

static void movimiento(int tipo, int monto)
{
    char fecha[11];
    char sql[300];
    obtener_fecha_actual(fecha);
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento(fecha, tipo, categoria, descripcion, monto) "
             "VALUES('%s', %d, 0, 'm', %d)",
             fecha, tipo, monto);
    entorno_sql(sql);
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    memset(&g_t, 0, sizeof(g_t));
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_nombre_de_cada_categoria(void)
{
    const char *nombres[] = {"Transporte", "Equipamiento", "Cuotas",   "Torneos",
                             "Arbitraje",  "Canchas",      "Medicina", "Otros"};
    const CategoriaFinanciera valores[] = {TRANSPORTE, EQUIPAMIENTO, CUOTAS,   TORNEOS,
                                           ARBITRAJE,  CANCHAS,      MEDICINA, OTROS};
    for (int i = 0; i < 8; i++)
    {
        TEST_ASSERT_EQUAL_STRING(nombres[i], get_nombre_categoria(valores[i]));
    }
    TEST_ASSERT_EQUAL_STRING("Desconocido", get_nombre_categoria((CategoriaFinanciera)99));
}

static void categoria(void)
{
    g_res = seleccionar_categoria_transaccion(&g_t);
}

static void test_cada_numero_elige_su_categoria(void)
{
    const CategoriaFinanciera valores[] = {TRANSPORTE, EQUIPAMIENTO, CUOTAS,   TORNEOS,
                                           ARBITRAJE,  CANCHAS,      MEDICINA, OTROS};
    char entrada[8];
    for (int i = 0; i < 8; i++)
    {
        snprintf(entrada, sizeof(entrada), "%d\n", i + 1);
        g_t.categoria = (CategoriaFinanciera)99;
        mono_guion(categoria, entrada);
        TEST_ASSERT_EQUAL_INT(1, g_res);
        TEST_ASSERT_EQUAL_INT(valores[i], g_t.categoria);
    }
    g_t.categoria = (CategoriaFinanciera)99;
    mono_guion(categoria, "9\n\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_INT(99, g_t.categoria);
}

static void mostrar_nada(void)
{
    mostrar_transaccion(NULL);
}

static void test_mostrar_sin_transaccion(void)
{
    mono_guion(mostrar_nada, "");
    TEST_ASSERT_TRUE(contiene("Puntero de transaccion nulo"));
    TEST_ASSERT_FALSE(contiene("ID:"));
}

static void precio(void)
{
    g_res = verificar_partido_precio_asignado(g_a);
}

static void test_un_precio_que_no_se_puede_leer_deja_seguir(void)
{
    sembrar_partido();
    entorno_sql("UPDATE partido SET precio = 100 WHERE id = 5");
    g_a = 5;
    mono_guion(precio, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    mock_base_fallar(1, 0);
    mono_guion(precio, "\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    g_a = 99;
    mono_guion(precio, "\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_FALSE(contiene("ya tiene un precio"));
}

static void test_item_de_un_partido_que_no_se_puede_leer(void)
{
    sembrar_partido();
    mock_base_fallar(1, 0);
    construir_item_partido(&g_t, 5);
    TEST_ASSERT_EQUAL_STRING("Partido ID: 5", g_t.item_especifico);
    construir_item_partido(&g_t, 6);
    TEST_ASSERT_EQUAL_STRING("Partido ID: 6 (no encontrado)", g_t.item_especifico);
}

static void item(void)
{
    g_res = completar_item_especifico(&g_t);
}

static void test_elegir_el_partido_de_una_cancha(void)
{
    sembrar_partido();
    g_t.tipo = GASTO;
    g_t.categoria = CANCHAS;
    g_res = 9;
    mono_guion(item, "0\n0\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("", g_t.item_especifico);
    mono_guion(item, "0\n99\n5\n\n");
    TEST_ASSERT_TRUE(contiene("ID de partido invalido"));
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_NOT_NULL(strstr(g_t.item_especifico, "Cancha:Norte"));
}

static void test_cortar_el_resultado_de_un_item_vacio(void)
{
    char vacio[4] = "";
    truncar_resultado_partido(NULL);
    truncar_resultado_partido(vacio);
    TEST_ASSERT_EQUAL_STRING("", vacio);
}

static void test_el_menu_de_presupuestos_avisa_al_entrar(void)
{
    presupuesto_del_mes(1000, 100, 1);
    movimiento(GASTO, 500);
    mono_guion(menu_presupuestos_mensuales, "0\n");
    TEST_ASSERT_TRUE(contiene("VERIFICACION DE ALERTAS DE PRESUPUESTO"));
    TEST_ASSERT_TRUE(contiene("Limite de gasto configurado: $"));
    TEST_ASSERT_TRUE(contiene("Ver Estado del Presupuesto"));
}

static void actualizar(void)
{
    PresupuestoMensual p = {.presupuesto_total = 2000, .limite_gasto = 200};
    obtener_mes_anio_actual(p.mes_anio);
    mock_base_fallar(g_a, 0);
    actualizar_presupuesto(&p);
}

static void test_un_presupuesto_que_no_se_puede_actualizar(void)
{
    presupuesto_del_mes(1000, 100, 1);
    g_a = 2;
    mono_guion(actualizar, "\n");
    TEST_ASSERT_TRUE(contiene("Error al actualizar presupuesto"));
    g_a = 1;
    mono_guion(actualizar, "\n");
    TEST_ASSERT_FALSE(contiene("Actualizado"));
    TEST_ASSERT_EQUAL_INT(1000, entorno_entero("SELECT presupuesto_total FROM presupuesto_mensual"));
}

static void estado(void)
{
    mock_base_fallar(g_a, 0);
    ver_estado_presupuesto();
}

/* Cada una de las consultas puede fallar: sin ingresos leidos se muestra cero. */
static void test_estado_del_presupuesto_con_consultas_que_fallan(void)
{
    presupuesto_del_mes(1000, 900, 0);
    movimiento(INGRESO, 777);
    movimiento(GASTO, 333);
    g_a = 0;
    mono_guion(estado, "\n");
    TEST_ASSERT_TRUE(contiene("Alertas habilitadas: No"));
    TEST_ASSERT_TRUE(contiene("Ingresos del mes: $777"));
    int sin_ingresos = 0;
    for (g_a = 1; g_a <= 15; g_a++)
    {
        mono_guion(estado, "\n");
        if (contiene("Ingresos del mes: $0") && contiene("Gastos del mes: $333"))
        {
            sin_ingresos++;
        }
    }
    TEST_ASSERT_EQUAL_INT(2, sin_ingresos);
}

static void test_gastos_del_mes_que_no_se_pueden_leer(void)
{
    movimiento(GASTO, 333);
    TEST_ASSERT_EQUAL_INT(333, obtener_gastos_mes_actual());
    mock_base_fallar(2, 0);
    TEST_ASSERT_EQUAL_INT(0, obtener_gastos_mes_actual());
}

static void test_balance_sin_gastos(void)
{
    movimiento(INGRESO, 10);
    mono_guion(ver_balance_gastos, "\n");
    TEST_ASSERT_TRUE(contiene("No hay gastos registrados."));
    TEST_ASSERT_FALSE(contiene("Promedio por gasto"));
}

static FILE *crear(const char *nombre)
{
    FILE *f = NULL;
    TEST_ASSERT_EQUAL_INT(0, fopen_s(&f, nombre, "w+"));
    return f;
}

static void test_cerrar_la_exportacion(void)
{
    limpiar_archivos_exportacion(NULL, NULL, NULL, NULL, NULL);
    cerrar_archivos_anteriores(NULL, NULL, NULL);
    limpiar_archivos_exportacion(crear("a.tmp"), crear("b.tmp"), crear("c.tmp"), crear("d.tmp"),
                                 cJSON_CreateArray());
    cerrar_archivos_anteriores(crear("e.tmp"), NULL, NULL);
    /* Windows no deja borrar un archivo abierto. */
    const char *nombres[] = {"a.tmp", "b.tmp", "c.tmp", "d.tmp", "e.tmp"};
    for (int i = 0; i < 5; i++)
    {
        TEST_ASSERT_EQUAL_INT(0, remove(nombres[i]));
    }
}

static void test_exportar_un_item_vacio(void)
{
    int count = 0;
    int ingresos = 0;
    int gastos = 0;
    ExportParams p = {crear("item.csv"), crear("item.txt"), crear("item.html"),
                      cJSON_CreateArray(), &count, &ingresos, &gastos};
    sqlite3_stmt *stmt;
    TEST_ASSERT_TRUE(preparar_stmt("SELECT 1, '2026-01-01', 1, 0, 'bus', 40, ''", &stmt));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    procesar_transaccion_exportacion(stmt, &p);
    sqlite3_finalize(stmt);
    fclose(p.csv_file);
    fclose(p.txt_file);
    fclose(p.html_file);
    char *csv = entorno_leer("item.csv", NULL);
    char *txt = entorno_leer("item.txt", NULL);
    char *html = entorno_leer("item.html", NULL);
    TEST_ASSERT_NOT_NULL(strstr(csv, ",40,"));
    TEST_ASSERT_NOT_NULL(strchr(csv, '\n'));
    TEST_ASSERT_NULL(strstr(txt, "Item Especifico"));
    TEST_ASSERT_NOT_NULL(strstr(html, "<td></td></tr>"));
    TEST_ASSERT_EQUAL_STRING("", cJSON_GetObjectItem(cJSON_GetArrayItem(p.json_array, 0),
                                                     "item_especifico")
                                     ->valuestring);
    TEST_ASSERT_TRUE(preparar_stmt("SELECT 2, '2026-01-01', 0, 0, 'bus', 7, NULL", &stmt));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    ExportParams sin_item = {crear("nulo.csv"), crear("nulo.txt"), crear("nulo.html"),
                             p.json_array, &count, &ingresos, &gastos};
    procesar_transaccion_exportacion(stmt, &sin_item);
    sqlite3_finalize(stmt);
    fclose(sin_item.csv_file);
    fclose(sin_item.txt_file);
    fclose(sin_item.html_file);
    char *nulo = entorno_leer("nulo.csv", NULL);
    TEST_ASSERT_NOT_NULL(strstr(nulo, ",7,"));
    TEST_ASSERT_NULL(strstr(nulo, "(null)"));
    free(nulo);
    nulo = entorno_leer("nulo.txt", NULL);
    TEST_ASSERT_NULL(strstr(nulo, "Item Especifico"));
    free(nulo);
    nulo = entorno_leer("nulo.html", NULL);
    TEST_ASSERT_NOT_NULL(strstr(nulo, "<td></td></tr>"));
    free(nulo);
    TEST_ASSERT_EQUAL_STRING("", cJSON_GetObjectItem(cJSON_GetArrayItem(p.json_array, 1),
                                                     "item_especifico")
                                     ->valuestring);
    TEST_ASSERT_EQUAL_INT(40, gastos);
    TEST_ASSERT_EQUAL_INT(7, ingresos);
    free(csv);
    free(txt);
    free(html);
    cJSON_Delete(p.json_array);
}

static void test_exportar_sin_carpeta(void)
{
    g_falla = "get_export_dir";
    mono_guion(exportar_financiamiento, "\n");
    TEST_ASSERT_TRUE(contiene("No se pudo obtener el directorio de exportacion"));
    TEST_ASSERT_FALSE(contiene("exportado"));
}

static void fecha(void)
{
    modificar_fecha_transaccion(1);
}

/* Con la entrada cerrada no hay fecha: se insiste hasta que la app se cierra sola. */
static void test_sin_fecha_no_se_cambia(void)
{
    entorno_sql("INSERT INTO financiamiento(id, fecha, tipo, categoria, descripcion, monto) "
                "VALUES(1, '2020-01-01', 0, 0, 'm', 1)");
    TEST_ASSERT_EQUAL_INT(MONO_SALIO, mono_guion(fecha, ""));
    TEST_ASSERT_TRUE(contiene("La fecha no puede estar vacia."));
    TEST_ASSERT_TRUE(entorno_reabrir());
    entorno_fijar_descriptores();
    TEST_ASSERT_EQUAL_STRING("2020-01-01", entorno_texto("SELECT fecha FROM financiamiento"));
}

static void test_leer_una_transaccion_sin_item(void)
{
    entorno_sql("INSERT INTO financiamiento(id, fecha, tipo, categoria, descripcion, monto) "
                "VALUES(1, '2020-01-01', 1, 2, 'cuota', 9)");
    TEST_ASSERT_EQUAL_INT(0, obtener_transaccion_por_id(1, NULL));
    snprintf(g_t.item_especifico, sizeof(g_t.item_especifico), "%s", "viejo");
    TEST_ASSERT_EQUAL_INT(1, obtener_transaccion_por_id(1, &g_t));
    TEST_ASSERT_EQUAL_STRING("", g_t.item_especifico);
}

static void fila(void)
{
    sqlite3_stmt *stmt;
    if (preparar_stmt("SELECT 1, '2020-01-01', 1, 2, 'cuota', 9, NULL", &stmt))
    {
        sqlite3_step(stmt);
        render_transaccion_fila(stmt, NULL);
        sqlite3_finalize(stmt);
    }
}

static void test_una_fila_sin_item(void)
{
    mono_guion(fila, "");
    TEST_ASSERT_TRUE(contiene("Descripcion: cuota"));
    TEST_ASSERT_FALSE(contiene("Item Especifico"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_financiamiento"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_nombre_de_cada_categoria);
    RUN_TEST(test_cada_numero_elige_su_categoria);
    RUN_TEST(test_mostrar_sin_transaccion);
    RUN_TEST(test_un_precio_que_no_se_puede_leer_deja_seguir);
    RUN_TEST(test_item_de_un_partido_que_no_se_puede_leer);
    RUN_TEST(test_elegir_el_partido_de_una_cancha);
    RUN_TEST(test_cortar_el_resultado_de_un_item_vacio);
    RUN_TEST(test_el_menu_de_presupuestos_avisa_al_entrar);
    RUN_TEST(test_un_presupuesto_que_no_se_puede_actualizar);
    RUN_TEST(test_estado_del_presupuesto_con_consultas_que_fallan);
    RUN_TEST(test_gastos_del_mes_que_no_se_pueden_leer);
    RUN_TEST(test_balance_sin_gastos);
    RUN_TEST(test_cerrar_la_exportacion);
    RUN_TEST(test_exportar_un_item_vacio);
    RUN_TEST(test_exportar_sin_carpeta);
    RUN_TEST(test_sin_fecha_no_se_cambia);
    RUN_TEST(test_leer_una_transaccion_sin_item);
    RUN_TEST(test_una_fila_sin_item);
    entorno_cerrar();
    return UNITY_END();
}
