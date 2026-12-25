/*
 * Tests de undo: snapshots JSON, registro del historial, deshacer CREATE/UPDATE/DELETE,
 * cancelacion, errores de restauracion, mostrar/limpiar, persistencia y tope de 50 entradas.
 *
 */

#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "undo.h"
#include "db.h"
#include "financiamiento.h"
#include "lesion.h"
#include "tienda.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_resultado;

static void accion_undo_ejecutar(void)
{
    g_resultado = undo_ejecutar();
}

static void ruta_historial(char *buf, size_t tam)
{
    snprintf(buf, tam, "%s" UNDO_SUFIJO, entorno_ruta_db());
}

static void fijar_historial(const char *contenido)
{
    char ruta[1024];
    ruta_historial(ruta, sizeof(ruta));
    entorno_escribir(ruta, contenido, strlen(contenido));
}

static char *leer_historial(void)
{
    char ruta[1024];
    size_t largo = 0;
    ruta_historial(ruta, sizeof(ruta));
    return entorno_leer(ruta, &largo);
}

static int contar_subcadena(const char *texto, const char *sub)
{
    int n = 0;
    size_t l = strlen(sub);
    const char *p = texto;

    while ((p = strstr(p, sub)) != NULL)
    {
        n++;
        p += l;
    }
    return n;
}

/* La app crea esta tabla al entrar a su menu. */
static void tienda_con_id(int id, const char *nombre)
{
    char sql[200];
    mono_guion(menu_tiendas, "0\n");
    /* Fecha fija, como en un backup: con la de ahora dos altas pueden diferir en un segundo. */
    snprintf(sql, sizeof(sql), "INSERT INTO tienda (id, nombre, fecha_agregado) "
             "VALUES (%d, '%s', '2024-01-01')", id, nombre);
    entorno_sql(sql);
}

static void crear_dependencias(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'Cancha Test')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Camiseta Test')");
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
    fijar_historial("[]");
    undo_init();
    g_resultado = -1;
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

/* 1. El snapshot JSON contiene los valores de la fila */
static void test_snapshot_refleja_la_fila(void)
{
    crear_dependencias();
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, comentario_personal, temperatura_c) "
                "VALUES (1, 1, '2024-05-01 18:30', 7, 3, 1, 'noche de lluvia', 23.5)");

    char *json = undo_tomar_snapshot("partido", 1);
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_TRUE(strstr(json, "\"goles\"") != NULL);
    TEST_ASSERT_TRUE(strstr(json, "\"fecha_hora\"") != NULL);
    TEST_ASSERT_TRUE(strstr(json, "\"temperatura_c\"") != NULL);
    TEST_ASSERT_TRUE(strstr(json, "2024-05-01 18:30") != NULL);
    TEST_ASSERT_TRUE(strstr(json, "noche de lluvia") != NULL);
    TEST_ASSERT_TRUE(strstr(json, "23.5") != NULL);
    free(json);
}

/* 2. Snapshot de id inexistente, id invalido o tabla inexistente devuelve NULL */
static void test_snapshot_inexistente_o_invalido(void)
{
    crear_dependencias();
    TEST_ASSERT_NULL(undo_tomar_snapshot("partido", 999));
    TEST_ASSERT_NULL(undo_tomar_snapshot("partido", 0));
    TEST_ASSERT_NULL(undo_tomar_snapshot("partido", -2));
    TEST_ASSERT_NULL(undo_tomar_snapshot(NULL, 1));
    TEST_ASSERT_NULL(undo_tomar_snapshot("tabla_que_no_existe", 1));
}

/* 3. Deshacer CREATE borra la fila; el id sale del snapshot si esta presente */
static void test_undo_create_elimina_la_fila(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (10, 'Nueva')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (11, 'Otra')");

    undo_registrar(UNDO_CREATE, "camiseta", 99, "crear camiseta", "{\"id\": 10}", NULL);

    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_resultado);
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id = 10"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id = 11"));

    const char *salida = mono_salida();
    TEST_ASSERT_TRUE(strstr(salida, "Operacion deshecha exitosamente") != NULL);
    TEST_ASSERT_TRUE(strstr(salida, "Creacion") != NULL);
    TEST_ASSERT_TRUE(strstr(salida, "ID 99") != NULL);

    mono_guion(accion_undo_ejecutar, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_resultado);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay operaciones para deshacer.") != NULL);
}

