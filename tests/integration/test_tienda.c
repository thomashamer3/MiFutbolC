#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "tienda.h"
#include <stdio.h>
#include <string.h>

/*
 * Tests del modulo tienda.c.
 * Cubre: alta (Online / Fisica), nombre vacio, listado (vacio / con datos /
 * orden favorito / marca [FAVORITO]), modificacion (cambio real, cancelar,
 * id inexistente, nombre vacio), eliminacion (ok, cancelar, confirmar no,
 * id inexistente) y menu (mostrar opciones, opcion listar).
 */

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

/* listar_tiendas asegura la existencia de la tabla tienda (asegurar_tabla_tienda).
 * Se usa como paso previo en los tests que necesitan la tabla ya creada. */
static void preparar_tabla(void)
{
    mono_guion(listar_tiendas, "\n");
}

static void insertar_tienda_basica(const char *nombre, int favorito)
{
    char sql[512];
    snprintf(sql, sizeof(sql),
             "INSERT INTO tienda (nombre, tipo, rating, favorito) "
             "VALUES ('%s', 1, 8, %d)",
             nombre, favorito);
    entorno_sql(sql);
}

void test_crear_tienda_online_datos_en_bd(void)
{
    preparar_tabla();
    mono_guion(crear_tienda,
        "TiendaFutbol\n"      /* nombre */
        "1\n"                 /* tipo Online */
        "https://tf.com\n"    /* url */
        "123456\n"            /* telefono */
        "112233\n"            /* whatsapp */
        "@tf\n"               /* instagram */
        "info@tf.com\n"       /* email */
        "1\n"                 /* botines */
        "1\n"                 /* camisetas */
        "0\n"                 /* pelotas */
        "0\n"                 /* equipamiento */
        "1\n"                 /* accesorios */
        "2\n"                 /* rango Medio */
        "1\n"                 /* envio */
        "1\n"                 /* mercadopago */
        "8\n"                 /* rating */
        "1\n"                 /* favorito */
        "Buenas ofertas\n"    /* notas */
        "\n");                /* pause */

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM tienda"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT tipo FROM tienda WHERE nombre='TiendaFutbol'"));
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT url FROM tienda WHERE nombre='TiendaFutbol'"), "https://tf.com") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT direccion FROM tienda WHERE nombre='TiendaFutbol'"), "") == 0);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT vende_botines FROM tienda WHERE nombre='TiendaFutbol'"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT vende_pelotas FROM tienda WHERE nombre='TiendaFutbol'"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT vende_accesorios FROM tienda WHERE nombre='TiendaFutbol'"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT rango_precio FROM tienda WHERE nombre='TiendaFutbol'"));
    TEST_ASSERT_EQUAL_INT(8, (int)entorno_entero("SELECT rating FROM tienda WHERE nombre='TiendaFutbol'"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT favorito FROM tienda WHERE nombre='TiendaFutbol'"));
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT notas FROM tienda WHERE nombre='TiendaFutbol'"), "Buenas ofertas") == 0);
}

void test_crear_tienda_fisica_guarda_direccion(void)
{
    preparar_tabla();
    mono_guion(crear_tienda,
        "LocalFisico\n"        /* nombre; NOSONAR: una respuesta por linea */
        "2\n"                  /* tipo Fisica */
        "Av. Siempre Viva\n"   /* direccion (tipo 2) */
        "555\n"                /* telefono */
        "666\n"                /* whatsapp */
        "@local\n"             /* instagram */
        "local@mail.com\n"     /* email */
        "1\n" "1\n" "1\n" "1\n" "1\n"  /* productos */
        "3\n"                  /* rango Premium */
        "0\n"                  /* envio */
        "0\n"                  /* mercadopago */
        "7\n"                  /* rating */
        "0\n"                  /* favorito */
        "\n"                   /* notas vacia */
        "\n");                 /* pause */

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM tienda"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT tipo FROM tienda WHERE nombre='LocalFisico'"));
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT direccion FROM tienda WHERE nombre='LocalFisico'"), "Av. Siempre Viva") == 0);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT url FROM tienda WHERE nombre='LocalFisico'"), "") == 0);
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT rango_precio FROM tienda WHERE nombre='LocalFisico'"));
    TEST_ASSERT_EQUAL_INT(7, (int)entorno_entero("SELECT rating FROM tienda WHERE nombre='LocalFisico'"));
}

