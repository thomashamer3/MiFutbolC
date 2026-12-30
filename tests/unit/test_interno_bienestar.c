/* bienestar.c por dentro: cancelaciones, datos nulos, consultas que no se preparan y limites. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "helpers/mono.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"

#include "db.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *falso_get_images_dir(void)
{
    return FALLA(get_images_dir) ? NULL : get_images_dir();
}

/* 0: el reloj responde; 1: falla; 2: da una fecha que no entra en el texto del mes. */
static int g_reloj;

static errno_t falso_localtime_s(struct tm *t, const time_t *cuando)
{
    int modo = g_reloj;
    g_reloj = 0;
    if (modo == 1)
    {
        return 1;
    }
    errno_t rc = localtime_s(t, cuando);
    if (modo == 2)
    {
        t->tm_year = 2000000000;
        t->tm_mon = 2000000000;
    }
    return rc;
}

#define get_images_dir falso_get_images_dir
#define localtime_s falso_localtime_s
#include "../../bienestar.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef get_images_dir
#undef localtime_s

static char g_texto[64];

static int contiene(const char *parte)
{
    return strstr(mono_salida(), parte) != NULL;
}

/* La salida en modo texto puede terminar en "\r\n": busca una linea que termine en @p fin. */
static int termina_linea(const char *fin)
{
    for (const char *p = strstr(mono_salida(), fin); p; p = strstr(p + 1, fin))
    {
        char c = p[strlen(fin)];
        if (c == '\r' || c == '\n')
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    g_falla = NULL;
    g_reloj = 0;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    entorno_fijar_descriptores();
    mock_sistema.bloquear = 1;
    mock_sistema.abiertos = 0;
    mock_sistema.abrir_ok = 0;
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    mock_base_fallar_sql(NULL);
    mock_sistema.dialogo = NULL;
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static const char *archivo_en_sandbox(const char *nombre)
{
    static char ruta[1100];
    snprintf(ruta, sizeof(ruta), "%s\\%s", mock_sandbox(), nombre);
    entorno_escribir(ruta, "dato", 4);
    return ruta;
}

/* ------------------------------------------------------------ imagen del menu */

static void test_solo_se_abre_un_archivo_que_existe_y_es_seguro(void)
{
    mock_sistema.abrir_ok = 1;
    TEST_ASSERT_EQUAL_INT(0, menuimg_abrir_imagen_en_sistema(NULL));
    TEST_ASSERT_EQUAL_INT(0, menuimg_abrir_imagen_en_sistema(""));
    TEST_ASSERT_EQUAL_INT(0, menuimg_abrir_imagen_en_sistema("no_existe.png"));
    TEST_ASSERT_EQUAL_INT(0, menuimg_abrir_imagen_en_sistema("a&b.png"));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
    TEST_ASSERT_EQUAL_INT(1, menuimg_abrir_imagen_en_sistema(archivo_en_sandbox("foto.png")));
    TEST_ASSERT_EQUAL_INT(1, mock_sistema.abiertos);
}

static void test_la_ruta_del_menu_no_se_entrega_vacia_ni_cortada(void)
{
    char ruta[40] = "antes";
    TEST_ASSERT_EQUAL_INT(0, menuimg_obtener_ruta_menu("salud", NULL, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, menuimg_obtener_ruta_menu("salud", ruta, 0));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
    TEST_ASSERT_EQUAL_INT(0, menuimg_construir_ruta_absoluta("salud", NULL, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, menuimg_construir_ruta_absoluta("salud", ruta, 0));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
    entorno_sql("INSERT INTO bienestar_menu_imagen VALUES('vacia', ''), ('nula', NULL), "
                "('larga', 'imagenes/abcdefghij.png')");
    TEST_ASSERT_EQUAL_INT(0, menuimg_obtener_ruta_menu("vacia", ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_INT(0, menuimg_obtener_ruta_menu("nula", ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("antes", ruta);
    TEST_ASSERT_EQUAL_INT(0, menuimg_obtener_ruta_menu("larga", ruta, 5));
    TEST_ASSERT_EQUAL_INT(1, menuimg_obtener_ruta_menu("larga", ruta, sizeof(ruta)));
    TEST_ASSERT_EQUAL_STRING("imagenes/abcdefghij.png", ruta);
}

/* -------------------------------------------------------------- utiles puros */

static void test_los_valores_se_recortan_al_rango(void)
{
    TEST_ASSERT_EQUAL_DOUBLE(1.0, clamp_double(0.5, 1.0, 2.0));
    TEST_ASSERT_EQUAL_DOUBLE(2.0, clamp_double(2.5, 1.0, 2.0));
    TEST_ASSERT_EQUAL_DOUBLE(1.5, clamp_double(1.5, 1.0, 2.0));
    TEST_ASSERT_EQUAL_INT(70, clamp_int(69, 70, 100));
    TEST_ASSERT_EQUAL_INT(100, clamp_int(101, 70, 100));
    TEST_ASSERT_EQUAL_INT(85, clamp_int(85, 70, 100));
}

static void test_una_consulta_sin_valor_da_cero(void)
{
    int n = 9;
    TEST_ASSERT_EQUAL_INT(1, obtener_int("SELECT NULL", &n));
    TEST_ASSERT_EQUAL_INT(0, n);
    n = 9;
    TEST_ASSERT_EQUAL_INT(1, obtener_int("SELECT 1 WHERE 0", &n));
    TEST_ASSERT_EQUAL_INT(0, n);
    TEST_ASSERT_EQUAL_INT(1, obtener_int("SELECT 7", &n));
    TEST_ASSERT_EQUAL_INT(7, n);
}

static void test_agregar_texto_no_desborda(void)
{
    char b[8] = "";
    size_t usado = 0;
    append_text(NULL, sizeof(b), &usado, "x");
    append_text(b, sizeof(b), NULL, "x");
    append_text(b, sizeof(b), &usado, NULL);
    append_text(b, sizeof(b), &usado, "");
    TEST_ASSERT_EQUAL_size_t(0, usado);
    TEST_ASSERT_EQUAL_STRING("", b);
    append_text(b, sizeof(b), &usado, "abc");
    TEST_ASSERT_EQUAL_size_t(3, usado);
    append_text(b, sizeof(b), &usado, "defg");
    TEST_ASSERT_EQUAL_size_t(7, usado);
    TEST_ASSERT_EQUAL_STRING("abcdefg", b);
    append_text(b, sizeof(b), &usado, "h");
    TEST_ASSERT_EQUAL_STRING("abcdefg", b);
    usado = 0;
    append_text(b, sizeof(b), &usado, "12345678");
    TEST_ASSERT_EQUAL_size_t(7, usado);
    TEST_ASSERT_EQUAL_STRING("1234567", b);
    usado = sizeof(b);
    append_text(b, sizeof(b), &usado, "z");
    TEST_ASSERT_EQUAL_size_t(sizeof(b), usado);
    TEST_ASSERT_EQUAL_STRING("1234567", b);
}

static void test_los_nombres_de_tipos(void)
{
    static const char *const entreno[] = {"Otro", "Fuerza", "Resistencia", "Tecnica",
                                          "Recuperacion", "Otro"
                                         };
    static const char *const comida[] = {"Otro", "Desayuno", "Almuerzo", "Cena", "Snack", "Otro"};
    static const char *const calidad[] = {"Desconocida", "Mala", "Regular", "Buena", "Desconocida"};
    static const char *const agua[] = {"Desconocida", "Baja", "Media", "Alta", "Desconocida"};
    for (int i = 0; i < 6; i++)
    {
        TEST_ASSERT_EQUAL_STRING(entreno[i], tipo_entrenamiento_texto(i));
        TEST_ASSERT_EQUAL_STRING(comida[i], tipo_comida_texto(i));
    }
    for (int i = 0; i < 5; i++)
    {
        TEST_ASSERT_EQUAL_STRING(calidad[i], calidad_comida_texto(i));
        TEST_ASSERT_EQUAL_STRING(agua[i], hidratacion_texto(i));
    }
}

static void test_extensiones_de_estudios(void)
{
    static const char *const imagenes[] = {"jpg", "JPEG", "png", "bmp", "webp"};
    static const char *const documentos[] = {"pdf", "docx", "doc", "TXT", "xlsx", "csv"};
    for (int i = 0; i < 5; i++)
    {
        TEST_ASSERT_TRUE(estudio_arch_es_imagen(imagenes[i]));
        TEST_ASSERT_TRUE(estudio_arch_extension_soportada(imagenes[i]));
    }
    for (int i = 0; i < 6; i++)
    {
        TEST_ASSERT_FALSE(estudio_arch_es_imagen(documentos[i]));
        TEST_ASSERT_TRUE(estudio_arch_extension_soportada(documentos[i]));
    }
    TEST_ASSERT_FALSE(estudio_arch_es_imagen(NULL));
    TEST_ASSERT_FALSE(estudio_arch_extension_soportada(NULL));
    TEST_ASSERT_FALSE(estudio_arch_extension_soportada("exe"));
    TEST_ASSERT_FALSE(estudio_arch_extension_soportada(""));
}

/* ------------------------------------------------------ consultas que fallan */

static void campo_fecha(void)
{
    actualizar_campo_fecha("bienestar_habito", 1, "F: ", "ok", "mal");
}

static void campo_entero(void)
{
    UpdateMensajes m = {"ok", "mal"};
    actualizar_campo_entero("bienestar_habito", 1, "nervios", "N: ", 0, 10, &m);
}

static void campo_texto_enorme(void)
{
    actualizar_campo_texto("bienestar_habito", 1, "notas", "T: ", 100000, "ok", "mal");
}

static void habito_todo(void)
{
    actualizar_habito_todo(1);
}

static void sesion_todo(void)
{
    actualizar_sesion_mental_todo(1);
}

static void sesion_momento(void)
{
    actualizar_sesion_mental_momento(1);
}

static void sesion_partido(void)
{
    actualizar_sesion_mental_partido(1);
}

#define HABITO "01/03/2026\n1\n5\n0\nbien\n3\n4\n5\nnota\n"
#define SESION "01/03/2026\n1\n3\n5\n5\n5\n5\n5\nm\np\nt\n"

static void datos_base(void)
{
    entorno_sql("INSERT INTO bienestar_habito(id, fecha, nervios, notas) "
                "VALUES(1, '2026-01-01', 9, 'vieja');"
                "INSERT INTO bienestar_sesion_mental(id, fecha, tipo, momento, confianza) "
                "VALUES(1, '2026-01-01', 'Charla', 'N/A', 2);"
                "INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "rendimiento_general) VALUES(3, 1, '2026-03-01 10:00', 0, 0, 1, 7)");
}

static void test_si_no_se_prepara_la_actualizacion_no_cambia_nada(void)
{
    static void (*const acciones[])(void) = {campo_fecha, campo_entero, campo_texto_enorme,
                                             habito_todo, sesion_todo, sesion_partido,
                                             sesion_momento
                                            };
    static const char *const entradas[] = {"01/03/2026\n\n", "1\n\n", "nueva\n\n", HABITO "\n",
                                           SESION "\n", "0\n\n",
                                           "3\n\n"
                                          };
    datos_base();
    mock_base_fallar_sql("UPDATE bienestar_");
    for (size_t i = 0; i < sizeof(acciones) / sizeof(acciones[0]); i++)
    {
        mono_guion(acciones[i], entradas[i]);
        TEST_ASSERT_TRUE_MESSAGE(contiene("Error preparando actualizacion."), entradas[i]);
        TEST_ASSERT_FALSE(contiene("ok\n"));
    }
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_STRING("2026-01-01|9|vieja",
                             entorno_texto("SELECT fecha || '|' || nervios || '|' || notas "
                                           "FROM bienestar_habito"));
    TEST_ASSERT_EQUAL_INT(2, entorno_entero("SELECT confianza FROM bienestar_sesion_mental"));
}

static void test_un_texto_mas_largo_que_el_campo_se_limita_al_buffer(void)
{
    datos_base();
    mono_guion(campo_texto_enorme, "nueva\n\n");
    TEST_ASSERT_EQUAL_STRING("nueva", entorno_texto("SELECT notas FROM bienestar_habito"));
}

static void test_sin_preparar_no_se_crea_el_objetivo(void)
{
    mock_base_fallar_sql("INSERT INTO bienestar_objetivo");
    mono_guion(crear_objetivo, "Meta\n01/01/2026\n02/01/2026\n1\nn\n\n");
    TEST_ASSERT_TRUE(contiene("Error preparando insercion."));
    mock_base_fallar_sql(NULL);
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM bienestar_objetivo"));
}

/* ----------------------------------------------------------------- habitos */

static void aspecto_habito(void)
{
    actualizar_habito_aspecto(1);
}

static void test_cada_aspecto_del_habito_cambia_su_columna(void)
{
    static const char *const entradas[] = {"6\n2\n\n", "7\n3\n\n", "8\n4\n\n"};
    static const char *const consultas[] = {"SELECT nervios FROM bienestar_habito",
                                            "SELECT confianza FROM bienestar_habito",
                                            "SELECT motivacion FROM bienestar_habito"
                                           };
    datos_base();
    for (int i = 0; i < 3; i++)
    {
        mono_guion(aspecto_habito, entradas[i]);
        TEST_ASSERT_TRUE(contiene("Habito actualizado."));
        TEST_ASSERT_EQUAL_INT(i + 2, entorno_entero(consultas[i]));
    }
    TEST_ASSERT_EQUAL_STRING("vieja", entorno_texto("SELECT notas FROM bienestar_habito"));
}

static void test_cancelar_con_cero_no_toca_nada(void)
{
    static void (*const acciones[])(void) = {modificar_habito, eliminar_habito,
                                             ver_detalle_sesion_mental, modificar_sesion_mental,
                                             eliminar_sesion_mental, marcar_entrenamiento_omitido,
                                             asociar_ejercicio, adjuntar_archivo_control,
                                             ver_archivos_control, eliminar_archivo_control
                                            };
    datos_base();
    for (size_t i = 0; i < sizeof(acciones) / sizeof(acciones[0]); i++)
    {
        TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(acciones[i], "0\n"));
        TEST_ASSERT_FALSE(contiene("no existe"));
        TEST_ASSERT_FALSE(contiene("no encontrad"));
        TEST_ASSERT_FALSE(contiene("Confirmar"));
        TEST_ASSERT_FALSE(contiene("No se encontro"));
        TEST_ASSERT_FALSE(contiene("Ejercicios:"));
        TEST_ASSERT_FALSE(contiene("No hay archivos"));
        TEST_ASSERT_FALSE(contiene("Presione ENTER"));
    }
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM bienestar_habito"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM bienestar_sesion_mental"));
}

static void test_un_animo_nulo_se_lista_vacio(void)
{
    entorno_sql("INSERT INTO bienestar_habito(id, fecha, estado_animico) "
                "VALUES(1, '2026-01-02', NULL)");
    mono_guion(listar_habitos, "\n");
    TEST_ASSERT_TRUE(contiene("02/01/2026"));
    TEST_ASSERT_FALSE(contiene("(null)"));
}

/* ----------------------------------------------------------- sesion mental */

static void detalle(void)
{
    ver_detalle_sesion_mental();
}

static void test_detalle_sin_partido_ni_textos(void)
{
    entorno_sql("INSERT INTO bienestar_sesion_mental(id, fecha, tipo, momento, miedos, "
                "pensamientos_clave, texto_libre) "
                "VALUES(1, '2026-01-02', 'Charla', 'N/A', NULL, NULL, NULL)");
    mono_guion(detalle, "1\n\n");
    TEST_ASSERT_TRUE(contiene("Partido: N/A"));
    TEST_ASSERT_FALSE(contiene("Partido ID"));
    TEST_ASSERT_TRUE(contiene("Miedos: "));
    TEST_ASSERT_TRUE(contiene("Texto libre: "));
    TEST_ASSERT_FALSE(contiene("(null)"));
}

static void aspecto_sesion(void)
{
    actualizar_sesion_mental_aspecto(1);
}

static const char *sesion(const char *columna)
{
    char sql[100];
    snprintf(sql, sizeof(sql), "SELECT IFNULL(%s, 'nulo') FROM bienestar_sesion_mental", columna);
    return entorno_texto(sql);
}

static void test_cada_aspecto_de_la_sesion_cambia_su_columna(void)
{
    static const struct
    {
        const char *entrada;
        const char *columna;
        const char *valor;
    } casos[] =
    {
        {"1\n05/04/2026\n\n", "fecha", "2026-04-05"},
        {"2\n2\n\n", "tipo", "Visualizacion"},
        {"3\n1\n3\n\n", "momento", "Antes"},
        {"3\n3\n\n", "partido_id", "nulo"},
        {"4\n3\n\n", "partido_id", "3"},
        {"4\n0\n\n", "partido_id", "nulo"},
        {"3\n2\n0\n\n", "momento", "Despues"},
        {"5\n1\n\n", "confianza", "1"},
        {"6\n3\n\n", "estres", "3"},
        {"7\n4\n\n", "motivacion", "4"},
        {"8\n6\n\n", "presion", "6"},
        {"9\n7\n\n", "concentracion", "7"},
        {"10\nperder\n\n", "miedos", "perder"},
        {"11\ncalma\n\n", "pensamientos_clave", "calma"},
        {"12\nlibre\n\n", "texto_libre", "libre"}
    };
    datos_base();
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++)
    {
        mono_guion(aspecto_sesion, casos[i].entrada);
        TEST_ASSERT_TRUE_MESSAGE(contiene("Sesion mental actualizada."), casos[i].columna);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(casos[i].valor, sesion(casos[i].columna), casos[i].entrada);
    }
}

static void test_momento_con_partido_lo_guarda(void)
{
    datos_base();
    mono_guion(aspecto_sesion, "3\n2\n3\n\n");
    TEST_ASSERT_EQUAL_STRING("3", sesion("partido_id"));
    TEST_ASSERT_EQUAL_STRING("Despues", sesion("momento"));
}

static void test_tendencia_con_confianza_alta(void)
{
    entorno_sql("INSERT INTO partido(id, cancha_id, fecha_hora, goles, asistencias, camiseta_id, "
                "rendimiento_general) VALUES(1, 1, '2026-01-01 10:00', 0, 0, 1, 9),"
                "(2, 1, '2026-01-02 10:00', 0, 0, 1, 4);"
                "INSERT INTO bienestar_sesion_mental(fecha, tipo, confianza) "
                "VALUES('2026-01-01', 'Charla', 8), ('2026-01-02', 'Charla', 4)");
    mono_guion(tendencias_mentales, "\n");
    TEST_ASSERT_TRUE(contiene("confianza alta (>=8): 9.00"));
    TEST_ASSERT_TRUE(contiene("confianza baja (<=4): 4.00"));
    TEST_ASSERT_TRUE(contiene("Jugas mejor cuando la confianza esta alta."));
}

/* --------------------------------------------------------------------- mes */

static void test_mes_y_anio(void)
{
    char mes[16] = "antes";
    static const char *const malos[] = {NULL, "", "1/2026", "03/20266", "a3/2026", "0a/2026",
                                        "03-2026", "03/a026", "03/2a26", "03/20a6", "03/202a",
                                        "00/2026", "13/2026"
                                       };
    for (size_t i = 0; i < sizeof(malos) / sizeof(malos[0]); i++)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, parse_mes_anio(malos[i], mes, sizeof(mes)),
                                      malos[i] ? malos[i] : "NULL");
    }
    TEST_ASSERT_EQUAL_STRING("antes", mes);
    TEST_ASSERT_EQUAL_INT(1, parse_mes_anio("01/2026", mes, sizeof(mes)));
    TEST_ASSERT_EQUAL_STRING("2026-01", mes);
    TEST_ASSERT_EQUAL_INT(1, parse_mes_anio("12/1999", mes, sizeof(mes)));
    TEST_ASSERT_EQUAL_STRING("1999-12", mes);
}

static void pedir_mes(void)
{
    pedir_mes_anio(g_texto, 16);
}

static void test_enter_toma_el_mes_actual(void)
{
    char hoy[16];
    time_t ahora = time(NULL);
    struct tm t;
    localtime_s(&t, &ahora);
    strftime(hoy, sizeof(hoy), "%Y-%m", &t);
    snprintf(g_texto, sizeof(g_texto), "%s", "antes");
    mono_guion(pedir_mes, "\n");
    TEST_ASSERT_EQUAL_STRING(hoy, g_texto);
}

/* Sin fecha que dar, vuelve a preguntar en vez de inventar un mes. */
static void test_sin_reloj_vuelve_a_preguntar(void)
{
    for (int modo = 1; modo <= 2; modo++)
    {
        g_reloj = modo;
        snprintf(g_texto, sizeof(g_texto), "%s", "antes");
        mono_guion(pedir_mes, "\n07/2025\n");
        TEST_ASSERT_EQUAL_STRING("2025-07", g_texto);
    }
}

/* ------------------------------------------------------------ alimentacion */

static void test_comida_sin_descripcion_y_dia_sin_peso(void)
{
    entorno_sql("INSERT INTO bienestar_comida(fecha, tipo, calidad, descripcion) "
                "VALUES('2026-01-02', 'Cena', 'Buena', NULL);"
                "INSERT INTO bienestar_dia_nutricional(fecha, hidratacion, alcohol) "
                "VALUES('2026-01-02', 'Alta', 1), ('2026-01-01', 'Baja', 0)");
    mono_guion(listar_comidas, "\n");
    TEST_ASSERT_TRUE(contiene("02/01/2026 | Cena | Buena | "));
    TEST_ASSERT_FALSE(contiene("(null)"));
    mono_guion(listar_dias_nutricionales, "\n");
    TEST_ASSERT_TRUE(contiene("02/01/2026 | Alta | Si | N/A"));
    TEST_ASSERT_TRUE(contiene("01/01/2026 | Baja | No | N/A"));
}

static void test_partidos_con_mala_alimentacion(void)
{
    datos_base();
    entorno_sql("INSERT INTO bienestar_comida(fecha, tipo, calidad) "
                "VALUES('2026-03-01', 'Cena', 'Mala')");
    mono_guion(flags_alimentacion, "\n");
    TEST_ASSERT_TRUE(contiene("01/03/2026 10:00 | 7"));
    TEST_ASSERT_FALSE(contiene("No hay partidos marcados"));
}

/* ------------------------------------------------------------------- salud */

static void test_perfil_de_salud_con_datos_nulos(void)
{
    entorno_sql("INSERT INTO bienestar_salud(id, altura_cm, peso_kg, tipo_sangre, ultima_revision, "
                "medidas, notas) VALUES(1, 170, 70, NULL, NULL, NULL, NULL)");
    mono_guion(mostrar_salud_perfil, "\n");
    TEST_ASSERT_TRUE(termina_linea("Tipo de sangre: "));
    TEST_ASSERT_TRUE(contiene("Ultimo control: N/A"));
    TEST_ASSERT_TRUE(termina_linea("Mediciones: "));
    TEST_ASSERT_TRUE(termina_linea("Notas: "));
    entorno_sql("UPDATE bienestar_salud SET ultima_revision = ''");
    mono_guion(mostrar_salud_perfil, "\n");
    TEST_ASSERT_TRUE(contiene("Ultimo control: N/A"));
    entorno_sql("UPDATE bienestar_salud SET ultima_revision = '2026-01-02', tipo_sangre = 'O+', "
                "medidas = 'm80', notas = 'sano'");
    mono_guion(mostrar_salud_perfil, "\n");
    TEST_ASSERT_TRUE(contiene("Tipo de sangre: O+"));
    TEST_ASSERT_TRUE(contiene("Ultimo control: 02/01/2026"));
    TEST_ASSERT_TRUE(contiene("Mediciones: m80"));
    TEST_ASSERT_TRUE(contiene("Notas: sano"));
}

/* Tablas sin NOT NULL, como las que puede traer una base de otra version. */
static void controles_con_nulos(void)
{
    entorno_sql("CREATE TEMP TABLE bienestar_control_medico(id INTEGER PRIMARY KEY, fecha TEXT, "
                "tipo TEXT, profesional TEXT, resultado TEXT, notas TEXT);"
                "CREATE TEMP TABLE bienestar_estudio_archivo(id INTEGER PRIMARY KEY, "
                "control_id INTEGER, nombre_original TEXT, ruta_archivo TEXT, tipo_archivo TEXT, "
                "fecha_subida TEXT);"
                "INSERT INTO bienestar_control_medico(id, fecha) VALUES(1, '2026-01-02');"
                "INSERT INTO bienestar_estudio_archivo(id, control_id) VALUES(5, 1)");
}

static void test_controles_y_archivos_sin_textos(void)
{
    controles_con_nulos();
    mono_guion(listar_controles_medicos, "\n");
    TEST_ASSERT_TRUE(contiene("02/01/2026 |  |  | "));
    TEST_ASSERT_FALSE(contiene("(null)"));
    mono_guion(ver_archivos_control, "1\n0\n");
    TEST_ASSERT_TRUE(contiene("5   |                              |           | "));
    TEST_ASSERT_FALSE(contiene("(null)"));
    mono_guion(eliminar_archivo_control, "1\n0\n");
    TEST_ASSERT_TRUE(contiene("5   |                              | "));
    TEST_ASSERT_FALSE(contiene("(null)"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM bienestar_estudio_archivo"));
}

static void test_archivo_sin_ruta_no_se_abre(void)
{
    controles_con_nulos();
    mono_guion(ver_archivos_control, "1\n5\n\n");
    TEST_ASSERT_TRUE(contiene("Archivo no encontrado."));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
}

static void test_abrir_un_archivo_adjunto(void)
{
    const char *dir = get_images_dir();
    TEST_ASSERT_NOT_NULL(dir);
    char ruta[1200];
    snprintf(ruta, sizeof(ruta), "%s\\adjunto.pdf", dir);
    entorno_escribir(ruta, "x", 1);
    controles_con_nulos();
    entorno_sql("UPDATE bienestar_estudio_archivo SET ruta_archivo = 'Imagenes/no_esta.pdf'");
    mono_guion(ver_archivos_control, "1\n5\n\n");
    TEST_ASSERT_TRUE(contiene("Archivo no encontrado en la carpeta de imagenes."));
    TEST_ASSERT_EQUAL_INT(0, mock_sistema.abiertos);
    entorno_sql("UPDATE bienestar_estudio_archivo SET ruta_archivo = 'Imagenes/adjunto.pdf'");
    mono_guion(ver_archivos_control, "1\n5\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo abrir el archivo en el sistema."));
    TEST_ASSERT_FALSE(contiene("Abriendo archivo..."));
    mock_sistema.abrir_ok = 1;
    mono_guion(ver_archivos_control, "1\n5\n\n");
    TEST_ASSERT_TRUE(contiene("Abriendo archivo..."));
    TEST_ASSERT_NOT_NULL(strstr(mock_sistema.ultimo, "adjunto.pdf"));
    remove(ruta);
}

static void test_sin_carpeta_de_imagenes_no_se_adjunta(void)
{
    entorno_sql("INSERT INTO bienestar_control_medico(id, fecha, tipo) VALUES(1, '2026-01-02', 'x')");
    mock_sistema.dialogo = archivo_en_sandbox("estudio.pdf");
    g_falla = "get_images_dir";
    mono_guion(adjuntar_archivo_control, "1\n\n");
    TEST_ASSERT_TRUE(contiene("No se pudo preparar la carpeta Imagenes."));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT COUNT(*) FROM bienestar_estudio_archivo"));
}

/* -------------------------------------------------------------- asistente */

static void test_recomendacion_sin_textos(void)
{
    entorno_sql("INSERT INTO bienestar_recomendacion(id, fecha, resumen, rutina) "
                "VALUES(1, '2026-01-02', NULL, NULL)");
    mono_guion(listar_recomendaciones_entrenamiento, "1\n\n");
    TEST_ASSERT_TRUE(termina_linea("Resumen: "));
    TEST_ASSERT_TRUE(contiene("(Sin rutina)"));
    TEST_ASSERT_FALSE(contiene("(null)"));
}

static void test_la_rutina_depende_del_nivel(void)
{
    char r[2048];
    construir_rutina_texto(r, sizeof(r), 2, 0, NULL);
    TEST_ASSERT_NOT_NULL(strstr(r, "Objetivo: Sin objetivo activo\nSemana de carga alta.\n"));
    TEST_ASSERT_NOT_NULL(strstr(r, "Lunes: fuerza + tecnica (70-90 min)\n"));
    TEST_ASSERT_NOT_NULL(strstr(r, "Viernes: partido/simulacion (70 min)\n"));
    construir_rutina_texto(r, sizeof(r), 1, 0, "");
    TEST_ASSERT_NOT_NULL(strstr(r, "Objetivo: Sin objetivo activo\nSemana de carga moderada.\n"));
    TEST_ASSERT_NOT_NULL(strstr(r, "Sabado: partido/amisto suave\nDomingo: descanso\n"));
    construir_rutina_texto(r, sizeof(r), 0, 0, "Subir");
    TEST_ASSERT_NOT_NULL(strstr(r, "Objetivo: Subir\nSemana de carga baja.\n"));
    construir_rutina_texto(r, sizeof(r), 2, 1, "Subir");
    TEST_ASSERT_NOT_NULL(strstr(r, "Enfoque: recuperacion y movilidad.\n"));
    TEST_ASSERT_NULL(strstr(r, "Semana de carga"));
}

static void test_objetivo_activo(void)
{
    char objetivo[32] = "antes";
    entorno_sql("INSERT INTO bienestar_objetivo(nombre, fecha_inicio, fecha_fin, estado) "
                "VALUES('', '2026-01-01', '2026-02-01', 'Activo')");
    cargar_objetivo_activo(objetivo, sizeof(objetivo));
    TEST_ASSERT_EQUAL_STRING("antes", objetivo);
    entorno_sql("INSERT INTO bienestar_objetivo(nombre, fecha_inicio, fecha_fin, estado) "
                "VALUES('Correr', '2026-01-01', '2026-03-01', 'Activo'),"
                "('Viejo', '2026-01-01', '2026-04-01', 'Logrado')");
    cargar_objetivo_activo(objetivo, sizeof(objetivo));
    TEST_ASSERT_EQUAL_STRING("Correr", objetivo);
    entorno_sql("CREATE TEMP TABLE bienestar_objetivo(nombre TEXT, fecha_fin TEXT, estado TEXT);"
                "INSERT INTO bienestar_objetivo VALUES(NULL, NULL, 'Activo')");
    cargar_objetivo_activo(objetivo, sizeof(objetivo));
    TEST_ASSERT_EQUAL_STRING("Correr", objetivo);
}

static void test_puntaje_de_entrenamiento_en_cada_limite(void)
{
    static const struct
    {
        int n;
        double intensidad;
        double duracion;
        double puntaje;
    } casos[] =
    {
        {0, 9, 60, 40}, {1, 8, 60, 55}, {1, 7.9, 60, 75}, {1, 6, 60, 75}, {1, 5.9, 60, 70},
        {1, 4, 60, 70}, {1, 3.9, 60, 60}, {1, 6, 90, 75}, {1, 6, 90.5, 70}, {1, 6, 30, 75},
        {1, 6, 29.5, 70}
    };
    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++) // NOSONAR: recorre los 11 casos
    {
        TEST_ASSERT_EQUAL_DOUBLE(casos[i].puntaje,
                                 calcular_score_entrenamiento(casos[i].n, casos[i].intensidad,
                                         casos[i].duracion));
    }
}

static void test_el_nivel_cambia_en_75_y_en_50(void)
{
    AsistenteMetricas m = {0};
    double prep = 0;
    int riesgo = 0;
    int nivel = 0;

    m.avg_rend = 3;
    m.hab_dormi = 1;
    m.hab_hid = 10;
    m.hab_conf = 10;
    m.hab_mot = 10;
    m.comida_avg = 3;
    m.dia_hid_avg = 3;
    m.mental_conf = 10;
    m.mental_mot = 10;
    m.mental_conc = 10;
    m.entreno_count = 1;
    m.entreno_int_avg = 1;
    m.entreno_dur_avg = 60;
    calcular_asistente_scores(&m, &prep, &riesgo, &nivel);
    TEST_ASSERT_EQUAL_DOUBLE(75.0, prep);
    TEST_ASSERT_EQUAL_INT(2, nivel);
    TEST_ASSERT_EQUAL_INT(15, riesgo);
    m.avg_rend = 2.9;
    calcular_asistente_scores(&m, &prep, &riesgo, &nivel);
    TEST_ASSERT_EQUAL_INT(1, nivel);

    m.avg_rend = 0;
    m.hab_dormi = 0;
    m.hab_hid = 5;
    m.hab_nerv = 5;
    m.hab_conf = 5;
    m.hab_mot = 5;
    m.mental_conf = 8;
    m.mental_mot = 8;
    m.mental_conc = 8;
    calcular_asistente_scores(&m, &prep, &riesgo, &nivel);
    TEST_ASSERT_EQUAL_DOUBLE(50.0, prep);
    TEST_ASSERT_EQUAL_INT(1, nivel);
    m.mental_conc = 7;
    calcular_asistente_scores(&m, &prep, &riesgo, &nivel);
    TEST_ASSERT_EQUAL_INT(0, nivel);

    m.mental_conc = 8;
    m.lesiones_activas = 1;
    calcular_asistente_scores(&m, &prep, &riesgo, &nivel);
    TEST_ASSERT_EQUAL_INT(0, nivel);
    TEST_ASSERT_EQUAL_INT(75, riesgo);
}

/* Decia que estaba hecho aunque el ID no existiera. */
static void test_cambiar_algo_que_no_existe_avisa(void)
{
    entorno_sql("INSERT INTO bienestar_entrenamiento(id, fecha, tipo, duracion_min, intensidad, omitido) "
                "VALUES(1, '2026-01-02', 'Fuerza', 30, 'Media', 0)");
    mono_guion(marcar_entrenamiento_omitido, "9\n\n");
    TEST_ASSERT_NULL(strstr(mono_salida(), "marcado como omitido"));
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "No existe un registro con ese ID."));
    TEST_ASSERT_EQUAL_INT(0, entorno_entero("SELECT omitido FROM bienestar_entrenamiento"));
    mono_guion(marcar_entrenamiento_omitido, "1\n\n");
    TEST_ASSERT_NOT_NULL(strstr(mono_salida(), "marcado como omitido"));
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT omitido FROM bienestar_entrenamiento"));
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("interno_bienestar"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_solo_se_abre_un_archivo_que_existe_y_es_seguro);
    RUN_TEST(test_la_ruta_del_menu_no_se_entrega_vacia_ni_cortada);
    RUN_TEST(test_los_valores_se_recortan_al_rango);
    RUN_TEST(test_una_consulta_sin_valor_da_cero);
    RUN_TEST(test_agregar_texto_no_desborda);
    RUN_TEST(test_los_nombres_de_tipos);
    RUN_TEST(test_extensiones_de_estudios);
    RUN_TEST(test_si_no_se_prepara_la_actualizacion_no_cambia_nada);
    RUN_TEST(test_un_texto_mas_largo_que_el_campo_se_limita_al_buffer);
    RUN_TEST(test_sin_preparar_no_se_crea_el_objetivo);
    RUN_TEST(test_cada_aspecto_del_habito_cambia_su_columna);
    RUN_TEST(test_cancelar_con_cero_no_toca_nada);
    RUN_TEST(test_un_animo_nulo_se_lista_vacio);
    RUN_TEST(test_detalle_sin_partido_ni_textos);
    RUN_TEST(test_cada_aspecto_de_la_sesion_cambia_su_columna);
    RUN_TEST(test_momento_con_partido_lo_guarda);
    RUN_TEST(test_tendencia_con_confianza_alta);
    RUN_TEST(test_mes_y_anio);
    RUN_TEST(test_enter_toma_el_mes_actual);
    RUN_TEST(test_sin_reloj_vuelve_a_preguntar);
    RUN_TEST(test_comida_sin_descripcion_y_dia_sin_peso);
    RUN_TEST(test_partidos_con_mala_alimentacion);
    RUN_TEST(test_perfil_de_salud_con_datos_nulos);
    RUN_TEST(test_controles_y_archivos_sin_textos);
    RUN_TEST(test_archivo_sin_ruta_no_se_abre);
    RUN_TEST(test_abrir_un_archivo_adjunto);
    RUN_TEST(test_sin_carpeta_de_imagenes_no_se_adjunta);
    RUN_TEST(test_recomendacion_sin_textos);
    RUN_TEST(test_la_rutina_depende_del_nivel);
    RUN_TEST(test_objetivo_activo);
    RUN_TEST(test_puntaje_de_entrenamiento_en_cada_limite);
    RUN_TEST(test_el_nivel_cambia_en_75_y_en_50);
    RUN_TEST(test_cambiar_algo_que_no_existe_avisa);
    entorno_cerrar();
    return UNITY_END();
}