/* 4. Deshacer CREATE sin "id" en el snapshot usa registro_id */
static void test_undo_create_sin_id_en_snapshot(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (20, 'Reciente')");
    undo_registrar(UNDO_CREATE, "camiseta", 20, "crear", "{}", NULL);

    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_resultado);
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id = 20"));
}

/* 5. Deshacer UPDATE restaura enteros, textos, NULL, booleanos y reales */
static void test_undo_update_restaura_valores(void)
{
    crear_dependencias();
    entorno_sql("INSERT INTO partido (id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, comentario_personal, lo_mejor, favorito) "
                "VALUES (1, 1, '2024-01-01 10:00', 2, 1, 1, 'antes', 'algo', 0)");
    entorno_sql("UPDATE partido SET goles = 9, comentario_personal = 'despues', lo_mejor = 'nuevo', favorito = 1, temperatura_c = 30.0 WHERE id = 1");

    undo_registrar(UNDO_UPDATE, "partido", 1, "modificar partido",
                   "{\"id\":1,\"goles\":2,\"comentario_personal\":\"antes\",\"lo_mejor\":null,\"favorito\":false,\"temperatura_c\":22.5}", NULL);

    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_resultado);
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT goles FROM partido WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT asistencias FROM partido WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("antes", entorno_texto("SELECT comentario_personal FROM partido WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT lo_mejor IS NULL FROM partido WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT favorito FROM partido WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("22.5", entorno_texto("SELECT temperatura_c FROM partido WHERE id = 1"));
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Modificacion") != NULL);
}

/* 6. Deshacer DELETE reinserta la fila con su id original */
static void test_undo_delete_reinserta_la_fila(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre, color_principal, costo_centavos, fue_regalo) "
                "VALUES (21, 'Borrada', 'Azul', 1500, 1)");
    entorno_sql("DELETE FROM camiseta WHERE id = 21");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id = 21"));

    undo_registrar(UNDO_DELETE, "camiseta", 21, "eliminar camiseta",
                   "{\"id\":21,\"nombre\":\"Borrada\",\"color_principal\":\"Azul\",\"costo_centavos\":1500,\"fue_regalo\":true}", NULL);

    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_resultado);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id = 21"));
    TEST_ASSERT_EQUAL_STRING("Borrada", entorno_texto("SELECT nombre FROM camiseta WHERE id = 21"));
    TEST_ASSERT_EQUAL_STRING("Azul", entorno_texto("SELECT color_principal FROM camiseta WHERE id = 21"));
    TEST_ASSERT_EQUAL_INT(1500, (int)entorno_entero("SELECT costo_centavos FROM camiseta WHERE id = 21"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT fue_regalo FROM camiseta WHERE id = 21"));
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Eliminacion") != NULL);
}

/* 7. Cancelar confirmacion no toca la base y conserva la entrada */
static void test_undo_cancelar_conserva_fila_e_historial(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (30, 'Cancelable')");
    undo_registrar(UNDO_CREATE, "camiseta", 30, "crear", "{}", NULL);

    mono_guion(accion_undo_ejecutar, "n\n\n");
    TEST_ASSERT_EQUAL_INT(0, g_resultado);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Operacion cancelada.") != NULL);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id = 30"));

    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_resultado);
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id = 30"));
}

/* 8. Snapshot vacio o que solo trae "id" falla y conserva la entrada */
static void test_undo_falla_con_snapshot_vacio_o_sin_datos(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'Intacta')");

    undo_registrar(UNDO_UPDATE, "camiseta", 1, "snapshot vacio", "", NULL);
    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(0, g_resultado);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No se pudo deshacer la operacion") != NULL);
    TEST_ASSERT_EQUAL_STRING("Intacta", entorno_texto("SELECT nombre FROM camiseta WHERE id = 1"));

    undo_registrar(UNDO_UPDATE, "camiseta", 1, "solo id", "{\"id\":1}", NULL);
    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(0, g_resultado);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay datos en el snapshot") != NULL);
    TEST_ASSERT_EQUAL_STRING("Intacta", entorno_texto("SELECT nombre FROM camiseta WHERE id = 1"));

    mono_guion(undo_mostrar_historial, "\n");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Total: 2 operacion(es) disponible(s)") != NULL);
}

