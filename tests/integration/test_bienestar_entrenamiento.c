/*
 * Tests de bienestar: objetivos, planes, habitos, entrenamientos, ejercicios,
 * sesiones mentales y recomendaciones del asistente.
 *
 * SOSPECHA: comparar_entrenamiento_vs_rendimiento, tendencias_mentales y
 * comparacion_alimentacion_vs_rendimiento consultan partido.fecha, columna que
 * no existe en el esquema (partido solo tiene fecha_hora); la sentencia no
 * prepara y esas funciones muestran el error de consulta.
 */
#include "bienestar.h"
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_sistema.h"
#include "unity/unity.h"
#include <string.h>

static void assert_entero(const char *sql, int esperado)
{
    TEST_ASSERT_EQUAL_INT(esperado, (int)entorno_entero(sql));
}

static void assert_texto(const char *sql, const char *esperado)
{
    TEST_ASSERT_EQUAL_STRING(esperado, entorno_texto(sql));
}

static void assert_contiene(const char *texto, const char *esperado)
{
    TEST_ASSERT_NOT_NULL(texto);
    TEST_ASSERT_TRUE_MESSAGE(strstr(texto, esperado) != NULL, esperado);
}

static void assert_salida_contiene(const char *esperado)
{
    assert_contiene(mono_salida(), esperado);
}

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
}

static void test_crear_objetivo_guarda_fechas_iso(void)
{
    mono_guion(menu_bienestar,
               "1\n1\nGanar torneo\n01/03/2026\n30/04/2026\n1\nnotas objetivo\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_objetivo", 1);
    assert_texto("SELECT nombre FROM bienestar_objetivo WHERE id=1", "Ganar torneo");
    assert_texto("SELECT fecha_inicio FROM bienestar_objetivo WHERE id=1", "2026-03-01");
    assert_texto("SELECT fecha_fin FROM bienestar_objetivo WHERE id=1", "2026-04-30");
    assert_texto("SELECT estado FROM bienestar_objetivo WHERE id=1", "Activo");
    assert_texto("SELECT notas FROM bienestar_objetivo WHERE id=1", "notas objetivo");
}

static void test_crear_objetivo_rechaza_fecha_invalida(void)
{
    mono_guion(menu_bienestar,
               "1\n1\nTest\n2026-03-01\n15/06/2026\nabc\n16/06/2026\n3\n\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_objetivo", 1);
    assert_texto("SELECT fecha_inicio FROM bienestar_objetivo WHERE id=1", "2026-06-15");
    assert_texto("SELECT fecha_fin FROM bienestar_objetivo WHERE id=1", "2026-06-16");
    assert_texto("SELECT estado FROM bienestar_objetivo WHERE id=1", "Abandonado");
    assert_texto("SELECT notas FROM bienestar_objetivo WHERE id=1", "");
}

static void test_crear_y_listar_objetivo_logrado(void)
{
    mono_guion(menu_bienestar,
               "1\n1\nCorrer\n01/01/2026\n02/01/2026\n2\n\n\n2\n\n0\n0\n");
    assert_texto("SELECT estado FROM bienestar_objetivo WHERE id=1", "Logrado");
    assert_salida_contiene("Correr");
    assert_salida_contiene("Logrado");
}

static void test_listar_objetivos_vacio(void)
{
    mono_guion(menu_bienestar, "1\n2\n\n0\n0\n");
    assert_salida_contiene("No hay objetivos registrados.");
}

static void test_cambiar_estado_objetivo(void)
{
    entorno_sql("INSERT INTO bienestar_objetivo(nombre, fecha_inicio, fecha_fin, estado) "
                "VALUES('Obj','2026-01-01','2026-02-01','Activo')");
    mono_guion(menu_bienestar, "1\n3\n\n1\n2\n\n0\n0\n");
    assert_texto("SELECT estado FROM bienestar_objetivo WHERE id=1", "Logrado");
}

static void test_cambiar_estado_objetivo_cancelar(void)
{
    entorno_sql("INSERT INTO bienestar_objetivo(nombre, fecha_inicio, fecha_fin, estado) "
                "VALUES('Obj','2026-01-01','2026-02-01','Activo')");
    mono_guion(menu_bienestar, "1\n3\n\n0\n0\n0\n");
    assert_texto("SELECT estado FROM bienestar_objetivo WHERE id=1", "Activo");
}

