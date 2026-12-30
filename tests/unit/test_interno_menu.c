/*
 * menu.c por dentro: arranque, copia de inicio, nombre de usuario y un paso de menu.
 *
 * El modulo se incluye sin UNIT_TEST, como se compila la app; sus funciones publicas
 * cambian de nombre para que la version de los tests siga estando en la biblioteca.
 */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"
#include "db.h"
#include "lang.h"
#include "menu.h"
#include "settings.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Lo que se le pide al resto de la app, anotado en orden. */
static char g_pasos[256];
static const char *g_activo;
static const char *g_nombre;
static int g_copia_partidos;
static DbRestaurarResultado g_restauracion;

static void anotar(const char *paso)
{
    size_t n = strlen(g_pasos);
    snprintf(g_pasos + n, sizeof(g_pasos) - n, "%s|", paso);
}

static int falso_db_init(void)
{
    anotar("base");
    return !FALLA(db_init);
}

static int falso_copia(char *ruta, size_t tam, int *partidos)
{
    if (!g_copia_partidos)
    {
        return 0;
    }
    snprintf(ruta, tam, "copia.db");
    *partidos = g_copia_partidos;
    return 1;
}

static DbRestaurarResultado falso_restaurar(const char *ruta, char *detalle, size_t tam)
{
    anotar(ruta);
    snprintf(detalle, tam, "disco lleno");
    return g_restauracion;
}

static const char *falso_usuario_activo(void)
{
    return g_activo;
}

static void falso_fijar_nombre(const char *nombre)
{
    anotar("fijar");
    g_nombre = nombre;
}

static char *falso_nombre(void)
{
    return g_nombre ? strdup(g_nombre) : NULL;
}

static int falso_lang_init(void)
{
    anotar("idioma");
    return 1;
}

static void falso_settings_init(void)
{
    anotar("ajustes");
}

static void falso_estilo_iniciar(void)
{
    anotar("estilo");
}

#define db_init falso_db_init
#define db_backup_inicio_para_restaurar falso_copia
#define db_restaurar_desde_archivo falso_restaurar
#define db_get_active_user falso_usuario_activo
#define set_user_name falso_fijar_nombre
#define get_user_name falso_nombre
#define lang_init falso_lang_init
#define settings_init falso_settings_init
#define estilo_iniciar falso_estilo_iniciar

#define ejecutar_menu interno_ejecutar_menu
#define initialize_application interno_initialize_application
#define handle_user_name interno_handle_user_name
#define create_filtered_menu interno_create_filtered_menu
#define run_menu interno_run_menu
#undef UNIT_TEST // NOSONAR: compila la version de la app, sin los ganchos de prueba
#include "../../menu.c"
#define UNIT_TEST
#undef ejecutar_menu

/* Desde aca ejecutar_menu es la version de la biblioteca, la que usan los demas tests. */

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

void setUp(void)
{
    g_falla = NULL;
    g_pasos[0] = '\0';
    g_activo = "";
    g_nombre = NULL;
    g_copia_partidos = 0;
    g_restauracion = DB_RESTAURAR_OK;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_memoria_fallar(0, 0);
    mock_sistema.bloquear = 0;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void arrancar(void)
{
    interno_initialize_application();
}

static void test_arranque_en_orden(void)
{
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(arrancar, ""));
    TEST_ASSERT_EQUAL_STRING("estilo|base|idioma|ajustes|", g_pasos);
    g_pasos[0] = '\0';
    g_activo = "ana";
    mono_guion(arrancar, "");
    TEST_ASSERT_EQUAL_STRING("estilo|base|fijar|idioma|ajustes|", g_pasos);
    TEST_ASSERT_EQUAL_STRING("ana", g_nombre);
}

