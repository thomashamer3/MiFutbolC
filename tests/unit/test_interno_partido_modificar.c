/* partido_modificar.c por dentro: cancelaciones, entradas invalidas y cambios que la base no guarda. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "partido.h"
#include "partido_internal.h"

#include <stdio.h>
#include <string.h>

static int falso_calcular_dia(const char *fecha, int *dia)
{
    return FALLA(calcular_dia_desde_fecha_hora) ? 0 : calcular_dia_desde_fecha_hora(fecha, dia);
}

/* SQLite devuelve NULL, aun con IFNULL, si no tiene memoria para convertir el texto. */
static const unsigned char *falso_column_text(sqlite3_stmt *stmt, int columna)
{
    return FALLA(sqlite3_column_text) ? NULL : sqlite3_column_text(stmt, columna);
}

#define sqlite3_column_text falso_column_text
#define calcular_dia_desde_fecha_hora falso_calcular_dia
#include "../../partido_modificar.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef calcular_dia_desde_fecha_hora
#undef sqlite3_column_text

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
    entorno_sql("INSERT INTO cancha(id, nombre, activa, latitud, longitud) VALUES"
                "(1, 'Norte', 1, -34.5, -58.4), (2, 'Sur', 1, NULL, NULL), (3, 'Cerrada', 0, NULL, NULL);"
                "INSERT INTO camiseta(id, nombre, activa) VALUES(1, 'Roja', 1), (2, 'Azul', 1), (3, 'Rota', 0);"
                "INSERT INTO botin(id, nombre, activa) VALUES(1, 'Rayo', 1), (2, 'Viejo', 0);"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "resultado, diferencia_gol, precio, temperatura_c, comentario_personal) "
                "VALUES(7, 1, '2025-01-01 10:00', 0, 0, 1, 1, 2, 0, 20, 'viejo')");
    current_partido_id = 7;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_memoria_fallar(0, 0);
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static long long campo(const char *nombre)
{
    char sql[128];
    snprintf(sql, sizeof(sql), "SELECT %s FROM partido WHERE id = 7", nombre);
    return entorno_entero(sql);
}

static const char *texto(const char *nombre)
{
    char sql[700];
    snprintf(sql, sizeof(sql), "SELECT %s FROM partido WHERE id = 7", nombre);
    return entorno_texto(sql);
}

/* Los datos que un cambio podria tocar, en una linea. */
static const char *foto(void)
{
    return texto("quote(cancha_id)||quote(fecha_hora)||quote(goles)||quote(asistencias)||"
                 "quote(camiseta_id)||quote(resultado)||quote(diferencia_gol)||quote(temperatura_c)||"
                 "quote(estado_cancha)||quote(goles_equipo)||quote(formato_partido)||"
                 "quote(goles_en_contra)||quote(arbitraje_score)||quote(comentario_personal)||"
                 "quote(goles_detalle)||quote(botin_id)||quote(precio)");
}

/* ------------------------------------------------------- la base no guarda */

typedef struct
{
    void (*accion)(void);
    const char *guion;
    const char *sql; /* UPDATE que hace el cambio */
} Cambio;

static const Cambio CAMBIOS[] =
{
    {modificar_cancha_partido, "2\n\n\n", "UPDATE partido SET cancha_id"},
    {modificar_fecha_hora_partido, "02/02/2025 18:00\n\n\n", "UPDATE partido SET fecha_hora"},
    {modificar_resultado_partido, "3\n\n", "UPDATE partido SET resultado"},
    {modificar_diferencia_gol_partido, "5\n\n", "UPDATE partido SET diferencia_gol"},
    {modificar_camiseta_partido, "2\n\n", "UPDATE partido SET camiseta_id"},
    {modificar_botin_partido, "1\n\n", "UPDATE partido SET botin_id"},
    {modificar_comentario_partido, "nuevo\n\n", "UPDATE partido SET comentario_personal"},
    {modificar_estado_cancha_partido, "4\n\n", "UPDATE partido SET estado_cancha"},
    {modificar_marcador_global_partido, "3\n1\n\n", "UPDATE partido SET goles_equipo"},
    {modificar_formato_partido_partido, "2\n\n", "UPDATE partido SET formato_partido"},
    {modificar_goles_en_contra_partido, "3\n\n", "UPDATE partido SET goles_en_contra"},
    {modificar_temperatura_partido, "\n\n", "UPDATE partido SET temperatura_c=NULL"},
    {modificar_temperatura_partido, "12\n\n", "UPDATE partido SET temperatura_c=?"},
    {modificar_arbitraje_score_partido, "4\n\n", "UPDATE partido SET arbitraje_score"},
    {
        modificar_todo_partido, "2\n02/02/2025 18:00\n0\n0\n2\n1\n0\n1\n0\n0\n\n\n",
        "UPDATE partido SET cancha_id=?"
    },
};

