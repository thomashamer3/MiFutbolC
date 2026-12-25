/* Respuesta de Open-Meteo: la interpreta y la aplica a un partido. */
#include "fuzz.h"

#include "clima_diferido.h"
#include "db.h"
#include "openmeteo_client.h"
#include <stdlib.h>

int LLVMFuzzerInitialize([[maybe_unused]] int *argc, [[maybe_unused]] char ***argv)
{
    fuzz_preparar("fuzz_clima");
    openmeteo_set_silencioso(1);
    if (!clima_diferido_init())
    {
        abort();
    }
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *datos, size_t largo)
{
    char *json = fuzz_texto(datos, largo);
    OpenMeteoResult r = {0};
    if (openmeteo_parse(json, &r))
    {
        openmeteo_result_free(&r);
    }
    free(json);

    fuzz_antes();
    (void)clima_diferido_encolar(1);
    fuzz_archivo(".", "clima.json", datos, largo);
    clima_diferido_test_aplicar_archivo(1, 1, "2024-02-02 11:30", "clima.json", 0);
    fuzz_despues();
    return 0;
}