void test_crear_tienda_nombre_vacio_no_inserta(void)
{
    preparar_tabla();
    /* Nombre vacio + pause del aviso de error */
    mono_guion(crear_tienda, "\n\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM tienda"));
}

void test_listar_tiendas_vacio_no_muestra_filas(void)
{
    mono_guion(listar_tiendas, "\n");
    /* Encabezado presente, pero ninguna fila con "Nombre:" */
    TEST_ASSERT_TRUE(strstr(mono_salida(), "LISTADO DE TIENDAS") != NULL);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Nombre:") == NULL);
}

void test_listar_tiendas_muestra_registros(void)
{
    preparar_tabla();
    insertar_tienda_basica("FutbolShop", 0);
    mono_guion(listar_tiendas, "\n");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "FutbolShop") != NULL);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Rating: 8/10") != NULL);
}

void test_listar_tiendas_favorito_primero(void)
{
    preparar_tabla();
    insertar_tienda_basica("Alfa", 1);   /* favorito */
    insertar_tienda_basica("Beta", 0);
    insertar_tienda_basica("Gama", 0);
    mono_guion(listar_tiendas, "\n");

    const char *s = mono_salida();
    const char *pA = strstr(s, "Alfa");
    const char *pB = strstr(s, "Beta");
    const char *pG = strstr(s, "Gama");
    TEST_ASSERT_TRUE(pA != NULL && pB != NULL && pG != NULL);
    /* Alfa (favorito) primero, luego Beta y Gama en orden alfabetico */
    TEST_ASSERT_TRUE(pA < pB);
    TEST_ASSERT_TRUE(pB < pG);
}

void test_listar_tiendas_marca_favorito(void)
{
    preparar_tabla();
    insertar_tienda_basica("FavShop", 1);
    insertar_tienda_basica("NormalShop", 0);
    mono_guion(listar_tiendas, "\n");
    TEST_ASSERT_TRUE(strstr(mono_salida(), "[FAVORITO]") != NULL);
}

void test_modificar_tienda_cambia_campos(void)
{
    preparar_tabla();
    insertar_tienda_basica("Original", 0);
    mono_guion(modificar_tienda,
        "\n"                 /* pause del listar_tiendas interno; NOSONAR: una respuesta por linea */
        "1\n"                /* id a modificar */
        "Modificada\n"       /* nombre */
        "1\n"                /* tipo Online */
        "https://new.com\n"  /* url */
        "999\n"              /* telefono */
        "888\n"              /* whatsapp */
        "@mod\n"             /* instagram */
        "mod@mail.com\n"     /* email */
        "1\n" "0\n" "0\n" "0\n" "0\n"  /* productos */
        "1\n"                /* rango Economico */
        "1\n"                /* envio */
        "0\n"                /* mercadopago */
        "9\n"                /* rating */
        "1\n"                /* favorito */
        "Cambiada\n"         /* notas */
        "\n");               /* pause final */

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM tienda"));
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM tienda WHERE id=1"), "Modificada") == 0);
    TEST_ASSERT_EQUAL_INT(9, (int)entorno_entero("SELECT rating FROM tienda WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT favorito FROM tienda WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT rango_precio FROM tienda WHERE id=1"));
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT notas FROM tienda WHERE id=1"), "Cambiada") == 0);
}

void test_modificar_tienda_cancelar(void)
{
    preparar_tabla();
    insertar_tienda_basica("SinCambios", 0);
    mono_guion(modificar_tienda,
        "\n"    /* pause listar */
        "0\n"); /* id=0 cancelar */
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM tienda WHERE id=1"), "SinCambios") == 0);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM tienda"));
}

