/* camiseta.c por dentro: visor de imagenes, ficha, borrado en transaccion y listado. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "db.h"
#include "estilo.h"
#include "partido.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int falso_app_validate_file_exists(const char *ruta)
{
    return FALLA(app_validate_file_exists) ? 0 : app_validate_file_exists(ruta);
}

static int falso_consola_soporta_unicode(void)
{
    return FALLA(consola_soporta_unicode) ? 0 : 1;
}

static int falso_partido_preguntar_borrar_gastos_por(const char *columna, long long valor)
{
    return FALLA(partido_preguntar_borrar_gastos_por)
               ? -1
               : partido_preguntar_borrar_gastos_por(columna, valor);
}

#define app_validate_file_exists falso_app_validate_file_exists
#define consola_soporta_unicode falso_consola_soporta_unicode
#define partido_preguntar_borrar_gastos_por falso_partido_preguntar_borrar_gastos_por
#include "../../camiseta.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef app_validate_file_exists
#undef consola_soporta_unicode
#undef partido_preguntar_borrar_gastos_por

static int g_res;
static int g_id;
static char g_buf[200];

static int contiene(const char *texto)
{
    return strstr(mono_salida(), texto) != NULL;
}

static int numero(const char *sql)
{
    return (int)entorno_entero(sql);
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    mock_sistema.dialogo = NULL;
    mock_sistema.abrir_ok = 1;
    entorno_sql("DELETE FROM camiseta; INSERT INTO cancha(id, nombre) VALUES(1, 'Central')");
}

void tearDown(void)
{
    char motivo[256] = "";
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void camiseta(int id, const char *nombre)
{
    char sql[200];
    snprintf(sql, sizeof(sql), "INSERT INTO camiseta(id, nombre) VALUES(%d, '%s')", id, nombre);
    entorno_sql(sql);
}

static void partido_con(int camiseta_id)
{
    char sql[300];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(cancha_id, fecha_hora, goles, asistencias, camiseta_id, resultado) "
             "VALUES(1, '2025-01-01 10:00', 1, 0, %d, 1)",
             camiseta_id);
    entorno_sql(sql);
}

static const char *imagen_de_prueba(void)
{
    static char ruta[1100];
    snprintf(ruta, sizeof(ruta), "%s\\foto.png", mock_sandbox());
    entorno_escribir(ruta, "png", 3);
    return ruta;
}

static void falla_al_borrar(const char *evento)
{
    char sql[300];
    snprintf(sql, sizeof(sql), "CREATE TRIGGER falla BEFORE %s BEGIN SELECT RAISE(ABORT, 'disco lleno'); END",
             evento);
    entorno_sql(sql);
}

/* ---------------- visor ---------------- */

static void test_el_visor_guardado_se_lee_entero_o_no_se_usa(void)
{
    char v[64] = "antes";
    TEST_ASSERT_EQUAL_INT(0, obtener_visor_preferido(NULL, sizeof(v)));
    TEST_ASSERT_EQUAL_INT(0, obtener_visor_preferido(v, 0));
    TEST_ASSERT_EQUAL_STRING("antes", v);
    TEST_ASSERT_TRUE(guardar_visor_preferido(" mspaint "));
    TEST_ASSERT_TRUE(obtener_visor_preferido(v, sizeof(v)));
    TEST_ASSERT_EQUAL_STRING("mspaint", v);
    TEST_ASSERT_EQUAL_INT(0, obtener_visor_preferido(v, 4));
    entorno_sql("UPDATE settings SET image_viewer = NULL");
    TEST_ASSERT_EQUAL_INT(0, obtener_visor_preferido(v, sizeof(v)));
    TEST_ASSERT_TRUE(guardar_visor_preferido(NULL));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT image_viewer = '' FROM settings WHERE id = 1"));
}

static void test_un_visor_que_no_se_puede_guardar_se_avisa(void)
{
    mock_base_fallar_sql("SET image_viewer");
    TEST_ASSERT_EQUAL_INT(0, guardar_visor_preferido("mspaint"));
    mono_guion(configurar_visor_preferido_imagen, "mspaint\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo guardar la configuracion del visor."));
    TEST_ASSERT_FALSE(contiene("Visor guardado"));
}

