/*
 * Tests del modulo cancha via su API publica:
 * - textos de tipo, superficie y techada (incluye mascara multi-opcion)
 * - alta simple y completa (con validaciones, horario corto HH:MM y coordenadas)
 * - modificacion campo por campo (texto, entero, hora) y cancelacion
 * - eliminacion sin partidos (ok, cancelar, id inexistente, ya inactiva)
 * - eliminacion con partidos: reasignar, retirar (inactivar), cancelar
 * - reactivar/desactivar via menu
 * - exportacion CSV, JSON, TXT, HTML, PDF y alcance de una cancha
 *
 */

#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "cancha.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    /* Unity exige que exista. */
}

static char *leer_exportacion(const char *nombre, size_t *largo)
{
    char ruta[1024];
    snprintf(ruta, sizeof(ruta), "%s/%s", get_export_dir(), nombre);
    return entorno_leer(ruta, largo);
}

/* ---------- textos ---------- */

static void test_texto_tipo_simples(void)
{
    TEST_ASSERT_EQUAL_STRING("Futbol 5", cancha_texto_tipo(5));
    TEST_ASSERT_EQUAL_STRING("Futbol 7", cancha_texto_tipo(7));
    TEST_ASSERT_EQUAL_STRING("Futbol 11", cancha_texto_tipo(11));
    TEST_ASSERT_EQUAL_STRING("Otro", cancha_texto_tipo(99));
    TEST_ASSERT_EQUAL_STRING("No especificado", cancha_texto_tipo(0));
    TEST_ASSERT_EQUAL_STRING("No especificado", cancha_texto_tipo(42));
}

static void test_texto_tipo_multiple(void)
{
    /* mask Futbol5 | Futbol7 = 3 -> codigo 1000 + 3 */
    TEST_ASSERT_EQUAL_STRING("Futbol 5, Futbol 7", cancha_texto_tipo(1003));
    /* mask Futbol5 | Futbol8 | Otro = 21 */
    TEST_ASSERT_EQUAL_STRING("Futbol 5, Futbol 8, Otro", cancha_texto_tipo(1021));
    /* mask vacio: cae a default */
    TEST_ASSERT_EQUAL_STRING("No especificado", cancha_texto_tipo(1000));
}

static void test_texto_superficie(void)
{
    TEST_ASSERT_EQUAL_STRING("Natural", cancha_texto_superficie(1));
    TEST_ASSERT_EQUAL_STRING("Sintetico", cancha_texto_superficie(2));
    TEST_ASSERT_EQUAL_STRING("Cemento", cancha_texto_superficie(3));
    TEST_ASSERT_EQUAL_STRING("Otra", cancha_texto_superficie(4));
    TEST_ASSERT_EQUAL_STRING("No especificada", cancha_texto_superficie(0));
    TEST_ASSERT_EQUAL_STRING("No especificada", cancha_texto_superficie(7));
    /* mask Natural | Sintetico = 3 -> codigo 2000 + 3 */
    TEST_ASSERT_EQUAL_STRING("Natural, Sintetico", cancha_texto_superficie(2003));
}

static void test_texto_techada(void)
{
    TEST_ASSERT_EQUAL_STRING("SI", cancha_texto_techada(1));
    TEST_ASSERT_EQUAL_STRING("NO", cancha_texto_techada(0));
    TEST_ASSERT_EQUAL_STRING("NO SE", cancha_texto_techada(2));
    TEST_ASSERT_EQUAL_STRING("NO SE", cancha_texto_techada(9));
}

/* ---------- crear ---------- */

static void test_crear_cancha_simple(void)
{
    MonoFin fin = mono_guion(crear_cancha,
                             "1\n"                        /* modo simple */
                             "Cancha Uno\n"               /* nombre */
                             "Av. Siempre Viva 742\n"     /* direccion */
                             "no\n"                       /* confirmar: no cargar imagen */
                             "\n");                       /* pause de la alerta */
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                              "SELECT COUNT(*) FROM cancha WHERE id=1 AND nombre='Cancha Uno'"));
    TEST_ASSERT_EQUAL_STRING("Av. Siempre Viva 742",
                             entorno_texto("SELECT direccion FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT activa FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT tiene_marcador FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT cantidad_canchas FROM cancha"));
}