static void test_crear_plan_entrenamiento_valida_frecuencia(void)
{
    entorno_sql("INSERT INTO bienestar_objetivo(nombre, fecha_inicio, fecha_fin, estado) "
                "VALUES('Base','2026-01-01','2026-03-01','Activo')");
    mono_guion(menu_bienestar, "1\n4\n1\n20\n5\nLunes fuerza\nnotas plan\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_plan_entrenamiento", 1);
    assert_entero("SELECT objetivo_id FROM bienestar_plan_entrenamiento WHERE id=1", 1);
    assert_entero("SELECT frecuencia_semanal FROM bienestar_plan_entrenamiento WHERE id=1", 5);
    assert_texto("SELECT rutina_semanal FROM bienestar_plan_entrenamiento WHERE id=1",
                 "Lunes fuerza");
    assert_texto("SELECT notas FROM bienestar_plan_entrenamiento WHERE id=1", "notas plan");
}

static void test_crear_plan_entrenamiento_cancelar(void)
{
    entorno_sql("INSERT INTO bienestar_objetivo(nombre, fecha_inicio, fecha_fin, estado) "
                "VALUES('Base','2026-01-01','2026-03-01','Activo')");
    mono_guion(menu_bienestar, "1\n4\n0\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_plan_entrenamiento", 0);
}

static void test_listar_planes_muestra_objetivo_y_frecuencia(void)
{
    entorno_sql("INSERT INTO bienestar_objetivo(nombre, fecha_inicio, fecha_fin, estado) "
                "VALUES('Objetivo A','2026-01-01','2026-03-01','Activo')");
    entorno_sql("INSERT INTO bienestar_plan_entrenamiento(objetivo_id, frecuencia_semanal, "
                "rutina_semanal) VALUES(1,4,'Lunes fuerza')");
    entorno_sql("INSERT INTO bienestar_plan_entrenamiento(objetivo_id, frecuencia_semanal, "
                "rutina_semanal) VALUES(1,6,'Martes velocidad')");
    mono_guion(menu_bienestar, "1\n5\n\n0\n0\n");
    assert_salida_contiene("Objetivo A");
    assert_salida_contiene("6/sem");
    assert_salida_contiene("Martes velocidad");
    assert_salida_contiene("4/sem");
}

static void test_registrar_habito_guarda_todos_los_campos(void)
{
    mono_guion(menu_bienestar,
               "2\n1\n15/01/2026\n1\n7\n0\nFeliz\n3\n8\n9\nSin novedades\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_habito", 1);
    assert_texto("SELECT fecha FROM bienestar_habito WHERE id=1", "2026-01-15");
    assert_entero("SELECT dormi_bien FROM bienestar_habito WHERE id=1", 1);
    assert_entero("SELECT hidratacion FROM bienestar_habito WHERE id=1", 7);
    assert_entero("SELECT alcohol FROM bienestar_habito WHERE id=1", 0);
    assert_texto("SELECT estado_animico FROM bienestar_habito WHERE id=1", "Feliz");
    assert_entero("SELECT nervios FROM bienestar_habito WHERE id=1", 3);
    assert_entero("SELECT confianza FROM bienestar_habito WHERE id=1", 8);
    assert_entero("SELECT motivacion FROM bienestar_habito WHERE id=1", 9);
    assert_texto("SELECT notas FROM bienestar_habito WHERE id=1", "Sin novedades");
}

static void test_registrar_habito_rechaza_invalidos(void)
{
    mono_guion(menu_bienestar,
               "2\n1\n01/02/2026\n2\n1\n11\n5\n0\nBien\n0\n0\n0\nn\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_habito", 1);
    assert_entero("SELECT dormi_bien FROM bienestar_habito WHERE id=1", 1);
    assert_entero("SELECT hidratacion FROM bienestar_habito WHERE id=1", 5);
    assert_texto("SELECT estado_animico FROM bienestar_habito WHERE id=1", "Bien");
    assert_texto("SELECT notas FROM bienestar_habito WHERE id=1", "n");
}