static void test_la_pantalla_muestra_el_visor_actual(void)
{
    mono_guion(configurar_visor_preferido_imagen, "\n\n");
    TEST_ASSERT_TRUE(contiene(" auto"));
    TEST_ASSERT_TRUE(guardar_visor_preferido("mspaint"));
    mono_guion(configurar_visor_preferido_imagen, "\n\n");
    TEST_ASSERT_TRUE(contiene(" mspaint\n") || contiene(" mspaint\r\n"));
}

static void test_una_ruta_de_imagen_sin_donde_o_que_no_existe(void)
{
    char ruta[64] = "antes";
    TEST_ASSERT_EQUAL_INT(0, construir_ruta_absoluta_imagen_por_id(1, NULL, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, construir_ruta_absoluta_imagen_por_id(1, ruta, 0));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
    int antes = mock_sistema.abiertos + mock_sistema.procesos;
    TEST_ASSERT_EQUAL_INT(0, abrir_imagen_en_sistema(NULL));
    TEST_ASSERT_EQUAL_INT(0, abrir_imagen_en_sistema(""));
    TEST_ASSERT_EQUAL_INT(0, abrir_imagen_en_sistema("no_existe.png"));
    TEST_ASSERT_EQUAL_INT(antes, mock_sistema.abiertos + mock_sistema.procesos);
}

static void test_cancelar_o_una_imagen_que_desaparece(void)
{
    camiseta(1, "Titular");
    mono_guion(ver_imagen_camiseta, "0\n\n");
    TEST_ASSERT_FALSE(contiene("inexistente"));
    TEST_ASSERT_FALSE(contiene("Abriendo"));
    mono_guion(cargar_imagen_camiseta, "0\n");
    TEST_ASSERT_FALSE(contiene("No se pudo completar"));

    mock_sistema.dialogo = imagen_de_prueba();
    mono_guion(cargar_imagen_camiseta, "1\n\n");
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT imagen_ruta <> '' FROM camiseta"));
    g_falla = "app_validate_file_exists";
    mono_guion(previsualizar_imagen_camiseta_consola, "1\n\n");
    TEST_ASSERT_TRUE(contiene("Ruta de imagen invalida o no existe."));
    TEST_ASSERT_FALSE(contiene("chafa"));
}

/* ---------------- borrado ---------------- */

static void pantalla_confirmar(void)
{
    g_res = confirmar_borrado_irreversible_camiseta(5, g_buf[0] ? g_buf : NULL);
}

static void pantalla_confirmar_vacio(void)
{
    g_res = confirmar_borrado_irreversible_camiseta(5, "");
}

static void test_la_advertencia_de_borrado_sin_detalle(void)
{
    g_buf[0] = '\0';
    mono_guion(pantalla_confirmar, "n\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("IRREVERSIBLE"));
    TEST_ASSERT_TRUE(strstr(mono_salida(), "IRREVERSIBLE.\n===") || strstr(mono_salida(), "IRREVERSIBLE.\r\n==="));
    /* Un detalle vacio no deja un renglon en blanco. */
    g_res = 1;
    g_buf[0] = '\0';
    mono_guion(pantalla_confirmar_vacio, "n\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(strstr(mono_salida(), "IRREVERSIBLE.\n===") || strstr(mono_salida(), "IRREVERSIBLE.\r\n==="));
    snprintf(g_buf, sizeof(g_buf), "Detalle del borrado");
    mono_guion(pantalla_confirmar, "s\nBORRAR CAMISETA 5\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_TRUE(contiene("Detalle del borrado"));
}

static void test_se_conserva_el_primer_motivo_del_fallo(void)
{
    g_motivo_borrado[0] = '\0';
    anotar_motivo_borrado("primero");
    anotar_motivo_borrado("segundo");
    TEST_ASSERT_EQUAL_STRING("primero", g_motivo_borrado);
}

static void test_un_paso_de_borrado_dice_por_que_fallo(void)
{
    camiseta(1, "Titular");
    g_motivo_borrado[0] = '\0';
    TEST_ASSERT_TRUE(ejecutar_paso_borrado("DELETE FROM camiseta WHERE id = ?", 9, 0, 0));
    TEST_ASSERT_EQUAL_INT(0, ejecutar_paso_borrado("DELETE FROM camiseta WHERE id = ?", 9, 0, 1));
    TEST_ASSERT_EQUAL_STRING("la camiseta no existe", g_motivo_borrado);

    g_motivo_borrado[0] = '\0';
    mock_base_fallar_sql("DELETE FROM camiseta");
    TEST_ASSERT_EQUAL_INT(0, ejecutar_paso_borrado("DELETE FROM camiseta WHERE id = ?", 1, 0, 1));
    TEST_ASSERT_TRUE(g_motivo_borrado[0] != '\0');
    mock_base_fallar_sql(NULL);

    g_motivo_borrado[0] = '\0';
    falla_al_borrar("DELETE ON camiseta");
    TEST_ASSERT_EQUAL_INT(0, ejecutar_paso_borrado("DELETE FROM camiseta WHERE id = ?", 1, 0, 0));
    TEST_ASSERT_EQUAL_STRING("disco lleno", g_motivo_borrado);
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT COUNT(*) FROM camiseta"));
}

static void preparar_reasignacion(void)
{
    camiseta(1, "Titular");
    camiseta(2, "Suplente");
    partido_con(1);
    entorno_sql("INSERT INTO lesion(jugador, tipo, descripcion, fecha, camiseta_id) "
                "VALUES('j', 't', 'd', '2025-01-01', 1)");
}

static void nada_se_toco(void)
{
    TEST_ASSERT_EQUAL_INT(2, numero("SELECT COUNT(*) FROM camiseta"));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT camiseta_id FROM partido"));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT camiseta_id FROM lesion"));
}

static void test_si_un_paso_falla_no_se_borra_nada(void)
{
    preparar_reasignacion();
    mock_base_fallar_sql("SAVEPOINT camiseta_eliminar");
    TEST_ASSERT_EQUAL_INT(0, eliminar_camiseta_en_transaccion(1, 2, 0));
    TEST_ASSERT_TRUE(g_motivo_borrado[0] != '\0');
    mock_base_fallar_sql(NULL);
    nada_se_toco();

    const char *eventos[] = {"UPDATE ON partido", "UPDATE ON lesion", "DELETE ON camiseta"};
    for (int i = 0; i < 3; i++)
    {
        falla_al_borrar(eventos[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, eliminar_camiseta_en_transaccion(1, 2, 0), eventos[i]);
        TEST_ASSERT_EQUAL_STRING("disco lleno", g_motivo_borrado);
        nada_se_toco();
        entorno_sql("DROP TRIGGER falla");
    }
}

static void test_reasignar_borra_tambien_las_estadisticas_si_existen(void)
{
    preparar_reasignacion();
    entorno_sql("DROP TABLE IF EXISTS estadistica");
    TEST_ASSERT_TRUE(eliminar_camiseta_en_transaccion(1, 2, 0));
    TEST_ASSERT_EQUAL_INT(2, numero("SELECT camiseta_id FROM partido"));
    TEST_ASSERT_EQUAL_INT(2, numero("SELECT camiseta_id FROM lesion"));
    entorno_sql("CREATE TABLE IF NOT EXISTS estadistica(camiseta_id INTEGER);"
                "INSERT INTO estadistica VALUES(2)");
    falla_al_borrar("DELETE ON estadistica");
    TEST_ASSERT_EQUAL_INT(0, eliminar_camiseta_en_transaccion(2, 0, 0));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT COUNT(*) FROM camiseta"));
    entorno_sql("DROP TRIGGER falla; DROP TABLE estadistica");
    entorno_sql("CREATE TABLE estadistica(camiseta_id INTEGER);"
                "INSERT INTO estadistica VALUES(2), (7);"
                "DELETE FROM partido; DELETE FROM lesion");
    TEST_ASSERT_TRUE(eliminar_camiseta_en_transaccion(2, 0, 0));
    TEST_ASSERT_EQUAL_INT(7, numero("SELECT SUM(camiseta_id) FROM estadistica"));
    TEST_ASSERT_EQUAL_INT(0, numero("SELECT COUNT(*) FROM camiseta"));
}

static int g_partidos = 1;

static void pantalla_reasignar(void)
{
    procesar_eliminacion_reasignando_partidos(1, g_partidos, 1);
}

static void test_reasignar_exige_otra_camiseta_activa(void)
{
    preparar_reasignacion();
    mono_guion(pantalla_reasignar, "0\n");
    TEST_ASSERT_FALSE(contiene("ADVERTENCIA"));
    TEST_ASSERT_FALSE(contiene("invalida"));
    const char *destinos[] = {"1\n\n", "9\n\n"};
    for (int i = 0; i < 2; i++)
    {
        mono_guion(pantalla_reasignar, destinos[i]);
        TEST_ASSERT_TRUE(contiene("Camiseta destino invalida."));
        nada_se_toco();
    }
    camiseta(3, "Retirada");
    camiseta(4, "Otra");
    entorno_sql("UPDATE camiseta SET activa = 0 WHERE id = 3");
    mono_guion(pantalla_reasignar, "3\n\n");
    TEST_ASSERT_TRUE(contiene("Camiseta destino invalida."));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT camiseta_id FROM partido"));

    falla_al_borrar("DELETE ON camiseta");
    mono_guion(pantalla_reasignar, "2\ns\nBORRAR CAMISETA 1\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo completar la reasignacion y eliminacion: disco lleno"));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT camiseta_id FROM partido"));
}

static void pantalla_borrar_con_partidos(void)
{
    procesar_eliminacion_con_partidos_asociados(1, 1, 1);
}

static void test_sin_poder_revisar_los_gastos_no_se_borra(void)
{
    preparar_reasignacion();
    g_falla = "partido_preguntar_borrar_gastos_por";
    mono_guion(pantalla_borrar_con_partidos, "s\nBORRAR CAMISETA 1\n\n");
    TEST_ASSERT_TRUE(contiene("No se elimino nada."));
    nada_se_toco();
}

static void pantalla_retiro(void)
{
    procesar_retiro_camiseta(1);
}

static void test_retirar_pide_confirmacion_y_avisa_si_no_puede(void)
{
    camiseta(1, "Titular");
    mono_guion(pantalla_retiro, "n\n");
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT IFNULL(activa, 1) FROM camiseta"));
    falla_al_borrar("UPDATE ON camiseta");
    mono_guion(pantalla_retiro, "s\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo marcar la camiseta como inactiva."));
    entorno_sql("DROP TRIGGER falla");
    mono_guion(pantalla_retiro, "s\n\n");
    TEST_ASSERT_EQUAL_INT(0, numero("SELECT activa FROM camiseta"));
    TEST_ASSERT_TRUE(contiene("Retirada"));
}

/* ---------------- ficha ---------------- */

static void pantalla_campo(void)
{
    solicitar_campo_no_vacio("Campo: ", g_buf, 50);
}

static void pantalla_estado(void)
{
    solicitar_estado_fisico(g_buf, 50);
}

static void test_un_campo_obligatorio_insiste_hasta_tener_texto(void)
{
    mono_guion(pantalla_campo, "\nAzul\n");
    TEST_ASSERT_EQUAL_STRING("Azul", g_buf);
    TEST_ASSERT_TRUE(contiene("El campo no puede estar vacio."));
    mono_guion(pantalla_campo, "");
    TEST_ASSERT_EQUAL_STRING("", g_buf);
}

static void test_cada_estado_fisico(void)
{
    const char *teclas[] = {"1\n", "2\n", "3\n", "4\n", "5\nParchada\n"};
    const char *esperado[] = {"Nueva", "Buena", "Desgastada", "Rota", "Parchada"};
    for (int i = 0; i < 5; i++)
    {
        mono_guion(pantalla_estado, teclas[i]);
        TEST_ASSERT_EQUAL_STRING(esperado[i], g_buf);
    }
    mono_guion(pantalla_estado, "-1\n4\n");
    TEST_ASSERT_EQUAL_STRING("Rota", g_buf);
    TEST_ASSERT_TRUE(contiene("Opcion invalida."));
    mono_guion(pantalla_estado, "9\n2\n");
    TEST_ASSERT_TRUE(contiene("Opcion invalida."));
    TEST_ASSERT_EQUAL_STRING("Buena", g_buf);
    snprintf(g_buf, sizeof(g_buf), "viejo");
    mono_guion(pantalla_estado, "");
    TEST_ASSERT_EQUAL_STRING("", g_buf);
}

static void test_solo_una_ficha_totalmente_vacia_esta_pendiente(void)
{
    CamisetaInfoDetalle info = {0};
    TEST_ASSERT_EQUAL_INT(0, camiseta_necesita_completar_info(NULL));
    TEST_ASSERT_TRUE(camiseta_necesita_completar_info(&info));
    char *textos[] = {info.color_principal, info.color_secundario, info.marca, info.modelo,
                      info.temporada, info.estado_fisico, info.fecha_compra, info.observaciones,
                      info.proveedor, info.regalo_de
                     };
    for (int i = 0; i < 10; i++)
    {
        textos[i][0] = 'x';
        TEST_ASSERT_FALSE(camiseta_necesita_completar_info(&info));
        textos[i][0] = '\0';
    }
    info.costo_centavos = 1;
    TEST_ASSERT_FALSE(camiseta_necesita_completar_info(&info));
    info.costo_centavos = 0;
    info.fue_regalo = 1;
    TEST_ASSERT_FALSE(camiseta_necesita_completar_info(&info));
    TEST_ASSERT_EQUAL_INT(0, cargar_info_camiseta_detalle(1, NULL));
    TEST_ASSERT_EQUAL_STRING("d", texto_o_defecto(NULL, "d"));
}

static void pantalla_ficha(void)
{
    CamisetaInfoDetalle info = {0};
    info.activa = g_res;
    imprimir_info_camiseta_detalle(1, &info);
}

static void test_la_ficha_dice_si_esta_inactiva(void)
{
    g_res = 0;
    mono_guion(pantalla_ficha, "");
    TEST_ASSERT_TRUE(contiene("Estado             : INACTIVA"));
    g_res = 1;
    mono_guion(pantalla_ficha, "");
    TEST_ASSERT_TRUE(contiene("Estado             : ACTIVA"));
}

#define FICHA "rojo\nazul\nAdi\nX\n2026\n1\n2026-01-01\n10\nobs\ntienda\n"

static void pantalla_completar(void)
{
    g_res = completar_informacion_camiseta(1);
}

static void test_completar_la_ficha_con_regalo(void)
{
    camiseta(1, "Titular");
    mono_guion(pantalla_completar, FICHA "1\nIvan\n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("1|Ivan|1000", entorno_texto("SELECT fue_regalo||'|'||regalo_de||'|'||"
                             "costo_centavos FROM camiseta"));
}

