/*
 * Tests para camiseta.c: creacion (simple y avanzada), edicion, eliminacion
 * (con y sin partidos, cancelada, con id inexistente), reactivar/desactivar
 * via menu, ver y cargar informacion via menu, sortear, y el flujo de imagen
 * (abrir con visor configurado, default, o visor no soportado en Windows,
 * incluyendo guardar el visor preferido desde Ajustes Imagen).
 */
#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"

#include "camiseta.h"
#include "db.h"

#include <stdio.h>
#include <string.h>

static void envoltorio_menu_camisetas(void)
{
    menu_camisetas();
}

void setUp(void)
{
    mock_sistema_reiniciar();
    mock_sistema.bloquear = 1;
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

/* --- crear_camiseta --- */

static void test_crear_camiseta_simple_inserta_registro(void)
{
    mono_guion(crear_camiseta, "1\nMiPrimera\nn\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM camiseta"));
    TEST_ASSERT_EQUAL_STRING("MiPrimera",
        entorno_texto("SELECT nombre FROM camiseta WHERE id=1"));
}

static void test_crear_camiseta_modo_cancelar_no_inserta(void)
{
    mono_guion(crear_camiseta, "0\n");

    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta"));
}

static void test_crear_camiseta_avanzada_guarda_campos(void)
{
    /* modo 2 = avanzado. Orden de prompts: nombre, color_principal, color_sec,
     * marca, modelo, temporada, estado_fisico (1..5), fecha, costo,
     * observaciones, proveedor, fue_regalo (1=Si/2=No), confirmar imagen. */
    mono_guion(crear_camiseta,
        "2\n"
        "AvanCam\n"
        "Rojo\n"
        "Azul\n"
        "Nike\n"
        "ModX\n"
        "2025\n"
        "1\n"
        "2025-01-15\n"
        "50.25\n"
        "\n"
        "ProveedorX\n"
        "2\n"
        "n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM camiseta"));
    TEST_ASSERT_EQUAL_STRING("AvanCam",
        entorno_texto("SELECT nombre FROM camiseta WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Rojo",
        entorno_texto("SELECT color_principal FROM camiseta WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Azul",
        entorno_texto("SELECT color_secundario FROM camiseta WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Nike",
        entorno_texto("SELECT marca FROM camiseta WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Nueva",
        entorno_texto("SELECT estado_fisico FROM camiseta WHERE id=1"));
    /* 50.25 -> 5025 centavos. */
    TEST_ASSERT_EQUAL_INT(5025,
        (int)entorno_entero("SELECT costo_centavos FROM camiseta WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(0,
        (int)entorno_entero("SELECT fue_regalo FROM camiseta WHERE id=1"));
}

/* --- editar_camiseta --- */

static void test_editar_camiseta_cambia_nombre(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Vieja')");

    mono_guion(editar_camiseta, "1\nNueva\n");

    TEST_ASSERT_EQUAL_STRING("Nueva",
        entorno_texto("SELECT nombre FROM camiseta WHERE id=1"));
}

static void test_editar_camiseta_cancelar_no_cambia(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Vieja')");

    mono_guion(editar_camiseta, "0\n");

    TEST_ASSERT_EQUAL_STRING("Vieja",
        entorno_texto("SELECT nombre FROM camiseta WHERE id=1"));
}

static void test_editar_camiseta_id_inexistente(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Vieja')");

    /* id 999 no existe; ademas consume el pause_console del error. */
    mono_guion(editar_camiseta, "999\n\n");

    TEST_ASSERT_EQUAL_STRING("Vieja",
        entorno_texto("SELECT nombre FROM camiseta WHERE id=1"));
}

/* --- eliminar_camiseta --- */

static void test_eliminar_camiseta_sin_partidos_confirmada(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Borrar')");

    /* id, confirmar(S), texto exacto "BORRAR CAMISETA 1". */
    mono_guion(eliminar_camiseta, "1\ns\nBORRAR CAMISETA 1\n");

    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM camiseta"));
}

static void test_eliminar_camiseta_cancelada(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Borrar')");

    /* El usuario dice "no" en la primera confirmacion. */
    mono_guion(eliminar_camiseta, "1\nn\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM camiseta"));
}

static void test_eliminar_camiseta_confirmacion_texto_erroneo(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Borrar')");

    /* Dice si, pero la frase no coincide; el codigo pausa y no borra. */
    mono_guion(eliminar_camiseta, "1\ns\nNO ES ESTO\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM camiseta"));
}

static void test_eliminar_camiseta_id_inexistente(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Existe')");

    mono_guion(eliminar_camiseta, "999\n\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM camiseta"));
}

/* --- reactivar_camiseta via menu_camisetas (opcion 11) --- */

static void test_menu_reactivar_desactiva(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre, activa) VALUES(1, 'C1', 1)");

    /* Opcion 11, id 1, confirmar "s" para desactivar, salir del menu con 0. */
    mono_guion(envoltorio_menu_camisetas, "11\n1\ns\n0\n");

    TEST_ASSERT_EQUAL_INT(0,
        (int)entorno_entero("SELECT activa FROM camiseta WHERE id=1"));
}

