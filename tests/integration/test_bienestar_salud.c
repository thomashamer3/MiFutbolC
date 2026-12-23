/*
 * Tests de bienestar (parte 2): salud, controles medicos, estudios adjuntos,
 * alimentacion, dias nutricionales e informe mensual PDF.
 *
 * La unica funcion publica del modulo es menu_bienestar(), asi que se navega
 * con mono_guion y se verifican filas/valores en la base
 * (entorno_entero/entorno_texto) y el texto mostrado (mono_salida).
 *
 * SOSPECHA: comparacion_alimentacion_vs_rendimiento: la consulta filtra por
 *   "partido.fecha", columna que no existe (la tabla tiene fecha_hora), asi
 *   que siempre termina mostrando "Error consultando comparacion.".
 * SOSPECHA: flags_alimentacion: el SQL usa strftime('%%Y-%%m-%%d', ...) dentro
 *   de un literal C (no pasa por printf), por lo que nunca coincide con
 *   bienestar_comida.fecha y el listado siempre sale vacio.
 */

#include "unity/unity.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "bienestar.h"
#include "db.h"
#include <stdio.h>
#include <string.h>

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

/* ---------- SALUD: perfil ---------- */

static void test_salud_perfil_vacio(void)
{
    mono_guion(menu_bienestar, "8\n1\n\n0\n0\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No hay datos de salud registrados."));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_salud"));
}

