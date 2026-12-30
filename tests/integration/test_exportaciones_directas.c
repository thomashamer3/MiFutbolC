/* Cada exportacion tiene que escribir todos sus archivos, bien formados y con
 * los datos sembrados. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"
#include "cJSON.h"
#include "export_bienestar.h"
#include "export_calendario.h"
#include "export_camisetas.h"
#include "export_carrera.h"
#include "export_colecciones.h"
#include "export_equipo.h"
#include "export_estadisticas.h"
#include "export_estadisticas_generales.h"
#include "export_ods.h"
#include "export_partidos.h"
#include "export_temporada.h"
#include "export_torneo.h"
#include "utils.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define crear_dir(ruta) _mkdir(ruta)
#else
#include <sys/stat.h>
#include <unistd.h>
#define crear_dir(ruta) mkdir(ruta, 0700)
#endif

typedef struct
{
    void (*accion)(void);
    const char *archivo;
} Exportacion;

static const Exportacion EXPORTACIONES[] = {
    {exportar_calendario_all, "calendario.csv"},
    {exportar_calendario_all, "calendario.txt"},
    {exportar_calendario_all, "calendario.json"},
    {exportar_calendario_all, "calendario.html"},
    {exportar_carrera_all, "carrera.csv"},
    {exportar_carrera_all, "carrera.txt"},
    {exportar_carrera_all, "carrera.json"},
    {exportar_carrera_all, "carrera.html"},
    {exportar_colecciones_all, "colecciones.csv"},
    {exportar_colecciones_all, "colecciones.txt"},
    {exportar_colecciones_all, "colecciones.json"},
    {exportar_colecciones_all, "colecciones.html"},
    {exportar_torneos_all, "torneos.csv"},
    {exportar_torneos_all, "torneos.txt"},
    {exportar_torneos_all, "torneos.json"},
    {exportar_torneos_all, "torneos.html"},
    {exportar_equipos_all, "equipos.csv"},
    {exportar_equipos_all, "equipos.txt"},
    {exportar_equipos_all, "equipos.json"},
    {exportar_equipos_all, "equipos.html"},
    {exportar_bienestar_all, "bienestar.csv"},
    {exportar_bienestar_all, "bienestar.txt"},
    {exportar_bienestar_all, "bienestar.json"},
    {exportar_bienestar_all, "bienestar.html"},
    {exportar_temporadas_all, "temporadas.txt"},
    {exportar_temporadas_all, "temporadas.json"},
    {exportar_temporadas_all, "temporadas.html"},
    {exportar_estadisticas_all, "estadisticas.html"},
    {exportar_estadisticas_all, "estadisticas.md"},
    {exportar_estadisticas_por_anio_all, "estadisticas_por_anio.html"},
    {exportar_partidos_all, "partidos.html"},
};
static constexpr int CANTIDAD = sizeof(EXPORTACIONES) / sizeof(EXPORTACIONES[0]);

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void revisar_formato(const char *archivo, const char *datos)
{
    const char *ext = strrchr(archivo, '.') + 1;
    if (strcmp(ext, "json") == 0)
    {
        cJSON *json = cJSON_Parse(datos);
        TEST_ASSERT_NOT_NULL_MESSAGE(json, archivo);
        TEST_ASSERT_TRUE_MESSAGE(cJSON_GetArraySize(json) > 0, archivo);
        cJSON_Delete(json);
    }
    else if (strcmp(ext, "html") == 0)
    {
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(datos, "<td>"), archivo);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(datos, "</html>"), archivo);
    }
    else
    {
        const char *fin = strchr(datos, '\n');
        TEST_ASSERT_TRUE_MESSAGE(fin && strlen(fin) > 5, archivo); /* mas que el titulo */
    }
}