static void test_menu_reactivar_reactiva(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre, activa) VALUES(1, 'C1', 0)");

    mono_guion(envoltorio_menu_camisetas, "11\n1\ns\n0\n");

    TEST_ASSERT_EQUAL_INT(1,
        (int)entorno_entero("SELECT activa FROM camiseta WHERE id=1"));
}

/* --- ver_informacion_camiseta via menu_camisetas (opcion 9) --- */

static void test_menu_ver_informacion_muestra_datos(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre, color_principal, marca) "
                "VALUES(1, 'CamTest', 'Rojo', 'Nike')");

    /* Opcion 9, id, pausa, salir. */
    mono_guion(envoltorio_menu_camisetas, "9\n1\n\n0\n");

    const char *salida = mono_salida();
    TEST_ASSERT_NOT_NULL(strstr(salida, "CamTest"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Rojo"));
    TEST_ASSERT_NOT_NULL(strstr(salida, "Nike"));
}

/* --- cargar_informacion_camiseta via menu_camisetas (opcion 10) --- */

static void test_menu_cargar_informacion_completa(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'CamSinInfo')");

    /* Opcion 10, id, y luego los campos en el orden de completar_informacion:
     * color_principal, color_secundario, marca, modelo, temporada,
     * estado_fisico (opcion 1..5), fecha_compra, costo, observaciones (vacio),
     * proveedor, fue_regalo (1=Si/2=No). Salir con 0. */
    mono_guion(envoltorio_menu_camisetas,
        "10\n"
        "1\n"
        "Rojo\n"
        "Azul\n"
        "Nike\n"
        "Mod\n"
        "2025\n"
        "1\n"
        "2025-01-15\n"
        "100\n"
        "\n"
        "Prov\n"
        "2\n"
        "0\n");

    TEST_ASSERT_EQUAL_STRING("Rojo",
        entorno_texto("SELECT color_principal FROM camiseta WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Nueva",
        entorno_texto("SELECT estado_fisico FROM camiseta WHERE id=1"));
    /* 100.00 -> 10000 centavos. */
    TEST_ASSERT_EQUAL_INT(10000,
        (int)entorno_entero("SELECT costo_centavos FROM camiseta WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(0,
        (int)entorno_entero("SELECT fue_regalo FROM camiseta WHERE id=1"));
}

/* --- Ajustes Imagen: guardar visor preferido (opcion 8, submenu 1) --- */

/* Windows solo acepta 'auto' o 'mspaint'; Linux, cualquier programa instalado. */
#ifdef _WIN32
#define VISOR "mspaint"
#else
#define VISOR "xdg-open"
#endif

static void test_menu_ajustes_visor_guarda_el_elegido(void)
{
    mock_visor_instalar();
    mono_guion(envoltorio_menu_camisetas, "8\n1\n" VISOR "\n\n0\n0\n");

    TEST_ASSERT_EQUAL_STRING(VISOR,
        entorno_texto("SELECT image_viewer FROM settings WHERE id=1"));
}

static void test_menu_ajustes_visor_auto_guarda_vacio(void)
{
    /* 'auto' se guarda como cadena vacia (default). */
    mono_guion(envoltorio_menu_camisetas, "8\n1\nauto\n\n0\n0\n");

    TEST_ASSERT_EQUAL_STRING("",
        entorno_texto("SELECT image_viewer FROM settings WHERE id=1"));
}

static void test_menu_ajustes_visor_rechaza_gedit_en_windows(void)
{
    /* En Windows cualquier valor que no sea 'auto'/'mspaint' se rechaza;
     * la fila settings queda en su valor por defecto ''. */
    mono_guion(envoltorio_menu_camisetas, "8\n1\ngedit\n\n0\n0\n");

    TEST_ASSERT_EQUAL_STRING("",
        entorno_texto("SELECT image_viewer FROM settings WHERE id=1"));
}

/* --- sortear_camiseta via menu_camisetas (opcion 5, submenu 1) --- */

static void test_menu_sortear_marca_camiseta(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre, activa, sorteada) "
                "VALUES(1, 'C1', 1, 0)");

    mono_guion(envoltorio_menu_camisetas, "5\n1\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT(1,
        (int)entorno_entero("SELECT sorteada FROM camiseta WHERE id=1"));
}

/* --- ver_imagen_camiseta --- */

static void test_ver_imagen_sin_imagen(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre, imagen_ruta) "
                "VALUES(1, 'C1', '')");

    /* id, pausa del error. */
    mono_guion(ver_imagen_camiseta, "1\n\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "imagen"));
}

