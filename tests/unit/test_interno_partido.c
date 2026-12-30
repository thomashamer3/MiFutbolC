/* partido.c por dentro: fechas raras, altas rapidas, gasto de cancha, clima historico y borrados. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"

#include "botin.h"
#include "openmeteo_client.h"
#include "settings.h"
#include "utils.h"

#include <stdio.h>
#include <string.h>

static int g_predeterminado;

static int falso_predeterminado(void)
{
    return g_predeterminado;
}

static int falso_feof(FILE *f)
{
    return FALLA(feof) ? 1 : feof(f);
}

static void falso_get_datetime(char *buffer, int size)
{
    if (FALLA(get_datetime))
    {
        snprintf(buffer, size, "sin reloj");
        return;
    }
    get_datetime(buffer, size);
}

/* Nunca sale a la red. */
static int g_hay_clima;
static int g_consultas;

static int falso_fetch(const OpenMeteoParams *p, OpenMeteoResult *r)
{
    g_consultas++;
    if (!g_hay_clima)
    {
        return 0;
    }
    r->temp_c = p->latitud < 0 ? 21.5 : 9.0;
    r->weather_code = p->mes;
    return 1;
}

#define botin_obtener_predeterminado falso_predeterminado
#define feof falso_feof
#define get_datetime falso_get_datetime
#define openmeteo_fetch falso_fetch
#include "../../partido.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef botin_obtener_predeterminado
#undef feof
#undef get_datetime
#undef openmeteo_fetch

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    g_falla = NULL;
    g_predeterminado = 0;
    g_hay_clima = 1;
    g_consultas = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
    entorno_sql("INSERT INTO cancha(id, nombre, activa, latitud, longitud) VALUES"
                "(1, 'Norte', 1, -34.5, -58.4), (2, 'Sin', 1, NULL, NULL), (3, 'Cerrada', 0, NULL, NULL);"
                "INSERT INTO camiseta(id, nombre, activa) VALUES(1, 'Roja', 1)");
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static long long n(const char *sql)
{
    return entorno_entero(sql);
}

static void trabar(const char *evento, const char *como)
{
    char sql[256];
    snprintf(sql, sizeof(sql), "CREATE TEMP TRIGGER no BEFORE %s BEGIN SELECT RAISE(%s, 'trabado'); END",
             evento, como);
    entorno_sql(sql);
}

static void sembrar_partido(int id)
{
    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, resultado) "
             "VALUES(%d, 1, '2025-03-0%d 10:00', 0, 0, 1, %d)", id, id, id);
    entorno_sql(sql);
}

#define PARTIDOS "SELECT COUNT(*) FROM partido"
#define GASTOS "SELECT COUNT(*) FROM financiamiento"

/* --------------------------------------------------------------- textos */

static void test_nombres_de_los_codigos(void)
{
    TEST_ASSERT_EQUAL_STRING("Amistoso o Torneo", tipo_partido_to_text(9));
    TEST_ASSERT_EQUAL_STRING("Entrenamiento", tipo_partido_to_text(3));
    TEST_ASSERT_EQUAL_STRING("Ninguna", dolor_fisico_to_text(0));
    TEST_ASSERT_EQUAL_STRING("Leve", dolor_fisico_to_text(1));
    TEST_ASSERT_EQUAL_STRING("No", tarjeta_to_text(0));
    TEST_ASSERT_EQUAL_STRING("No", tarjeta_to_text(4));
    TEST_ASSERT_EQUAL_STRING("Roja", tarjeta_to_text(3));
    TEST_ASSERT_EQUAL_STRING("N/A", detalle_tipo_to_text(-1, 0));
    TEST_ASSERT_EQUAL_STRING("N/A", detalle_tipo_to_text(100, 1));
    TEST_ASSERT_EQUAL_STRING("N/A", detalle_tipo_to_text((int)(sizeof(TIPOS_GOL) / sizeof(TIPOS_GOL[0])), 0));
    TEST_ASSERT_EQUAL_STRING(TIPOS_GOL[0], detalle_tipo_to_text(0, 0));
}