static void test_cada_exportacion_escribe_su_archivo(void)
{
    TEST_ASSERT_TRUE(entorno_sembrar(5));
    for (int i = 0; i < CANTIDAD; i++)
    {
        const Exportacion *e = &EXPORTACIONES[i];
        char ruta[1300];
        snprintf(ruta, sizeof(ruta), "%s/%s", get_export_dir(), e->archivo);
        remove(ruta);
        e->accion();
        char *datos = entorno_leer(ruta, NULL);
        TEST_ASSERT_NOT_NULL_MESSAGE(datos, e->archivo);
        revisar_formato(e->archivo, datos);
        free(datos);
    }
}

static void exportar_sin_fugas(void (*accion)(void), const char *nombre)
{
    mock_memoria_vigilar(1);
    accion();
    long vivos = mock_memoria_vivos(NULL, NULL);
    mock_memoria_vigilar(0);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, vivos, nombre);
}

static void test_sin_datos_no_falla(void)
{
    for (int i = 0; i < CANTIDAD; i++)
    {
        exportar_sin_fugas(EXPORTACIONES[i].accion, EXPORTACIONES[i].archivo);
    }
    exportar_sin_fugas(exportar_camisetas_all, "camisetas (todos)");
    exportar_sin_fugas(exportar_camisetas_json, "camisetas.json");
}

/* Una carpeta con el nombre del archivo impide crearlo. */
static void test_sin_poder_crear_el_archivo_no_hay_fugas(void)
{
    char ruta[1300];
    TEST_ASSERT_TRUE(entorno_sembrar(5));
    snprintf(ruta, sizeof(ruta), "%s/camisetas.json", get_export_dir());
    remove(ruta);
    TEST_ASSERT_EQUAL_INT(0, crear_dir(ruta));
    exportar_sin_fugas(exportar_camisetas_json, "camisetas.json");
    exportar_sin_fugas(exportar_camisetas_all, "camisetas (todos)");
    TEST_ASSERT_EQUAL_INT(0, rmdir(ruta));
}

static int g_planillas;

static void contar_planillas(const char *extension)
{
    DIR *d = opendir(get_export_dir());
    TEST_ASSERT_NOT_NULL(d);
    g_planillas = 0;
    for (const struct dirent *e; (e = readdir(d)) != NULL;)
    {
        const char *punto = strrchr(e->d_name, '.');
        g_planillas += punto && strcmp(punto, extension) == 0;
    }
    closedir(d);
}

/* Llevan la hora en el nombre; el contenido lo revisa test_regresiones. */
static void test_cada_planilla_escribe_su_archivo(void)
{
    static const char guion[] = "1\n\n2\n\n3\n\n4\n\n5\n\n6\n\n0\n";
    TEST_ASSERT_TRUE(entorno_sembrar(5));
    mono_guion(menu_exportar_ods, guion);
    contar_planillas(".ods");
    TEST_ASSERT_EQUAL_INT(6, g_planillas);
    mono_guion(menu_exportar_xlsx, guion);
    contar_planillas(".xlsx");
    TEST_ASSERT_EQUAL_INT(6, g_planillas);
}

/* Lo que la app dice haber exportado en @p ruta; 0 si aviso que no pudo. */
static int anunciado(const char *archivo, char *ruta, size_t tam)
{
    const char *linea = strstr(mono_salida(), "xportado");
    while (linea)
    {
        const char *inicio = strstr(linea, ": ");
        size_t largo = strcspn(linea, "\r\n");
        if (inicio && inicio < linea + largo)
        {
            snprintf(ruta, tam, "%.*s", (int)(largo - (size_t)(inicio + 2 - linea)), inicio + 2);
            if (strstr(ruta, archivo))
            {
                return 1;
            }
        }
        linea = strstr(linea + largo, "xportado");
    }
    return 0;
}

