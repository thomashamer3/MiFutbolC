/*
 * Seguridad: textos y archivos preparados para hacer dano. Los datos pueden
 * llegar de un archivo importado o de la sincronizacion, no solo del teclado.
 */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "backup.h"
#include "busqueda.h"
#include "camiseta.h"
#include "export.h"
#include "export_all.h"
#include "import.h"
#include "settings.h"
#include "undo.h"
#include "usuarios.h"
#include "utils.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#else
#include <dirent.h>
#endif

#define INYECCION "x'); DROP TABLE partido; --"
#define SCRIPT "<script>alert(1)</script>"
#define CLAVE "Secreta-91827"

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

typedef void (*PorArchivo)(const char *ruta, const char *nombre);

static int recorrer_carpeta(const char *dir, PorArchivo hacer)
{
    int n = 0;
    char ruta[1500];
#ifdef _WIN32
    struct _finddata_t dato;
    snprintf(ruta, sizeof(ruta), "%s\\*.*", dir);
    intptr_t h = _findfirst(ruta, &dato);
    if (h == -1)
    {
        return 0;
    }
    do
    {
        if (!(dato.attrib & _A_SUBDIR))
        {
            snprintf(ruta, sizeof(ruta), "%s\\%s", dir, dato.name);
            hacer(ruta, dato.name);
            n++;
        }
    }
    while (_findnext(h, &dato) == 0);
    _findclose(h);
#else
    DIR *d = opendir(dir);
    if (!d)
    {
        return 0;
    }
    for (struct dirent *e = readdir(d); e; e = readdir(d))
    {
        if (e->d_name[0] != '.')
        {
            snprintf(ruta, sizeof(ruta), "%s/%s", dir, e->d_name);
            hacer(ruta, e->d_name);
            n++;
        }
    }
    closedir(d);
#endif
    return n;
}

/* ---------- inyeccion SQL ---------- */

static void test_buscar_no_ejecuta_sql(void)
{
    TEST_ASSERT_TRUE(entorno_sembrar(3));
    static const char *const textos[] = {INYECCION, "%' OR 1=1 --", "'", "\"", "%", "_", "\\"};
    for (size_t i = 0; i < sizeof(textos) / sizeof(textos[0]); i++)
    {
        buscar_en_partidos(textos[i]);
        buscar_en_equipos(textos[i]);
        buscar_en_camisetas(textos[i]);
        buscar_en_canchas(textos[i]);
        buscar_en_jugadores(textos[i]);
        buscar_en_lesiones(textos[i]);
        buscar_en_torneos(textos[i]);
        buscar_en_temporadas(textos[i]);
        buscar_en_financiamiento(textos[i]);
        buscar_en_bienestar(textos[i]);
    }
    TEST_ASSERT_EQUAL_INT(3, entorno_entero("SELECT COUNT(*) FROM partido"));
    TEST_ASSERT_EQUAL_INT(0, buscar_en_camisetas("%' OR 1=1 --"));
}

static void test_importar_guarda_el_texto_sin_ejecutarlo(void)
{
    char ruta[1200];
    app_build_path(ruta, sizeof(ruta), get_import_dir(), "camisetas.json");
    static const char json[] = "[{\"id\":1,\"nombre\":\"" INYECCION "\"}]";
    entorno_escribir(ruta, json, strlen(json));
    mono_guion(importar_camisetas_json, "\n");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM sqlite_master WHERE name='partido'"));
    TEST_ASSERT_EQUAL_STRING(INYECCION, entorno_texto("SELECT nombre FROM camiseta WHERE id = 1"));
}