static void test_modificar_habito_inexistente_no_cambia(void)
{
    entorno_sql("INSERT INTO bienestar_habito(fecha,dormi_bien,hidratacion,alcohol,"
                "estado_animico,nervios,confianza,motivacion,notas) "
                "VALUES('2026-01-15',1,7,0,'Feliz',3,8,9,'orig')");
    mono_guion(menu_bienestar, "2\n3\n999\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_habito", 1);
    assert_entero("SELECT hidratacion FROM bienestar_habito WHERE id=1", 7);
    assert_salida_contiene("El registro no existe.");
}

static void test_modificar_habito_cancelar_confirmacion(void)
{
    entorno_sql("INSERT INTO bienestar_habito(fecha,dormi_bien,hidratacion,alcohol,"
                "estado_animico,nervios,confianza,motivacion,notas) "
                "VALUES('2026-01-15',1,7,0,'Feliz',3,8,9,'orig')");
    mono_guion(menu_bienestar, "2\n3\n1\nn\n\n0\n0\n");
    assert_entero("SELECT hidratacion FROM bienestar_habito WHERE id=1", 7);
    assert_texto("SELECT notas FROM bienestar_habito WHERE id=1", "orig");
    assert_salida_contiene("Operacion cancelada.");
}

static void test_modificar_habito_todo(void)
{
    entorno_sql("INSERT INTO bienestar_habito(fecha,dormi_bien,hidratacion,alcohol,"
                "estado_animico,nervios,confianza,motivacion,notas) "
                "VALUES('2026-01-15',1,7,0,'Feliz',3,8,9,'orig')");
    mono_guion(menu_bienestar,
               "2\n3\n1\ns\n1\n20/03/2026\n0\n4\n1\nTriste\n6\n5\n4\nNueva nota\n\n0\n0\n");
    assert_texto("SELECT fecha FROM bienestar_habito WHERE id=1", "2026-03-20");
    assert_entero("SELECT dormi_bien FROM bienestar_habito WHERE id=1", 0);
    assert_entero("SELECT hidratacion FROM bienestar_habito WHERE id=1", 4);
    assert_entero("SELECT alcohol FROM bienestar_habito WHERE id=1", 1);
    assert_texto("SELECT estado_animico FROM bienestar_habito WHERE id=1", "Triste");
    assert_entero("SELECT nervios FROM bienestar_habito WHERE id=1", 6);
    assert_entero("SELECT confianza FROM bienestar_habito WHERE id=1", 5);
    assert_entero("SELECT motivacion FROM bienestar_habito WHERE id=1", 4);
    assert_texto("SELECT notas FROM bienestar_habito WHERE id=1", "Nueva nota");
}

static void test_modificar_habito_aspectos(void)
{
    entorno_sql("INSERT INTO bienestar_habito(fecha,dormi_bien,hidratacion,alcohol,"
                "estado_animico,nervios,confianza,motivacion,notas) "
                "VALUES('2026-01-15',1,7,0,'Feliz',3,8,9,'orig')");
    mono_guion(menu_bienestar,
               "2\n3\n1\ns\n2\n3\n11\n9\n\n"
               "3\n1\ns\n2\n2\n0\n\n"
               "3\n1\ns\n2\n5\nSereno\n\n"
               "3\n1\ns\n2\n1\n10/12/2025\n\n"
               "3\n1\ns\n2\n9\nNuevas\n\n"
               "0\n0\n");
    assert_entero("SELECT hidratacion FROM bienestar_habito WHERE id=1", 9);
    assert_entero("SELECT dormi_bien FROM bienestar_habito WHERE id=1", 0);
    assert_texto("SELECT estado_animico FROM bienestar_habito WHERE id=1", "Sereno");
    assert_texto("SELECT fecha FROM bienestar_habito WHERE id=1", "2025-12-10");
    assert_texto("SELECT notas FROM bienestar_habito WHERE id=1", "Nuevas");
}

static void test_eliminar_habito_cancelar(void)
{
    entorno_sql("INSERT INTO bienestar_habito(fecha,dormi_bien,hidratacion,alcohol,"
                "estado_animico,nervios,confianza,motivacion,notas) "
                "VALUES('2026-01-15',1,7,0,'Feliz',3,8,9,'orig')");
    mono_guion(menu_bienestar, "2\n4\n1\nn\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_habito", 1);
    assert_salida_contiene("Operacion cancelada.");
}