/* 9. Deshacer sobre una tabla inexistente falla y no descarta la entrada */
static void test_undo_falla_con_tabla_inexistente(void)
{
    undo_registrar(UNDO_UPDATE, "fantasma", 1, "tabla mala", "{\"x\":1}", NULL);

    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(0, g_resultado);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "tabla que no existe") != NULL);

    mono_guion(undo_mostrar_historial, "\n");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Total: 1 operacion(es) disponible(s)") != NULL);
}

/* 10. Mostrar historial lista los tipos, incluido el desconocido */
static void test_mostrar_historial_lista_tipos(void)
{
    undo_registrar(UNDO_CREATE, "partido", 1, "d0", "{}", NULL);
    undo_registrar(UNDO_UPDATE, "partido", 2, "d1", "{}", NULL);
    undo_registrar(UNDO_DELETE, "partido", 3, "d2", "{}", NULL);
    undo_registrar(7, "partido", 4, "d3", "{}", NULL);

    mono_guion(undo_mostrar_historial, "\n");
    const char *s = mono_salida();
    TEST_ASSERT_TRUE(strstr(s, "HISTORIAL DE OPERACIONES (UNDO)") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "Tipo: CREAR") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "Tipo: MODIFICAR") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "Tipo: ELIMINAR") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "Tipo: DESCONOCIDO") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "Tabla: partido") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "Descripcion: d2") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "Fecha:") != NULL);
    TEST_ASSERT_TRUE(strstr(s, "Total: 4 operacion(es) disponible(s)") != NULL);
}

/* 11. Limpiar: vacio, cancelado y confirmado (archivo queda en []) */
static void test_limpiar_historial(void)
{
    mono_guion(undo_limpiar, "\n");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "El historial ya esta vacio.") != NULL);

    undo_registrar(UNDO_CREATE, "camiseta", 55, "limpiar", "{}", NULL);

    mono_guion(undo_limpiar, "n\n\n");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Operacion cancelada.") != NULL);
    mono_guion(undo_mostrar_historial, "\n");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Total: 1 operacion(es) disponible(s)") != NULL);

    mono_guion(undo_limpiar, "s\n\n");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Historial de undo limpiado exitosamente.") != NULL);

    char *datos = leer_historial();
    TEST_ASSERT_NOT_NULL(datos);
    TEST_ASSERT_TRUE(strstr(datos, "[]") != NULL);
    free(datos);

    mono_guion(accion_undo_ejecutar, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_resultado);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay operaciones para deshacer.") != NULL);
}

/* 12. Guardar escribe el JSON y undo_init recarga el historial */
static void test_persistencia_guardar_cargar(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (11, 'Once')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (12, 'Doce')");

    undo_registrar(UNDO_CREATE, "camiseta", 11, "guardada1", "{}", "{\"a\":1}");
    undo_registrar(UNDO_CREATE, "camiseta", 12, "guardada2", "{}", NULL);

    char *datos = leer_historial();
    TEST_ASSERT_NOT_NULL(datos);
    TEST_ASSERT_EQUAL_INT('[', datos[0]);
    TEST_ASSERT_TRUE(strstr(datos, "guardada1") != NULL);
    TEST_ASSERT_TRUE(strstr(datos, "guardada2") != NULL);
    TEST_ASSERT_TRUE(strstr(datos, "\"snapshot_before\"") != NULL);
    TEST_ASSERT_TRUE(strstr(datos, "\"snapshot_after\"") != NULL);
    TEST_ASSERT_TRUE(strstr(datos, "\"timestamp\"") != NULL);
    TEST_ASSERT_EQUAL_INT(2, contar_subcadena(datos, "\"tabla\""));
    free(datos);

    undo_init();
    mono_guion(undo_mostrar_historial, "\n");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Total: 2 operacion(es) disponible(s)") != NULL);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "guardada2") != NULL);

    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_resultado);
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id = 12"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id = 11"));

    datos = leer_historial();
    TEST_ASSERT_NOT_NULL(datos);
    TEST_ASSERT_TRUE(strstr(datos, "guardada1") != NULL);
    TEST_ASSERT_TRUE(strstr(datos, "guardada2") == NULL);
    free(datos);
}

