/*
 * Tests de financiamiento.c
 * Cubre: formato_monto, get_nombre_tipo_transaccion/get_nombre_categoria,
 * obtener_gastos_mes_actual, obtener_presupuesto_mes_actual,
 * configurar_presupuesto_mensual (nuevo, actualizar y rechazar: cubre
 * actualizar_presupuesto), agregar_transaccion (ingreso, cancelaciones,
 * validaciones, gasto cancha con partido: cubre guardar_transaccion_db,
 * construir_item_partido, verificar_partido_precio_asignado),
 * modificar_transaccion (tipo, categoria, monto, id inexistente: cubre
 * modificar_tipo_,modificar_categoria_), eliminar_transaccion (confirmar,
 * cancelar, id 0), verificar_alertas_presupuesto (sin presupuesto, exceso,
 * advertencia, dentro), ver_estado_presupuesto (sin/con presupuesto),
 * mostrar_resumen_financiero, ver_balance_gastos y exportar_financiamiento.
 * Nota: en el flujo GASTO+CANCHAS, completar_item_especifico llama a
 * listar_partidos() antes de pedir el ID, y ese listado consume una linea
 * (salida/ENTER del paginado). El guion la incluye como "0".
 */
#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "financiamiento.h"
#include "db.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>

static const char *mes_actual(void)
{
    static char buf[8];
    const char *s = entorno_texto("SELECT strftime('%Y-%m', 'now', 'localtime');");
    snprintf(buf, sizeof(buf), "%.7s", s ? s : "");
    return buf;
}

static void insert_fin(int id, const char *fecha, int tipo, int cat, const char *desc, int monto)
{
    char sql[512];
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento (id, fecha, tipo, categoria, descripcion, monto, item_especifico) "
             "VALUES (%d, '%s', %d, %d, '%s', %d, '');",
             id, fecha, tipo, cat, desc, monto);
    entorno_sql(sql);
}

static void insert_presupuesto(const char *mes, int total, int limite, int alertas)
{
    char sql[512];
    snprintf(sql, sizeof(sql),
             "INSERT INTO presupuesto_mensual (mes_anio, presupuesto_total, limite_gasto, "
             "alertas_habilitadas, fecha_creacion, fecha_modificacion) "
             "VALUES ('%s', %d, %d, %d, '2024-01-01', '2024-01-01');",
             mes, total, limite, alertas);
    entorno_sql(sql);
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

static void test_formato_monto(void)
{
    TEST_ASSERT_EQUAL_STRING("0", formato_monto(0));
    TEST_ASSERT_EQUAL_STRING("999", formato_monto(999));
    TEST_ASSERT_EQUAL_STRING("1.000", formato_monto(1000));
    TEST_ASSERT_EQUAL_STRING("1.234", formato_monto(1234));
    TEST_ASSERT_EQUAL_STRING("1.000.000", formato_monto(1000000));
    TEST_ASSERT_EQUAL_STRING("-1.500", formato_monto(-1500));
    TEST_ASSERT_EQUAL_STRING("-10.000", formato_monto(-10000));
}

static void test_get_nombres(void)
{
    TEST_ASSERT_EQUAL_STRING("Ingreso", get_nombre_tipo_transaccion(INGRESO));
    TEST_ASSERT_EQUAL_STRING("Gasto", get_nombre_tipo_transaccion(GASTO));
    TEST_ASSERT_EQUAL_STRING("Transporte", get_nombre_categoria(TRANSPORTE));
    TEST_ASSERT_EQUAL_STRING("Equipamiento", get_nombre_categoria(EQUIPAMIENTO));
    TEST_ASSERT_EQUAL_STRING("Cuotas", get_nombre_categoria(CUOTAS));
    TEST_ASSERT_EQUAL_STRING("Otros", get_nombre_categoria(OTROS));
}

static void test_obtener_gastos_mes_actual_filtra(void)
{
    char sql[256];
    const char *m = mes_actual();
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) VALUES ('%s-01', 1, 0, 'g1', 5000);", m);
    entorno_sql(sql);
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) VALUES ('%s-05', 1, 4, 'g2', 2500);", m);
    entorno_sql(sql);
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) VALUES ('%s-05', 0, 2, 'ing', 9000);", m);
    entorno_sql(sql);
    entorno_sql("INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) VALUES ('2020-06-01', 1, 0, 'viejo', 700);");
    TEST_ASSERT_EQUAL_INT(7500, obtener_gastos_mes_actual());
}