static void test_historial_de_deshacer_modificado_a_mano(void)
{
    entorno_sql("INSERT INTO camiseta(id, nombre) VALUES(1, 'Roja')");
    char ruta[1200];
    snprintf(ruta, sizeof(ruta), "%s" UNDO_SUFIJO, entorno_ruta_db());
    static const char json[] =
        "[{\"tipo\":2,\"tabla\":\"camiseta SET nombre='X'; --\",\"registro_id\":1,"
        "\"descripcion\":\"x\",\"datos_antes\":\"{\\\"nombre\\\":\\\"Y\\\"}\"},"
        "{\"tipo\":2,\"tabla\":\"camiseta\",\"registro_id\":1,\"descripcion\":\"x\","
        "\"datos_antes\":\"{\\\"nombre = 'Z' --\\\":\\\"Y\\\"}\"}]";
    entorno_escribir(ruta, json, strlen(json));
    undo_cargar();
    undo_ejecutar();
    undo_ejecutar();
    TEST_ASSERT_EQUAL_STRING("Roja", entorno_texto("SELECT nombre FROM camiseta WHERE id = 1"));
    remove(ruta);
}

/* ---------- exportaciones ---------- */

static int g_malos;

static void sin_script(const char *ruta, const char *nombre)
{
    if (!strstr(nombre, ".html"))
    {
        return;
    }
    char *texto = entorno_leer(ruta, NULL);
    if (texto && strstr(texto, SCRIPT))
    {
        g_malos++;
        fprintf(stderr, "%s: <script> sin escapar\n", nombre);
    }
    free(texto);
}

/* Cantidad de columnas de una fila CSV, respetando las comillas. */
static int columnas(const char *linea, size_t largo)
{
    int n = 1;
    int entre_comillas = 0;
    for (size_t i = 0; i < largo; i++)
    {
        entre_comillas ^= linea[i] == '"';
        n += linea[i] == ',' && !entre_comillas;
    }
    return entre_comillas ? -1 : n;
}

static void csv_con_columnas_parejas(const char *ruta, const char *nombre)
{
    /* analisis.csv junta tablas de distinto ancho a proposito. */
    if (!strstr(nombre, ".csv") || strcmp(nombre, "analisis.csv") == 0)
    {
        return;
    }
    char *texto = entorno_leer(ruta, NULL);
    if (!texto)
    {
        return;
    }
    /* Un archivo puede tener varias secciones: se compara cada fila con el
     * encabezado mas cercano, separado por una linea vacia o sin comas. */
    int esperado = 0;
    for (const char *p = texto; *p;)
    {
        size_t largo = strcspn(p, "\n");
        int n = columnas(p, largo);
        if (largo == 0 || n == 1)
        {
            esperado = 0;
        }
        else if (!esperado)
        {
            esperado = n;
        }
        else if (n != esperado)
        {
            g_malos++;
            fprintf(stderr, "%s: %d columnas en lugar de %d: %.*s\n", nombre, n, esperado,
                    (int)(largo > 90 ? 90 : largo), p);
            break;
        }
        p += largo + (p[largo] == '\n');
    }
    free(texto);
}

/* Pone @p valor en todas las columnas de texto libre de la base. */
static void ensuciar(const char *valor)
{
    TEST_ASSERT_TRUE(entorno_sembrar(3));
    char *ordenes[400];
    int n = 0;
    sqlite3_stmt *stmt = NULL;
    sqlite3_prepare_v2(db, "SELECT m.name, c.name FROM sqlite_master m JOIN "
                       "pragma_table_info(m.name) c WHERE m.type = 'table' AND m.name NOT LIKE 'sq%' "
                       "AND m.name NOT LIKE 'sync%' AND (c.name LIKE 'nombre%' OR c.name LIKE "
                       "'descripcion%' OR c.name LIKE 'nota%' OR c.name LIKE 'comentario%' OR "
                       "c.name IN ('jugador', 'tipo', 'titulo', 'historia', 'localidad', 'direccion', "
                       "'marca', 'modelo', 'lesiones', 'detalle')) AND c.type = 'TEXT'", -1, &stmt,
                       NULL);
    while (n < 400 && sqlite3_step(stmt) == SQLITE_ROW)
    {
        ordenes[n++] = sqlite3_mprintf("UPDATE OR IGNORE \"%w\" SET \"%w\" = %Q",
                                       sqlite3_column_text(stmt, 0), sqlite3_column_text(stmt, 1),
                                       valor);
    }
    sqlite3_finalize(stmt);
    TEST_ASSERT_GREATER_THAN_INT(40, n);
    for (int i = 0; i < n; i++)
    {
        entorno_sql(ordenes[i]);
        sqlite3_free(ordenes[i]);
    }
}