/* 13. Archivo de historial corrupto o que no es arreglo deja el historial vacio */
static void test_cargar_archivo_invalido(void)
{
    fijar_historial("esto no es json");
    undo_init();
    mono_guion(accion_undo_ejecutar, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_resultado);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay operaciones para deshacer.") != NULL);

    fijar_historial("{\"a\":1}");
    undo_init();
    mono_guion(accion_undo_ejecutar, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_resultado);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay operaciones para deshacer.") != NULL);
}

/* 14. Entrada sin id ni tipo: usa defaults (id siguiente, tipo CREATE) */
static void test_cargar_entrada_con_campos_por_defecto(void)
{
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (40, 'Vieja')");
    fijar_historial("[{\"tabla\":\"camiseta\",\"registro_id\":40,\"descripcion\":\"sin tipo\",\"snapshot_before\":\"{}\"}]");

    undo_init();
    mono_guion(undo_mostrar_historial, "\n");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Total: 1 operacion(es) disponible(s)") != NULL);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Tipo: CREAR") != NULL);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "ID: 40") != NULL);

    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_resultado);
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta WHERE id = 40"));
}

/* 15. Al superar 50 entradas se descarta la mas antigua */
static void test_historial_tope_maximo(void)
{
    for (int i = 1; i <= 51; i++)
    {
        char desc[32];
        snprintf(desc, sizeof(desc), "desc#%04d", i);
        undo_registrar(UNDO_CREATE, "camiseta", i, desc, "{}", NULL);
    }

    mono_guion(undo_mostrar_historial, "\n");
    const char *s = mono_salida();
    TEST_ASSERT_TRUE(strstr(s, "Total: 50 operacion(es) disponible(s)") != NULL);
    TEST_ASSERT_NOT_NULL(strstr(s, "desc#0051"));
    TEST_ASSERT_NOT_NULL(strstr(s, "desc#0002"));
    TEST_ASSERT_NULL(strstr(s, "desc#0001"));
}

/* 16. Registrar con tabla NULL o id invalido no agrega nada */
static void test_registrar_datos_invalidos(void)
{
    undo_registrar(UNDO_CREATE, NULL, 5, "invalida", "{}", NULL);
    undo_registrar(UNDO_CREATE, "camiseta", 0, "invalida", "{}", NULL);
    undo_registrar(UNDO_CREATE, "camiseta", -5, "invalida", "{}", NULL);

    char *datos = leer_historial();
    TEST_ASSERT_NOT_NULL(datos);
    TEST_ASSERT_TRUE(strstr(datos, "[]") != NULL);
    TEST_ASSERT_NULL(strstr(datos, "invalida"));
    free(datos);

    mono_guion(accion_undo_ejecutar, "\n");
    TEST_ASSERT_EQUAL_INT(0, g_resultado);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "No hay operaciones para deshacer.") != NULL);
}