static void test_eliminar_habito_confirmar(void)
{
    entorno_sql("INSERT INTO bienestar_habito(fecha,dormi_bien,hidratacion,alcohol,"
                "estado_animico,nervios,confianza,motivacion,notas) "
                "VALUES('2026-01-15',1,7,0,'Feliz',3,8,9,'orig')");
    mono_guion(menu_bienestar, "2\n4\n1\ns\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_habito", 0);
    assert_salida_contiene("Registro eliminado.");
}

static void test_eliminar_habito_inexistente(void)
{
    entorno_sql("INSERT INTO bienestar_habito(fecha,dormi_bien,hidratacion,alcohol,"
                "estado_animico,nervios,confianza,motivacion,notas) "
                "VALUES('2026-01-15',1,7,0,'Feliz',3,8,9,'orig')");
    mono_guion(menu_bienestar, "2\n4\n999\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_habito", 1);
    assert_salida_contiene("El registro no existe.");
}

static void test_registrar_entrenamiento(void)
{
    mono_guion(menu_bienestar, "3\n1\n10/05/2026\n2\n75\n7\nBuen entreno\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_entrenamiento", 1);
    assert_texto("SELECT fecha FROM bienestar_entrenamiento WHERE id=1", "2026-05-10");
    assert_texto("SELECT tipo FROM bienestar_entrenamiento WHERE id=1", "Resistencia");
    assert_entero("SELECT duracion_min FROM bienestar_entrenamiento WHERE id=1", 75);
    assert_entero("SELECT intensidad FROM bienestar_entrenamiento WHERE id=1", 7);
    assert_entero("SELECT omitido FROM bienestar_entrenamiento WHERE id=1", 0);
    assert_texto("SELECT notas FROM bienestar_entrenamiento WHERE id=1", "Buen entreno");
}

static void test_registrar_entrenamiento_valida_rangos(void)
{
    mono_guion(menu_bienestar,
               "3\n1\n11/05/2026\n4\n0\n900\n60\n11\n5\nnotas\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_entrenamiento", 1);
    assert_texto("SELECT tipo FROM bienestar_entrenamiento WHERE id=1", "Recuperacion");
    assert_entero("SELECT duracion_min FROM bienestar_entrenamiento WHERE id=1", 60);
    assert_entero("SELECT intensidad FROM bienestar_entrenamiento WHERE id=1", 5);
}

static void test_marcar_entrenamiento_omitido(void)
{
    entorno_sql("INSERT INTO bienestar_entrenamiento(fecha,tipo,duracion_min,intensidad,omitido) "
                "VALUES('2026-05-10','Fuerza',60,7,0)");
    mono_guion(menu_bienestar, "3\n3\n1\n\n0\n0\n");
    assert_entero("SELECT omitido FROM bienestar_entrenamiento WHERE id=1", 1);
    assert_salida_contiene("Entrenamiento marcado como omitido.");
}

static void test_registrar_ejercicio_y_asociar(void)
{
    entorno_sql("INSERT INTO bienestar_entrenamiento(fecha,tipo,duracion_min,intensidad,omitido) "
                "VALUES('2026-05-10','Fuerza',60,7,0)");
    mono_guion(menu_bienestar,
               "3\n4\nPress banca\nPecho\n\n5\n1\n1\n4\n12\n0\n\n0\n0\n");
    assert_texto("SELECT nombre FROM bienestar_ejercicio WHERE id=1", "Press banca");
    assert_texto("SELECT grupo_muscular FROM bienestar_ejercicio WHERE id=1", "Pecho");
    assert_entero("SELECT COUNT(*) FROM bienestar_entrenamiento_ejercicio", 1);
    assert_entero("SELECT entrenamiento_id FROM bienestar_entrenamiento_ejercicio WHERE id=1", 1);
    assert_entero("SELECT ejercicio_id FROM bienestar_entrenamiento_ejercicio WHERE id=1", 1);
    assert_entero("SELECT series FROM bienestar_entrenamiento_ejercicio WHERE id=1", 4);
    assert_entero("SELECT repeticiones FROM bienestar_entrenamiento_ejercicio WHERE id=1", 12);
}

