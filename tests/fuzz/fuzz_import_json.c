/* Importar desde JSON. El primer byte elige que se importa. */
#include "fuzz.h"

#include "db.h"
#include "import.h"

int LLVMFuzzerInitialize([[maybe_unused]] int *argc, [[maybe_unused]] char ***argv)
{
    fuzz_preparar("fuzz_import_json");
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *datos, size_t largo)
{
    static const struct
    {
        const char *archivo;
        void (*importar)(void);
    } casos[] = {{"camisetas.json", importar_camisetas_json},
        {"partidos.json", importar_partidos_json},
        {"lesiones.json", importar_lesiones_json},
        {"estadisticas.json", importar_estadisticas_json}
    };
    if (largo < 1)
    {
        return 0;
    }
    size_t c = datos[0] % (sizeof(casos) / sizeof(casos[0]));
    fuzz_archivo(get_import_dir(), casos[c].archivo, datos + 1, largo - 1);
    fuzz_antes();
    casos[c].importar();
    fuzz_despues();
    return 0;
}