/* 17. Lo borrado desde su pantalla vuelve igual con Deshacer */
static void test_borrar_y_recuperar_desde_las_pantallas(void)
{
    tienda_con_id(4, "La Casaca");
    entorno_sql("INSERT INTO lesion (id, jugador, tipo, descripcion, fecha) "
                "VALUES (7, 'Ana', 'Esguince', 'tobillo ñ \"izq\"', '2024-05-01')");
    entorno_sql("INSERT INTO financiamiento (id, fecha, tipo, categoria, descripcion, monto) "
                "VALUES (3, '2024-05-02', 1, 0, 'cuota', 1500)");
    char *lesion = undo_tomar_snapshot("lesion", 7);
    char *gasto = undo_tomar_snapshot("financiamiento", 3);

    mono_guion(eliminar_tienda, "\n4\ns\n\n");
    mono_guion(eliminar_lesion, "0\n7\ns\n\n");
    mono_guion(eliminar_transaccion, "3\ns\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT (SELECT COUNT(*) FROM tienda) + (SELECT COUNT(*) FROM lesion)"
                                                 " + (SELECT COUNT(*) FROM financiamiento)"));

    /* Sigue disponible despues de cerrar y volver a abrir la app. */
    undo_init();
    mono_guion(menu_undo, "1\n\n2\ns\n\n2\ns\n\n2\ns\n\n0\n");

    TEST_ASSERT_EQUAL_STRING("La Casaca", entorno_texto("SELECT nombre FROM tienda WHERE id = 4"));
    char *lesion_despues = undo_tomar_snapshot("lesion", 7);
    char *gasto_despues = undo_tomar_snapshot("financiamiento", 3);
    TEST_ASSERT_EQUAL_STRING(lesion, lesion_despues);
    TEST_ASSERT_EQUAL_STRING(gasto, gasto_despues);
    free(lesion);
    free(gasto);
    free(lesion_despues);
    free(gasto_despues);
}

/* 18. Cancelar el borrado no anota nada */
static void test_borrado_cancelado_no_se_anota(void)
{
    tienda_con_id(1, "Uno");
    mono_guion(eliminar_tienda, "\n1\nn\n\n");
    mono_guion(undo_mostrar_historial, "\n");
    TEST_ASSERT_NULL(strstr(mono_salida(), "Total:"));
}

/* 19. Si otro registro ocupa ese ID, lo recuperado toma uno nuevo */
static void test_deshacer_con_el_id_ocupado(void)
{
    tienda_con_id(1, "Vieja");
    TEST_ASSERT_EQUAL_INT(1, undo_borrar_fila("tienda", 1, "Tienda"));
    tienda_con_id(1, "Nueva");
    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(1, g_resultado);
    TEST_ASSERT_EQUAL_STRING("Nueva", entorno_texto("SELECT nombre FROM tienda WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM tienda WHERE nombre = 'Vieja'"));
}

/* 20. Si un backup restaurado ya devolvio la fila, no se duplica */
static void test_deshacer_lo_que_ya_volvio(void)
{
    tienda_con_id(1, "Vieja");
    undo_borrar_fila("tienda", 1, "Tienda");
    tienda_con_id(1, "Vieja");
    mono_guion(accion_undo_ejecutar, "s\n\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM tienda"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "ya esta en la base"));
    mono_guion(accion_undo_ejecutar, "\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No hay operaciones para deshacer."));
}

int main(void)
{
    if (!entorno_abrir("undo"))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_snapshot_refleja_la_fila);
    RUN_TEST(test_snapshot_inexistente_o_invalido);
    RUN_TEST(test_undo_create_elimina_la_fila);
    RUN_TEST(test_undo_create_sin_id_en_snapshot);
    RUN_TEST(test_undo_update_restaura_valores);
    RUN_TEST(test_undo_delete_reinserta_la_fila);
    RUN_TEST(test_undo_cancelar_conserva_fila_e_historial);
    RUN_TEST(test_undo_falla_con_snapshot_vacio_o_sin_datos);
    RUN_TEST(test_undo_falla_con_tabla_inexistente);
    RUN_TEST(test_mostrar_historial_lista_tipos);
    RUN_TEST(test_limpiar_historial);
    RUN_TEST(test_persistencia_guardar_cargar);
    RUN_TEST(test_cargar_archivo_invalido);
    RUN_TEST(test_cargar_entrada_con_campos_por_defecto);
    RUN_TEST(test_historial_tope_maximo);
    RUN_TEST(test_registrar_datos_invalidos);
    RUN_TEST(test_borrar_y_recuperar_desde_las_pantallas);
    RUN_TEST(test_borrado_cancelado_no_se_anota);
    RUN_TEST(test_deshacer_con_el_id_ocupado);
    RUN_TEST(test_deshacer_lo_que_ya_volvio);
    int fallos = UNITY_END();

    entorno_cerrar();
    return fallos;
}