static void test_salud_actualizar_perfil_y_ver(void)
{
    mono_guion(menu_bienestar,
               "8\n2\n175.5\n70.2\nO+\n15/03/2025\ncintura 80\nnotas uno\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_salud WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(175, (int)entorno_entero(
        "SELECT CAST(altura_cm AS INTEGER) FROM bienestar_salud WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(70, (int)entorno_entero(
        "SELECT CAST(peso_kg AS INTEGER) FROM bienestar_salud WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("O+", entorno_texto("SELECT tipo_sangre FROM bienestar_salud WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("2025-03-15", entorno_texto(
        "SELECT ultima_revision FROM bienestar_salud WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("cintura 80", entorno_texto("SELECT medidas FROM bienestar_salud WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("notas uno", entorno_texto("SELECT notas FROM bienestar_salud WHERE id = 1"));

    mono_guion(menu_bienestar, "8\n1\n\n0\n0\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Altura (cm): 175.5"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Peso (kg): 70.2"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Tipo de sangre: O+"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Mediciones: cintura 80"));
}

static void test_salud_perfil_valores_invalidos_guardan_cero(void)
{
    mono_guion(menu_bienestar,
               "8\n2\nabc\n-3.5\n\n10/01/2025\n\n\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM bienestar_salud WHERE id = 1 AND altura_cm = 0 AND peso_kg = 0"));
    TEST_ASSERT_EQUAL_STRING("2025-01-10", entorno_texto(
        "SELECT ultima_revision FROM bienestar_salud WHERE id = 1"));
}

/* ---------- SALUD: controles medicos ---------- */

static void test_salud_registrar_control_medico_fecha_invalida_reintenta(void)
{
    mono_guion(menu_bienestar,
               "8\n3\n10-04-2025\n10/04/2025\nCardiologia\nDr Perez\nTodo bien\nNada\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_control_medico"));
    TEST_ASSERT_EQUAL_STRING("2025-04-10", entorno_texto(
        "SELECT fecha FROM bienestar_control_medico WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Cardiologia", entorno_texto(
        "SELECT tipo FROM bienestar_control_medico WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Dr Perez", entorno_texto(
        "SELECT profesional FROM bienestar_control_medico WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Todo bien", entorno_texto(
        "SELECT resultado FROM bienestar_control_medico WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Nada", entorno_texto(
        "SELECT notas FROM bienestar_control_medico WHERE id = 1"));

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Fecha invalida"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Control medico guardado."));
}

static void test_salud_listar_controles_medicos(void)
{
    entorno_sql("INSERT INTO bienestar_control_medico(fecha, tipo, profesional, resultado) "
                "VALUES('2025-02-01', 'Cardiologia', 'Dr Perez', 'Normal')");
    entorno_sql("INSERT INTO bienestar_control_medico(fecha, tipo, profesional, resultado) "
                "VALUES('2025-03-05', 'Clinico', 'Dra Gomez', 'Ok')");

    mono_guion(menu_bienestar, "8\n4\n\n0\n0\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Cardiologia"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Dr Perez"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Clinico"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Dra Gomez"));
}

static void test_salud_editar_control_medico(void)
{
    entorno_sql("INSERT INTO bienestar_control_medico(fecha, tipo, profesional, resultado, notas) "
                "VALUES('2025-01-01', 'Original', 'Viejo', 'Sin datos', 'nada')");

    /* ID 0 cancela: el registro queda igual. */
    mono_guion(menu_bienestar, "8\n5\n\n0\n0\n0\n");
    TEST_ASSERT_EQUAL_STRING("Original", entorno_texto(
        "SELECT tipo FROM bienestar_control_medico WHERE id = 1"));

    mono_guion(menu_bienestar,
               "8\n5\n\n1\n12/05/2025\nClinico\nDra Gomez\nNormal\nTodo ok\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_control_medico"));
    TEST_ASSERT_EQUAL_STRING("2025-05-12", entorno_texto(
        "SELECT fecha FROM bienestar_control_medico WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Clinico", entorno_texto(
        "SELECT tipo FROM bienestar_control_medico WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Dra Gomez", entorno_texto(
        "SELECT profesional FROM bienestar_control_medico WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Normal", entorno_texto(
        "SELECT resultado FROM bienestar_control_medico WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Todo ok", entorno_texto(
        "SELECT notas FROM bienestar_control_medico WHERE id = 1"));
}

static void test_salud_eliminar_control_medico(void)
{
    entorno_sql("INSERT INTO bienestar_control_medico(fecha, tipo) VALUES('2025-01-01', 'Uno')");
    entorno_sql("INSERT INTO bienestar_control_medico(fecha, tipo) VALUES('2025-02-01', 'Dos')");

    /* ID 0: cancela. */
    mono_guion(menu_bienestar, "8\n6\n\n0\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_control_medico"));

    /* Confirmacion negativa: no borra. */
    mono_guion(menu_bienestar, "8\n6\n\n1\nn\n\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(2, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_control_medico"));

    /* Confirmacion positiva: borra solo el ID elegido. */
    mono_guion(menu_bienestar, "8\n6\n\n2\ns\n\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_control_medico"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM bienestar_control_medico WHERE id = 1"));
}

/* ---------- SALUD: estudios adjuntos ---------- */

static void test_salud_adjuntar_documento(void)
{
    entorno_sql("INSERT INTO bienestar_control_medico(fecha, tipo) VALUES('2025-01-01', 'Clinico')");

    /* El dialogo se simula con un nombre simple (sin separador) para que
     * app_get_file_extension / app_get_file_name_from_path lo procesen limpio. */
    entorno_escribir("estudio_prueba.txt", "contenido del estudio", 21);
    mock_sistema.dialogo = "estudio_prueba.txt";

    mono_guion(menu_bienestar, "8\n7\n1\n\n0\n0\n");
    mock_sistema.dialogo = NULL;

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM bienestar_estudio_archivo WHERE control_id = 1"));
    TEST_ASSERT_EQUAL_STRING("documento", entorno_texto(
        "SELECT tipo_archivo FROM bienestar_estudio_archivo WHERE id = 1"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM bienestar_estudio_archivo "
        "WHERE ruta_archivo LIKE 'Imagenes/estudio_1_%.txt'"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Archivo adjuntado correctamente."));
}

static void test_salud_adjuntar_cancela_selector(void)
{
    entorno_sql("INSERT INTO bienestar_control_medico(fecha, tipo) VALUES('2025-01-01', 'Clinico')");
    mock_sistema.dialogo = NULL;

    mono_guion(menu_bienestar, "8\n7\n1\n\n0\n0\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No se selecciono ningun archivo."));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_estudio_archivo"));
}

static void test_salud_adjuntar_formato_no_soportado(void)
{
    entorno_sql("INSERT INTO bienestar_control_medico(fecha, tipo) VALUES('2025-01-01', 'Clinico')");
    entorno_escribir("estudio_malo.exe", "MZ", 2);
    mock_sistema.dialogo = "estudio_malo.exe";

    mono_guion(menu_bienestar, "8\n7\n1\n\n0\n0\n");
    mock_sistema.dialogo = NULL;

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Formato no soportado"));
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_estudio_archivo"));
}

static void test_salud_ver_archivos_de_control(void)
{
    entorno_sql("INSERT INTO bienestar_control_medico(fecha, tipo) VALUES('2025-01-01', 'Clinico')");

    /* Control sin archivos. */
    mono_guion(menu_bienestar, "8\n8\n1\n\n0\n0\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No hay archivos adjuntos para este control."));

    /* Archivo registrado cuya copia no existe en disco. */
    entorno_sql("INSERT INTO bienestar_estudio_archivo(control_id, nombre_original, ruta_archivo, "
                "tipo_archivo, fecha_subida) "
                "VALUES(1, 'receta.txt', 'Imagenes/receta_inexistente.txt', 'documento', '2025-01-02')");

    mono_guion(menu_bienestar, "8\n8\n1\n1\n\n0\n0\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "receta.txt"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Archivo no encontrado en la carpeta de imagenes."));
}

static void test_salud_eliminar_archivo_de_control(void)
{
    entorno_sql("INSERT INTO bienestar_control_medico(fecha, tipo) VALUES('2025-01-01', 'Clinico')");
    entorno_sql("INSERT INTO bienestar_estudio_archivo(control_id, nombre_original, ruta_archivo, "
                "tipo_archivo, fecha_subida) "
                "VALUES(1, 'receta.txt', 'Imagenes/receta.txt', 'documento', '2025-01-02')");

    /* Confirmacion negativa: no se borra. */
    mono_guion(menu_bienestar, "8\n9\n1\n1\nn\n\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_estudio_archivo"));

    /* Confirmacion positiva: se borra el registro. */
    mono_guion(menu_bienestar, "8\n9\n1\n1\ns\n\n0\n0\n");
    TEST_ASSERT_EQUAL_INT(0, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_estudio_archivo"));
}

/* ---------- ALIMENTACION ---------- */

static void test_alimentacion_registrar_comida(void)
{
    mono_guion(menu_bienestar, "4\n1\n05/04/2025\n2\n1\nMilanesa\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_comida"));
    TEST_ASSERT_EQUAL_STRING("2025-04-05", entorno_texto("SELECT fecha FROM bienestar_comida WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Almuerzo", entorno_texto("SELECT tipo FROM bienestar_comida WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Mala", entorno_texto("SELECT calidad FROM bienestar_comida WHERE id = 1"));
    TEST_ASSERT_EQUAL_STRING("Milanesa", entorno_texto(
        "SELECT descripcion FROM bienestar_comida WHERE id = 1"));
}

static void test_alimentacion_listar_comidas(void)
{
    mono_guion(menu_bienestar, "4\n2\n\n0\n0\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No hay comidas registradas."));

    entorno_sql("INSERT INTO bienestar_comida(fecha, tipo, calidad, descripcion) "
                "VALUES('2025-04-04', 'Desayuno', 'Regular', 'Cafe')");
    entorno_sql("INSERT INTO bienestar_comida(fecha, tipo, calidad, descripcion) "
                "VALUES('2025-04-05', 'Cena', 'Buena', 'Pasta')");

    mono_guion(menu_bienestar, "4\n2\n\n0\n0\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Cafe"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Pasta"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Buena"));
}

static void test_alimentacion_estadisticas(void)
{
    /* Sin datos: 0 dias, 0%. */
    mono_guion(menu_bienestar, "4\n7\n\n0\n0\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Dias con alimentacion registrada: 0"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(),
                                 "Porcentaje de dias con buena alimentacion: 0.0%"));

    /* Dos dias distintos: 01/04 tiene una Buena y una Mala, 02/04 solo Mala. */
    entorno_sql("INSERT INTO bienestar_comida(fecha, tipo, calidad, descripcion) "
                "VALUES('2025-04-01', 'Desayuno', 'Buena', '')");
    entorno_sql("INSERT INTO bienestar_comida(fecha, tipo, calidad, descripcion) "
                "VALUES('2025-04-01', 'Almuerzo', 'Mala', '')");
    entorno_sql("INSERT INTO bienestar_comida(fecha, tipo, calidad, descripcion) "
                "VALUES('2025-04-02', 'Cena', 'Mala', '')");

    mono_guion(menu_bienestar, "4\n7\n\n0\n0\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Dias con alimentacion registrada: 2"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Dias con alimentacion buena: 1"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(),
                                 "Porcentaje de dias con buena alimentacion: 50.0%"));
}

static void test_alimentacion_dia_nutricional_y_upsert(void)
{
    mono_guion(menu_bienestar, "4\n3\n20/03/2025\n2\n1\n70.5\nbuen dia\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM bienestar_dia_nutricional "
        "WHERE fecha = '2025-03-20' AND hidratacion = 'Media' AND alcohol = 1 "
        "AND notas = 'buen dia' AND peso_corporal > 70.4 AND peso_corporal < 70.6"));

    /* Misma fecha: actualiza la fila y un peso no numerico queda en NULL. */
    mono_guion(menu_bienestar, "4\n3\n20/03/2025\n3\n0\nabc\nsegunda\n\n0\n0\n");

    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero("SELECT COUNT(*) FROM bienestar_dia_nutricional"));
    TEST_ASSERT_EQUAL_INT(1, (int)entorno_entero(
        "SELECT COUNT(*) FROM bienestar_dia_nutricional "
        "WHERE hidratacion = 'Alta' AND alcohol = 0 AND peso_corporal IS NULL "
        "AND notas = 'segunda'"));
}

static void test_alimentacion_listar_dias_nutricionales(void)
{
    entorno_sql("INSERT INTO bienestar_dia_nutricional(fecha, hidratacion, alcohol, peso_corporal, notas) "
                "VALUES('2025-03-20', 'Baja', 1, NULL, '')");
    entorno_sql("INSERT INTO bienestar_dia_nutricional(fecha, hidratacion, alcohol, peso_corporal, notas) "
                "VALUES('2025-03-21', 'Alta', 0, 72.5, '')");

    mono_guion(menu_bienestar, "4\n4\n\n0\n0\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Alta | No | 72.5"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Baja | Si | N/A"));
}

/* ---------- INFORME MENSUAL PDF ---------- */

static void test_informe_mensual_mes_invalido_reintenta(void)
{
    /* "13/2025" es un mes invalido: repregunta; despues acepta "03/2025". */
    mono_guion(menu_bienestar, "7\n13/2025\n03/2025\n\n0\n0\n0\n0\n");

    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "INFORME PERSONAL MENSUAL"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "Mes invalido. Use formato MM/AAAA"));
}

