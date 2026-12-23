/* Validacion y conversion de textos: fechas, nombres, rutas, URL y lineas sueltas. */
#include "fuzz.h"

#include "import.h"
#include "sync.h"
#include "sync_internal.h"
#include "utils.h"
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerInitialize([[maybe_unused]] int *argc, [[maybe_unused]] char ***argv)
{
    fuzz_preparar("fuzz_textos");
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *datos, size_t largo)
{
    if (largo < 1 || largo > 4096)
    {
        return 0;
    }
    /* El primer byte elige el tamano del destino: los chicos son los que fallan. */
    size_t tam = (size_t)datos[0] % 64 + 1;
    char *texto = fuzz_texto(datos + 1, largo - 1);
    char *salida = malloc(tam);
    if (!salida)
    {
        abort();
    }

    salida[0] = '\0';
    format_date_for_display(texto, salida, (int)tam);
    salida[0] = '\0';
    format_date_with_weekday_for_display(texto, salida, (int)tam);
    salida[0] = '\0';
    convert_display_date_to_storage(texto, salida, (int)tam);
    salida[0] = '\0';
    sanitizar_ascii_basico(texto, salida, tam);
    salida[0] = '\0';
    app_get_file_extension(texto, salida, tam);
    salida[0] = '\0';
    app_get_file_name_from_path(texto, salida, tam);
    salida[0] = '\0';
    sync_normalizar_url(texto, salida, tam);
    sync_texto_copiar(salida, tam, texto);

    (void)sync_texto_seguro(texto);
    (void)sync_url_esquema_permitido(texto);
    (void)app_is_path_safe_for_shell(texto);
    (void)html_texto(texto);
    (void)remover_tildes(texto);

    char nombre[256] = "";
    int id = 0;
    (void)import_test_parse_camiseta(texto, datos[0] & 1, &id, nombre, sizeof(nombre));

    trim_whitespace(texto);
    sync_recortar(texto);
    free(salida);
    free(texto);
    return 0;
}