static void test_obtener_presupuesto_inexistente(void)
{
    PresupuestoMensual p = {0};
    TEST_ASSERT_EQUAL_INT(0, obtener_presupuesto_mes_actual(&p));
}

static void test_obtener_presupuesto_existente(void)
{
    insert_presupuesto(mes_actual(), 120000, 80000, 1);
    PresupuestoMensual p = {0};
    TEST_ASSERT_EQUAL_INT(1, obtener_presupuesto_mes_actual(&p));
    TEST_ASSERT_EQUAL_INT(120000, p.presupuesto_total);
    TEST_ASSERT_EQUAL_INT(80000, p.limite_gasto);
    TEST_ASSERT_EQUAL_INT(1, p.alertas_habilitadas);
    TEST_ASSERT_EQUAL_STRING(mes_actual(), p.mes_anio);
}

static void test_configurar_presupuesto_nuevo(void)
{
    mono_guion(configurar_presupuesto_mensual, "200000\n100000\n1\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM presupuesto_mensual;"));
    TEST_ASSERT_EQUAL_INT(200000, (int)entorno_entero("SELECT presupuesto_total FROM presupuesto_mensual;"));
    TEST_ASSERT_EQUAL_INT(100000, (int)entorno_entero("SELECT limite_gasto FROM presupuesto_mensual;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT alertas_habilitadas FROM presupuesto_mensual;"));
}

static void test_configurar_presupuesto_actualiza(void)
{
    insert_presupuesto(mes_actual(), 50000, 40000, 1);
    mono_guion(configurar_presupuesto_mensual, "300000\n150000\n0\ns\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM presupuesto_mensual;"));
    TEST_ASSERT_EQUAL_INT(300000, (int)entorno_entero("SELECT presupuesto_total FROM presupuesto_mensual;"));
    TEST_ASSERT_EQUAL_INT(150000, (int)entorno_entero("SELECT limite_gasto FROM presupuesto_mensual;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT alertas_habilitadas FROM presupuesto_mensual;"));
}

static void test_configurar_presupuesto_no_actualiza(void)
{
    insert_presupuesto(mes_actual(), 50000, 40000, 1);
    mono_guion(configurar_presupuesto_mensual, "90000\n80000\n1\nn\n\n");
    TEST_ASSERT_EQUAL_INT(50000, (int)entorno_entero("SELECT presupuesto_total FROM presupuesto_mensual;"));
    TEST_ASSERT_EQUAL_INT(40000, (int)entorno_entero("SELECT limite_gasto FROM presupuesto_mensual;"));
}

static void test_agregar_transaccion_ingreso(void)
{
    mono_guion(agregar_transaccion, "1\n1\nCuota jugador\n5000\nsin item\ns\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tipo FROM financiamiento LIMIT 1;"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT categoria FROM financiamiento LIMIT 1;"));
    TEST_ASSERT_EQUAL_INT(5000, (int)entorno_entero("SELECT monto FROM financiamiento LIMIT 1;"));
    TEST_ASSERT_EQUAL_STRING("Cuota jugador", entorno_texto("SELECT descripcion FROM financiamiento LIMIT 1;"));
}

static void test_agregar_transaccion_cancela_tipo(void)
{
    mono_guion(agregar_transaccion, "0\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento;"));
}

static void test_agregar_transaccion_cancela_confirmacion(void)
{
    mono_guion(agregar_transaccion, "1\n1\ndesc\n1000\nitem\nn\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento;"));
}