void test_modificar_tienda_id_inexistente(void)
{
    preparar_tabla();
    insertar_tienda_basica("Existe", 0);
    mono_guion(modificar_tienda,
        "\n"     /* pause listar */
        "999\n"  /* ID inexistente */
        "\n");   /* pause del error */
    TEST_ASSERT_TRUE(strstr(mono_salida(), "invalido") != NULL);
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM tienda WHERE id=1"), "Existe") == 0);
}

void test_modificar_tienda_nombre_vacio_no_modifica(void)
{
    preparar_tabla();
    insertar_tienda_basica("Original2", 0);
    mono_guion(modificar_tienda,
        "\n"     /* pause listar */
        "1\n"    /* id */
        "\n"     /* nombre vacio */
        "\n");   /* pause del aviso */
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM tienda WHERE id=1"), "Original2") == 0);
}

void test_eliminar_tienda_exitoso(void)
{
    preparar_tabla();
    insertar_tienda_basica("AEliminar", 0);
    mono_guion(eliminar_tienda,
        "\n"    /* pause listar */
        "1\n"   /* id */
        "s\n"   /* confirmar */
        "\n");  /* pause final */
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM tienda"));
}

void test_eliminar_tienda_cancelar_por_id(void)
{
    preparar_tabla();
    insertar_tienda_basica("Intocada", 0);
    mono_guion(eliminar_tienda,
        "\n"    /* pause listar */
        "0\n"); /* id=0 cancelar */
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM tienda"));
    TEST_ASSERT_TRUE(strcmp(entorno_texto("SELECT nombre FROM tienda WHERE id=1"), "Intocada") == 0);
}

void test_eliminar_tienda_confirmar_no(void)
{
    preparar_tabla();
    insertar_tienda_basica("Sobrevive", 0);
    mono_guion(eliminar_tienda,
        "\n"    /* pause listar */
        "1\n"   /* id */
        "n\n"); /* confirmar no */
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM tienda"));
}

void test_eliminar_tienda_id_inexistente(void)
{
    preparar_tabla();
    insertar_tienda_basica("Unica", 0);
    mono_guion(eliminar_tienda,
        "\n"     /* pause listar */
        "999\n"  /* ID inexistente */
        "\n");   /* pause del error */
    TEST_ASSERT_TRUE(strstr(mono_salida(), "invalido") != NULL);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM tienda"));
}

void test_menu_tiendas_muestra_opciones(void)
{
    mono_guion(menu_tiendas, "0\n");
    /* El menu debe mostrar sus opciones antes de leer la eleccion */
    TEST_ASSERT_TRUE(strstr(mono_salida(), "Crear Tienda") != NULL);
}

void test_menu_tiendas_opcion_listar(void)
{
    mono_guion(menu_tiendas,
        "2\n"   /* listar */
        "\n"    /* pause del listar_tiendas */
        "0\n"); /* volver */
    TEST_ASSERT_TRUE(strstr(mono_salida(), "LISTADO DE TIENDAS") != NULL);
}

int main(void)
{
    if (!entorno_abrir("tienda"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_crear_tienda_online_datos_en_bd);
    RUN_TEST(test_crear_tienda_fisica_guarda_direccion);
    RUN_TEST(test_crear_tienda_nombre_vacio_no_inserta);
    RUN_TEST(test_listar_tiendas_vacio_no_muestra_filas);
    RUN_TEST(test_listar_tiendas_muestra_registros);
    RUN_TEST(test_listar_tiendas_favorito_primero);
    RUN_TEST(test_listar_tiendas_marca_favorito);
    RUN_TEST(test_modificar_tienda_cambia_campos);
    RUN_TEST(test_modificar_tienda_cancelar);
    RUN_TEST(test_modificar_tienda_id_inexistente);
    RUN_TEST(test_modificar_tienda_nombre_vacio_no_modifica);
    RUN_TEST(test_eliminar_tienda_exitoso);
    RUN_TEST(test_eliminar_tienda_cancelar_por_id);
    RUN_TEST(test_eliminar_tienda_confirmar_no);
    RUN_TEST(test_eliminar_tienda_id_inexistente);
    RUN_TEST(test_menu_tiendas_muestra_opciones);
    RUN_TEST(test_menu_tiendas_opcion_listar);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
