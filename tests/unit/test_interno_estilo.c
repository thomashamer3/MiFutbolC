/* estilo.c por dentro: consola que no responde, mensajes largos y barras en los limites. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_consola.h"
#include "estilo.h"

#include <io.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static intptr_t g_handle_falso;
static const char *g_no_color;

static intptr_t falso__get_osfhandle(int fd)
{
    return FALLA(_get_osfhandle) ? g_handle_falso : _get_osfhandle(fd);
}

static char *falso_getenv(const char *nombre)
{
    if (FALLA(getenv))
    {
        return strcmp(nombre, "NO_COLOR") == 0 ? (char *)g_no_color : NULL; // NOSONAR: getenv devuelve char *
    }
    return getenv(nombre); // NOSONAR: solo lectura
}

static void *falso_malloc(size_t n)
{
    return FALLA(malloc) ? NULL : malloc(n);
}

static int falso_vsnprintf(char *destino, size_t tam, const char *formato, va_list args)
{
    return FALLA(vsnprintf) ? -1 : vsnprintf(destino, tam, formato, args); // NOSONAR: el formato es el de la app
}

#define _get_osfhandle falso__get_osfhandle
#define getenv falso_getenv
#define malloc falso_malloc
#define vsnprintf falso_vsnprintf
#include "../../estilo.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef _get_osfhandle
#undef getenv
#undef malloc
#undef vsnprintf

#define VT ENABLE_VIRTUAL_TERMINAL_PROCESSING

void setUp(void)
{
    g_falla = NULL;
    g_colores = 1;
    g_con_fondo = 0;
    mock_consola_iniciar();
    estilo_test_forzar(-1, -1);
    estilo_fijar_base("0", 0);
    estilo_fijar_acento(ACENTO_CELESTE);
}

void tearDown(void)
{
    char motivo[256] = "";
    g_falla = NULL;
    mock_consola.activa = 0;
    estilo_test_forzar(-1, -1);
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

/* La salida sin los \r que agrega Windows al final de cada renglon. */
static const char *salida_plana(void)
{
    static char plana[512];
    size_t n = 0;
    const char *p = mono_salida();
    while (*p && n < sizeof(plana) - 1)
    {
        if (!(p[0] == '\r' && p[1] == '\n'))
        {
            plana[n++] = *p;
        }
        p++;
    }
    plana[n] = '\0';
    return plana;
}

static void test_sin_salida_estandar_no_hay_consola(void)
{
    HANDLE h = NULL;
    DWORD modo = 99;
    mock_consola.modo = VT;
    g_falla = "_get_osfhandle";
    g_handle_falso = -1;
    TEST_ASSERT_EQUAL_INT(0, modo_consola(&h, &modo));
    g_handle_falso = -2;
    TEST_ASSERT_EQUAL_INT(0, modo_consola(&h, &modo));
    TEST_ASSERT_EQUAL_UINT(99, modo);
    TEST_ASSERT_EQUAL_INT(0, estilo_colores_activos());
}