static void nada([[maybe_unused]] const char *camino, [[maybe_unused]] MonoFin fin)
{
    /* Solo interesa recorrer el menu. */
}

static void exportar_todo(void)
{
    mono_olvidar_visitados();
    mono_correr("Exportar", menu_exportar, MONO_VALIDO, 1, 60, nada);
    TEST_ASSERT_GREATER_THAN_INT(20, mono_acciones());
}

static void test_exportar_html_escapa_los_textos(void)
{
    ensuciar(SCRIPT);
    exportar_todo();
    g_malos = 0;
    TEST_ASSERT_GREATER_THAN_INT(20, recorrer_carpeta(get_export_dir(), sin_script));
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_malos, "ver el detalle arriba");
}

static void test_exportar_csv_no_corre_las_columnas(void)
{
    ensuciar("uno, dos \"tres\"");
    exportar_todo();
    g_malos = 0;
    TEST_ASSERT_GREATER_THAN_INT(20, recorrer_carpeta(get_export_dir(), csv_con_columnas_parejas));
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, g_malos, "ver el detalle arriba");
}

/* ---------- rutas ---------- */

static void test_perfil_no_puede_salir_de_la_carpeta(void)
{
    char antes[256];
    snprintf(antes, sizeof(antes), "%s", db_get_active_user());
    static const char *const nombres[] = {"../../afuera", "..\\afuera", "C:\\afuera", "a/b", "a:b"};
    for (size_t i = 0; i < sizeof(nombres) / sizeof(nombres[0]); i++)
    {
        if (db_set_active_user(nombres[i]))
        {
            TEST_ASSERT_NULL_MESSAGE(strpbrk(db_get_active_user(), "/\\:"), nombres[i]);
            TEST_ASSERT_NULL_MESSAGE(strstr(db_get_active_user(), ".."), nombres[i]);
        }
    }
    TEST_ASSERT_TRUE(db_set_active_user(antes));
}

static void test_copia_fuera_de_la_carpeta_no_se_toca(void)
{
    entorno_escribir("ajeno.db", "importante", 10);
    TEST_ASSERT_FALSE(eliminar_backup("../../../ajeno.db"));
    TEST_ASSERT_FALSE(restaurar_backup("../../../ajeno.db"));
    char *texto = entorno_leer("ajeno.db", NULL);
    TEST_ASSERT_EQUAL_STRING("importante", texto);
    free(texto);
    remove("ajeno.db");
}

static void test_ruta_con_ordenes_de_consola(void)
{
    static const char *const malas[] = {"a & calc", "a | b", "a; b", "`a`", "$(a)", "a > b",
                                        "../a", ""
                                       };
    for (size_t i = 0; i < sizeof(malas) / sizeof(malas[0]); i++)
    {
        TEST_ASSERT_FALSE_MESSAGE(app_is_path_safe_for_shell(malas[i]), malas[i]);
    }
    TEST_ASSERT_TRUE(app_is_path_safe_for_shell("C:\\Mis Fotos\\foto 1.png"));
}

/* ---------- contrasenas y registro ---------- */

static int g_con_clave;

static void buscar_clave(const char *ruta, const char *nombre)
{
    size_t largo = 0;
    char *datos = entorno_leer(ruta, &largo);
    for (size_t i = 0; datos && i + strlen(CLAVE) <= largo; i++)
    {
        if (memcmp(datos + i, CLAVE, strlen(CLAVE)) == 0)
        {
            g_con_clave++;
            fprintf(stderr, "%s contiene la contrasena\n", nombre);
            break;
        }
    }
    free(datos);
}

static void entrar(void)
{
    (void)iniciar_sesion_multiusuario_local();
}