static void test_asociar_ejercicio_cancelar(void)
{
    entorno_sql("INSERT INTO bienestar_entrenamiento(fecha,tipo,duracion_min,intensidad,omitido) "
                "VALUES('2026-05-10','Fuerza',60,7,0)");
    entorno_sql("INSERT INTO bienestar_ejercicio(nombre,grupo_muscular) "
                "VALUES('Sentadilla','Piernas')");
    mono_guion(menu_bienestar, "3\n5\n1\n0\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_entrenamiento_ejercicio", 0);
}

static void test_alertas_entrenamiento_cuenta_solo_ultimos_dias(void)
{
    entorno_sql("INSERT INTO bienestar_entrenamiento(fecha,tipo,duracion_min,intensidad,omitido) "
                "VALUES(date('now'),'Fuerza',50,8,0)");
    entorno_sql("INSERT INTO bienestar_entrenamiento(fecha,tipo,duracion_min,intensidad,omitido) "
                "VALUES(date('now'),'Fuerza',50,9,0)");
    entorno_sql("INSERT INTO bienestar_entrenamiento(fecha,tipo,duracion_min,intensidad,omitido) "
                "VALUES(date('now'),'Fuerza',50,10,0)");
    entorno_sql("INSERT INTO bienestar_entrenamiento(fecha,tipo,duracion_min,intensidad,omitido) "
                "VALUES(date('now'),'Fuerza',50,8,0)");
    entorno_sql("INSERT INTO bienestar_entrenamiento(fecha,tipo,duracion_min,intensidad,omitido) "
                "VALUES(date('now'),'Fuerza',50,10,1)");
    mono_guion(menu_bienestar, "3\n7\n\n0\n0\n");
    assert_salida_contiene("ultimos 7 dias: 4");
}

static void test_registrar_sesion_mental_sin_partido(void)
{
    mono_guion(menu_bienestar,
               "6\n1\n05/04/2026\n2\n3\n7\n4\n6\n5\n8\nMiedo escenario\n"
               "Pensar positivo\nTexto libre\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_sesion_mental", 1);
    assert_texto("SELECT fecha FROM bienestar_sesion_mental WHERE id=1", "2026-04-05");
    assert_texto("SELECT tipo FROM bienestar_sesion_mental WHERE id=1", "Visualizacion");
    assert_texto("SELECT momento FROM bienestar_sesion_mental WHERE id=1", "N/A");
    assert_entero("SELECT COUNT(*) FROM bienestar_sesion_mental WHERE partido_id IS NULL", 1);
    assert_entero("SELECT confianza FROM bienestar_sesion_mental WHERE id=1", 7);
    assert_entero("SELECT estres FROM bienestar_sesion_mental WHERE id=1", 4);
    assert_entero("SELECT motivacion FROM bienestar_sesion_mental WHERE id=1", 6);
    assert_entero("SELECT presion FROM bienestar_sesion_mental WHERE id=1", 5);
    assert_entero("SELECT concentracion FROM bienestar_sesion_mental WHERE id=1", 8);
    assert_texto("SELECT miedos FROM bienestar_sesion_mental WHERE id=1", "Miedo escenario");
    assert_texto("SELECT pensamientos_clave FROM bienestar_sesion_mental WHERE id=1",
                 "Pensar positivo");
    assert_texto("SELECT texto_libre FROM bienestar_sesion_mental WHERE id=1", "Texto libre");
}

static void test_registrar_sesion_mental_partido_inexistente(void)
{
    mono_guion(menu_bienestar,
               "6\n1\n06/04/2026\n1\n1\n555\n7\n3\n8\n2\n9\n\n\n\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_sesion_mental", 1);
    assert_texto("SELECT momento FROM bienestar_sesion_mental WHERE id=1", "Antes");
    assert_entero("SELECT COUNT(*) FROM bienestar_sesion_mental WHERE partido_id IS NULL", 1);
    assert_salida_contiene("El partido no existe. Se guardara sin ID.");
}