static void test_sin_base_no_se_arranca(void)
{
    g_falla = "db_init";
    TEST_ASSERT_EQUAL_INT(MONO_SALIO, mono_guion(arrancar, ""));
    TEST_ASSERT_TRUE(contiene("Error inicializando base de datos"));
    TEST_ASSERT_EQUAL_STRING("estilo|base|", g_pasos);
    TEST_ASSERT_TRUE(entorno_reabrir());
}

static void test_la_copia_de_inicio_se_restaura_solo_si_se_acepta(void)
{
    g_copia_partidos = 7;
    static const char *const no[] = {"", "n\n", "\n"};
    for (int i = 0; i < 3; i++)
    {
        mono_guion(ofrecer_restaurar_backup_inicio, no[i]);
        TEST_ASSERT_TRUE(contiene("con 7 partidos en:") && contiene("copia.db"));
        TEST_ASSERT_TRUE(contiene("No se restauro la copia."));
    }
    TEST_ASSERT_EQUAL_STRING("", g_pasos);

    mono_guion(ofrecer_restaurar_backup_inicio, "s\n");
    TEST_ASSERT_EQUAL_STRING("copia.db|", g_pasos);
    TEST_ASSERT_TRUE(contiene("Copia restaurada correctamente."));

    g_restauracion = (DbRestaurarResultado)(DB_RESTAURAR_OK + 1);
    mono_guion(ofrecer_restaurar_backup_inicio, "S\n");
    TEST_ASSERT_TRUE(contiene("No se pudo restaurar la copia"));
    TEST_ASSERT_TRUE(contiene("disco lleno"));
    TEST_ASSERT_FALSE(contiene("restaurada correctamente"));
}

static void saludar(void)
{
    interno_handle_user_name();
}

static void test_saludo_segun_el_usuario(void)
{
    mono_guion(saludar, "\n");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    TEST_ASSERT_EQUAL_STRING("", g_pasos);

    g_activo = "beto";
    mono_guion(saludar, "\n");
    TEST_ASSERT_EQUAL_STRING("fijar|", g_pasos);
    TEST_ASSERT_TRUE(contiene(", beto"));

    g_pasos[0] = '\0';
    g_nombre = "ana";
    mono_guion(saludar, "\n");
    TEST_ASSERT_EQUAL_STRING("", g_pasos);
    TEST_ASSERT_TRUE(contiene(", ana"));
}

static void armar(void)
{
    int n = 0;
    free(interno_create_filtered_menu(&n));
}

static void test_sin_memoria_para_el_menu_se_sale_avisando(void)
{
    mock_memoria_fallar(1, 0);
    TEST_ASSERT_EQUAL_INT(MONO_SALIO, mono_guion(armar, ""));
    TEST_ASSERT_TRUE(contiene("Error de memoria"));
    TEST_ASSERT_TRUE(entorno_reabrir());
}

static void test_un_titulo_o_una_opcion_sin_texto(void)
{
    char log[512];
    MenuItem sin_texto = {3, NULL, NULL};
    TEST_ASSERT_EQUAL_STRING("(sin titulo)", menu_safe_title(NULL));
    TEST_ASSERT_EQUAL_STRING("x", menu_safe_title("x"));
    TEST_ASSERT_EQUAL_INT(0, ejecutar_accion_menu(NULL, &sin_texto, log, sizeof(log)));
    TEST_ASSERT_EQUAL_STRING("Salida del menu: (sin titulo)", log);
}

static int g_sigue;

static void un_paso(void)
{
    g_sigue = menu_paso(NULL, NULL, 0);
}

static void test_un_menu_sin_titulo_no_es_el_principal(void)
{
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'C')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'R')");
    entorno_sql("INSERT INTO partido (cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "resultado) VALUES (1, '2024-01-01 10:00', 0, 0, 1, 1)");
    mono_guion(un_paso, "9\n");
    TEST_ASSERT_EQUAL_INT(1, g_sigue);
    TEST_ASSERT_FALSE(contiene(get_text("menu_racha")));
}

static void racha(void)
{
    imprimir_racha();
}