#define TOTAL_CAMBIOS (sizeof(CAMBIOS) / sizeof(CAMBIOS[0]))

static void test_si_la_consulta_no_se_prepara_no_se_cambia_nada(void)
{
    char antes[600];
    snprintf(antes, sizeof(antes), "%s", foto());
    for (size_t i = 0; i < TOTAL_CAMBIOS; i++)
    {
        mock_base_fallar_sql(CAMBIOS[i].sql);
        mono_guion(CAMBIOS[i].accion, CAMBIOS[i].guion);
        mock_base_fallar_sql(NULL);
        TEST_ASSERT_TRUE_MESSAGE(contiene("No se pudo guardar el cambio"), CAMBIOS[i].sql);
        TEST_ASSERT_FALSE_MESSAGE(contiene("Modificad"), CAMBIOS[i].sql);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(antes, foto(), CAMBIOS[i].sql);
    }
}

static void test_si_la_base_rechaza_el_cambio_se_dice_por_que(void)
{
    char antes[600];
    snprintf(antes, sizeof(antes), "%s", foto());
    entorno_sql("CREATE TEMP TRIGGER no BEFORE UPDATE ON partido BEGIN "
                "SELECT RAISE(ABORT, 'trabado'); END");
    for (size_t i = 0; i < TOTAL_CAMBIOS; i++)
    {
        mono_guion(CAMBIOS[i].accion, CAMBIOS[i].guion);
        TEST_ASSERT_TRUE_MESSAGE(contiene("No se pudo guardar el cambio: trabado"), CAMBIOS[i].sql);
        TEST_ASSERT_FALSE_MESSAGE(contiene("Modificad"), CAMBIOS[i].sql);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(antes, foto(), CAMBIOS[i].sql);
    }
    entorno_sql("DROP TRIGGER no");
}

/* --------------------------------------------------------------- lecturas */

static int g_res;
static int g_valor;

static void leer_goles(void)
{
    g_res = leer_int_partido(current_partido_id, "goles", &g_valor);
}

static void test_leer_un_dato_del_partido(void)
{
    g_valor = 55;
    mock_base_fallar(1, 0);
    mono_guion(leer_goles, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No se pudo leer el partido"));
    mock_base_fallar(2, 0);
    mono_guion(leer_goles, "");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("No se pudo leer el partido"));
    current_partido_id = 99;
    mono_guion(leer_goles, "");
    TEST_ASSERT_TRUE(contiene("el partido ya no existe"));
    TEST_ASSERT_EQUAL_INT(55, g_valor);
}

static void actual_comentario(void)
{
    mostrar_valor_actual_partido("comentario_personal");
}