static void test_hora_valida_solo_entre_00_00_y_23_59(void)
{
    int hora = 77;
    TEST_ASSERT_EQUAL_INT(0, obtener_hora_desde_fecha_hora(NULL, &hora));
    TEST_ASSERT_EQUAL_INT(0, obtener_hora_desde_fecha_hora("10:00", NULL));
    static const char *const malas[] = {"24:00", "-1:00", "10:60", "10:-1", "sin hora"};
    for (size_t i = 0; i < 5; i++)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, obtener_hora_desde_fecha_hora(malas[i], &hora), malas[i]);
    }
    TEST_ASSERT_EQUAL_INT(77, hora);
    TEST_ASSERT_EQUAL_INT(1, obtener_hora_desde_fecha_hora("2025-01-01 23:59", &hora));
    TEST_ASSERT_EQUAL_INT(23, hora);
    TEST_ASSERT_EQUAL_INT(1, obtener_hora_desde_fecha_hora("2025-01-01T00:00", &hora));
    TEST_ASSERT_EQUAL_INT(0, hora);
}

static void test_mes_de_una_fecha_en_cualquier_formato(void)
{
    TEST_ASSERT_EQUAL_INT(0, obtener_mes_desde_fecha(NULL));
    TEST_ASSERT_EQUAL_INT(0, obtener_mes_desde_fecha(""));
    TEST_ASSERT_EQUAL_INT(11, obtener_mes_desde_fecha("2025-11"));
    TEST_ASSERT_EQUAL_INT(12, obtener_mes_desde_fecha("15/12/2025"));
    TEST_ASSERT_EQUAL_INT(0, obtener_mes_desde_fecha("15/12/202"));
    TEST_ASSERT_EQUAL_INT(0, obtener_mes_desde_fecha("2025-1"));
    TEST_ASSERT_EQUAL_INT(0, obtener_mes_desde_fecha("abcdefghijk"));
}

static void test_franja_del_listado(void)
{
    TEST_ASSERT_EQUAL_STRING(dia_to_text(1), dia_partido_para_listado("sin", 1));
    TEST_ASSERT_EQUAL_STRING(dia_to_text(6), dia_partido_para_listado("sin", 6));
    TEST_ASSERT_EQUAL_STRING("Desconocido", dia_partido_para_listado("sin", 0));
    TEST_ASSERT_EQUAL_STRING("Desconocido", dia_partido_para_listado("sin", 7));
    TEST_ASSERT_EQUAL_STRING("Manana", dia_partido_para_listado("2025-01-01 09:00", 0));
}

static void columnas(void)
{
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_TRUE(preparar_stmt("SELECT 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,"
                                   "3, -1", &stmt));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    imprimir_marcador_global_si_disponible(stmt);
    imprimir_diferencia_gol(stmt);
    sqlite3_finalize(stmt);
}

static void test_sin_marcador_completo_no_se_muestra(void)
{
    mono_guion(columnas, "");
    TEST_ASSERT_FALSE(contiene("Marcador global"));
    /* Sin la columna de diferencia se toma 0. */
    TEST_ASSERT_TRUE(contiene("Diferencia de Gol: 0"));
}

static void diferencia_vacia(void)
{
    char sql[512] = "SELECT NULL";
    for (int i = 1; i < 50; i++)
    {
        strcat_s(sql, sizeof(sql), ",NULL");
    }
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_TRUE(preparar_stmt(sql, &stmt));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    imprimir_diferencia_gol(stmt);
    sqlite3_finalize(stmt);
}

static void test_una_diferencia_sin_dato_vale_cero(void)
{
    mono_guion(diferencia_vacia, "");
    TEST_ASSERT_TRUE(contiene("Diferencia de Gol: 0"));
}

static void test_atajaste_sin_dato_o_cero(void)
{
    sembrar_partido(1);
    static const char *const valores[] = {"NULL", "0"};
    for (size_t i = 0; i < 2; i++)
    {
        char sql[128];
        snprintf(sql, sizeof(sql), "UPDATE partido SET atajaste_todo_el_partido = %s, diferencia_gol = NULL", valores[i]);
        entorno_sql(sql);
        mono_guion(listar_partidos, "0\n");
        TEST_ASSERT_TRUE_MESSAGE(contiene("Atajaste todo el partido: -"), valores[i]);
        TEST_ASSERT_TRUE(contiene("Diferencia de Gol: 0"));
    }
}

/* ---------------------------------------------------------- altas rapidas */

static int g_res;
static int g_tam;

static void alta(void)
{
    g_res = crear_entidad_inline("botin", "Nombre: ", g_tam, "no se creo", "no se guardo", "Botin");
}

