/*
 * Archivos que la app escribe y vuelve a leer, y que el usuario puede tocar:
 * historial de deshacer, recordatorios, copia de colecciones e idioma.
 */
#include "fuzz.h"

#include "colecciones.h"
#include "db.h"
#include "helpers/mono.h"
#include "lang.h"
#include "recordatorios.h"
#include "undo.h"
#include <sys/stat.h>
#ifdef _WIN32
#include <unistd.h>
#endif

int LLVMFuzzerInitialize([[maybe_unused]] int *argc, [[maybe_unused]] char ***argv)
{
    fuzz_preparar("fuzz_guardados");
#ifdef _WIN32
    mkdir("Importaciones");
    mkdir("langs");
#else
    mkdir("Importaciones", 0700);
    mkdir("langs", 0700);
#endif
    return 0;
}

static void deshacer(void)
{
    (void)undo_ejecutar();
}

int LLVMFuzzerTestOneInput(const uint8_t *datos, size_t largo)
{
    if (largo < 1)
    {
        return 0;
    }
    const uint8_t *resto = datos + 1;
    size_t n = largo - 1;
    fuzz_antes();
    switch (datos[0] % 4)
    {
    case 0:
        fuzz_archivo(get_export_dir(), "undo_history.json", resto, n);
        undo_cargar();
        undo_mostrar_historial();
        mono_guion(deshacer, "s\n\n");
        break;
    case 1:
        fuzz_archivo("Importaciones", "recordatorios.json", resto, n);
        mono_guion(menu_recordatorios, "2\n\n\n0\n");
        break;
    case 2:
        fuzz_archivo(get_import_dir(), "colecciones_inventario.json", resto, n);
        mono_guion(menu_colecciones_inventario, "11\n\ns\n\n\n0\n");
        break;
    default:
        fuzz_archivo("langs", "xx.json", resto, n);
        lang_set("xx");
        (void)tr("menu_exit");
        (void)lang_init();
        break;
    }
    fuzz_despues();
    return 0;
}