static void test_crear_cancha_cancelar(void)
{
    /* modo 0: vuelve sin crear */
    MonoFin fin = mono_guion(crear_cancha, "0\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM cancha"));
}

static void test_crear_cancha_completa(void)
{
    MonoFin fin = mono_guion(crear_cancha,
                             "2\n"               /* modo completo */
                             "Cancha Full\n"     /* nombre */
                             "1155556666\n"      /* telefono */
                             "Calle 2 456\n"     /* direccion */
                             "Belgrano\n"        /* localidad */
                             "5\n"               /* tipo */
                             "1\n"               /* superficie */
                             "1\n"               /* techada si */
                             "2\n"               /* iluminacion no */
                             "8:00\n"            /* apertura (formato corto) */
                             "22:00\n"           /* cierre */
                             "1000\n"            /* precio dia */
                             "1500\n"            /* precio noche */
                             "1\n"               /* vestuarios si */
                             "2\n"               /* duchas no */
                             "1\n"               /* buffet si */
                             "2\n"               /* estacionamiento no */
                             "3\n"               /* cantidad canchas */
                             "habilitada\n"      /* estado */
                             "Pasto sintetico\n" /* descripcion */
                             "wsp 123\n"         /* contacto alternativo */
                             "1\n"               /* grabacion si */
                             "1\n"               /* marcador si */
                             "-34.5, -58.4\n"    /* coordenadas */
                             "no\n"              /* confirmar: no cargar imagen */
                             "\n");              /* pause de la alerta */
    TEST_ASSERT_TRUE(fin == MONO_OK);

    TEST_ASSERT_EQUAL_INT(480, (int)entorno_entero(
                              "SELECT horario_apertura_min FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1320, (int)entorno_entero(
                              "SELECT horario_cierre_min FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(100000, (int)entorno_entero(
                              "SELECT precio_hora_dia_centavos FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(150000, (int)entorno_entero(
                              "SELECT precio_hora_noche_centavos FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(3, (int)entorno_entero("SELECT cantidad_canchas FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT tiene_grabacion FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT tiene_marcador FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(5, (int)entorno_entero("SELECT tipo_cancha_codigo FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT superficie_codigo FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT techada_estado_codigo FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tiene_iluminacion FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT tiene_vestuarios FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tiene_duchas FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT tiene_buffet FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT tiene_estacionamiento FROM cancha WHERE id=1"));

    TEST_ASSERT_EQUAL_STRING("-34.5", entorno_texto(
                             "SELECT ROUND(latitud, 4) FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("-58.4", entorno_texto(
                             "SELECT ROUND(longitud, 4) FROM cancha WHERE id=1"));
}

/* ---------- modificar ---------- */

static void test_modificar_cancha_telefono(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre, telefono) VALUES(1, 'Original', '111')");
    MonoFin fin = mono_guion(modificar_cancha,
                             "1\n"    /* ID */
                             "2\n"    /* opcion: telefono */
                             "2222\n" /* nuevo valor */
                             "\n"     /* pause: campo actualizado */
                             "0\n");  /* volver */
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_STRING("2222", entorno_texto(
                             "SELECT telefono FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_STRING("Original", entorno_texto(
                             "SELECT nombre FROM cancha WHERE id=1"));
}

static void test_modificar_cancha_cancelar(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Orig')");
    MonoFin fin = mono_guion(modificar_cancha, "1\n0\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_STRING("Orig", entorno_texto("SELECT nombre FROM cancha WHERE id=1"));
}

static void test_modificar_cancha_id_inexistente(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Orig')");
    /* 999 no existe: mostrar_no_existe + pause_console */
    MonoFin fin = mono_guion(modificar_cancha, "999\n\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM cancha"));
}

static void test_modificar_cancha_iluminacion(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre, tiene_iluminacion) VALUES(1, 'X', 0)");
    MonoFin fin = mono_guion(modificar_cancha,
                             "1\n"
                             "8\n"  /* iluminacion */
                             "1\n"  /* si */
                             "\n"   /* pause */
                             "0\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                              "SELECT tiene_iluminacion FROM cancha WHERE id=1"));
}

static void test_modificar_cancha_servicios(void)
{
    static const struct
    {
        int opcion;
        const char *campo;
    } servicios[] =
    {
        {13, "tiene_vestuarios"}, {14, "tiene_duchas"}, {15, "tiene_buffet"},
        {16, "tiene_estacionamiento"}, {21, "tiene_grabacion"}
    };
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'X')");
    for (size_t i = 0; i < sizeof(servicios) / sizeof(servicios[0]); i++)
    {
        char teclas[40];
        char sql[100];
        snprintf(teclas, sizeof(teclas), "1\n%d\n1\n\n0\n", servicios[i].opcion);
        TEST_ASSERT_TRUE(mono_guion(modificar_cancha, teclas) == MONO_OK);
        snprintf(sql, sizeof(sql), "SELECT %s FROM cancha WHERE id=1", servicios[i].campo);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, (int)entorno_entero(sql), servicios[i].campo);
    }
    /* Cada opcion cambio solo la suya: la iluminacion sigue sin marcar. */
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT IFNULL(tiene_iluminacion, 0) FROM cancha"));
}

