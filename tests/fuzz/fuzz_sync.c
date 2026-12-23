/* Registros y paginas que llegan del servidor de sincronizacion. */
#include "fuzz.h"

#include "sync.h"
#include <stdlib.h>

int LLVMFuzzerInitialize([[maybe_unused]] int *argc, [[maybe_unused]] char ***argv)
{
    fuzz_preparar("fuzz_sync");
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *datos, size_t largo)
{
    static const char *const entidades[] = {"partido", "camiseta", "cancha", "botin"};
    if (largo < 1)
    {
        return 0;
    }
    const char *entidad = entidades[datos[0] % 4];
    char *json = fuzz_texto(datos + 1, largo - 1);
    fuzz_antes();
    if (datos[0] & 0x80)
    {
        (void)sync_test_aplicar_pagina(entidad, json);
    }
    else
    {
        (void)sync_test_aplicar_remoto(entidad, json);
    }
    fuzz_despues();
    free(json);
    return 0;
}