static void test_registrar_sesion_con_partido_y_ver_detalle(void)
{
    entorno_sql("INSERT INTO cancha(id,nombre) VALUES(1,'Cancha Uno')");
    entorno_sql("INSERT INTO camiseta(id,nombre) VALUES(1,'Titular')");
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,"
                "resultado,rendimiento_general) VALUES(7,1,'2026-04-06 20:00',1,0,1,1,8)");
    mono_guion(menu_bienestar,
               "6\n1\n06/04/2026\n1\n1\n7\n7\n3\n8\n2\n9\nMiedo\nPensar\nTexto\n\n"
               "3\n1\n\n0\n0\n");
    assert_entero("SELECT partido_id FROM bienestar_sesion_mental WHERE id=1", 7);
    assert_salida_contiene("Tipo: Charla | Momento: Antes");
    assert_salida_contiene("Partido ID: 7");
    assert_salida_contiene("Confianza: 7 | Estres: 3 | Motivacion: 8");
    assert_salida_contiene("Presion: 2 | Concentracion: 9");
    assert_salida_contiene("Miedos: Miedo");
    assert_salida_contiene("Pensamientos clave: Pensar");
    assert_salida_contiene("Texto libre: Texto");
}

static void test_ver_detalle_sesion_inexistente(void)
{
    mono_guion(menu_bienestar, "6\n3\n999\n\n0\n0\n");
    assert_salida_contiene("Sesion no encontrada.");
}

static void test_modificar_sesion_mental_todo(void)
{
    entorno_sql("INSERT INTO bienestar_sesion_mental(fecha,tipo,momento,partido_id,confianza,"
                "estres,motivacion,miedos,presion,concentracion,pensamientos_clave,texto_libre) "
                "VALUES('2026-01-10','Charla','N/A',NULL,5,5,5,'m0',5,5,'p0','t0')");
    mono_guion(menu_bienestar,
               "6\n4\n1\ns\n1\n12/07/2026\n3\n2\n0\n4\n5\n6\n7\n8\nm\np\nt\n\n0\n0\n");
    assert_texto("SELECT fecha FROM bienestar_sesion_mental WHERE id=1", "2026-07-12");
    assert_texto("SELECT tipo FROM bienestar_sesion_mental WHERE id=1", "Reflexion");
    assert_texto("SELECT momento FROM bienestar_sesion_mental WHERE id=1", "Despues");
    assert_entero("SELECT COUNT(*) FROM bienestar_sesion_mental WHERE partido_id IS NULL", 1);
    assert_entero("SELECT confianza FROM bienestar_sesion_mental WHERE id=1", 4);
    assert_entero("SELECT estres FROM bienestar_sesion_mental WHERE id=1", 5);
    assert_entero("SELECT motivacion FROM bienestar_sesion_mental WHERE id=1", 6);
    assert_entero("SELECT presion FROM bienestar_sesion_mental WHERE id=1", 7);
    assert_entero("SELECT concentracion FROM bienestar_sesion_mental WHERE id=1", 8);
    assert_texto("SELECT miedos FROM bienestar_sesion_mental WHERE id=1", "m");
    assert_texto("SELECT pensamientos_clave FROM bienestar_sesion_mental WHERE id=1", "p");
    assert_texto("SELECT texto_libre FROM bienestar_sesion_mental WHERE id=1", "t");
}