static void test_una_ficha_a_medias_no_se_guarda(void)
{
    camiseta(1, "Titular");
    mono_guion(pantalla_completar, "rojo\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    mock_base_fallar_sql("proveedor = ?, fue_regalo");
    mono_guion(pantalla_completar, FICHA "2\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_INT(0, numero("SELECT COUNT(marca) FROM camiseta WHERE marca <> ''"));
    mono_guion(cargar_informacion_camiseta, "1\n" FICHA "2\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo completar la informacion de la camiseta."));
}

static void test_cargar_informacion_cancelada_o_con_un_id_que_no_esta(void)
{
    camiseta(1, "Titular");
    mono_guion(cargar_informacion_camiseta, "0\n");
    TEST_ASSERT_FALSE(contiene("inexistente"));
    mono_guion(cargar_informacion_camiseta, "99\n\n");
    TEST_ASSERT_TRUE(contiene("ID inexistente"));
    mono_guion(ver_informacion_camiseta, "0\n");
    TEST_ASSERT_FALSE(contiene("inexistente"));
}

static void test_una_ficha_que_no_se_puede_releer_se_avisa(void)
{
    camiseta(1, "Titular");
    int avisado = 0;
    /* La consulta se repite; se busca la llamada que falla al releer. */
    int n = 1;
    while (n < 30 && !avisado)
    {
        mock_base_fallar(n, 0);
        mono_guion(cargar_informacion_camiseta, "1\n");
        avisado = contiene("No se pudo recuperar la informacion actual");
        n++;
    }
    TEST_ASSERT_TRUE(avisado);
}

/* ---------------- altas ---------------- */

static void test_un_nombre_vacio_con_la_entrada_cerrada_no_crea_nada(void)
{
    mono_guion(crear_camiseta_simple, "");
    TEST_ASSERT_EQUAL_INT(0, numero("SELECT COUNT(*) FROM camiseta"));
}

static void test_alta_simple_con_imagen(void)
{
    mock_sistema.dialogo = imagen_de_prueba();
    mono_guion(crear_camiseta_simple, "Uno\ns\n\n");
    TEST_ASSERT_FALSE(contiene("No se pudo cargar la imagen"));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT imagen_ruta <> '' FROM camiseta"));
}

static void test_alta_avanzada_con_imagen_o_sin_ella(void)
{
    mono_guion(crear_camiseta_avanzada, "Uno\n" FICHA "2\ns\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo cargar la imagen en este momento."));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT COUNT(*) FROM camiseta WHERE IFNULL(imagen_ruta, '') = ''"));
    mock_sistema.dialogo = imagen_de_prueba();
    mono_guion(crear_camiseta_avanzada, "Dos\n" FICHA "2\ns\n\n");
    TEST_ASSERT_FALSE(contiene("No se pudo cargar la imagen"));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT imagen_ruta <> '' FROM camiseta WHERE nombre = 'Dos'"));
}