static void test_la_racha_va_de_la_mas_vieja_a_la_mas_nueva(void)
{
    mono_guion(racha, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    entorno_sql("INSERT INTO cancha (id, nombre) VALUES (1, 'C')");
    entorno_sql("INSERT INTO camiseta (id, nombre) VALUES (1, 'R')");
    entorno_sql("INSERT INTO partido (cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "resultado) VALUES (1, '2024-01-01 10:00', 0, 0, 1, 1), "
                "(1, '2024-02-01 10:00', 0, 0, 1, 3)");
    mono_guion(racha, "");
    char esperada[64];
    snprintf(esperada, sizeof(esperada), "%c", resultado_to_text(1)[0]);
    const char *vieja = strstr(strchr(mono_salida(), ':'), esperada);
    snprintf(esperada, sizeof(esperada), "%c", resultado_to_text(3)[0]);
    const char *nueva = strstr(strchr(mono_salida(), ':'), esperada);
    TEST_ASSERT_NOT_NULL(vieja);
    TEST_ASSERT_NOT_NULL(nueva);
    TEST_ASSERT_TRUE(vieja < nueva);
}

static int g_veces;

static void contar(void)
{
    g_veces++;
}

static void menu_propio(void)
{
    static const MenuItem items[] = {{1, "Contar", &contar}, {0, "Volver", NULL}};
    interno_ejecutar_menu("PRUEBA", items, 2);
}

static void test_un_menu_se_repite_hasta_volver(void)
{
    g_veces = 0;
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(menu_propio, "1\n1\n0\n"));
    TEST_ASSERT_EQUAL_INT(2, g_veces);
}

static void principal(void)
{
    MenuItem *items = malloc(2 * sizeof(MenuItem));
    items[0] = (MenuItem){1, "Contar", &contar};
    items[1] = (MenuItem){0, "Volver", NULL};
    interno_run_menu(items, 2);
}

static void test_el_menu_principal_se_rearma_despues_de_cada_accion(void)
{
    g_veces = 0;
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(principal, "1\n0\n"));
    TEST_ASSERT_EQUAL_INT(1, g_veces);
    /* La segunda vuelta ya muestra el menu armado segun el modo, no el recibido. */
    TEST_ASSERT_TRUE(contiene(get_menu_partidos()));
}

static void test_la_captura_de_un_menu_sin_opciones_queda_vacia(void)
{
    MenuItem item = {1, "uno", NULL};
    MenuTestCapture c = {NULL, -1, {9, "viejo", NULL}};
    menu_test_set_capture(&c);
    ejecutar_menu("t", NULL, 2);
    TEST_ASSERT_NULL(c.last_item.texto);
    TEST_ASSERT_EQUAL_INT(0, c.last_item.opcion);
    c.last_item.opcion = 9;
    ejecutar_menu("t", &item, 0);
    menu_test_set_capture(NULL);
    TEST_ASSERT_EQUAL_INT(0, c.last_item.opcion);
    TEST_ASSERT_EQUAL_INT(0, c.cantidad);
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_menu"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_arranque_en_orden);
    RUN_TEST(test_sin_base_no_se_arranca);
    RUN_TEST(test_la_copia_de_inicio_se_restaura_solo_si_se_acepta);
    RUN_TEST(test_saludo_segun_el_usuario);
    RUN_TEST(test_sin_memoria_para_el_menu_se_sale_avisando);
    RUN_TEST(test_un_titulo_o_una_opcion_sin_texto);
    RUN_TEST(test_un_menu_sin_titulo_no_es_el_principal);
    RUN_TEST(test_la_racha_va_de_la_mas_vieja_a_la_mas_nueva);
    RUN_TEST(test_un_menu_se_repite_hasta_volver);
    RUN_TEST(test_el_menu_principal_se_rearma_despues_de_cada_accion);
    RUN_TEST(test_la_captura_de_un_menu_sin_opciones_queda_vacia);
    entorno_cerrar();
    return UNITY_END();
}