static void leer_hash(char *salida, size_t tam)
{
    char ruta[1300];
    sqlite3 *usuarios = NULL;
    sqlite3_stmt *stmt = NULL;
    app_build_path(ruta, sizeof(ruta), get_data_dir(), "users.db");
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(ruta, &usuarios));
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(usuarios,
                          "SELECT password_hash FROM local_users WHERE username = 'Ana'", -1, &stmt, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));
    snprintf(salida, tam, "%s", (const char *)sqlite3_column_text(stmt, 0));
    sqlite3_finalize(stmt);
    sqlite3_close(usuarios);
}

/* La misma clave guardada dos veces tampoco se reconoce: cada vez lleva otra sal. */
static void test_la_contrasena_no_queda_en_ningun_archivo(void)
{
    char perfil[256];
    char primero[256];
    char segundo[256];
    snprintf(perfil, sizeof(perfil), "%s", db_get_active_user());
    mono_guion(entrar, "Ana\ns\n" CLAVE "\n" CLAVE "\n1\n");
    TEST_ASSERT_EQUAL_STRING("Ana", db_get_active_user());
    leer_hash(primero, sizeof(primero));
    mono_guion(menu_usuario, "4\n" CLAVE "\n" CLAVE "\n" CLAVE "\n\n0\n");
    leer_hash(segundo, sizeof(segundo));
    TEST_ASSERT_TRUE(db_set_active_user(perfil));
    TEST_ASSERT_GREATER_THAN_INT(20, (int)strlen(primero));
    TEST_ASSERT_NOT_EQUAL(0, strcmp(primero, segundo));
    g_con_clave = 0;
    TEST_ASSERT_GREATER_THAN_INT(0, recorrer_carpeta(get_data_dir(), buscar_clave));
    TEST_ASSERT_EQUAL_INT(0, g_con_clave);
}

static void test_registro_en_una_sola_linea(void)
{
    app_log_event("PRUEBA", "uno\nFALSA: linea inventada");
    app_log_close();
    char *log = NULL;
    char ruta[1300];
    snprintf(ruta, sizeof(ruta), "%s", entorno_ruta_db());
    char *punto = strrchr(ruta, '.');
    TEST_ASSERT_NOT_NULL(punto);
    snprintf(punto, 5, ".log");
    log = entorno_leer(ruta, NULL);
    TEST_ASSERT_NOT_NULL_MESSAGE(log, ruta);
    TEST_ASSERT_NULL(strstr(log, "\nFALSA:"));
    free(log);
    app_log_init();
}

/* ---------- textos enormes ---------- */

static void test_texto_de_un_mega_en_la_entrada(void)
{
    size_t largo = 1 << 20;
    char *guion = malloc(largo + 40);
    TEST_ASSERT_NOT_NULL(guion);
    memset(guion, 'A', largo);
    memcpy(guion + largo, "\n\n\n\n\n", 6);
    TEST_ASSERT_EQUAL_INT(MONO_OK, mono_guion(crear_camiseta, guion));
    free(guion);
    TEST_ASSERT_TRUE(entorno_base_integra());
}

int main(void)
{
    if (!entorno_abrir("maliciosas"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_buscar_no_ejecuta_sql);
    RUN_TEST(test_importar_guarda_el_texto_sin_ejecutarlo);
    RUN_TEST(test_historial_de_deshacer_modificado_a_mano);
    RUN_TEST(test_exportar_html_escapa_los_textos);
    RUN_TEST(test_exportar_csv_no_corre_las_columnas);
    RUN_TEST(test_perfil_no_puede_salir_de_la_carpeta);
    RUN_TEST(test_copia_fuera_de_la_carpeta_no_se_toca);
    RUN_TEST(test_ruta_con_ordenes_de_consola);
    RUN_TEST(test_la_contrasena_no_queda_en_ningun_archivo);
    RUN_TEST(test_registro_en_una_sola_linea);
    RUN_TEST(test_texto_de_un_mega_en_la_entrada);
    entorno_cerrar();
    return UNITY_END();
}