static void test_modificar_cancha_horario_corto(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre, horario_apertura_min) VALUES(1, 'X', -1)");
    MonoFin fin = mono_guion(modificar_cancha,
                             "1\n"
                             "9\n"    /* apertura */
                             "7:30\n" /* hora corta H:MM */
                             "\n"
                             "0\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(450, (int)entorno_entero(
                              "SELECT horario_apertura_min FROM cancha WHERE id=1"));
}

/* ---------- eliminar ---------- */

static void test_eliminar_cancha_sin_partidos_cancelar(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'A')");
    /* confirmar usa formato textual si/no, no el 1/2 de solicitar_si_no */
    MonoFin fin = mono_guion(eliminar_cancha, "1\nno\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM cancha"));
}

static void test_eliminar_cancha_sin_partidos_confirmacion_incorrecta(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'A')");
    MonoFin fin = mono_guion(eliminar_cancha,
                             "1\n"
                             "si\n"       /* confirmar si */
                             "texto mal\n" /* no coincide */
                             "\n");       /* pause tras aviso */
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM cancha WHERE id=1"));
}

static void test_eliminar_cancha_sin_partidos_ok(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'A')");
    MonoFin fin = mono_guion(eliminar_cancha,
                             "1\n"
                             "si\n"
                             "BORRAR CANCHA 1\n"
                             "\n");  /* pause de la alerta */
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM cancha WHERE id=1"));
}

static void test_eliminar_cancha_id_inexistente(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'A')");
    MonoFin fin = mono_guion(eliminar_cancha, "999\n\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM cancha"));
}

static void test_eliminar_cancha_ya_inactiva(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre, activa) VALUES(1, 'A', 0)");
    MonoFin fin = mono_guion(eliminar_cancha, "1\n\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM cancha"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT activa FROM cancha WHERE id=1"));
}

static void test_eliminar_cancha_reasignar_partidos(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'C1')");
    entorno_sql("INSERT INTO cancha(id, nombre, activa) VALUES(1, 'Vieja', 1)");
    entorno_sql("INSERT INTO cancha(id, nombre, activa) VALUES(2, 'Nueva', 1)");
    entorno_sql("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, "
                "camiseta_id, resultado) VALUES(1, 1, '2024-01-01 10:00', 2, 1, 1, 1)");
    entorno_sql("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, "
                "camiseta_id, resultado) VALUES(2, 1, '2024-01-02 11:00', 3, 2, 1, 2)");

    MonoFin fin = mono_guion(eliminar_cancha,
                             "1\n"               /* ID */
                             "1\n"               /* opcion: reasignar */
                             "2\n"               /* cancha destino */
                             "si\n"              /* confirmar si */
                             "BORRAR CANCHA 1\n" /* texto exacto */
                             "\n");              /* pause alerta */
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM cancha WHERE id=2"));
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero(
                              "SELECT COUNT(*) FROM partido WHERE cancha_id=2"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero(
                              "SELECT COUNT(*) FROM partido WHERE cancha_id=1"));
}