static void test_agregar_transaccion_descripcion_vacia_reintenta(void)
{
    mono_guion(agregar_transaccion, "1\n1\n\nValida\n1000\nitem\ns\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento;"));
    TEST_ASSERT_EQUAL_STRING("Valida", entorno_texto("SELECT descripcion FROM financiamiento LIMIT 1;"));
}

static void test_agregar_transaccion_monto_negativo_reintenta(void)
{
    mono_guion(agregar_transaccion, "1\n1\ndesc\n-50\n1000\nitem\ns\n\n");
    TEST_ASSERT_EQUAL_INT(1000, (int)entorno_entero("SELECT monto FROM financiamiento LIMIT 1;"));
}

static void test_agregar_transaccion_gasto_cancha_con_partido(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha X');");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Camiseta Roja');");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, resultado, clima, dia, precio) "
                "VALUES (1, 1, '2024-03-15 20:00', 2, 5, 1, 1, 0, 0, 0);");
    /* tipo, categoria, descripcion, monto, salida del listado de partidos, ID partido, confirmar, pause */
    mono_guion(agregar_transaccion, "2\n6\nGasto cancha\n8000\n0\n1\ns\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento;"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT tipo FROM financiamiento LIMIT 1;"));
    TEST_ASSERT_EQUAL_INT(5, (int)entorno_entero("SELECT categoria FROM financiamiento LIMIT 1;"));
    TEST_ASSERT_TRUE(strstr(entorno_texto("SELECT item_especifico FROM financiamiento LIMIT 1;"), "Cancha X") != NULL);
}

static void test_agregar_transaccion_gasto_cancha_con_partido_precio(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha X');");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Camiseta Roja');");
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, resultado, clima, dia, precio) "
                "VALUES (1, 1, '2024-03-15 20:00', 2, 5, 1, 1, 0, 0, 9999);");
    /* tipo, categoria, descripcion, monto, salida del listado, ID partido, pause de precio asignado */
    mono_guion(agregar_transaccion, "2\n6\nGasto cancha\n8000\n0\n1\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento;"));
}

static void test_modificar_tipo(void)
{
    insert_fin(1, "2024-05-10", 0, 0, "Test", 1000);
    mono_guion(modificar_transaccion, "1\n2\n2\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT tipo FROM financiamiento WHERE id=1;"));
}

static void test_modificar_categoria(void)
{
    insert_fin(1, "2024-05-10", 0, 0, "Test", 1000);
    mono_guion(modificar_transaccion, "1\n3\n3\n\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT categoria FROM financiamiento WHERE id=1;"));
}

static void test_modificar_monto(void)
{
    insert_fin(1, "2024-05-10", 0, 0, "Test", 1000);
    mono_guion(modificar_transaccion, "1\n5\n9999\n\n");
    TEST_ASSERT_EQUAL_INT(9999, (int)entorno_entero("SELECT monto FROM financiamiento WHERE id=1;"));
}

static void test_modificar_id_inexistente(void)
{
    insert_fin(1, "2024-05-10", 0, 0, "Test", 1000);
    mono_guion(modificar_transaccion, "999\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento;"));
    TEST_ASSERT_EQUAL_STRING("Test", entorno_texto("SELECT descripcion FROM financiamiento WHERE id=1;"));
}

static void test_eliminar_confirmando(void)
{
    insert_fin(1, "2024-05-10", 0, 0, "Test", 1000);
    mono_guion(eliminar_transaccion, "1\ns\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento;"));
}

static void test_eliminar_cancelando(void)
{
    insert_fin(1, "2024-05-10", 0, 0, "Test", 1000);
    mono_guion(eliminar_transaccion, "1\nn\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento;"));
}

static void test_eliminar_id_cero(void)
{
    insert_fin(1, "2024-05-10", 0, 0, "Test", 1000);
    mono_guion(eliminar_transaccion, "0\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM financiamiento;"));
}