static void test_ver_imagen_con_imagen_auto_llama_a_abrir(void)
{
    /* El archivo debe existir en get_images_dir() para que resuelva la ruta. */
    char ruta[1024];
    snprintf(ruta, sizeof(ruta), "%s/test_cam_auto.jpg", get_images_dir());
    entorno_escribir(ruta, "jpgdata", 7);

    entorno_sql("INSERT INTO camiseta(id, nombre, imagen_ruta) "
                "VALUES(1, 'C1', 'test_cam_auto.jpg')");
    entorno_sql("INSERT OR REPLACE INTO settings(id, image_viewer) "
                "VALUES(1, 'auto')");

    mock_visor_instalar();
    mock_sistema.abrir_ok = 1;

    mono_guion(ver_imagen_camiseta, "1\n\n");

    /* Con viewer 'auto', abrir_imagen_en_sistema cae al default. */
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Abriendo imagen"));
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.abiertos);
}

static void test_ver_imagen_con_visor_elegido(void)
{
    char ruta[1024];
    snprintf(ruta, sizeof(ruta), "%s/test_cam_visor.jpg", get_images_dir());
    entorno_escribir(ruta, "jpgdata", 7);

    entorno_sql("INSERT INTO camiseta(id, nombre, imagen_ruta) "
                "VALUES(1, 'C1', 'test_cam_visor.jpg')");
    entorno_sql("INSERT OR REPLACE INTO settings(id, image_viewer) "
                "VALUES(1, '" VISOR "')");

    mock_visor_instalar();
    mock_sistema.abrir_ok = 1;

    mono_guion(ver_imagen_camiseta, "1\n\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Abriendo imagen"));
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.abiertos);
}

static void test_ver_imagen_con_visor_no_soportado(void)
{
    char ruta[1024];
    snprintf(ruta, sizeof(ruta), "%s/test_cam_ausente.jpg", get_images_dir());
    entorno_escribir(ruta, "jpgdata", 7);

    entorno_sql("INSERT INTO camiseta(id, nombre, imagen_ruta) "
                "VALUES(1, 'C1', 'test_cam_ausente.jpg')");
    entorno_sql("INSERT OR REPLACE INTO settings(id, image_viewer) "
                "VALUES(1, 'visor-ausente')");

    mock_visor_instalar();
    mock_sistema.abrir_ok = 1;

    mono_guion(ver_imagen_camiseta, "1\n\n");

    /* Aparece el aviso con el nombre del visor no soportado y luego se abre
     * con la aplicacion por defecto. */
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "visor-ausente"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Abriendo imagen"));
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.abiertos);
}

/* Antes se limpiaba y se dibujaba el encabezado dos veces: la pantalla parpadeaba. */
static void test_el_listado_se_dibuja_una_sola_vez(void)
{
    TEST_ASSERT_TRUE(entorno_sembrar(3));
    mono_guion(listar_camisetas, "0\n");
    int veces = 0;
    for (const char *p = mono_salida(); (p = strstr(p, "\033[2J")) != NULL; p++)
    {
        veces++;
    }
    TEST_ASSERT_EQUAL_INT(1, veces);
}

int main(void)
{
    if (!entorno_abrir("camiseta_flujos"))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_crear_camiseta_simple_inserta_registro);
    RUN_TEST(test_crear_camiseta_modo_cancelar_no_inserta);
    RUN_TEST(test_crear_camiseta_avanzada_guarda_campos);
    RUN_TEST(test_editar_camiseta_cambia_nombre);
    RUN_TEST(test_editar_camiseta_cancelar_no_cambia);
    RUN_TEST(test_editar_camiseta_id_inexistente);
    RUN_TEST(test_eliminar_camiseta_sin_partidos_confirmada);
    RUN_TEST(test_eliminar_camiseta_cancelada);
    RUN_TEST(test_eliminar_camiseta_confirmacion_texto_erroneo);
    RUN_TEST(test_eliminar_camiseta_id_inexistente);
    RUN_TEST(test_menu_reactivar_desactiva);
    RUN_TEST(test_menu_reactivar_reactiva);
    RUN_TEST(test_menu_ver_informacion_muestra_datos);
    RUN_TEST(test_menu_cargar_informacion_completa);
    RUN_TEST(test_menu_ajustes_visor_guarda_el_elegido);
    RUN_TEST(test_menu_ajustes_visor_auto_guarda_vacio);
    RUN_TEST(test_menu_ajustes_visor_rechaza_gedit_en_windows);
    RUN_TEST(test_menu_sortear_marca_camiseta);
    RUN_TEST(test_ver_imagen_sin_imagen);
    RUN_TEST(test_ver_imagen_con_imagen_auto_llama_a_abrir);
    RUN_TEST(test_ver_imagen_con_visor_elegido);
    RUN_TEST(test_ver_imagen_con_visor_no_soportado);
    RUN_TEST(test_el_listado_se_dibuja_una_sola_vez);

    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
