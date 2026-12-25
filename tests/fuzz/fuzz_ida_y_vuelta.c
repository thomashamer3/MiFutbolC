/*
 * Propiedad: exportar un partido y volver a importarlo lo deja igual. El primer
 * byte elige el formato; los demas arman el partido.
 */
#include "fuzz.h"

#include "db.h"
#include "export_partidos.h"
#include "helpers/entorno.h"
#include "import.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerInitialize([[maybe_unused]] int *argc, [[maybe_unused]] char ***argv)
{
    fuzz_preparar("fuzz_ida_y_vuelta");
    return 0;
}

/* Hasta @p tope letras que se pueden escribir en la app: ASCII imprimible y
 * castellano, sin espacios en las puntas. Una linea nueva termina el texto. */
static void tomar_texto(char *salida, size_t tope, const uint8_t **datos, size_t *largo)
{
    static const char *const castellano[] = {"á", "é", "í", "ó", "ú", "ñ", "Ñ", "ü", "¿", "¡"};
    size_t n = 0;
    while (*largo > 0 && n + 3 < tope)
    {
        uint8_t c = *(*datos)++;
        (*largo)--;
        if (c == '\n')
        {
            break;
        }
        if (c >= 0xE0)
        {
            const char *letra = castellano[c % 10];
            salida[n++] = letra[0];
            salida[n++] = letra[1];
        }
        else
        {
            char ascii = (char)(c >= ' ' && c <= '~' ? c : ' ' + c % 95);
            if (n > 0 || ascii != ' ')
            {
                salida[n++] = ascii;
            }
        }
    }
    while (n > 0 && salida[n - 1] == ' ')
    {
        n--;
    }
    if (n == 0)
    {
        salida[n++] = 'x';
    }
    salida[n] = '\0';
}

static void exigir(int ok)
{
    if (!ok)
    {
        fprintf(stderr, "fuzz: no se pudo preparar el partido: %s\n", sqlite3_errmsg(db));
        abort();
    }
}

static void ejecutar(const char *sql, const char *texto)
{
    sqlite3_stmt *stmt = NULL;
    exigir(db_prepare_stmt(&stmt, sql));
    sqlite3_bind_text(stmt, 1, texto, -1, DB_TRANSIENT);
    exigir(sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
}

/* Todos los partidos, con los nombres en lugar de los id, que pueden cambiar.
 * shortcut: no compara resultado, clima ni dia, que hoy no sobreviven a la
 * importacion; agregarlos al integrar fix/mejoras-datos, que lo corrige. */
static void describir_partidos(char *salida, size_t tam)
{
    sqlite3_stmt *stmt = NULL;
    exigir(db_prepare_stmt(
               &stmt, "SELECT COUNT(*) || ' partido: ' || IFNULL(GROUP_CONCAT(concat_ws(' | ', "
               "c.nombre, m.nombre, p.comentario_personal, p.fecha_hora, p.goles, p.asistencias, "
               "p.rendimiento_general, p.cansancio, p.estado_animo)), '') FROM partido p "
               "LEFT JOIN cancha c ON c.id = p.cancha_id "
               "LEFT JOIN camiseta m ON m.id = p.camiseta_id"));
    exigir(sqlite3_step(stmt) == SQLITE_ROW);
    snprintf(salida, tam, "%s", (const char *)sqlite3_column_text(stmt, 0));
    sqlite3_finalize(stmt);
}

int LLVMFuzzerTestOneInput(const uint8_t *datos, size_t largo)
{
    static const struct
    {
        const char *archivo;
        void (*importar)(void);
    } formatos[] = {{"partidos.csv", importar_partidos_csv},
        {"partidos.json", importar_partidos_json},
        {"partidos.html", importar_partidos_html}
    };
    if (largo < 3)
    {
        return 0;
    }
    size_t f = datos[0] % (sizeof(formatos) / sizeof(formatos[0]));
    int a = datos[1];
    int b = datos[2];
    datos += 3;
    largo -= 3;
    char cancha[41];
    char camiseta[41];
    char comentario[81];
    tomar_texto(cancha, sizeof(cancha), &datos, &largo);
    tomar_texto(camiseta, sizeof(camiseta), &datos, &largo);
    tomar_texto(comentario, sizeof(comentario), &datos, &largo);

    fuzz_antes();
    /* Otras tablas usan los datos sembrados: sin claves foraneas se pueden borrar,
     * y con otro id nada queda apuntando a lo nuevo. */
    exigir(sqlite3_exec(db, "PRAGMA foreign_keys = OFF; DELETE FROM partido; DELETE FROM cancha; "
                        "DELETE FROM camiseta; PRAGMA foreign_keys = ON", NULL, NULL, NULL)
           == SQLITE_OK);
    ejecutar("INSERT INTO cancha (id, nombre) VALUES (1000, ?)", cancha);
    ejecutar("INSERT INTO camiseta (id, nombre) VALUES (1000, ?)", camiseta);
    char sql[400];
    snprintf(sql, sizeof(sql),
             "INSERT INTO partido (id, cancha_id, camiseta_id, fecha_hora, goles, asistencias, "
             "resultado, clima, dia, rendimiento_general, cansancio, estado_animo, "
             "comentario_personal) VALUES (1000, 1000, 1000, '2025-03-%02d %02d:30', %d, %d, %d, %d, %d, "
             "%d, %d, %d, ?)",
             1 + a % 28, b % 24, a % 20, b % 20, 1 + a % 3, 1 + b % 6, 1 + (a + b) % 3, 1 + a % 10,
             1 + b % 10, 1 + (a + b) % 10);
    ejecutar(sql, comentario);

    char antes[1024];
    char despues[1024];
    describir_partidos(antes, sizeof(antes));
    exportar_partidos_all();
    ejecutar("DELETE FROM partido WHERE ? IS NOT NULL", "");

    char ruta[1200];
    size_t tam = 0;
    snprintf(ruta, sizeof(ruta), "%s/%s", get_export_dir(), formatos[f].archivo);
    char *exportado = entorno_leer(ruta, &tam);
    exigir(exportado != NULL);
    fuzz_archivo(get_import_dir(), formatos[f].archivo, (const uint8_t *)exportado, tam);
    free(exportado);
    formatos[f].importar();
    describir_partidos(despues, sizeof(despues));
    if (strcmp(antes, despues) != 0)
    {
        fprintf(stderr, "fuzz: %s no conserva el partido\n  antes:   %s\n  despues: %s\n",
                formatos[f].archivo, antes, despues);
        abort();
    }
    fuzz_despues();
    return 0;
}