static void test_verificar_alertas_sin_presupuesto(void)
{
    mono_guion(verificar_alertas_presupuesto, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No hay presupuesto configurado"));
}

static void test_verificar_alertas_exceso(void)
{
    insert_presupuesto(mes_actual(), 100000, 1000, 1);
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) VALUES ('%s-01', 1, 0, 'g', 1500);", mes_actual());
    entorno_sql(sql);
    mono_guion(verificar_alertas_presupuesto, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "ALERTA DE GASTO"));
}

static void test_verificar_alertas_advertencia(void)
{
    insert_presupuesto(mes_actual(), 100000, 1000, 1);
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) VALUES ('%s-01', 1, 0, 'g', 920);", mes_actual());
    entorno_sql(sql);
    mono_guion(verificar_alertas_presupuesto, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "ADVERTENCIA"));
}

static void test_verificar_alertas_dentro(void)
{
    insert_presupuesto(mes_actual(), 100000, 1000, 1);
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) VALUES ('%s-01', 1, 0, 'g', 500);", mes_actual());
    entorno_sql(sql);
    mono_guion(verificar_alertas_presupuesto, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "dentro de los limites"));
}

static void test_ver_estado_sin_presupuesto(void)
{
    mono_guion(ver_estado_presupuesto, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No hay presupuesto configurado"));
}

static void test_ver_estado_con_presupuesto(void)
{
    insert_presupuesto(mes_actual(), 200000, 100000, 1);
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) VALUES ('%s-01', 0, 2, 'ing', 50000);", mes_actual());
    entorno_sql(sql);
    snprintf(sql, sizeof(sql),
             "INSERT INTO financiamiento (fecha, tipo, categoria, descripcion, monto) VALUES ('%s-01', 1, 0, 'gasto', 30000);", mes_actual());
    entorno_sql(sql);
    mono_guion(ver_estado_presupuesto, "\n");
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Presupuesto total: $"));
    TEST_ASSERT_NOT_NULL(strstr(out, "20.000"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Cumplimiento del presupuesto: 10.0%"));
}

static void test_mostrar_resumen_financiero_con_datos(void)
{
    insert_fin(1, "2024-05-10", 0, 2, "Cuota mayo", 5000);
    insert_fin(2, "2024-05-11", 1, 0, "Colectivo", 2000);
    mono_guion(mostrar_resumen_financiero, "\n");
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Total de transacciones: 2"));
    TEST_ASSERT_NOT_NULL(strstr(out, "5.000"));
    TEST_ASSERT_NOT_NULL(strstr(out, "2.000"));
    TEST_ASSERT_NOT_NULL(strstr(out, "3.000"));
}

static void test_ver_balance_gastos_con_gastos(void)
{
    insert_fin(1, "2024-05-10", 1, 0, "Colectivo", 2000);
    insert_fin(2, "2024-05-11", 1, 1, "Botines", 3000);
    mono_guion(ver_balance_gastos, "\n");
    const char *out = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(out, "Total de gastos registrados: 2"));
    TEST_ASSERT_NOT_NULL(strstr(out, "5.000"));
}

static void test_exportar_genera_csv_con_resumen(void)
{
    insert_fin(1, "2024-05-10", 0, 2, "DESC_EXPORT_XYZ", 5000);
    insert_fin(2, "2024-05-11", 1, 0, "GASTO_EXPORT_XYZ", 2000);
    mono_guion(exportar_financiamiento, "\n");
    const char *dir = get_export_dir();
    DIR *d = opendir(dir);
    TEST_ASSERT_NOT_NULL(d);
    struct dirent *ent;
    int found = 0;
    int balances = 0;
    while ((ent = readdir(d)) != NULL)
    {
        if (strncmp(ent->d_name, "financiamiento_", 15) == 0)
        {
            char ruta[400];
            snprintf(ruta, sizeof(ruta), "%s/%s", dir, ent->d_name);
            size_t len = 0;
            char *c = entorno_leer(ruta, &len);
            if (c && strstr(c, "DESC_EXPORT_XYZ") && strstr(c, "Total Ingresos:,$5000")
                && strstr(c, "Total Gastos:,$2000") && strstr(c, "Balance Neto:,$3000"))
            {
                found = 1;
            }
            balances += c && (strstr(c, "Balance Neto: $3.000") || strstr(c, "<th>Balance Neto</th><td>$3.000</td>"));
            free(c);
        }
    }
    closedir(d);
    TEST_ASSERT_TRUE(found);
    TEST_ASSERT_EQUAL_INT(2, balances); /* TXT y HTML */
}

static void test_listar_muestra_el_balance_y_el_item(void)
{
    insert_fin(1, "2024-05-10", 0, 2, "Cuota", 5000);
    insert_fin(2, "2024-05-11", 1, 0, "Viaje", 7000);
    entorno_sql("UPDATE financiamiento SET item_especifico = 'Colectivo 60' WHERE id = 2");
    mono_guion(listar_transacciones, "\n\n");
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(mono_salida(), "-2.000"), mono_salida());
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Item Especifico: Colectivo 60"));
    const char *primero = strstr(mono_salida(), "Item Especifico:");
    TEST_ASSERT_NULL(strstr(primero + 1, "Item Especifico:")); /* la otra no tiene */
}