static void test_al_salir_se_devuelve_la_consola_como_estaba(void)
{
    g_modo_original = 3;
    g_cp_salida_original = 850;
    g_cp_entrada_original = 437;
    mock_consola.modo = VT;
    mono_guion(restaurar_consola, "");
    TEST_ASSERT_EQUAL_STRING("\033[0m", mono_salida());
    TEST_ASSERT_EQUAL_UINT(3, mock_consola.modo);
    TEST_ASSERT_EQUAL_UINT(850, mock_consola.cp_salida);
    TEST_ASSERT_EQUAL_UINT(437, mock_consola.cp_entrada);

    /* Sin ANSI no se escribe el codigo: se veria tal cual. */
    mock_consola.modo = 1;
    mono_guion(restaurar_consola, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    TEST_ASSERT_EQUAL_UINT(3, mock_consola.modo);

    mock_consola.modo = VT;
    mock_consola.cp_salida = CP_UTF8;
    g_falla = "_get_osfhandle";
    g_handle_falso = -1;
    mono_guion(restaurar_consola, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    TEST_ASSERT_EQUAL_UINT(VT, mock_consola.modo);
    TEST_ASSERT_EQUAL_UINT(850, mock_consola.cp_salida);
}

static void test_no_color_vacio_no_apaga_los_colores(void)
{
    mock_consola.modo = VT;
    g_falla = "getenv";
    g_no_color = "";
    TEST_ASSERT_EQUAL_INT(1, estilo_colores_activos());
    g_no_color = "1";
    TEST_ASSERT_EQUAL_INT(0, estilo_colores_activos());
    g_no_color = NULL;
    TEST_ASSERT_EQUAL_INT(1, estilo_colores_activos());
    g_colores = 0;
    TEST_ASSERT_EQUAL_INT(0, estilo_colores_activos());
}

static void test_base_acento_y_estilo_fuera_de_rango(void)
{
    estilo_test_forzar(1, 0);
    estilo_fijar_base(NULL, 0);
    TEST_ASSERT_EQUAL_STRING("\033[0m", estilo_fin());
    estilo_fijar_base("0;37;44", 1);
    TEST_ASSERT_EQUAL_STRING("\033[0;37;44m", estilo_fin());
    estilo_fijar_base("0", 0);

    const int malos[] = {-1, ACENTO_TOTAL};
    for (int i = 0; i < 2; i++)
    {
        estilo_fijar_acento(ACENTO_VERDE);
        TEST_ASSERT_EQUAL_STRING("\033[32m", estilo(ESTILO_ACENTO));
        estilo_fijar_acento(malos[i]);
        TEST_ASSERT_EQUAL_STRING("\033[36m", estilo(ESTILO_ACENTO));
    }
    estilo_fijar_acento(ACENTO_BLANCO);
    TEST_ASSERT_EQUAL_STRING("\033[1;37m", estilo(ESTILO_TITULO));

    TEST_ASSERT_EQUAL_STRING("", estilo((Estilo)-1));
    TEST_ASSERT_EQUAL_STRING("", estilo(ESTILO_TOTAL));
    TEST_ASSERT_EQUAL_STRING("\033[32m", estilo(ESTILO_EXITO));
    estilo_test_forzar(0, 0);
    TEST_ASSERT_EQUAL_STRING("", estilo(ESTILO_EXITO));
}

static void test_columnas_y_puestos(void)
{
    TEST_ASSERT_EQUAL_INT(0, texto_columnas(NULL));
    TEST_ASSERT_EQUAL_INT(0, texto_columnas(""));
    TEST_ASSERT_EQUAL_INT(4, texto_columnas("a\xC3\xB1o!"));
    TEST_ASSERT_EQUAL_INT(ESTILO_NORMAL, estilo_de_puesto(0));
    TEST_ASSERT_EQUAL_INT(ESTILO_ORO, estilo_de_puesto(1));
    TEST_ASSERT_EQUAL_INT(ESTILO_BRONCE, estilo_de_puesto(3));
    TEST_ASSERT_EQUAL_INT(ESTILO_NORMAL, estilo_de_puesto(4));
}

/* ---------------- mensajes ---------------- */

static char g_texto[3000];

static void mensaje(void)
{
    ui_exito("%s", g_texto);
}

static void largo_de(size_t n)
{
    memset(g_texto, 'a', n);
    g_texto[n - 1] = 'Z';
    g_texto[n] = '\0';
}

static void test_un_mensaje_largo_sale_entero(void)
{
    estilo_test_forzar(0, 0);
    const size_t largos[] = {1023, 1024, 2500};
    for (int i = 0; i < 3; i++)
    {
        largo_de(largos[i]);
        mono_guion(mensaje, "");
        TEST_ASSERT_EQUAL_size_t(largos[i], strlen(mono_salida()));
        TEST_ASSERT_EQUAL_CHAR('Z', mono_salida()[largos[i] - 1]);
    }
}

static void test_sin_memoria_un_mensaje_largo_sale_cortado(void)
{
    estilo_test_forzar(0, 0);
    largo_de(2500);
    g_falla = "malloc";
    mono_guion(mensaje, "");
    TEST_ASSERT_EQUAL_size_t(1023, strlen(mono_salida()));
}

static void test_un_formato_que_falla_no_escribe_nada(void)
{
    estilo_test_forzar(0, 0);
    largo_de(10);
    g_falla = "vsnprintf";
    mono_guion(mensaje, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
}

static void test_la_sangria_y_el_final_quedan_fuera_del_color(void)
{
    estilo_test_forzar(1, 0);
    snprintf(g_texto, sizeof(g_texto), "  Hola \n ");
    mono_guion(mensaje, "");
    TEST_ASSERT_EQUAL_STRING("  \033[32m+ Hola\033[0m \n ", salida_plana());
    /* Solo espacios: no hay texto que colorear y nada se repite. */
    snprintf(g_texto, sizeof(g_texto), "  \n");
    mono_guion(mensaje, "");
    TEST_ASSERT_EQUAL_STRING("  \n\033[32m+ \033[0m", salida_plana());
}

/* ---------------- barras y progreso ---------------- */

static void test_la_barra_respeta_el_lugar_y_el_ancho(void)
{
    estilo_test_forzar(0, 0);
    char b[100] = "antes";
    barra_armar(NULL, sizeof(b), 50, 10);
    barra_armar(b, 0, 50, 10);
    TEST_ASSERT_EQUAL_STRING("antes", b);
    barra_armar(b, sizeof(b), 100, 0);
    TEST_ASSERT_EQUAL_STRING("[#]", b);
    barra_armar(b, sizeof(b), 0, -5);
    TEST_ASSERT_EQUAL_STRING("[-]", b);
    barra_armar(b, sizeof(b), 100, 61);
    TEST_ASSERT_EQUAL_size_t(62, strlen(b));
    barra_armar(b, sizeof(b), 100, 59);
    TEST_ASSERT_EQUAL_size_t(61, strlen(b));
}

static int g_paso;
static const char *g_etiqueta;
static long g_total;

static void actualizar(void)
{
    progreso_actualizar(g_etiqueta, 1, g_total);
}

static void paso(void)
{
    progreso_paso(g_etiqueta, g_paso, 2);
}

static void test_el_progreso_se_dibuja_y_se_borra_una_sola_vez(void)
{
    estilo_test_forzar(0, 0);
    g_etiqueta = "Copiando";
    g_total = 2;
    mono_guion(actualizar, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());
    mono_guion(progreso_fin, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());

    estilo_test_forzar(1, 0);
    mono_guion(actualizar, "");
    TEST_ASSERT_EQUAL_STRING("\r\033[2K\033[36m[###############---------------]\033[0m  50% Copiando",
                             mono_salida());
    mono_guion(progreso_fin, "");
    TEST_ASSERT_EQUAL_STRING("\r\033[2K", mono_salida());
    mono_guion(progreso_fin, "");
    TEST_ASSERT_EQUAL_STRING("", mono_salida());

    g_etiqueta = NULL;
    g_total = 0;
    mono_guion(actualizar, "");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "[------------------------------]\033[0m   0% "));
    mono_guion(progreso_fin, "");
}

static void test_un_paso_sin_etiqueta(void)
{
    estilo_test_forzar(0, 0);
    g_etiqueta = NULL;
    g_paso = 2;
    mono_guion(paso, "");
    TEST_ASSERT_EQUAL_STRING("[##########----------] (2/2) \n", salida_plana());
}

int main(void)
{
    if (!entorno_abrir("interno_estilo"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sin_salida_estandar_no_hay_consola);
    RUN_TEST(test_al_salir_se_devuelve_la_consola_como_estaba);
    RUN_TEST(test_no_color_vacio_no_apaga_los_colores);
    RUN_TEST(test_base_acento_y_estilo_fuera_de_rango);
    RUN_TEST(test_columnas_y_puestos);
    RUN_TEST(test_un_mensaje_largo_sale_entero);
    RUN_TEST(test_sin_memoria_un_mensaje_largo_sale_cortado);
    RUN_TEST(test_un_formato_que_falla_no_escribe_nada);
    RUN_TEST(test_la_sangria_y_el_final_quedan_fuera_del_color);
    RUN_TEST(test_la_barra_respeta_el_lugar_y_el_ancho);
    RUN_TEST(test_el_progreso_se_dibuja_y_se_borra_una_sola_vez);
    RUN_TEST(test_un_paso_sin_etiqueta);
    entorno_cerrar();
    return UNITY_END();
}