static void test_un_alta_avanzada_que_falla_se_avisa(void)
{
    mock_base_fallar_sql("VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    mono_guion(crear_camiseta_avanzada, "Uno\n" FICHA "2\n\n");
    TEST_ASSERT_TRUE(contiene("Error al crear la camiseta."));
    mock_base_fallar_sql(NULL);
    falla_al_borrar("INSERT ON camiseta");
    mono_guion(crear_camiseta_avanzada, "Uno\n" FICHA "2\n\n");
    TEST_ASSERT_TRUE(contiene("Error al crear la camiseta en la base de datos."));
    TEST_ASSERT_EQUAL_INT(0, numero("SELECT COUNT(*) FROM camiseta"));
}

/* ---------------- listado ---------------- */

static void test_la_mejor_camiseta_respeta_el_filtro(void)
{
    camiseta(1, "Titular");
    camiseta(2, "Suplente");
    partido_con(1);
    partido_con(1);
    partido_con(2);
    TEST_ASSERT_EQUAL_INT(1, camiseta_mejor_efectiva_id("", NULL));
    TEST_ASSERT_EQUAL_INT(2, camiseta_mejor_efectiva_id("WHERE c.nombre = ?1 ", "Suplente"));
    TEST_ASSERT_EQUAL_INT(-1, camiseta_mejor_efectiva_id("WHERE c.nombre = ?1 ", "Ninguna"));
}

static CamisetaListadoCtx g_lista;
static CamisetaListadoCtx *g_ctx;
static const char *g_fila;

static void pantalla_fila(void)
{
    sqlite3_stmt *stmt;
    TEST_ASSERT_TRUE(db_prepare_stmt(&stmt, g_fila));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    render_camiseta_fila(stmt, g_ctx);
    sqlite3_finalize(stmt);
}

static void test_una_fila_marca_inactiva_sin_uso_y_la_mejor(void)
{
    g_fila = "SELECT 7, NULL, 0, 0, 0, 0, 0, 0, 0";
    g_ctx = NULL;
    mono_guion(pantalla_fila, "");
    TEST_ASSERT_TRUE(contiene("(sin nombre)"));
    TEST_ASSERT_TRUE(contiene("[INACTIVA] | Partidos:  0"));
    TEST_ASSERT_FALSE(contiene("MAS EFECTIVA"));
    g_lista = (CamisetaListadoCtx){0};
    g_lista.mejor_id = 7;
    g_ctx = &g_lista;
    g_fila = "SELECT 7, 'Titular', 1, 0, 0, 0, 0, 0, 0";
    mono_guion(pantalla_fila, "");
    TEST_ASSERT_TRUE(contiene("(sin uso) | Partidos:  0"));
    TEST_ASSERT_TRUE(contiene("MAS EFECTIVA"));
    g_lista.sep = " # ";
    g_lista.mejor_id = 8;
    mono_guion(pantalla_fila, "");
    TEST_ASSERT_TRUE(contiene("(sin uso) # Partidos:  0"));
    TEST_ASSERT_FALSE(contiene("MAS EFECTIVA"));
}

static void pantalla_resumen(void)
{
    g_res = camiseta_listado_resumen(g_ctx);
}

static void test_el_resumen_respeta_el_texto_buscado(void)
{
    camiseta(1, "Titular");
    camiseta(2, "Suplente");
    partido_con(1);
    partido_con(2);
    g_ctx = NULL;
    mono_guion(pantalla_resumen, "");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_FALSE(contiene("RESUMEN"));
    g_lista = (CamisetaListadoCtx){0};
    g_lista.where = "WHERE c.nombre = ?1 ";
    g_lista.filtro_texto = "Titular";
    g_ctx = &g_lista;
    mono_guion(pantalla_resumen, "");
    TEST_ASSERT_TRUE(contiene("Camisetas: 1 | Partidos: 1"));
}

static void pantalla_exportar(void)
{
    camiseta_listado_exportar(NULL);
}

static void test_exportar_sin_contexto_exporta_todas(void)
{
    camiseta(1, "Titular");
    char ruta[1200];
    app_build_path(ruta, sizeof(ruta), get_export_dir(), "camisetas_listado.csv");
    remove(ruta);
    mono_guion(pantalla_exportar, "\n\n");
    char *texto = entorno_leer(ruta, NULL);
    TEST_ASSERT_NOT_NULL(texto);
    TEST_ASSERT_NOT_NULL(strstr(texto, "Titular"));
    free(texto);
}

static void pantalla_orden(void)
{
    g_res = camiseta_pedir_orden(&g_id);
}

static void pantalla_reconfigurar(void)
{
    g_res = camiseta_listado_reconfigurar(NULL);
}

static void test_el_orden_solo_admite_de_1_a_5(void)
{
    const char *malas[] = {"6\n\n", "-2\n\n"};
    for (int i = 0; i < 2; i++)
    {
        g_id = 0;
        mono_guion(pantalla_orden, malas[i]);
        TEST_ASSERT_EQUAL_INT(0, g_res);
        TEST_ASSERT_EQUAL_INT(0, g_id);
        TEST_ASSERT_TRUE(contiene("Opcion invalida."));
    }
    mono_guion(pantalla_orden, "5\n");
    TEST_ASSERT_EQUAL_INT(5, g_id);
    mono_guion(pantalla_reconfigurar, "1\n1\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_FALSE(contiene("FILTRAR"));
}

static void test_una_consola_sin_unicode_separa_con_barra_comun(void)
{
    camiseta(1, "Titular");
    mono_guion(listar_camisetas_con_stats, "0\n\n");
    TEST_ASSERT_TRUE(contiene("\xe2\x94\x82 Partidos:"));
    g_falla = "consola_soporta_unicode";
    mono_guion(listar_camisetas_con_stats, "0\n\n");
    TEST_ASSERT_TRUE(contiene(" | Partidos:"));
    TEST_ASSERT_FALSE(contiene("\xe2\x94\x82 Partidos:"));
}

static void test_el_grafico_con_una_camiseta_sin_nombre(void)
{
    entorno_sql("PRAGMA foreign_keys=OFF; PRAGMA legacy_alter_table=ON;"
                "CREATE TABLE copia AS SELECT * FROM camiseta; DROP TABLE camiseta;"
                "ALTER TABLE copia RENAME TO camiseta; INSERT INTO camiseta(id, nombre) VALUES(1, NULL)");
    mono_guion(mostrar_grafico_uso_camisetas, "\n");
    TEST_ASSERT_TRUE(contiene("(sin nombre)"));
}

/* ---------------- sorteo ---------------- */

static void test_un_sorteo_que_no_se_puede_reiniciar(void)
{
    camiseta(1, "Titular");
    entorno_sql("UPDATE camiseta SET sorteada = 1");
    mock_base_fallar_sql("SET sorteada = 0");
    mono_guion(reiniciar_sorteo_camiseta, "s\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo reiniciar el sorteo"));
    TEST_ASSERT_EQUAL_INT(1, numero("SELECT sorteada FROM camiseta"));
}

int main(void)
{
    if (!entorno_abrir("interno_camiseta"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_el_visor_guardado_se_lee_entero_o_no_se_usa);
    RUN_TEST(test_un_visor_que_no_se_puede_guardar_se_avisa);
    RUN_TEST(test_la_pantalla_muestra_el_visor_actual);
    RUN_TEST(test_una_ruta_de_imagen_sin_donde_o_que_no_existe);
    RUN_TEST(test_cancelar_o_una_imagen_que_desaparece);
    RUN_TEST(test_la_advertencia_de_borrado_sin_detalle);
    RUN_TEST(test_se_conserva_el_primer_motivo_del_fallo);
    RUN_TEST(test_un_paso_de_borrado_dice_por_que_fallo);
    RUN_TEST(test_si_un_paso_falla_no_se_borra_nada);
    RUN_TEST(test_reasignar_borra_tambien_las_estadisticas_si_existen);
    RUN_TEST(test_reasignar_exige_otra_camiseta_activa);
    RUN_TEST(test_sin_poder_revisar_los_gastos_no_se_borra);
    RUN_TEST(test_retirar_pide_confirmacion_y_avisa_si_no_puede);
    RUN_TEST(test_un_campo_obligatorio_insiste_hasta_tener_texto);
    RUN_TEST(test_cada_estado_fisico);
    RUN_TEST(test_solo_una_ficha_totalmente_vacia_esta_pendiente);
    RUN_TEST(test_la_ficha_dice_si_esta_inactiva);
    RUN_TEST(test_completar_la_ficha_con_regalo);
    RUN_TEST(test_una_ficha_a_medias_no_se_guarda);
    RUN_TEST(test_cargar_informacion_cancelada_o_con_un_id_que_no_esta);
    RUN_TEST(test_una_ficha_que_no_se_puede_releer_se_avisa);
    RUN_TEST(test_un_nombre_vacio_con_la_entrada_cerrada_no_crea_nada);
    RUN_TEST(test_alta_simple_con_imagen);
    RUN_TEST(test_alta_avanzada_con_imagen_o_sin_ella);
    RUN_TEST(test_un_alta_avanzada_que_falla_se_avisa);
    RUN_TEST(test_la_mejor_camiseta_respeta_el_filtro);
    RUN_TEST(test_una_fila_marca_inactiva_sin_uso_y_la_mejor);
    RUN_TEST(test_el_resumen_respeta_el_texto_buscado);
    RUN_TEST(test_exportar_sin_contexto_exporta_todas);
    RUN_TEST(test_el_orden_solo_admite_de_1_a_5);
    RUN_TEST(test_una_consola_sin_unicode_separa_con_barra_comun);
    RUN_TEST(test_el_grafico_con_una_camiseta_sin_nombre);
    RUN_TEST(test_un_sorteo_que_no_se_puede_reiniciar);
    entorno_cerrar();
    return UNITY_END();
}