static void test_modificar_descripcion_solo_cambia_ese_campo(void)
{
    insert_fin(1, "2024-05-10", 0, 2, "Vieja", 5000);
    mono_guion(modificar_transaccion, "\n1\n4\nNueva\n\n\n");
    TEST_ASSERT_EQUAL_STRING("Nueva|5000.0|0|2|2024-05-10", entorno_texto(
        "SELECT descripcion || '|' || monto || '|' || tipo || '|' || categoria || '|' || "
        "substr(fecha, 1, 10) FROM financiamiento"));
}

int main(void)
{
    if (!entorno_abrir("financiamiento_flujos")) return 1;
    UNITY_BEGIN();
    RUN_TEST(test_formato_monto);
    RUN_TEST(test_get_nombres);
    RUN_TEST(test_obtener_gastos_mes_actual_filtra);
    RUN_TEST(test_obtener_presupuesto_inexistente);
    RUN_TEST(test_obtener_presupuesto_existente);
    RUN_TEST(test_configurar_presupuesto_nuevo);
    RUN_TEST(test_configurar_presupuesto_actualiza);
    RUN_TEST(test_configurar_presupuesto_no_actualiza);
    RUN_TEST(test_agregar_transaccion_ingreso);
    RUN_TEST(test_agregar_transaccion_cancela_tipo);
    RUN_TEST(test_agregar_transaccion_cancela_confirmacion);
    RUN_TEST(test_agregar_transaccion_descripcion_vacia_reintenta);
    RUN_TEST(test_agregar_transaccion_monto_negativo_reintenta);
    RUN_TEST(test_agregar_transaccion_gasto_cancha_con_partido);
    RUN_TEST(test_agregar_transaccion_gasto_cancha_con_partido_precio);
    RUN_TEST(test_modificar_tipo);
    RUN_TEST(test_modificar_categoria);
    RUN_TEST(test_modificar_monto);
    RUN_TEST(test_modificar_id_inexistente);
    RUN_TEST(test_eliminar_confirmando);
    RUN_TEST(test_eliminar_cancelando);
    RUN_TEST(test_eliminar_id_cero);
    RUN_TEST(test_verificar_alertas_sin_presupuesto);
    RUN_TEST(test_verificar_alertas_exceso);
    RUN_TEST(test_verificar_alertas_advertencia);
    RUN_TEST(test_verificar_alertas_dentro);
    RUN_TEST(test_ver_estado_sin_presupuesto);
    RUN_TEST(test_ver_estado_con_presupuesto);
    RUN_TEST(test_mostrar_resumen_financiero_con_datos);
    RUN_TEST(test_ver_balance_gastos_con_gastos);
    RUN_TEST(test_exportar_genera_csv_con_resumen);
    RUN_TEST(test_listar_muestra_el_balance_y_el_item);
    RUN_TEST(test_modificar_descripcion_solo_cambia_ese_campo);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