static void test_modificar_sesion_mental_aspectos(void)
{
    entorno_sql("INSERT INTO cancha(id,nombre) VALUES(1,'Cancha Uno')");
    entorno_sql("INSERT INTO camiseta(id,nombre) VALUES(1,'Titular')");
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,"
                "resultado,rendimiento_general) VALUES(7,1,'2026-01-10 20:00',1,0,1,1,8)");
    entorno_sql("INSERT INTO bienestar_sesion_mental(fecha,tipo,momento,partido_id,confianza,"
                "estres,motivacion,miedos,presion,concentracion,pensamientos_clave,texto_libre) "
                "VALUES('2026-01-10','Charla','N/A',NULL,5,5,5,'m0',5,5,'p0','t0')");
    mono_guion(menu_bienestar,
               "6\n4\n1\ns\n2\n2\n2\n\n"
               "4\n1\ns\n2\n1\n09/02/2026\n\n"
               "4\n1\ns\n2\n5\n11\n9\n\n"
               "4\n1\ns\n2\n10\nnuevo miedo\n\n"
               "4\n1\ns\n2\n3\n1\n0\n\n"
               "4\n1\ns\n2\n4\n7\n\n"
               "0\n0\n");
    assert_texto("SELECT tipo FROM bienestar_sesion_mental WHERE id=1", "Visualizacion");
    assert_texto("SELECT fecha FROM bienestar_sesion_mental WHERE id=1", "2026-02-09");
    assert_entero("SELECT confianza FROM bienestar_sesion_mental WHERE id=1", 9);
    assert_texto("SELECT miedos FROM bienestar_sesion_mental WHERE id=1", "nuevo miedo");
    assert_texto("SELECT momento FROM bienestar_sesion_mental WHERE id=1", "Antes");
    assert_entero("SELECT partido_id FROM bienestar_sesion_mental WHERE id=1", 7);
    assert_entero("SELECT estres FROM bienestar_sesion_mental WHERE id=1", 5);
}

static void test_eliminar_sesion_mental_cancelar(void)
{
    entorno_sql("INSERT INTO bienestar_sesion_mental(fecha,tipo,momento) "
                "VALUES('2026-01-10','Charla','N/A')");
    mono_guion(menu_bienestar, "6\n5\n1\nn\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_sesion_mental", 1);
    assert_salida_contiene("Operacion cancelada.");
}

static void test_eliminar_sesion_mental_confirmar(void)
{
    entorno_sql("INSERT INTO bienestar_sesion_mental(fecha,tipo,momento) "
                "VALUES('2026-01-10','Charla','N/A')");
    mono_guion(menu_bienestar, "6\n5\n1\ns\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_sesion_mental", 0);
    assert_salida_contiene("Sesion mental eliminada.");
}

static void test_eliminar_sesion_mental_inexistente(void)
{
    entorno_sql("INSERT INTO bienestar_sesion_mental(fecha,tipo,momento) "
                "VALUES('2026-01-10','Charla','N/A')");
    mono_guion(menu_bienestar, "6\n5\n999\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_sesion_mental", 1);
    assert_salida_contiene("La sesion no existe.");
}

static void test_sesiones_antes_despues_partido(void)
{
    entorno_sql("INSERT INTO cancha(id,nombre) VALUES(1,'Cancha Uno')");
    entorno_sql("INSERT INTO camiseta(id,nombre) VALUES(1,'Titular')");
    entorno_sql("INSERT INTO partido(id,cancha_id,fecha_hora,goles,asistencias,camiseta_id,"
                "resultado,rendimiento_general) VALUES(7,1,'2026-01-10 20:00',1,0,1,1,8)");
    entorno_sql("INSERT INTO bienestar_sesion_mental(fecha,tipo,momento,partido_id,confianza,"
                "estres,motivacion) VALUES('2026-01-10','Charla','Antes',7,8,2,9)");
    entorno_sql("INSERT INTO bienestar_sesion_mental(fecha,tipo,momento,partido_id,confianza,"
                "estres,motivacion) VALUES('2026-01-11','Charla','N/A',NULL,5,4,3)");
    mono_guion(menu_bienestar, "6\n6\n\n0\n0\n");
    assert_salida_contiene("Antes | 8 | 2 | 9 | 8");
    assert_salida_contiene("N/A | 5 | 4 | 3 | N/A");
}

static void test_asistente_recomendacion_base_vacia(void)
{
    mono_guion(menu_bienestar, "5\n1\n\n0\n0\n");
    assert_entero("SELECT COUNT(*) FROM bienestar_recomendacion", 1);
    assert_entero("SELECT score_preparacion FROM bienestar_recomendacion WHERE id=1", 8);
    assert_entero("SELECT riesgo_lesion FROM bienestar_recomendacion WHERE id=1", 55);
    assert_texto("SELECT resumen FROM bienestar_recomendacion WHERE id=1",
                 "Prep 8/100 | Riesgo 55/100 | Lesiones 0 | Rend 0.0");
    const char *rutina = entorno_texto("SELECT rutina FROM bienestar_recomendacion WHERE id=1");
    assert_contiene(rutina, "Objetivo: Sin objetivo activo");
    assert_contiene(rutina, "Semana de carga baja.");
    assert_contiene(rutina, "Lunes: movilidad (30 min)");
    TEST_ASSERT_TRUE(strstr(rutina, "Alerta") == NULL);
}