/* Sin memoria puede no exportar, pero no dar por bueno un archivo a medias. */
static void test_sin_memoria_no_anuncia_un_json_roto(void)
{
    char ruta[1300];
    TEST_ASSERT_TRUE(entorno_sembrar(5));
    for (int i = 0; i < CANTIDAD; i++)
    {
        const Exportacion *e = &EXPORTACIONES[i];
        if (!strstr(e->archivo, ".json"))
        {
            continue;
        }
        long reservas = 0;
        int fallidas = 0;
        for (long n = 1; n == 1 || n <= reservas; n++)
        {
            mock_memoria_fallar(n, 0);
            mono_guion(e->accion, "");
            reservas = mock_memoria_reservas();
            mock_memoria_fallar(0, 0);
            if (!anunciado(e->archivo, ruta, sizeof(ruta)))
            {
                fallidas++;
                continue;
            }
            char *datos = entorno_leer(ruta, NULL);
            cJSON *json = datos ? cJSON_Parse(datos) : NULL;
            TEST_ASSERT_NOT_NULL_MESSAGE(json, e->archivo);
            cJSON_Delete(json);
            free(datos);
        }
        TEST_ASSERT_GREATER_THAN_INT_MESSAGE(0, fallidas, e->archivo);
        mono_guion(e->accion, "");
        TEST_ASSERT_TRUE_MESSAGE(anunciado(e->archivo, ruta, sizeof(ruta)), "la siguiente sale bien");
    }
}

static int contiene_bytes(const char *datos, size_t largo, const char *texto)
{
    size_t tam = strlen(texto);
    for (size_t p = 0; p + tam <= largo; p++)
    {
        if (memcmp(datos + p, texto, tam) == 0)
        {
            return 1;
        }
    }
    return 0;
}

static void test_sin_memoria_no_anuncia_una_planilla_rota(void)
{
    static const struct
    {
        void (*menu)(void);
        const char *extension;
        const char *comienzo;
        const char *final;
    } casos[] = {{menu_exportar_ods, ".ods", "<office:document-content ", "</office:document-content>"},
        {menu_exportar_xlsx, ".xlsx", "<worksheet ", "</worksheet>"}
    };
    char ruta[1300];
    TEST_ASSERT_TRUE(entorno_sembrar(5));
    for (int i = 0; i < 2; i++)
    {
        long reservas = 0;
        int fallidas = 0;
        for (long n = 1; n == 1 || n <= reservas; n++)
        {
            mock_memoria_fallar(n, 0);
            mono_guion(casos[i].menu, "1\n\n0\n");
            reservas = mock_memoria_reservas();
            mock_memoria_fallar(0, 0);
            if (!anunciado(casos[i].extension, ruta, sizeof(ruta)))
            {
                fallidas++;
                continue;
            }
            size_t largo = 0;
            char *datos = entorno_leer(ruta, &largo);
            TEST_ASSERT_NOT_NULL(datos);
            int entera = contiene_bytes(datos, largo, casos[i].comienzo) &&
                         contiene_bytes(datos, largo, casos[i].final);
            free(datos);
            TEST_ASSERT_TRUE_MESSAGE(entera, casos[i].extension);
        }
        TEST_ASSERT_GREATER_THAN_INT_MESSAGE(0, fallidas, casos[i].extension);
        mono_guion(casos[i].menu, "1\n\n0\n");
        TEST_ASSERT_TRUE_MESSAGE(anunciado(casos[i].extension, ruta, sizeof(ruta)), "la siguiente sale bien");
    }
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("exportaciones_directas"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sin_datos_no_falla);
    RUN_TEST(test_sin_poder_crear_el_archivo_no_hay_fugas);
    RUN_TEST(test_cada_exportacion_escribe_su_archivo);
    RUN_TEST(test_cada_planilla_escribe_su_archivo);
    RUN_TEST(test_sin_memoria_no_anuncia_un_json_roto);
    RUN_TEST(test_sin_memoria_no_anuncia_una_planilla_rota);
    entorno_cerrar();
    return UNITY_END();
}
