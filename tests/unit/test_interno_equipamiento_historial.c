/* equipamiento_historial.c por dentro: codigos, campos vacios y valores fuera de rango. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"

#include "cJSON.h"
#include "db.h"
#include "export.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void falso_input_date(const char *msg, char *b, int n)
{
    if (FALLA(input_date))
    {
        b[0] = '\0';
        return;
    }
    input_date(msg, b, n);
}

#define input_date falso_input_date
#include "../../equipamiento_historial.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef input_date

static char g_leido[65536];

/* Contenido de un archivo exportado ("" si no existe). */
static const char *exportado(const char *nombre)
{
    size_t largo = 0;
    char *datos = entorno_leer(get_export_path(nombre), &largo);
    snprintf(g_leido, sizeof(g_leido), "%s", datos ? datos : "");
    free(datos);
    return g_leido;
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* La consola agrega retornos de carro que no importan para comparar lineas. */
static const char *salida(void)
{
    static char t[16384];
    size_t n = 0;
    for (const char *p = mono_salida(); *p && n + 1 < sizeof(t); p++)
    {
        if (*p != '\r')
        {
            t[n++] = *p;
        }
    }
    t[n] = '\0';
    return t;
}


static void un_item(const char *campos)
{
    char sql[300];
    snprintf(sql, sizeof(sql),
             "INSERT INTO equipamiento_historial(id, tipo, marca, modelo, fecha_compra, precio, "
             "partidos_usados, estado_fisico, rating, notas, activo) VALUES(%s)", campos);
    entorno_sql(sql);
}

static void test_cada_codigo_tiene_su_nombre(void)
{
    const char *const tipos[] = {"Desconocido", "Botines", "Camiseta", "Short", "Canilleras",
                                 "Guantes", "Otro", "Desconocido"
                                };
    const char *const estados[] = {"N/A", "Nuevo", "Bueno", "Usado", "Gastado", "Descarte", "N/A"};
    for (int i = 0; i < 8; i++)
    {
        TEST_ASSERT_EQUAL_STRING(tipos[i], item_tipo_texto(i));
    }
    for (int i = 0; i < 7; i++)
    {
        TEST_ASSERT_EQUAL_STRING(estados[i], estado_fisico_texto(i));
    }
}

static void test_alta_con_campos_vacios_y_precio_negativo(void)
{
    g_falla = "input_date";
    mono_guion(equipamiento_historial_crear, "1\n\n\n-5\n2\n7\n\n\n");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM equipamiento_historial WHERE "
                          "marca='' AND modelo='' AND fecha_compra='' AND notas='' "
                          "AND precio=0 AND estado_fisico=2 AND rating=7"));
}

static void test_listar_items_sin_datos_opcionales(void)
{
    un_item("1, 1, NULL, NULL, NULL, 0, 0, 1, 5, NULL, 0");
    un_item("2, 2, 'M', 'X', '', 0, 0, 1, 5, '', 1");
    mono_guion(equipamiento_historial_listar, "\n");
    TEST_ASSERT_NOT_NULL(strstr(salida(), "1. [INACTIVO]  \n"));
    TEST_ASSERT_NOT_NULL(strstr(salida(), "2. [ACTIVO] M X\n"));
    TEST_ASSERT_NULL(strstr(salida(), "Compra:"));
    TEST_ASSERT_NULL(strstr(salida(), "Notas:"));
}

static void test_leer_un_item_sin_datos_opcionales(void)
{
    un_item("1, 1, NULL, NULL, NULL, 0, 0, 1, 5, NULL, 1");
    EquipamientoActual a;
    memset(&a, 'x', sizeof(a));
    TEST_ASSERT_TRUE(leer_equipamiento_actual(1, &a));
    TEST_ASSERT_EQUAL_STRING("", a.marca);
    TEST_ASSERT_EQUAL_STRING("", a.modelo);
    TEST_ASSERT_EQUAL_STRING("", a.fecha);
    TEST_ASSERT_EQUAL_STRING("", a.notas);
}

static void editar(void)
{
    equipamiento_historial_editar();
}

static void test_un_activo_fuera_de_rango_se_descarta(void)
{
    un_item("1, 1, 'M', 'X', '', 0, 3, 1, 5, '', 1");
    const char *const activos[] = {"2", "-1", "0"};
    for (int i = 0; i < 3; i++)
    {
        char guion[80];
        snprintf(guion, sizeof(guion), "\n1\nNueva\n\n\n\n3\n3\n1\n5\n%s\n\n", activos[i]);
        mono_guion(editar, guion);
        TEST_ASSERT_EQUAL_STRING("Nueva", entorno_texto("SELECT marca FROM equipamiento_historial"));
        TEST_ASSERT_EQUAL_INT(3, entorno_entero("SELECT partidos_usados FROM equipamiento_historial"));
        TEST_ASSERT_EQUAL_INT(i < 2, entorno_entero("SELECT activo FROM equipamiento_historial"));
    }
}

static void test_eliminar_un_item_sin_marca_ni_modelo(void)
{
    un_item("1, 1, NULL, NULL, NULL, 0, 0, 1, 5, NULL, 1");
    mono_guion(equipamiento_historial_eliminar, "\n1\ns\n\n");
    TEST_ASSERT_NOT_NULL(strstr(salida(), "Eliminar ' '? (ID: 1)"));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM equipamiento_historial"));
}

int main(void)
{
    if (!entorno_abrir("interno_equipamiento_historial"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_cada_codigo_tiene_su_nombre);
    RUN_TEST(test_alta_con_campos_vacios_y_precio_negativo);
    RUN_TEST(test_listar_items_sin_datos_opcionales);
    RUN_TEST(test_leer_un_item_sin_datos_opcionales);
    RUN_TEST(test_un_activo_fuera_de_rango_se_descarta);
    RUN_TEST(test_eliminar_un_item_sin_marca_ni_modelo);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