static void test_eliminar_cancha_retirar_inactiva(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'C1')");
    entorno_sql("INSERT INTO cancha(id, nombre, activa) VALUES(1, 'A', 1)");
    entorno_sql("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, "
                "camiseta_id, resultado) VALUES(1, 1, '2024-01-01 10:00', 2, 1, 1, 1)");

    MonoFin fin = mono_guion(eliminar_cancha,
                             "1\n"  /* ID */
                             "3\n"  /* retirar (inactivar) */
                             "si\n" /* confirmar si */
                             "\n"); /* pause alerta */
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT activa FROM cancha WHERE id=1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
                              "SELECT COUNT(*) FROM partido WHERE cancha_id=1"));
}

/* ---------- reactivar/desactivar ---------- */

static void test_menu_desactivar_cancha(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre, activa) VALUES(1, 'A', 1)");
    MonoFin fin = mono_guion(menu_canchas,
                             "8\n"   /* Reactivar/Desactivar */
                             "1\n"   /* ID */
                             "si\n"  /* confirmar si */
                             "\n"    /* pause alerta */
                             "0\n"); /* volver */
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT activa FROM cancha WHERE id=1"));
}

static void test_menu_reactivar_cancha(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre, activa) VALUES(1, 'A', 0)");
    MonoFin fin = mono_guion(menu_canchas,
                             "8\n"
                             "1\n"
                             "si\n"
                             "\n"
                             "0\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT activa FROM cancha WHERE id=1"));
}

static void test_menu_reactivar_cancelar(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre, activa) VALUES(1, 'A', 1)");
    MonoFin fin = mono_guion(menu_canchas,
                             "8\n"
                             "1\n"
                             "no\n"  /* confirmar no: sin pause */
                             "0\n"); /* volver */
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT activa FROM cancha WHERE id=1"));
}

/* ---------- exportacion ---------- */

static void test_exportar_csv(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre, telefono, direccion, localidad, "
                "tipo_cancha_codigo, superficie_codigo, techada_estado_codigo, "
                "tiene_iluminacion, horario_apertura_min, horario_cierre_min, "
                "precio_hora_dia_centavos, precio_hora_noche_centavos, "
                "tiene_vestuarios, tiene_duchas, tiene_buffet, tiene_estacionamiento, "
                "cantidad_canchas, estado, descripcion, contacto_alt, activa, "
                "tiene_grabacion, tiene_marcador) VALUES( "
                "1, 'Cancha Uno', '111', 'Av. 1', 'Centro', "
                "5, 2, 1, 1, 480, 1320, 100000, 150000, "
                "1, 0, 1, 0, 2, 'habilitada', 'desc', 'wsp', 1, 0, 2)");

    MonoFin fin = mono_guion(menu_canchas,
                             "9\n"   /* exportar informacion */
                             "1\n"   /* todas */
                             "1\n"   /* formato especifico */
                             "2\n"   /* CSV */
                             "\n"    /* pause alerta */
                             "0\n"); /* volver */
    TEST_ASSERT_TRUE(fin == MONO_OK);

    size_t largo = 0;
    char *contenido = leer_exportacion("canchas_informacion.csv", &largo);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "id,nombre,telefono,direccion,localidad"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "1,\"Cancha Uno\",\"111\",\"Av. 1\""));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Futbol 5"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Sintetico"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "1000.00,1500.00,1,0,1,0,2"));
    free(contenido);
}

static void test_exportar_json(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Norte')");
    MonoFin fin = mono_guion(menu_canchas, "9\n1\n1\n3\n\n0\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    size_t largo = 0;
    char *contenido = leer_exportacion("canchas_informacion.json", &largo);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"canchas_informacion\""));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"Norte\""));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"canchas\""));
    free(contenido);
}

static void test_exportar_txt(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Sur')");
    MonoFin fin = mono_guion(menu_canchas, "9\n1\n1\n1\n\n0\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    size_t largo = 0;
    char *contenido = leer_exportacion("canchas_informacion.txt", &largo);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "ID                 : 1"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "Nombre             : Sur"));
    free(contenido);
}