static void test_alta_rapida(void)
{
    static const int tamanos[] = {0, 101};
    for (size_t i = 0; i < 2; i++)
    {
        g_tam = tamanos[i];
        mono_guion(alta, "Un botin con un nombre bastante largo\n");
        TEST_ASSERT_EQUAL_INT((int)i + 1, g_res);
    }
    TEST_ASSERT_EQUAL_INT(2, n("SELECT COUNT(*) FROM botin WHERE length(nombre) > 30"));
    g_tam = 100;
    mock_base_fallar_sql("INSERT INTO botin");
    mono_guion(alta, "Rayo\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("no se creo"));
    trabar("INSERT ON botin", "ABORT");
    mono_guion(alta, "Rayo\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_TRUE(contiene("no se guardo"));
    TEST_ASSERT_EQUAL_INT(2, n("SELECT COUNT(*) FROM botin"));
}

static void cancha_obligatoria(void)
{
    g_res = pedir_cancha_o_nueva(0);
}

static void test_sin_poder_cancelar_el_cero_no_es_una_cancha(void)
{
    mono_guion(cancha_obligatoria, "0\n1\n");
    TEST_ASSERT_TRUE(contiene("La cancha no existe"));
    TEST_ASSERT_EQUAL_INT(1, g_res);
}

static void botin(void)
{
    g_res = pedir_botin_o_nueva();
}

static void test_el_botin_predeterminado_solo_si_sirve(void)
{
    entorno_sql("INSERT INTO botin(id, nombre, activa) VALUES(1, 'Uno', 1), (2, 'Dos', 1), (3, 'Roto', 0)");
    g_predeterminado = 2;
    mono_guion(botin, "");
    TEST_ASSERT_EQUAL_INT(2, g_res);
    static const int malos[] = {3, 9};
    for (size_t i = 0; i < 2; i++)
    {
        g_predeterminado = malos[i];
        mono_guion(botin, "1\n");
        TEST_ASSERT_EQUAL_INT(1, g_res);
        TEST_ASSERT_FALSE(contiene("predeterminado"));
    }
}

static void test_con_un_solo_botin_se_elige_solo_si_se_puede_leer(void)
{
    entorno_sql("INSERT INTO botin(id, nombre, activa) VALUES(4, 'Uno', 1)");
    mono_guion(botin, "");
    TEST_ASSERT_EQUAL_INT(4, g_res);
    mock_base_fallar_sql("SELECT id FROM botin");
    mono_guion(botin, "4\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(4, g_res);
    TEST_ASSERT_FALSE(contiene("Auto-seleccionando"));
    /* Contado pero ya no esta al leerlo: se pregunta. */
    mock_base_fallar(4, 0);
    mono_guion(botin, "4\n");
    TEST_ASSERT_EQUAL_INT(4, g_res);
    TEST_ASSERT_FALSE(contiene("Auto-seleccionando"));
}

static void test_crear_un_botin_desde_el_pedido(void)
{
    mono_guion(botin, "-1\n\n-1\nNuevo\n");
    TEST_ASSERT_TRUE(contiene("El nombre no puede estar vacio"));
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("Nuevo", entorno_texto("SELECT nombre FROM botin"));
    entorno_sql("DELETE FROM botin");
    g_falla = "feof";
    g_res = 9;
    mono_guion(botin, "-1\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_INT(0, n("SELECT COUNT(*) FROM botin"));
}

/* -------------------------------------------------------------- detalles */

static char g_buffer[64];
static size_t g_largo;

static void detalle(void)
{
    pedir_detalle_evento(g_tam, 0, g_buffer, g_largo);
}

static void sin_detalle(void)
{
    pedir_detalle_evento(1, 0, NULL, 10);
    pedir_detalle_evento(1, 0, g_buffer, 0);
    pedir_detalle_evento(0, 0, g_buffer, sizeof(g_buffer));
    detalle_tipo_mostrar_cargados("Goles", NULL);
}

static void test_detalle_sin_lugar_para_cargar(void)
{
    strcpy_s(g_buffer, sizeof(g_buffer), "queda");
    mono_guion(sin_detalle, "1\n");
    TEST_ASSERT_EQUAL_STRING("queda", g_buffer);
    TEST_ASSERT_TRUE(contiene("Goles cargados: (ninguno)"));
    TEST_ASSERT_FALSE(contiene("Tipo de gol"));
}

static void test_detalle_hasta_donde_entra(void)
{
    g_tam = 2;
    size_t justo = 2 * strlen(TIPOS_GOL[0]) + 3; /* dos tipos, la coma, el fin y uno de margen */
    g_largo = justo;
    mono_guion(detalle, "1\n1\n");
    TEST_ASSERT_FALSE(contiene("No hay mas espacio"));
    TEST_ASSERT_EQUAL_size_t(2 * strlen(TIPOS_GOL[0]) + 1, strlen(g_buffer));
    g_largo = justo - 1;
    mono_guion(detalle, "1\n1\n\n");
    TEST_ASSERT_TRUE(contiene("No hay mas espacio"));
    TEST_ASSERT_EQUAL_STRING(TIPOS_GOL[0], g_buffer);
}

static char g_texto[40];

static void futbol_sin_cancelar(void)
{
    g_res = solicitar_futbol_partido(g_texto, (int)sizeof(g_texto), 0);
}

static void tipo_rival(void)
{
    solicitar_tipo_rival(g_texto, (int)sizeof(g_texto));
}

static void test_opciones_de_futbol_y_rival(void)
{
    mono_guion(futbol_sin_cancelar, "5\n4\n");
    TEST_ASSERT_FALSE(contiene("5) Cancelar"));
    TEST_ASSERT_TRUE(contiene("Opcion invalida"));
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_EQUAL_STRING("Futbol 11", g_texto);
    mono_guion(tipo_rival, "9\n3\n");
    TEST_ASSERT_TRUE(contiene("Opcion invalida"));
    TEST_ASSERT_EQUAL_STRING("Entrenamiento", g_texto);
    mono_guion(tipo_rival, "4\nBarrio\n");
    TEST_ASSERT_EQUAL_STRING("Barrio", g_texto);
}

/* ------------------------------------------------------------ recopilado */

static DatosPartido g_datos;

static void sin_datos(void)
{
    recopilar_notas_y_ratings_formales(NULL, "x");
    recopilar_notas_y_ratings_formales(&g_datos, NULL);
    g_res = recopilar_datos_partido_base(NULL, 1, 1);
}

static void marcador(void)
{
    recopilar_marcador_partido(&g_datos, 0);
}

static void test_recopilar_sin_destino_o_sin_entrada(void)
{
    g_res = 9;
    mono_guion(sin_datos, "a\nb\n");
    TEST_ASSERT_EQUAL_INT(0, g_res);
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    g_datos.formal.marcador.diferencia_gol = 9;
    g_datos.resultado = 9;
    mono_guion(marcador, "");
    TEST_ASSERT_EQUAL_INT(0, g_datos.resultado);
    TEST_ASSERT_EQUAL_INT(0, g_datos.formal.marcador.diferencia_gol);
}

static char g_fecha[32];

static void pedir_fecha_hora(void)
{
    g_res = solicitar_fecha_hora_partido(g_fecha, sizeof(g_fecha));
}

static void completar(void)
{
    completar_dia_partido(&g_datos, g_fecha, sizeof(g_fecha));
}

static void test_fecha_del_partido(void)
{
    mono_guion(pedir_fecha_hora, " \n");
    TEST_ASSERT_EQUAL_INT(1, g_res);
    TEST_ASSERT_TRUE(contiene("Usando fecha/hora actual"));
    TEST_ASSERT_EQUAL_size_t(16, strlen(g_fecha));
    strcpy_s(g_fecha, sizeof(g_fecha), "nada");
    g_falla = "get_datetime";
    g_datos.dia = 0;
    mono_guion(completar, "");
    TEST_ASSERT_EQUAL_INT(6, g_datos.dia);
    TEST_ASSERT_TRUE(contiene("No se pudo interpretar la hora"));
}

static void insertar(void)
{
    insertar_partido(5, &g_datos, g_fecha);
}

static void test_guardar_temperatura_botin_y_mes(void)
{
    memset(&g_datos, 0, sizeof(g_datos));
    g_datos.cancha_id = 1;
    g_datos.camiseta = 1;
    g_datos.formal.contexto.temperatura_registrada = 1;
    g_datos.formal.contexto.temperatura_c = 18.5;
    strcpy_s(g_fecha, sizeof(g_fecha), "x");
    mono_guion(insertar, "\n");
    TEST_ASSERT_EQUAL_INT(1, n(PARTIDOS " WHERE temperatura_c = 18.5 AND botin_id IS NULL "
                               "AND mes_anio = ''"));
    entorno_sql("DELETE FROM partido");
    strcpy_s(g_fecha, sizeof(g_fecha), "sin fecha");
    mono_guion(insertar, "\n");
    TEST_ASSERT_EQUAL_INT(1, n(PARTIDOS " WHERE mes_anio = ''"));
}

static long long g_id;

static void guardar(void)
{
    g_id = guardar_partido_nuevo(&g_datos, "2025-03-01 10:00");
}

static void test_un_partido_que_no_se_guarda_no_deja_gasto(void)
{
    memset(&g_datos, 0, sizeof(g_datos));
    g_datos.cancha_id = 1;
    g_datos.camiseta = 1;
    g_datos.precio = 100;
    /* La base deshace sola la transaccion. */
    trabar("INSERT ON partido", "ROLLBACK");
    mono_guion(guardar, "\n");
    TEST_ASSERT_EQUAL_INT64(0, g_id);
    TEST_ASSERT_TRUE(contiene("No se pudo guardar el partido."));
    entorno_sql("DROP TRIGGER no");
    /* Sin precio, igual. */
    g_datos.precio = 0;
    trabar("INSERT ON partido", "ROLLBACK");
    mono_guion(guardar, "\n");
    TEST_ASSERT_EQUAL_INT64(0, g_id);
    entorno_sql("DROP TRIGGER no");
    /* Solo falla el INSERT: no hay a que asociar el pago. */
    g_datos.precio = 100;
    trabar("INSERT ON partido", "ABORT");
    mono_guion(guardar, "\n");
    TEST_ASSERT_EQUAL_INT(0, n(GASTOS));
    entorno_sql("DROP TRIGGER no");
    mock_base_fallar_sql("COMMIT;");
    mono_guion(guardar, "\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT64(0, g_id);
    TEST_ASSERT_EQUAL_INT(0, n(PARTIDOS));
    TEST_ASSERT_EQUAL_INT(0, n(GASTOS));
}

static void test_en_modo_simple_no_se_pide_el_clima_al_crear(void)
{
    entorno_sql("INSERT INTO botin(id, nombre, activa) VALUES(1, 'Uno', 1)");
    int modo = settings_get()->mode;
    settings_get()->mode = MODE_SIMPLE;
    mono_guion(crear_partido, "1\n1\n2\n1\n0\n0\n0\n1\n1\n1\n5\n5\n5\nbien\n1\n0\n0\n01/01/2025 10:00\n\n\n\n");
    settings_get()->mode = modo;
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, n(PARTIDOS), mono_salida());
    TEST_ASSERT_FALSE(contiene("segundo plano"));
}

static void encolar(void)
{
    encolar_clima_partido_creado(g_id);
}

static void test_encolar_el_clima_de_un_partido_creado(void)
{
    g_id = 0;
    mono_guion(encolar, "");
    TEST_ASSERT_FALSE(contiene("segundo plano"));
    g_id = 1;
    mock_base_fallar_sql("INSERT INTO partido_clima_pendiente");
    mono_guion(encolar, "");
    TEST_ASSERT_FALSE(contiene("segundo plano"));
}

/* ----------------------------------------------------------------- gasto */

static void test_sincronizar_el_gasto_de_la_cancha(void)
{
    sembrar_partido(1);
    mock_base_fallar_sql("SELECT id FROM financiamiento");
    TEST_ASSERT_EQUAL_INT(0, partido_sincronizar_transaccion(1, 100));
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(1, 0));
    TEST_ASSERT_EQUAL_INT(0, n(GASTOS));
    trabar("INSERT ON financiamiento", "ABORT");
    TEST_ASSERT_EQUAL_INT(0, partido_sincronizar_transaccion(1, 100));
    entorno_sql("DROP TRIGGER no");
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(1, 100));
    TEST_ASSERT_EQUAL_INT(100, n("SELECT monto FROM financiamiento"));
    mock_base_fallar_sql("UPDATE financiamiento SET monto");
    TEST_ASSERT_EQUAL_INT(0, partido_sincronizar_transaccion(1, 200));
    mock_base_fallar_sql(NULL);
    trabar("UPDATE ON financiamiento", "ABORT");
    TEST_ASSERT_EQUAL_INT(0, partido_sincronizar_transaccion(1, 200));
    TEST_ASSERT_EQUAL_INT(100, n("SELECT monto FROM financiamiento"));
    TEST_ASSERT_EQUAL_INT(1, partido_sincronizar_transaccion(1, 0));
    TEST_ASSERT_EQUAL_INT(0, n(GASTOS));
}

static void test_fechas_que_se_pueden_partir(void)
{
    int a;
    int m;
    int d;
    int h;
    int mi;
    TEST_ASSERT_EQUAL_INT(0, parsear_solo_fecha(NULL, &a, &m, &d));
    TEST_ASSERT_EQUAL_INT(0, parsear_solo_fecha("N/A", &a, &m, &d));
    TEST_ASSERT_EQUAL_INT(0, parsear_solo_fecha("2025-03x10", &a, &m, &d));
    TEST_ASSERT_EQUAL_INT(0, parsear_solo_fecha("12/03x2025", &a, &m, &d));
    TEST_ASSERT_EQUAL_INT(0, parsear_solo_fecha("12x03/2025", &a, &m, &d));
    static const char *const sin_hora[] = {"01/02/2025 10:30", "2025-02-01T10:30", "2025-02-01"};
    for (size_t i = 0; i < 3; i++)
    {
        TEST_ASSERT_EQUAL_INT(1, partido_parsear_fecha_hora(sin_hora[i], &a, &m, &d, &h, &mi));
        TEST_ASSERT_EQUAL_INT_MESSAGE(12, h, sin_hora[i]);
        TEST_ASSERT_EQUAL_INT(2, m);
        TEST_ASSERT_EQUAL_INT(1, d);
    }
    TEST_ASSERT_EQUAL_INT(1, partido_parsear_fecha_hora("2025-02-01 10:30", &a, &m, &d, &h, &mi));
    TEST_ASSERT_EQUAL_INT(10, h);
    TEST_ASSERT_EQUAL_INT(30, mi);
    TEST_ASSERT_EQUAL_INT(0, partido_parsear_fecha_hora("2025-02-01", NULL, &m, &d, &h, &mi));
    TEST_ASSERT_EQUAL_INT(0, partido_parsear_fecha_hora("2025-02-01", &a, NULL, &d, &h, &mi));
    TEST_ASSERT_EQUAL_INT(0, partido_parsear_fecha_hora("2025-02-01", &a, &m, NULL, &h, &mi));
    TEST_ASSERT_EQUAL_INT(0, partido_parsear_fecha_hora("2025-02-01", &a, &m, &d, NULL, &mi));
    TEST_ASSERT_EQUAL_INT(0, partido_parsear_fecha_hora("2025-02-01", &a, &m, &d, &h, NULL));
}

/* ---------------------------------------------------------------- borrado */

static void test_el_primer_motivo_de_un_borrado_fallido_se_conserva(void)
{
    g_error_eliminar[0] = '\0';
    TEST_ASSERT_EQUAL_STRING("error desconocido", partido_error_eliminar());
    anotar_error_eliminar("primero");
    anotar_error_eliminar("segundo");
    TEST_ASSERT_EQUAL_STRING("primero", partido_error_eliminar());
}

static void test_monto_de_un_gasto_que_no_se_puede_leer(void)
{
    sembrar_partido(1);
    partido_sincronizar_transaccion(1, 100);
    int id = (int)n("SELECT id FROM financiamiento");
    TEST_ASSERT_EQUAL_INT(100, monto_transaccion_partido(id));
    TEST_ASSERT_EQUAL_INT(0, monto_transaccion_partido(id + 1));
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(0, monto_transaccion_partido(id));
}

static void test_un_borrado_que_falla_conserva_partido_y_gasto(void)
{
    sembrar_partido(1);
    partido_sincronizar_transaccion(1, 100);
    static const char *const fallas[] =
    {
        "SELECT id FROM financiamiento", "SAVEPOINT partido_eliminar_gasto",
        "DELETE FROM financiamiento WHERE id = ?"
    };
    for (size_t i = 0; i < 3; i++)
    {
        mock_base_fallar_sql(fallas[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, partido_eliminar_con_transaccion(1, 1), fallas[i]);
        mock_base_fallar_sql(NULL);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, n(PARTIDOS), fallas[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, n(GASTOS), fallas[i]);
    }
    trabar("DELETE ON financiamiento", "ABORT");
    TEST_ASSERT_EQUAL_INT(0, partido_eliminar_con_transaccion(1, 1));
    TEST_ASSERT_EQUAL_STRING("trabado", partido_error_eliminar());
    TEST_ASSERT_EQUAL_INT(1, n(PARTIDOS));
    entorno_sql("DROP TRIGGER no");
    TEST_ASSERT_EQUAL_INT(1, partido_eliminar_con_transaccion(1, 1));
    TEST_ASSERT_EQUAL_INT(0, n(PARTIDOS));
    TEST_ASSERT_EQUAL_INT(0, n(GASTOS));
}

static void test_contar_y_borrar_por_cancha_con_la_base_ocupada(void)
{
    sembrar_partido(1);
    sembrar_partido(2);
    partido_sincronizar_transaccion(1, 100);
    TEST_ASSERT_EQUAL_INT(1, partido_contar_gastos_por("cancha_id", 1));
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(-1, partido_contar_gastos_por("cancha_id", 1));
    mock_base_fallar(2, 0);
    TEST_ASSERT_EQUAL_INT(-1, partido_contar_gastos_por("cancha_id", 1));
    mock_base_fallar_sql("SELECT id FROM financiamiento");
    TEST_ASSERT_EQUAL_INT(-1, partido_contar_gastos_por("cancha_id", 1));
    mock_base_fallar_sql(NULL);
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(0, partido_eliminar_todos_por("cancha_id", 1, 0));
    mock_base_fallar(2, 0);
    TEST_ASSERT_EQUAL_INT(0, partido_eliminar_todos_por("cancha_id", 1, 0));
    TEST_ASSERT_EQUAL_INT(2, n(PARTIDOS));
}

static void test_siguiente_id_sin_poder_leer(void)
{
    sembrar_partido(5);
    TEST_ASSERT_EQUAL_INT64(6, partido_siguiente_id());
    mock_base_fallar(2, 0);
    TEST_ASSERT_EQUAL_INT64(1, partido_siguiente_id());
    mock_base_fallar(0, 0);
    /* Sin la tabla de secuencia se usa MAX(id). */
    mock_base_fallar_sql("partido_id_secuencia");
    TEST_ASSERT_EQUAL_INT64(6, partido_siguiente_id());
    mock_base_fallar(3, 0);
    TEST_ASSERT_EQUAL_INT64(1, partido_siguiente_id());
}

static void test_racha_reciente_sin_lugar(void)
{
    sembrar_partido(1);
    sembrar_partido(2);
    int r[3] = {9, 9, 9};
    TEST_ASSERT_EQUAL_INT(0, partido_racha_reciente(NULL, 2));
    TEST_ASSERT_EQUAL_INT(0, partido_racha_reciente(r, 0));
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(0, partido_racha_reciente(r, 2));
    TEST_ASSERT_EQUAL_INT(9, r[0]);
    mock_base_fallar(0, 0);
    TEST_ASSERT_EQUAL_INT(1, partido_racha_reciente(r, 1));
    TEST_ASSERT_EQUAL_INT(2, r[0]);
    TEST_ASSERT_EQUAL_INT(9, r[1]);
}

/* ------------------------------------------------------- clima historico */

static void eliminar(void)
{
    eliminar_partido();
}

static void test_un_fallo_sin_mensaje_se_avisa_igual(void)
{
    sembrar_partido(1);
    entorno_sql("CREATE TEMP TRIGGER no BEFORE DELETE ON partido BEGIN SELECT RAISE(ABORT, ''); END");
    mono_guion(eliminar, "0\n1\ns\n\n");
    TEST_ASSERT_TRUE_MESSAGE(contiene("No se pudo eliminar el partido: error desconocido"), mono_salida());
    TEST_ASSERT_EQUAL_INT(1, n(PARTIDOS));
}

static void historicos(void)
{
    obtener_clima_partidos_historicos();
}

#define SIN_CLIMA PARTIDOS " WHERE temperatura_c IS NULL"

static void test_clima_historico(void)
{
    sembrar_partido(1);
    g_hay_clima = 0;
    mono_guion(historicos, "\n");
    TEST_ASSERT_TRUE(contiene("sin conexion a Internet"));
    TEST_ASSERT_TRUE(contiene("0/1 partidos actualizados"));
    TEST_ASSERT_TRUE(contiene("Partidos sin clima (ID): 1"));
    g_hay_clima = 1;
    mock_base_fallar_sql("UPDATE partido SET temperatura_c");
    mono_guion(historicos, "\n");
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_TRUE(contiene("no se pudo guardar"));
    trabar("UPDATE ON partido", "ABORT");
    mono_guion(historicos, "\n");
    TEST_ASSERT_TRUE(contiene("no se pudo guardar: trabado"));
    TEST_ASSERT_EQUAL_INT(1, n(SIN_CLIMA));
    entorno_sql("DROP TRIGGER no");
    mono_guion(historicos, "\n");
    TEST_ASSERT_TRUE(contiene("OK (21.5 C)"));
    TEST_ASSERT_TRUE(contiene("1/1 partidos actualizados"));
    TEST_ASSERT_FALSE(contiene("Partidos sin clima"));
    TEST_ASSERT_EQUAL_INT(1, n(PARTIDOS " WHERE temperatura_c = 21.5 AND weather_code = 3"));
}

static void test_clima_sin_coordenadas(void)
{
    g_consultas = 0;
    TEST_ASSERT_EQUAL_INT(0, procesar_clima_partido_historico(1, 2, "2025-03-01"));
    TEST_ASSERT_EQUAL_INT(0, procesar_clima_partido_historico(1, 99, "2025-03-01"));
    mock_base_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(0, procesar_clima_partido_historico(1, 1, "2025-03-01"));
    TEST_ASSERT_EQUAL_INT(0, g_consultas);
    mock_base_fallar(0, 0);
    /* Sobre el ecuador o sobre Greenwich sigue habiendo coordenadas. */
    entorno_sql("UPDATE cancha SET latitud = 0, longitud = 10 WHERE id = 2;"
                "UPDATE cancha SET longitud = 0 WHERE id = 1");
    procesar_clima_partido_historico(1, 2, "2025-03-01");
    procesar_clima_partido_historico(1, 1, "2025-03-01");
    TEST_ASSERT_EQUAL_INT(2, g_consultas);
}

static void sin_clima(void)
{
    mostrar_ids_partidos_sin_clima();
}

static void test_clima_no_disponible(void)
{
    sembrar_partido(1);
    mock_base_fallar(1, 0);
    mono_guion(sin_clima, "");
    TEST_ASSERT_TRUE(contiene("Error al buscar partidos sin clima"));
    int modo = settings_get()->mode;
    settings_get()->mode = MODE_SIMPLE;
    mono_guion(historicos, "\n");
    settings_get()->mode = modo;
    TEST_ASSERT_TRUE(contiene("no esta disponible en modo SIMPLE"));
    TEST_ASSERT_EQUAL_INT(0, g_consultas);
}

int main(void)
{
    if (!entorno_abrir("interno_partido"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_nombres_de_los_codigos);
    RUN_TEST(test_hora_valida_solo_entre_00_00_y_23_59);
    RUN_TEST(test_mes_de_una_fecha_en_cualquier_formato);
    RUN_TEST(test_franja_del_listado);
    RUN_TEST(test_sin_marcador_completo_no_se_muestra);
    RUN_TEST(test_una_diferencia_sin_dato_vale_cero);
    RUN_TEST(test_atajaste_sin_dato_o_cero);
    RUN_TEST(test_alta_rapida);
    RUN_TEST(test_sin_poder_cancelar_el_cero_no_es_una_cancha);
    RUN_TEST(test_el_botin_predeterminado_solo_si_sirve);
    RUN_TEST(test_con_un_solo_botin_se_elige_solo_si_se_puede_leer);
    RUN_TEST(test_crear_un_botin_desde_el_pedido);
    RUN_TEST(test_detalle_sin_lugar_para_cargar);
    RUN_TEST(test_detalle_hasta_donde_entra);
    RUN_TEST(test_opciones_de_futbol_y_rival);
    RUN_TEST(test_recopilar_sin_destino_o_sin_entrada);
    RUN_TEST(test_fecha_del_partido);
    RUN_TEST(test_guardar_temperatura_botin_y_mes);
    RUN_TEST(test_un_partido_que_no_se_guarda_no_deja_gasto);
    RUN_TEST(test_en_modo_simple_no_se_pide_el_clima_al_crear);
    RUN_TEST(test_encolar_el_clima_de_un_partido_creado);
    RUN_TEST(test_sincronizar_el_gasto_de_la_cancha);
    RUN_TEST(test_fechas_que_se_pueden_partir);
    RUN_TEST(test_el_primer_motivo_de_un_borrado_fallido_se_conserva);
    RUN_TEST(test_monto_de_un_gasto_que_no_se_puede_leer);
    RUN_TEST(test_un_borrado_que_falla_conserva_partido_y_gasto);
    RUN_TEST(test_contar_y_borrar_por_cancha_con_la_base_ocupada);
    RUN_TEST(test_siguiente_id_sin_poder_leer);
    RUN_TEST(test_racha_reciente_sin_lugar);
    RUN_TEST(test_un_fallo_sin_mensaje_se_avisa_igual);
    RUN_TEST(test_clima_historico);
    RUN_TEST(test_clima_sin_coordenadas);
    RUN_TEST(test_clima_no_disponible);
    entorno_cerrar();
    return UNITY_END();
}