static void test_asistente_recomendacion_con_lesion_activa(void)
{
    entorno_sql("INSERT INTO camiseta(id,nombre) VALUES(1,'Titular')");
    entorno_sql("INSERT INTO lesion(jugador,tipo,descripcion,fecha,camiseta_id,estado) "
                "VALUES('Yo','Esguince','Tobillo','2026-01-01',1,'Activa')");
    mono_guion(menu_bienestar, "5\n1\n\n0\n0\n");
    assert_entero("SELECT score_preparacion FROM bienestar_recomendacion WHERE id=1", 8);
    assert_entero("SELECT riesgo_lesion FROM bienestar_recomendacion WHERE id=1", 75);
    assert_texto("SELECT resumen FROM bienestar_recomendacion WHERE id=1",
                 "Prep 8/100 | Riesgo 75/100 | Lesiones 1 | Rend 0.0");
    const char *rutina = entorno_texto("SELECT rutina FROM bienestar_recomendacion WHERE id=1");
    assert_contiene(rutina, "Enfoque: recuperacion y movilidad.");
    assert_contiene(rutina, "Alerta: riesgo de lesion elevado. Prioriza recuperacion.");
}

int main(void)
{
    if (!entorno_abrir("bienestar_entrenamiento"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_crear_objetivo_guarda_fechas_iso);
    RUN_TEST(test_crear_objetivo_rechaza_fecha_invalida);
    RUN_TEST(test_crear_y_listar_objetivo_logrado);
    RUN_TEST(test_listar_objetivos_vacio);
    RUN_TEST(test_cambiar_estado_objetivo);
    RUN_TEST(test_cambiar_estado_objetivo_cancelar);
    RUN_TEST(test_crear_plan_entrenamiento_valida_frecuencia);
    RUN_TEST(test_crear_plan_entrenamiento_cancelar);
    RUN_TEST(test_listar_planes_muestra_objetivo_y_frecuencia);
    RUN_TEST(test_registrar_habito_guarda_todos_los_campos);
    RUN_TEST(test_registrar_habito_rechaza_invalidos);
    RUN_TEST(test_modificar_habito_inexistente_no_cambia);
    RUN_TEST(test_modificar_habito_cancelar_confirmacion);
    RUN_TEST(test_modificar_habito_todo);
    RUN_TEST(test_modificar_habito_aspectos);
    RUN_TEST(test_eliminar_habito_cancelar);
    RUN_TEST(test_eliminar_habito_confirmar);
    RUN_TEST(test_eliminar_habito_inexistente);
    RUN_TEST(test_registrar_entrenamiento);
    RUN_TEST(test_registrar_entrenamiento_valida_rangos);
    RUN_TEST(test_marcar_entrenamiento_omitido);
    RUN_TEST(test_registrar_ejercicio_y_asociar);
    RUN_TEST(test_asociar_ejercicio_cancelar);
    RUN_TEST(test_alertas_entrenamiento_cuenta_solo_ultimos_dias);
    RUN_TEST(test_registrar_sesion_mental_sin_partido);
    RUN_TEST(test_registrar_sesion_mental_partido_inexistente);
    RUN_TEST(test_registrar_sesion_con_partido_y_ver_detalle);
    RUN_TEST(test_ver_detalle_sesion_inexistente);
    RUN_TEST(test_modificar_sesion_mental_todo);
    RUN_TEST(test_modificar_sesion_mental_aspectos);
    RUN_TEST(test_eliminar_sesion_mental_cancelar);
    RUN_TEST(test_eliminar_sesion_mental_confirmar);
    RUN_TEST(test_eliminar_sesion_mental_inexistente);
    RUN_TEST(test_sesiones_antes_despues_partido);
    RUN_TEST(test_asistente_recomendacion_base_vacia);
    RUN_TEST(test_asistente_recomendacion_con_lesion_activa);
    int fallos = UNITY_END();
    entorno_cerrar();
    return fallos;
}
