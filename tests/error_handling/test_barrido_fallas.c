/*
 * Barrido completo (ver helpers/barrido.h) de cada accion de cada menu. test_consulta_falla
 * y test_sin_memoria prueban los menus enteros eligiendo la falla al azar; aca no
 * queda ningun lugar sin probar.
 *
 * Con argumentos "parte total" corre una de cada total acciones: asi CTest lo
 * reparte en varios procesos.
 */
#include "helpers/barrido.h"
#include "helpers/entorno.h"
#include "mocks/mock_archivos.h"
#include "mocks/mock_base.h"
#include "mocks/mock_memoria.h"
#include "export_camisetas.h"
#include "export_estadisticas.h"
#include "export_lesiones.h"
#include "export_partidos.h"
#include "menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FILAS 24
#define RESPUESTAS 60
#define SEMILLAS 8

static sqlite3 *g_copia; /* la base sembrada, para volver a ella en milisegundos */
static int g_cambios;    /* sqlite3_total_changes al sembrarla */
static char g_foto[1100];
static int g_parte;
static int g_partes = 1;

static void menu_principal(void)
{
    ejecutar_menu("MENU PRINCIPAL", menu_get_items(), menu_get_item_count());
}

static int copiar_base(sqlite3 *destino, sqlite3 *origen)
{
    sqlite3_backup *copia = sqlite3_backup_init(destino, "main", origen, "main");
    return copia && sqlite3_backup_step(copia, -1) == SQLITE_DONE &&
           sqlite3_backup_finish(copia) == SQLITE_OK;
}

static void base_sembrada(void)
{
    static const sqlite3 *sembrada;
    if (db && db == sembrada && sqlite3_total_changes(db) == g_cambios)
    {
        return;
    }
    if ((!db && !entorno_base_limpia()) || !copiar_base(db, g_copia))
    {
        /* Una accion pudo dejar otra base, o ninguna: se empieza de nuevo. */
        if (!entorno_base_limpia() || !copiar_base(db, g_copia))
        {
            fprintf(stderr, "no se pudo recrear la base: %s\n", sqlite3_errmsg(db));
            abort();
        }
    }
    entorno_fijar_descriptores();
    sembrada = db;
    g_cambios = sqlite3_total_changes(db);
}

/* Hay acciones que cierran la base (borrar la cuenta, restaurar una copia). */
static void reponer_base([[maybe_unused]] const char *camino, [[maybe_unused]] MonoFin fin)
{
    base_sembrada();
}

/* Todas las filas con una imagen que existe, y lo exportado listo para importar. */
static void preparar_archivos(void)
{
    char origen[1200];
    char destino[1200];
    snprintf(g_foto, sizeof(g_foto), "%s/foto.png", get_images_dir());
    entorno_escribir(g_foto, "\x89PNG", 4);
    entorno_sql("INSERT OR REPLACE INTO bienestar_menu_imagen(menu_key) "
                "VALUES('entrenamiento'),('alimentacion'),('salud')");
    char actualizar[2000];
    snprintf(actualizar, sizeof(actualizar), "%s", entorno_texto(
                 "SELECT group_concat('UPDATE ' || m.name || ' SET imagen_ruta=''imagenes/foto.png''', ';') "
                 "FROM sqlite_master m JOIN pragma_table_info(m.name) c "
                 "WHERE m.type='table' AND c.name='imagen_ruta'"));
    entorno_sql(actualizar);

    exportar_camisetas_all();
    exportar_partidos_all();
    exportar_lesiones_all();
    exportar_estadisticas_all();
    static const char *const nombres[] = {"camisetas", "partidos", "lesiones", "estadisticas"};
    static const char *const formatos[] = {"csv", "txt", "json", "html"};
    for (int i = 0; i < 16; i++)
    {
        size_t largo = 0;
        snprintf(origen, sizeof(origen), "%s/%s.%s", get_export_dir(), nombres[i / 4], formatos[i % 4]);
        snprintf(destino, sizeof(destino), "%s/%s.%s", get_import_dir(), nombres[i / 4], formatos[i % 4]);
        char *datos = entorno_leer(origen, &largo);
        if (datos) /* no hay estadisticas en HTML */
        {
            entorno_escribir(destino, datos, largo);
            free(datos);
        }
    }
}

void setUp(void)
{
    /* Unity exige que exista. */
}

void tearDown(void)
{
    mock_base_fallar(0, 0);
    mock_memoria_fallar(0, 0);
    mock_archivos_fallar(0, 0);
}

static void test_cada_accion_soporta_que_falle_cada_llamada(void)
{
    static BarridoPuntos puntos;
    int problemas = 0;

    TEST_ASSERT_TRUE(entorno_sembrar(FILAS));
    preparar_archivos();
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_open(":memory:", &g_copia));
    TEST_ASSERT_TRUE(copiar_base(g_copia, db));
    mono_olvidar_visitados();
    mono_correr("Principal", menu_principal, MONO_VALIDO, 1, RESPUESTAS, reponer_base);
    int total = mono_acciones();
    TEST_ASSERT_GREATER_THAN_INT(250, total);

    for (int i = g_parte; i < total; i += g_partes)
    {
        const char *camino;
        void (*accion)(void) = mono_accion(i, &camino);
        memset(&puntos, 0, sizeof(puntos));
        for (unsigned semilla = 1; semilla <= SEMILLAS; semilla++)
        {
            /* La mitad de las veces el usuario elige una imagen y hay con que abrirla. */
            mock_sistema.dialogo = semilla > 2 && semilla % 4 > 1 ? g_foto : NULL;
            mock_sistema.abrir_ok = mock_sistema.dialogo != NULL;
            const Barrido b = {.nombre = camino, .accion = accion, .preparar = base_sembrada,
                               .semilla = semilla, .respuestas = RESPUESTAS};
            problemas += barrer(&b, &puntos);
        }
    }
    TEST_ASSERT_TRUE(entorno_base_integra());
    sqlite3_close(g_copia);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, problemas, "ver el detalle arriba");
}

int main(int argc, char **argv)
{
    char carpeta[40];
    if (argc == 3)
    {
        g_parte = atoi(argv[1]);
        g_partes = atoi(argv[2]);
    }
    snprintf(carpeta, sizeof(carpeta), "barrido_fallas_%d", g_parte);
    mock_memoria_iniciar();
    if (!entorno_abrir(carpeta))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_cada_accion_soporta_que_falle_cada_llamada);
    entorno_cerrar();
    return UNITY_END();
}