static void test_exportar_html(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'Oeste')");
    MonoFin fin = mono_guion(menu_canchas, "9\n1\n1\n4\n\n0\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    size_t largo = 0;
    char *contenido = leer_exportacion("canchas_informacion.html", &largo);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<html"));
    TEST_ASSERT_NOT_NULL(strstr(contenido, "<td>Oeste</td>"));
    free(contenido);
}

static void test_exportar_pdf(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'PDF Test')");
    MonoFin fin = mono_guion(menu_canchas, "9\n1\n1\n5\n\n0\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    size_t largo = 0;
    char *contenido = leer_exportacion("canchas_informacion.pdf", &largo);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_TRUE(largo > 4);
    TEST_ASSERT_TRUE(strncmp(contenido, "%PDF", 4) == 0);
    free(contenido);
}

static void test_exportar_una_cancha_csv(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'SoloUno')");
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(2, 'OtroNo')");
    MonoFin fin = mono_guion(menu_canchas,
                             "9\n"   /* exportar */
                             "2\n"   /* solo una cancha */
                             "1\n"   /* id */
                             "1\n"   /* formato especifico */
                             "2\n"   /* CSV */
                             "\n"    /* pause */
                             "0\n"); /* volver */
    TEST_ASSERT_TRUE(fin == MONO_OK);
    size_t largo = 0;
    char *contenido = leer_exportacion("cancha_1_informacion.csv", &largo);
    TEST_ASSERT_NOT_NULL(contenido);
    TEST_ASSERT_NOT_NULL(strstr(contenido, "\"SoloUno\""));
    TEST_ASSERT_NULL(strstr(contenido, "\"OtroNo\""));
    free(contenido);
}

static void test_exportar_cancelar(void)
{
    entorno_sql("INSERT INTO cancha(id, nombre) VALUES(1, 'A')");
    /* 9 -> 0 (cancelar alcance) -> 0 (volver al menu) */
    MonoFin fin = mono_guion(menu_canchas, "9\n0\n0\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_NULL(strstr(mono_salida(), "Exportado"));
}

static void test_exportar_sin_canchas(void)
{
    /* sin registros: mostrar_no_hay_registros + pause; luego volver */
    MonoFin fin = mono_guion(menu_canchas, "9\n\n0\n");
    TEST_ASSERT_TRUE(fin == MONO_OK);
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No hay"));
}

int main(void)
{
    if (!entorno_abrir("cancha_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_texto_tipo_simples);
    RUN_TEST(test_texto_tipo_multiple);
    RUN_TEST(test_texto_superficie);
    RUN_TEST(test_texto_techada);
    RUN_TEST(test_crear_cancha_simple);
    RUN_TEST(test_crear_cancha_cancelar);
    RUN_TEST(test_crear_cancha_completa);
    RUN_TEST(test_modificar_cancha_telefono);
    RUN_TEST(test_modificar_cancha_cancelar);
    RUN_TEST(test_modificar_cancha_id_inexistente);
    RUN_TEST(test_modificar_cancha_iluminacion);
    RUN_TEST(test_modificar_cancha_servicios);
    RUN_TEST(test_modificar_cancha_horario_corto);
    RUN_TEST(test_eliminar_cancha_sin_partidos_cancelar);
    RUN_TEST(test_eliminar_cancha_sin_partidos_confirmacion_incorrecta);
    RUN_TEST(test_eliminar_cancha_sin_partidos_ok);
    RUN_TEST(test_eliminar_cancha_id_inexistente);
    RUN_TEST(test_eliminar_cancha_ya_inactiva);
    RUN_TEST(test_eliminar_cancha_reasignar_partidos);
    RUN_TEST(test_eliminar_cancha_retirar_inactiva);
    RUN_TEST(test_menu_desactivar_cancha);
    RUN_TEST(test_menu_reactivar_cancha);
    RUN_TEST(test_menu_reactivar_cancelar);
    RUN_TEST(test_exportar_csv);
    RUN_TEST(test_exportar_json);
    RUN_TEST(test_exportar_txt);
    RUN_TEST(test_exportar_html);
    RUN_TEST(test_exportar_pdf);
    RUN_TEST(test_exportar_una_cancha_csv);
    RUN_TEST(test_exportar_cancelar);
    RUN_TEST(test_exportar_sin_canchas);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
