/* Se hace fallar cada reserva de memoria de una exportacion, de a una: puede no
 * exportar, pero no anunciar como bueno un archivo roto. */
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "mocks/mock_memoria.h"
#include "cJSON.h"
#include "export_bienestar.h"
#include "export_calendario.h"
#include "export_carrera.h"
#include "export_colecciones.h"
#include "export_equipo.h"
#include "export_ods.h"
#include "export_temporada.h"
#include "export_torneo.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct
{
    void (*accion)(void);
    const char *archivo;
} Exportacion;

static const Exportacion EXPORTACIONES[] = {
    {exportar_calendario_all, "calendario.json"},
    {exportar_carrera_all, "carrera.json"},
    {exportar_colecciones_all, "colecciones.json"},
    {exportar_torneos_all, "torneos.json"},
    {exportar_equipos_all, "equipos.json"},
    {exportar_bienestar_all, "bienestar.json"},
    {exportar_temporadas_all, "temporadas.json"},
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
        long reservas = 0;
        int fallidas = 0;
        long n = 0;
        do
        {
            n++;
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
        } while (n < reservas);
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
        long n = 0;
        do
        {
            n++;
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
        } while (n < reservas);
        TEST_ASSERT_GREATER_THAN_INT_MESSAGE(0, fallidas, casos[i].extension);
        mono_guion(casos[i].menu, "1\n\n0\n");
        TEST_ASSERT_TRUE_MESSAGE(anunciado(casos[i].extension, ruta, sizeof(ruta)), "la siguiente sale bien");
    }
}

int main(void)
{
    mock_memoria_iniciar();
    if (!entorno_abrir("exportar_sin_memoria"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sin_memoria_no_anuncia_un_json_roto);
    RUN_TEST(test_sin_memoria_no_anuncia_una_planilla_rota);
    entorno_cerrar();
    return UNITY_END();
}
