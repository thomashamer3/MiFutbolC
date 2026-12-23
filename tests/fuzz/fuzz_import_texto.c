/* Importar desde TXT, CSV y HTML. El primer byte elige archivo y formato. */
#include "fuzz.h"

#include "db.h"
#include "import.h"

int LLVMFuzzerInitialize([[maybe_unused]] int *argc, [[maybe_unused]] char ***argv)
{
    fuzz_preparar("fuzz_import_texto");
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *datos, size_t largo)
{
    static const struct
    {
        const char *archivo;
        void (*importar)(void);
    } casos[] = {{"camisetas.txt", importar_camisetas_txt},
        {"partidos.txt", importar_partidos_txt},
        {"lesiones.txt", importar_lesiones_txt},
        {"estadisticas.txt", importar_estadisticas_txt},
        {"camisetas.csv", importar_camisetas_csv},
        {"partidos.csv", importar_partidos_csv},
        {"lesiones.csv", importar_lesiones_csv},
        {"estadisticas.csv", importar_estadisticas_csv},
        {"camisetas.html", importar_camisetas_html},
        {"partidos.html", importar_partidos_html},
        {"lesiones.html", importar_lesiones_html},
        {"estadisticas.html", importar_estadisticas_html}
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