static void test_mostrar_el_valor_actual(void)
{
    mono_guion(actual_comentario, "");
    TEST_ASSERT_TRUE(contiene("Actual: viejo"));
    entorno_sql("UPDATE partido SET comentario_personal = ''");
    mono_guion(actual_comentario, "");
    TEST_ASSERT_TRUE(contiene("Actual: (vacio)"));
    entorno_sql("UPDATE partido SET comentario_personal = NULL");
    mono_guion(actual_comentario, "");
    TEST_ASSERT_TRUE(contiene("Actual: (vacio)"));
    mock_base_fallar(1, 0);
    mono_guion(actual_comentario, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    current_partido_id = 99;
    mono_guion(actual_comentario, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
}

/* ------------------------------------------------------------------ clima */

static void test_volver_a_pedir_el_clima(void)
{
    /* Sin coordenadas se conserva. */
    entorno_sql("UPDATE partido SET cancha_id = 2");
    TEST_ASSERT_EQUAL_INT(0, partido_reencolar_clima(7));
    TEST_ASSERT_EQUAL_INT(20, campo("temperatura_c"));
    entorno_sql("UPDATE partido SET cancha_id = 1");
    mock_base_fallar_sql("SET temperatura_c=NULL");
    TEST_ASSERT_EQUAL_INT(0, partido_reencolar_clima(7));
    TEST_ASSERT_EQUAL_INT(20, campo("temperatura_c"));
    mock_base_fallar_sql(NULL);
    entorno_sql("CREATE TEMP TRIGGER no BEFORE UPDATE ON partido BEGIN "
                "SELECT RAISE(ABORT, 'trabado'); END");
    TEST_ASSERT_EQUAL_INT(0, partido_reencolar_clima(7));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM partido_clima_pendiente"));
    entorno_sql("DROP TRIGGER no");
    mock_base_fallar_sql("INSERT INTO partido_clima_pendiente");
    TEST_ASSERT_EQUAL_INT(0, partido_reencolar_clima(7));
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(1, partido_reencolar_clima(7));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM partido_clima_pendiente"));
}

static void test_sin_coordenadas_no_se_anuncia_el_clima(void)
{
    entorno_sql("UPDATE partido SET cancha_id = 2");
    mono_guion(reencolar_clima_partido_modificado, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    TEST_ASSERT_EQUAL_INT(20, campo("temperatura_c"));
}

static void test_en_modo_simple_no_se_pide_el_clima(void)
{
    int modo = settings_get()->mode;
    settings_get()->mode = MODE_SIMPLE;
    mono_guion(reencolar_clima_partido_modificado, "");
    settings_get()->mode = modo;
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    TEST_ASSERT_EQUAL_INT(20, campo("temperatura_c"));
}

/* ----------------------------------------------------------------- campos */

static void sin_buffer(void)
{
    modificar_campo_texto_partido("comentario_personal", "Texto: ", "Listo", 0);
    modificar_campo_texto_partido("comentario_personal", "Texto: ", "Listo", -1);
}

static void test_texto_sin_lugar_sin_memoria_o_sin_entrada(void)
{
    mono_guion(sin_buffer, "nuevo\n");
    TEST_ASSERT_TRUE(contiene("de buffer invalido"));
    TEST_ASSERT_FALSE(contiene("Texto: "));
    mock_memoria_fallar(1, 0);
    mono_guion(modificar_comentario_partido, "nuevo\n\n");
    mock_memoria_fallar(0, 0);
    TEST_ASSERT_TRUE(contiene("Error de memoria"));
    mono_guion(modificar_comentario_partido, "");
    TEST_ASSERT_TRUE(contiene("Operacion cancelada"));
    TEST_ASSERT_EQUAL_STRING("viejo", texto("comentario_personal"));
}

static void test_una_cancha_o_camiseta_inactiva_o_inexistente_se_vuelve_a_pedir(void)
{
    mono_guion(modificar_cancha_partido, "9\n3\n0\n");
    TEST_ASSERT_TRUE(contiene("La cancha no existe o esta inactiva"));
    TEST_ASSERT_EQUAL_INT(1, campo("cancha_id"));
    mono_guion(modificar_camiseta_partido, "9\n3\n0\n");
    TEST_ASSERT_TRUE(contiene("La camiseta no existe o esta inactiva"));
    TEST_ASSERT_EQUAL_INT(1, campo("camiseta_id"));
}

static void test_fecha_cancelada_o_sin_franja(void)
{
    mono_guion(modificar_fecha_hora_partido, "");
    TEST_ASSERT_TRUE(contiene("Operacion cancelada"));
    g_falla = "calcular_dia_desde_fecha_hora";
    mono_guion(modificar_fecha_hora_partido, "02/02/2025 18:00\n\n");
    TEST_ASSERT_TRUE(contiene("Operacion cancelada"));
    TEST_ASSERT_EQUAL_STRING("2025-01-01 10:00", texto("fecha_hora"));
}

static void test_si_no_se_puede_leer_no_se_cambia_la_cantidad(void)
{
    mock_base_fallar_sql("IFNULL(goles, 0)");
    mono_guion(modificar_goles_partido, "3\n\n");
    TEST_ASSERT_FALSE(contiene("Goles modificados"));
    mock_base_fallar_sql("IFNULL(goles_detalle <> ''");
    mono_guion(modificar_goles_partido, "3\n\n");
    TEST_ASSERT_FALSE(contiene("Goles modificados"));
    TEST_ASSERT_EQUAL_INT(0, campo("goles"));
    mock_base_fallar_sql("IFNULL(diferencia_gol");
    mono_guion(modificar_resultado_partido, "3\n\n");
    TEST_ASSERT_FALSE(contiene("Resultado modificado"));
    TEST_ASSERT_EQUAL_INT(1, campo("resultado"));
    mock_base_fallar_sql("IFNULL(resultado");
    mono_guion(modificar_diferencia_gol_partido, "5\n\n");
    TEST_ASSERT_EQUAL_INT(2, campo("diferencia_gol"));
}

static void test_el_detalle_acompana_a_la_cantidad(void)
{
    entorno_sql("UPDATE partido SET goles = 2, goles_detalle = 'Cabeza,Penal'");
    /* Misma cantidad: no pregunta. */
    mono_guion(modificar_goles_partido, "2\n\n");
    TEST_ASSERT_FALSE(contiene("Desea actualizar el detalle"));
    mono_guion(modificar_goles_partido, "3\nn\n\n");
    TEST_ASSERT_TRUE(contiene("Desea actualizar el detalle"));
    TEST_ASSERT_EQUAL_STRING("Cabeza,Penal", texto("goles_detalle"));
    mock_base_fallar_sql("SET goles_detalle=''");
    mono_guion(modificar_goles_partido, "0\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_FALSE(contiene("Se limpio el detalle"));
    TEST_ASSERT_EQUAL_STRING("Cabeza,Penal", texto("goles_detalle"));
    entorno_sql("CREATE TEMP TRIGGER no BEFORE UPDATE OF goles_detalle ON partido BEGIN "
                "SELECT RAISE(ABORT, 'trabado'); END");
    mono_guion(modificar_goles_partido, "0\n\n");
    TEST_ASSERT_FALSE(contiene("Se limpio el detalle"));
    entorno_sql("DROP TRIGGER no");
    mono_guion(modificar_goles_partido, "0\n\n");
    TEST_ASSERT_TRUE(contiene("Se limpio el detalle de goles"));
    TEST_ASSERT_EQUAL_STRING("", texto("goles_detalle"));
    /* Sin detalle previo no hay nada que actualizar. */
    mono_guion(modificar_goles_partido, "1\n\n");
    TEST_ASSERT_FALSE(contiene("Desea actualizar el detalle"));
    mono_guion(modificar_goles_partido, "0\n\n");
    TEST_ASSERT_FALSE(contiene("Se limpio"));
}

static void test_modificar_el_detalle(void)
{
    mono_guion(modificar_goles_detalle_partido, "\n");
    TEST_ASSERT_TRUE(contiene("el partido no tiene goles"));
    mono_guion(modificar_asistencias_detalle_partido, "\n");
    TEST_ASSERT_TRUE(contiene("el partido no tiene asistencias"));

    entorno_sql("UPDATE partido SET goles = 1, asistencias = 1");
    mono_guion(modificar_goles_detalle_partido, "0\n\n");
    TEST_ASSERT_TRUE(contiene("No se realizo ningun cambio"));

    mono_guion(modificar_goles_detalle_partido, "1\n\n");
    TEST_ASSERT_TRUE(contiene("Detalle de goles modificado"));
    TEST_ASSERT_TRUE(strlen(texto("goles_detalle")) > 0);

    mock_base_fallar_sql("UPDATE partido SET goles_detalle");
    mono_guion(modificar_goles_detalle_partido, "0\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_FALSE(contiene("Detalle de goles modificado"));
    TEST_ASSERT_TRUE(strlen(texto("goles_detalle")) > 0);

    entorno_sql("CREATE TEMP TRIGGER no BEFORE UPDATE ON partido BEGIN "
                "SELECT RAISE(ABORT, 'trabado'); END");
    mono_guion(modificar_goles_detalle_partido, "0\n\n");
    TEST_ASSERT_FALSE(contiene("Detalle de goles modificado"));
    entorno_sql("DROP TRIGGER no");

    /* Con detalle previo, finalizar sin cargar nada lo vacia. */
    mono_guion(modificar_goles_detalle_partido, "0\n\n");
    TEST_ASSERT_EQUAL_STRING("", texto("goles_detalle"));

    mock_base_fallar_sql("IFNULL(goles_detalle, ''), IFNULL");
    mono_guion(modificar_goles_detalle_partido, "1\n\n");
    TEST_ASSERT_FALSE(contiene("Detalle actual"));
    mock_base_fallar_sql(NULL);
    current_partido_id = 99;
    mono_guion(modificar_goles_detalle_partido, "\n");
    TEST_ASSERT_TRUE(contiene("el partido no tiene goles"));
}

static void test_un_texto_que_sqlite_no_puede_entregar_queda_vacio(void)
{
    char goles[16] = "x";
    char asist[16] = "x";
    entorno_sql("UPDATE partido SET goles = 1, goles_detalle = 'Penal'");
    g_falla = "sqlite3_column_text";
    cargar_detalle_partido_actual(goles, sizeof(goles), asist, sizeof(asist));
    mono_guion(modificar_goles_detalle_partido, "0\n\n");
    g_falla = NULL;
    TEST_ASSERT_EQUAL_STRING("", goles);
    TEST_ASSERT_EQUAL_STRING("", asist);
    TEST_ASSERT_TRUE(contiene("Detalle actual de goles: (sin detalle)"));
    TEST_ASSERT_EQUAL_STRING("Penal", texto("goles_detalle"));
}

static void test_precio_guardado_sin_su_transaccion(void)
{
    mock_base_fallar_sql("SELECT id FROM financiamiento");
    mono_guion(modificar_precio_partido, "500\n\n");
    TEST_ASSERT_TRUE(contiene("no se pudo actualizar su transaccion"));
    TEST_ASSERT_FALSE(contiene("Precio modificado"));
    TEST_ASSERT_EQUAL_INT(500, campo("precio"));
}

static void test_un_marcador_menor_que_sin_dato_se_vuelve_a_pedir(void)
{
    mono_guion(modificar_marcador_global_partido, "-2\n-3\n4\n-2\n0\n\n");
    TEST_ASSERT_TRUE(contiene("Valor invalido"));
    TEST_ASSERT_EQUAL_INT(4, campo("goles_equipo"));
    TEST_ASSERT_EQUAL_INT(0, campo("goles_rival"));
}

static void test_cancelar_los_goles_en_contra(void)
{
    mono_guion(modificar_goles_en_contra_partido, "");
    TEST_ASSERT_TRUE(contiene("Operacion cancelada"));
    TEST_ASSERT_FALSE(contiene("Modificados"));
}

static void test_limites_de_la_temperatura(void)
{
    static const char *const malas[] = {"-31\n\n", "61\n\n", "12 x\n\n", "doce\n\n"};
    for (size_t i = 0; i < 4; i++)
    {
        mono_guion(modificar_temperatura_partido, malas[i]);
        TEST_ASSERT_TRUE_MESSAGE(contiene("Temperatura invalida"), malas[i]);
        TEST_ASSERT_EQUAL_INT(20, campo("temperatura_c"));
    }
    mono_guion(modificar_temperatura_partido, "-30\n\n");
    TEST_ASSERT_EQUAL_INT(-30, campo("temperatura_c"));
    mono_guion(modificar_temperatura_partido, "60\n\n");
    TEST_ASSERT_EQUAL_INT(60, campo("temperatura_c"));
}

/* --------------------------------------------------------- el partido entero */

static void cargar_sin_destino(void)
{
    char uno[4] = "abc";
    cargar_detalle_partido_actual(NULL, 4, NULL, 4);
    cargar_detalle_partido_actual(uno, 0, uno, 0);
    TEST_ASSERT_EQUAL_STRING("abc", uno);
}

static void test_cargar_el_detalle_guardado(void)
{
    char goles[16] = "x";
    char asist[16] = "x";
    entorno_sql("UPDATE partido SET goles_detalle = 'Penal', asistencias_detalle = 'Centro'");
    cargar_detalle_partido_actual(goles, sizeof(goles), asist, sizeof(asist));
    TEST_ASSERT_EQUAL_STRING("Penal", goles);
    TEST_ASSERT_EQUAL_STRING("Centro", asist);
    cargar_sin_destino();
    mock_base_fallar(1, 0);
    cargar_detalle_partido_actual(goles, sizeof(goles), asist, sizeof(asist));
    TEST_ASSERT_EQUAL_STRING("", goles);
    TEST_ASSERT_EQUAL_STRING("", asist);
    current_partido_id = 99;
    cargar_detalle_partido_actual(goles, sizeof(goles), asist, sizeof(asist));
    TEST_ASSERT_EQUAL_STRING("", goles);
}

static char g_detalle[64];
static int g_cantidad;

static void actualizar_detalle(void)
{
    actualizar_detalle_evento(g_cantidad, 0, g_detalle, sizeof(g_detalle));
}

static void test_ofrecer_el_detalle_al_modificar_todo(void)
{
    g_cantidad = 1;
    strcpy_s(g_detalle, sizeof(g_detalle), "Penal");
    mono_guion(actualizar_detalle, "n\n");
    TEST_ASSERT_TRUE(contiene("Detalle actual de goles: Penal"));
    TEST_ASSERT_EQUAL_STRING("Penal", g_detalle);
    g_detalle[0] = '\0';
    mono_guion(actualizar_detalle, "n\n");
    TEST_ASSERT_TRUE(contiene("Detalle actual de goles: (sin detalle)"));
    g_cantidad = -1;
    strcpy_s(g_detalle, sizeof(g_detalle), "Penal");
    mono_guion(actualizar_detalle, "s\n");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    TEST_ASSERT_EQUAL_STRING("Penal", g_detalle);
    g_cantidad = 0;
    mono_guion(actualizar_detalle, "s\n");
    TEST_ASSERT_EQUAL_STRING("", g_detalle);
}

static void recopilar_sin_destino(void)
{
    char fecha[32];
    g_res = recopilar_datos_completos_partido(NULL, fecha, sizeof(fecha));
}

static void test_modificar_todo_se_cancela_en_cualquier_pregunta(void)
{
    static const struct
    {
        const char *guion;
        const char *aviso;
    } casos[] =
    {
        {"9\n\n", "La cancha no existe"},
        {"3\n\n", "La cancha no existe"},
        {"2\n", "Operacion cancelada"},
        {"2\n02/02/2025 18:00\n", "Operacion cancelada"},
        {"2\n02/02/2025 18:00\n0\n", "Operacion cancelada"},
        {"2\n02/02/2025 18:00\n0\n0\n", "Operacion cancelada"},
        {"2\n02/02/2025 18:00\n0\n0\n1\n", "Operacion cancelada"},
        {"2\n02/02/2025 18:00\n0\n0\n2\n9\n\n", "La camiseta no existe"},
        {"2\n02/02/2025 18:00\n0\n0\n2\n3\n\n", "La camiseta no existe"},
        {"2\n02/02/2025 18:00\n0\n0\n2\n2\n9\n\n", "El botin no existe"},
        {"2\n02/02/2025 18:00\n0\n0\n2\n2\n2\n\n", "El botin no existe"},
        {"2\n02/02/2025 18:00\n0\n0\n2\n2\n1\n", "Operacion cancelada"},
        {"2\n02/02/2025 18:00\n0\n0\n2\n2\n1\n4\n", "Operacion cancelada"},
    };
    char antes[600];
    snprintf(antes, sizeof(antes), "%s", foto());
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        mono_guion(modificar_todo_partido, casos[i].guion);
        TEST_ASSERT_TRUE_MESSAGE(contiene(casos[i].aviso), casos[i].guion);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(antes, foto(), casos[i].guion);
    }
    g_res = 1;
    mono_guion(recopilar_sin_destino, "1\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
}

static void test_modificar_todo_avisa_si_no_hay_transaccion_y_pide_el_clima(void)
{
    mock_base_fallar_sql("SELECT id FROM financiamiento");
    mono_guion(modificar_todo_partido, "1\n02/02/2025 18:00\n0\n0\n3\n4\n2\n1\n4\n100\n1\n\n\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE(contiene("no se pudo actualizar su transaccion"));
    TEST_ASSERT_TRUE(contiene("El clima real se volvera a consultar"));
    TEST_ASSERT_EQUAL_STRING("2025-02-02 18:00", texto("fecha_hora"));
    TEST_ASSERT_EQUAL_INT(-4, campo("diferencia_gol"));
    TEST_ASSERT_EQUAL_INT(2, campo("camiseta_id"));
    TEST_ASSERT_EQUAL_INT(1, campo("botin_id"));
    TEST_ASSERT_EQUAL_INT(100, campo("precio"));
}

static void test_saber_si_cambio_la_cancha_o_la_fecha(void)
{
    TEST_ASSERT_EQUAL_INT(0, cambia_cancha_o_fecha_partido(1, "2025-01-01 10:00"));
    TEST_ASSERT_EQUAL_INT(1, cambia_cancha_o_fecha_partido(2, "2025-01-01 10:00"));
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(1, cambia_cancha_o_fecha_partido(1, "2025-01-01 10:00"));
    current_partido_id = 99;
    TEST_ASSERT_EQUAL_INT(1, cambia_cancha_o_fecha_partido(1, "2025-01-01 10:00"));
}

static void ficha(void)
{
    mostrar_ficha_partido(current_partido_id);
}

static void test_ficha_sin_datos(void)
{
    mono_guion(ficha, "\n");
    TEST_ASSERT_TRUE(contiene("--- Partido 7 (valores actuales) ---"));
    TEST_ASSERT_TRUE(contiene("Cancha: Norte"));
    mock_base_fallar(1, 0);
    mono_guion(ficha, "\n");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    current_partido_id = 99;
    mono_guion(ficha, "\n");
    TEST_ASSERT_FALSE(contiene("Cancha:"));
}

static void test_cancelar_antes_de_elegir_partido(void)
{
    current_partido_id = 0;
    /* El primer 0 sale del listado. */
    mono_guion(modificar_partido, "0\n0\n");
    TEST_ASSERT_FALSE(contiene("El Partido no Existe"));
    TEST_ASSERT_EQUAL_INT(0, current_partido_id);
}

/* Con la entrada cerrada se guardaba "sin dato" encima de lo que habia. */
static void test_sin_entrada_no_se_borran_datos(void)
{
    entorno_sql("UPDATE partido SET goles_equipo = 3, goles_rival = 1");
    mono_guion(modificar_temperatura_partido, "");
    TEST_ASSERT_EQUAL_INT(20, campo("temperatura_c"));
    mono_guion(modificar_marcador_global_partido, "");
    TEST_ASSERT_EQUAL_INT(3, campo("goles_equipo"));
    mono_guion(modificar_marcador_global_partido, "5\n");
    TEST_ASSERT_EQUAL_INT(3, campo("goles_equipo"));
    TEST_ASSERT_EQUAL_INT(1, campo("goles_rival"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_partido_modificar"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_si_la_consulta_no_se_prepara_no_se_cambia_nada);
    RUN_TEST(test_si_la_base_rechaza_el_cambio_se_dice_por_que);
    RUN_TEST(test_leer_un_dato_del_partido);
    RUN_TEST(test_mostrar_el_valor_actual);
    RUN_TEST(test_volver_a_pedir_el_clima);
    RUN_TEST(test_sin_coordenadas_no_se_anuncia_el_clima);
    RUN_TEST(test_en_modo_simple_no_se_pide_el_clima);
    RUN_TEST(test_texto_sin_lugar_sin_memoria_o_sin_entrada);
    RUN_TEST(test_una_cancha_o_camiseta_inactiva_o_inexistente_se_vuelve_a_pedir);
    RUN_TEST(test_fecha_cancelada_o_sin_franja);
    RUN_TEST(test_si_no_se_puede_leer_no_se_cambia_la_cantidad);
    RUN_TEST(test_el_detalle_acompana_a_la_cantidad);
    RUN_TEST(test_modificar_el_detalle);
    RUN_TEST(test_un_texto_que_sqlite_no_puede_entregar_queda_vacio);
    RUN_TEST(test_precio_guardado_sin_su_transaccion);
    RUN_TEST(test_un_marcador_menor_que_sin_dato_se_vuelve_a_pedir);
    RUN_TEST(test_cancelar_los_goles_en_contra);
    RUN_TEST(test_limites_de_la_temperatura);
    RUN_TEST(test_cargar_el_detalle_guardado);
    RUN_TEST(test_ofrecer_el_detalle_al_modificar_todo);
    RUN_TEST(test_modificar_todo_se_cancela_en_cualquier_pregunta);
    RUN_TEST(test_modificar_todo_avisa_si_no_hay_transaccion_y_pide_el_clima);
    RUN_TEST(test_saber_si_cambio_la_cancha_o_la_fecha);
    RUN_TEST(test_ficha_sin_datos);
    RUN_TEST(test_cancelar_antes_de_elegir_partido);
    RUN_TEST(test_sin_entrada_no_se_borran_datos);
    entorno_cerrar();
    return UNITY_END();
}