int main(void)
{
    if (!entorno_abrir("bienestar_salud"))
    {
        return 1;
    }

    UNITY_BEGIN();
    RUN_TEST(test_salud_perfil_vacio);
    RUN_TEST(test_salud_actualizar_perfil_y_ver);
    RUN_TEST(test_salud_perfil_valores_invalidos_guardan_cero);
    RUN_TEST(test_salud_registrar_control_medico_fecha_invalida_reintenta);
    RUN_TEST(test_salud_listar_controles_medicos);
    RUN_TEST(test_salud_editar_control_medico);
    RUN_TEST(test_salud_eliminar_control_medico);
    RUN_TEST(test_salud_adjuntar_documento);
    RUN_TEST(test_salud_adjuntar_cancela_selector);
    RUN_TEST(test_salud_adjuntar_formato_no_soportado);
    RUN_TEST(test_salud_ver_archivos_de_control);
    RUN_TEST(test_salud_eliminar_archivo_de_control);
    RUN_TEST(test_alimentacion_registrar_comida);
    RUN_TEST(test_alimentacion_listar_comidas);
    RUN_TEST(test_alimentacion_estadisticas);
    RUN_TEST(test_alimentacion_dia_nutricional_y_upsert);
    RUN_TEST(test_alimentacion_listar_dias_nutricionales);
    RUN_TEST(test_informe_mensual_mes_invalido_reintenta);
    int fallos = UNITY_END();

    entorno_cerrar();
    return fallos;
}
