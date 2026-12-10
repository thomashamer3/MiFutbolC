#include "camiseta.h"
#include "ascii_charts.h"
#include "db.h"
#include "export_camisetas.h"
#include "estilo.h"
#include "menu.h"
#include "partido.h"
#include "settings.h"
#include "utils.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef _WIN32
#include <spawn.h>
#include <sys/wait.h>
#endif

static int preparar_stmt(sqlite3_stmt **stmt, const char *sql);
static void listar_camisetas_simple(void);
static int cargar_imagen_para_camiseta_id(int id);

#ifndef _WIN32
extern char **environ;

static int run_command_posix_argv(const char *const argv[])
{
    if (!argv || !argv[0] || argv[0][0] == '\0')
    {
        return 0;
    }

    pid_t pid = (pid_t)0;
    if (posix_spawnp(&pid, argv[0], NULL, NULL, (char *const *)argv, environ) != 0)
    {
        return 0;
    }

    int status = 0;
    if (waitpid(pid, &status, 0) < 0)
    {
        return 0;
    }

    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static int is_safe_package_name(const char *package_name)
{
    if (!package_name || package_name[0] == '\0')
    {
        return 0;
    }

    const unsigned char *p = (const unsigned char *)package_name;
    while (*p != '\0')
    {
        if (!(isalnum(*p) || *p == '_' || *p == '-' || *p == '+' || *p == '.'))
        {
            return 0;
        }
        p++;
    }

    return 1;
}
#endif

static void asegurar_fila_settings(void)
{
    sqlite3_exec(db,
                 "INSERT OR IGNORE INTO settings(id, theme, language, mode, "
                 "text_size, image_viewer) "
                 "VALUES(1, 0, 0, 0, 1, '');",
                 NULL, NULL, NULL);
}

static int obtener_visor_preferido(char *buffer, size_t size)
{
    if (!buffer || size == 0)
    {
        return 0;
    }

    asegurar_fila_settings();

    sqlite3_stmt *stmt;
    if (!preparar_stmt(&stmt, "SELECT image_viewer FROM settings WHERE id = 1"))
    {
        return 0;
    }

    int flag = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const unsigned char *flag_char = sqlite3_column_text(stmt, 0);
        if (flag_char && strncpy_s(buffer, size, (const char *)flag_char, _TRUNCATE) == 0)
        {
            trim_whitespace(buffer);
            flag = 1;
        }
    }

    sqlite3_finalize(stmt);
    return flag;
}

static int guardar_visor_preferido(const char *viewer)
{
    asegurar_fila_settings();

    sqlite3_stmt *stmt;
    if (!preparar_stmt(&stmt, "UPDATE settings SET image_viewer = ? WHERE id = 1"))
    {
        return 0;
    }

    sqlite3_bind_text(stmt, 1, viewer ? viewer : "", -1, DB_TRANSIENT);
    int result = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return result == SQLITE_DONE;
}

#ifndef _WIN32
static int instalar_paquete_linux(const char *package_name)
{
    if (!is_safe_package_name(package_name))
    {
        return 0;
    }

    if (app_command_exists("apt-get"))
    {
        const char *update_argv[] = {"sudo", "apt-get", "update", NULL};
        const char *install_argv[] = {"sudo", "apt-get", "install", "-y", package_name, NULL};
        return run_command_posix_argv(update_argv) && run_command_posix_argv(install_argv);
    }

    if (app_command_exists("dnf"))
    {
        const char *argv[] = {"sudo", "dnf", "install", "-y", package_name, NULL};
        return run_command_posix_argv(argv);
    }

    if (app_command_exists("pacman"))
    {
        const char *argv[] = {"sudo", "pacman", "-Sy", "--noconfirm", package_name, NULL};
        return run_command_posix_argv(argv);
    }

    if (app_command_exists("zypper"))
    {
        const char *argv[] = {"sudo", "zypper", "--non-interactive", "install", package_name, NULL};
        return run_command_posix_argv(argv);
    }

    return 0;
}
#endif

static int construir_ruta_absoluta_imagen_por_id(int id, char *ruta_absoluta, size_t size)
{
    if (!ruta_absoluta || size == 0)
    {
        return 0;
    }

    char ruta_db[300] = {0};
    if (!db_get_image_path_by_id("camiseta", id, ruta_db, sizeof(ruta_db)))
    {
        return 0;
    }

    return db_resolve_image_absolute_path(ruta_db, ruta_absoluta, size);
}

#ifdef _WIN32
static int abrir_con_visor_configurado_windows(const char *ruta)
{
    char viewer[64] = {0};

    obtener_visor_preferido(viewer, sizeof(viewer));
    if (viewer[0] == '\0' || _stricmp(viewer, "auto") == 0)
    {
        return 0;
    }
    if (_stricmp(viewer, "mspaint") == 0)
    {
        return app_open_with_command("mspaint", ruta);
    }

    printf("%s %s\n", get_text("camiseta_visor_no_soportado_windows"), viewer);
    return 0;
}
#else
static const char *resolver_visor_configurado(const char *viewer)
{
    if (viewer[0] == '\0' || strcmp(viewer, "auto") == 0)
    {
        return NULL;
    }
    if (app_command_exists(viewer))
    {
        return viewer;
    }

    printf("%s %s\n", get_text("camiseta_visor_no_instalado"), viewer);
    return NULL;
}

static const char *elegir_visor_disponible(void)
{
    static const char *const visores[] = {"xdg-open", "gio", "feh", "eog", "gwenview", NULL};

    for (int i = 0; visores[i] != NULL; i++)
    {
        if (app_command_exists(visores[i]))
        {
            return visores[i];
        }
    }
    return NULL;
}

static const char *instalar_visor_alternativo(const char *viewer)
{
    if (!confirmar(get_text("camiseta_instalar_visor_prompt")))
    {
        return NULL;
    }

    printf("%s", get_text("camiseta_instalando_visor"));
    if (!instalar_paquete_linux("feh"))
    {
        printf("%s", get_text("camiseta_no_instalar_visor"));
        return NULL;
    }

    if (viewer[0] == '\0' || strcmp(viewer, "auto") == 0)
    {
        guardar_visor_preferido("feh");
    }
    return "feh";
}
#endif

static int abrir_imagen_en_sistema(const char *ruta)
{
    if (!ruta || ruta[0] == '\0')
    {
        return 0;
    }
    if (!app_validate_file_exists(ruta))
    {
        return 0;
    }

#ifdef _WIN32
    if (abrir_con_visor_configurado_windows(ruta))
    {
        return 1;
    }
    if (app_open_with_default_app(ruta))
    {
        return 1;
    }
    return app_open_with_command("mspaint", ruta);
#else
    char viewer[64] = {0};
    const char *visor;

    obtener_visor_preferido(viewer, sizeof(viewer));
    visor = resolver_visor_configurado(viewer);
    if (!visor)
    {
        visor = elegir_visor_disponible();
    }
    if (!visor)
    {
        visor = instalar_visor_alternativo(viewer);
    }
    if (!visor)
    {
        return 0;
    }
    return app_open_with_command(visor, ruta);
#endif
}

static void configurar_visor_preferido_imagen(void)
{
    clear_screen();
    print_header(get_text("camiseta_config_visor_titulo"));

    char actual[64] = {0};
    obtener_visor_preferido(actual, sizeof(actual));
    printf("%s %s\n", get_text("camiseta_visor_actual"),
           actual[0] ? actual : "auto");

    fputs(get_text("camiseta_visor_escribir"), stdout);
#ifdef _WIN32
    fputs(get_text("camiseta_visor_opciones_windows"), stdout);
#else
    printf("%s", get_text("camiseta_visor_opciones_linux"));
#endif

    char nuevo[64] = {0};
    input_string(get_text("camiseta_visor_input"), nuevo, (int)sizeof(nuevo));
    trim_whitespace(nuevo);

    if (nuevo[0] == '\0')
    {
        printf("No se realizaron cambios.\n");
        pause_console();
        return;
    }

#ifdef _WIN32
    if (_stricmp(nuevo, "auto") != 0 && _stricmp(nuevo, "mspaint") != 0)
    {
        printf("Visor no soportado en Windows. Usa 'auto' o 'mspaint'.\n");
        pause_console();
        return;
    }
#else
    if (strcasecmp(nuevo, "auto") != 0 && !app_command_exists(nuevo))
    {
        printf("No se encontro ese comando en el sistema.\n");
        pause_console();
        return;
    }
#endif

    const char *valor =
#ifdef _WIN32
        (_stricmp(nuevo, "auto") == 0) ? "" : nuevo;
#else
        (strcasecmp(nuevo, "auto") == 0) ? "" : nuevo;
#endif

    if (!guardar_visor_preferido(valor))
    {
        ui_error("No se pudo guardar la configuracion del visor.\n");
        pause_console();
        return;
    }

    printf("Visor guardado: %s\n", valor[0] ? valor : "auto");
    pause_console();
}

static int pedir_imagen_camiseta_y_resolver_ruta(char *ruta_absoluta, size_t size)
{
    if (!hay_registros("camiseta"))
    {
        mostrar_no_hay_registros("camisetas");
        return 0;
    }

    listar_camisetas_simple();
    int id = input_int("\nID de camiseta (0 para cancelar): ");
    if (id == 0)
    {
        return 0;
    }

    if (!existe_id("camiseta", id))
    {
        ui_error("ID inexistente.\n");
        return 0;
    }

    if (!construir_ruta_absoluta_imagen_por_id(id, ruta_absoluta, size))
    {
        printf("No se encontro imagen cargada en disco para esa camiseta.\n");
        return 0;
    }

    return 1;
}

static void previsualizar_imagen_camiseta_consola(void)
{
    clear_screen();
    print_header("PREVISUALIZAR IMAGEN (CONSOLA)");

    char ruta_absoluta[1200] = {0};
    if (!pedir_imagen_camiseta_y_resolver_ruta(ruta_absoluta, sizeof(ruta_absoluta)))
    {
        pause_console();
        return;
    }

    if (!app_validate_file_exists(ruta_absoluta))
    {
        ui_error("Ruta de imagen invalida o no existe.\n");
        pause_console();
        return;
    }

#ifdef _WIN32
    (void)ruta_absoluta;
    printf("La previsualizacion en consola con 'chafa' solo esta disponible en "
           "Linux/macOS.\n");
#else
    if (!app_command_exists("chafa"))
    {
        if (!confirmar("No se detecto 'chafa'. Desea instalarlo automaticamente?"))
        {
            pause_console();
            return;
        }

        printf("Instalando 'chafa'...\n");
        if (!instalar_paquete_linux("chafa"))
        {
            ui_error("No se pudo instalar 'chafa'.\n");
            pause_console();
            return;
        }
    }

    const char *chafa_argv[] = {"chafa", "--size", "80x40", ruta_absoluta, NULL};
    if (!run_command_posix_argv(chafa_argv))
    {
        ui_error("No se pudo previsualizar con chafa.\n");
        pause_console();
        return;
    }
#endif

    pause_console();
}

static void probar_visor_imagen_actual(void)
{
    clear_screen();
    print_header("PROBAR VISOR DE IMAGEN");

    char ruta_absoluta[1200] = {0};
    if (!pedir_imagen_camiseta_y_resolver_ruta(ruta_absoluta, sizeof(ruta_absoluta)))
    {
        pause_console();
        return;
    }

    if (!abrir_imagen_en_sistema(ruta_absoluta))
    {
        ui_error("No se pudo abrir la imagen con el visor actual.\n");
        pause_console();
        return;
    }

    ui_exito("Visor ejecutado correctamente.\n");
    pause_console();
}

static void menu_ajustes_imagen_camiseta(void)
{
    MenuItem items[] = {{1, "Configurar visor", &configurar_visor_preferido_imagen},
        {2, "Probar visor", &probar_visor_imagen_actual},
        {3, "Previsualizar en consola", &previsualizar_imagen_camiseta_consola},
        {0, "Volver", NULL}
    };
    ejecutar_menu("AJUSTES IMAGEN", items, 4);
}

static int preparar_stmt(sqlite3_stmt **stmt, const char *sql)
{
    return db_prepare_stmt(stmt, sql);
}

/* COUNT(*) de @p sql con ?1 = @p camiseta_id; -1 ante error. */
static int contar_por_camiseta(const char *sql, int camiseta_id)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt(&stmt, sql))
    {
        return -1;
    }

    sqlite3_bind_int(stmt, 1, camiseta_id);
    int count = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        count = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return count;
}

static int contar_partidos_por_camiseta(int camiseta_id)
{
    return contar_por_camiseta("SELECT COUNT(*) FROM partido WHERE camiseta_id = ?", camiseta_id);
}

static int contar_lesiones_por_camiseta(int camiseta_id)
{
    return contar_por_camiseta("SELECT COUNT(*) FROM lesion WHERE camiseta_id = ?", camiseta_id);
}

static int camiseta_esta_activa(int camiseta_id)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt(&stmt, "SELECT IFNULL(activa, 1) FROM camiseta WHERE id = ?"))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, camiseta_id);
    int activa = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        activa = sqlite3_column_int(stmt, 0) == 1;
    }
    sqlite3_finalize(stmt);
    return activa;
}

static int
actualizar_estado_camiseta(int camiseta_id, // NOLINT(bugprone-easily-swappable-parameters)
                           int activa)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt(&stmt, "UPDATE camiseta SET activa = ? WHERE id = ?"))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, activa ? 1 : 0);
    sqlite3_bind_int(stmt, 2, camiseta_id);
    int flag = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return flag;
}

static void listar_camisetas_excluyendo(int camiseta_excluida)
{
    sqlite3_stmt *stmt;

    if (!preparar_stmt(&stmt, "SELECT id, nombre FROM camiseta WHERE id <> ? AND "
                       "IFNULL(activa, 1) = 1 ORDER BY id"))
    {
        ui_error("Error al consultar la base de datos.\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, camiseta_excluida);

    int hay = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        ui_printf_centered_line("%d - %s", sqlite3_column_int(stmt, 0),
                                sqlite3_column_text(stmt, 1));
        hay = 1;
    }

    if (!hay)
    {
        mostrar_no_hay_registros("camisetas destino");
    }
    sqlite3_finalize(stmt);
}

static int confirmar_borrado_irreversible_camiseta(int camiseta_id, const char *detalle)
{
    char esperado[64] = {0};
    char ingreso[64] = {0};

    printf("\n================ ADVERTENCIA =================\n");
    printf("Esta operacion es IRREVERSIBLE.\n");
    if (detalle && detalle[0] != '\0')
    {
        printf("%s\n", detalle);
    }
    printf("=============================================\n\n");

    if (!confirmar("Desea continuar?"))
    {
        return 0;
    }

    snprintf(esperado, sizeof(esperado), "BORRAR CAMISETA %d", camiseta_id);
    printf("Para confirmar, escriba exactamente: %s\n", esperado);
    input_string("Confirmacion: ", ingreso, sizeof(ingreso));
    trim_whitespace(ingreso);

    if (strcmp(ingreso, esperado) != 0)
    {
        ui_aviso("Confirmacion incorrecta. Operacion cancelada.\n");
        pause_console();
        return 0;
    }

    return 1;
}

/* Motivo del ultimo borrado fallido: se guarda antes del ROLLBACK, que pisa
 * el mensaje de sqlite3_errmsg con "not an error". */
static char g_motivo_borrado[256];

static void anotar_motivo_borrado(const char *motivo)
{
    if (!g_motivo_borrado[0])
    {
        snprintf(g_motivo_borrado, sizeof(g_motivo_borrado), "%s", motivo);
    }
}

/* Ejecuta @p sql con ?1 = @p a y, si lo usa, ?2 = @p b. Con @p exigir_cambios,
 * 0 filas afectadas cuenta como error. */
static int ejecutar_paso_borrado(const char *sql, int a, int b, int exigir_cambios)
{
    sqlite3_stmt *stmt = NULL;
    if (!preparar_stmt(&stmt, sql))
    {
        anotar_motivo_borrado(sqlite3_errmsg(db));
        return 0;
    }
    sqlite3_bind_int(stmt, 1, a);
    if (sqlite3_bind_parameter_count(stmt) > 1)
    {
        sqlite3_bind_int(stmt, 2, b);
    }
    int rc = sqlite3_step(stmt);
    int ok = rc == SQLITE_DONE && (!exigir_cambios || sqlite3_changes(db) > 0);
    if (!ok)
    {
        anotar_motivo_borrado(rc == SQLITE_DONE ? "la camiseta no existe" : sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
    return ok;
}

/*
 * Elimina la camiseta en un SAVEPOINT: con @p destino > 0 le pasa sus partidos
 * y lesiones; si no, borra sus partidos (y sus gastos si @p borrar_gastos) y sus
 * lesiones. Si algo falla no se borra nada y el motivo queda en g_motivo_borrado.
 */
static int eliminar_camiseta_en_transaccion(int camiseta_id, int destino, int borrar_gastos)
{
    g_motivo_borrado[0] = '\0';
    if (sqlite3_exec(db, "SAVEPOINT camiseta_eliminar", NULL, NULL, NULL) != SQLITE_OK)
    {
        anotar_motivo_borrado(sqlite3_errmsg(db));
        return 0;
    }

    int ok;
    if (destino > 0)
    {
        ok = ejecutar_paso_borrado("UPDATE partido SET camiseta_id = ?2 WHERE camiseta_id = ?1",
                                   camiseta_id, destino, 0) &&
             ejecutar_paso_borrado("UPDATE lesion SET camiseta_id = ?2 WHERE camiseta_id = ?1",
                                   camiseta_id, destino, 0);
    }
    else
    {
        ok = partido_eliminar_todos_por("camiseta_id", camiseta_id, borrar_gastos);
        if (!ok)
        {
            anotar_motivo_borrado(partido_error_eliminar());
        }
    }

    /* foreign_keys esta apagado: el ON DELETE SET NULL de inventario_item no corre solo. */
    ok = ok &&
         ejecutar_paso_borrado("DELETE FROM lesion WHERE camiseta_id = ?", camiseta_id, 0, 0) &&
         ejecutar_paso_borrado("UPDATE inventario_item SET camiseta_id = NULL WHERE camiseta_id = ?",
                               camiseta_id, 0, 0) &&
         ejecutar_paso_borrado("DELETE FROM camiseta WHERE id = ?", camiseta_id, 0, 1);

    if (!ok)
    {
        sqlite3_exec(db, "ROLLBACK TO camiseta_eliminar", NULL, NULL, NULL);
    }
    sqlite3_exec(db, "RELEASE camiseta_eliminar", NULL, NULL, NULL);
    return ok;
}

static void solicitar_nombre_camiseta(const char *prompt, char *buffer, int size)
{
    while (1)
    {
        input_string_extended(prompt, buffer, size);
        trim_whitespace(buffer);

        if (buffer[0] != '\0' || feof(stdin))
        {
            return;
        }
        printf("El nombre no puede estar vacio.\n");
    }
}

typedef struct
{
    char nombre[100];
    char color_principal[50];
    char color_secundario[50];
    char marca[60];
    char modelo[80];
    char temporada[40];
    char estado_fisico[40];
    char fecha_compra[20];
    int costo_centavos;
    char observaciones[240];
    char proveedor[120];
    int fue_regalo;
    char regalo_de[100];
    int activa;
} CamisetaInfoDetalle;

static const char *texto_o_defecto(const char *valor, const char *defecto)
{
    if (valor && valor[0] != '\0')
    {
        return valor;
    }
    return defecto;
}

static void solicitar_campo_no_vacio(const char *prompt, char *buffer, int size)
{
    while (1)
    {
        input_string_extended(prompt, buffer, size);
        trim_whitespace(buffer);

        if (buffer[0] != '\0' || feof(stdin))
        {
            return;
        }

        printf("El campo no puede estar vacio.\n");
    }
}

static int solicitar_si_no(const char *titulo)
{
    while (1)
    {
        printf("%s\n", titulo);
        printf("1) Si\n");
        printf("2) No\n");
        int opcion = input_int("Opcion: ");
        if (opcion == 1)
        {
            return 1;
        }
        if (opcion == 2 || (opcion == -1 && feof(stdin)))
        {
            return 0;
        }
        ui_error("Opcion invalida.\n");
    }
}

static void solicitar_estado_fisico(char *buffer, int size)
{
    while (1)
    {
        printf("Estado fisico de la camiseta:\n");
        printf("1) Nueva\n");
        printf("2) Buena\n");
        printf("3) Desgastada\n");
        printf("4) Rota\n");
        printf("5) Otra\n");

        int opcion = input_int("Opcion: ");
        switch (opcion)
        {
        case 1:
            snprintf(buffer, size, "Nueva");
            return;
        case 2:
            snprintf(buffer, size, "Buena");
            return;
        case 3:
            snprintf(buffer, size, "Desgastada");
            return;
        case 4:
            snprintf(buffer, size, "Rota");
            return;
        case 5:
            solicitar_campo_no_vacio("Estado fisico (texto): ", buffer, size);
            return;
        default:
            if (opcion == -1 && feof(stdin))
            {
                buffer[0] = '\0';
                return;
            }
            ui_error("Opcion invalida.\n");
            break;
        }
    }
}

static int solicitar_costo_centavos(const char *prompt)
{
    while (1)
    {
        double monto = input_double(prompt);
        if (monto < 0.0)
        {
            if (feof(stdin))
            {
                return 0;
            }
            printf("El monto no puede ser negativo.\n");
            continue;
        }
        return (int)(monto * 100.0 + 0.5);
    }
}

static int cargar_info_camiseta_detalle(int id, CamisetaInfoDetalle *info)
{
    if (!info)
    {
        return 0;
    }

    sqlite3_stmt *stmt;
    if (!preparar_stmt(&stmt, "SELECT nombre, IFNULL(color_principal, ''), "
                       "IFNULL(color_secundario, ''), IFNULL(marca, ''), "
                       "IFNULL(modelo, ''), IFNULL(temporada, ''), IFNULL(estado_fisico, "
                       "''), IFNULL(fecha_compra, ''), "
                       "IFNULL(costo_centavos, 0), IFNULL(observaciones, ''), "
                       "IFNULL(proveedor, ''), "
                       "IFNULL(fue_regalo, 0), IFNULL(regalo_de, ''), IFNULL(activa, 1) "
                       "FROM camiseta WHERE id = ?"))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, id);
    if (sqlite3_step(stmt) != SQLITE_ROW)
    {
        sqlite3_finalize(stmt);
        return 0;
    }

    snprintf(info->nombre, sizeof(info->nombre), "%s", (const char *)sqlite3_column_text(stmt, 0));
    snprintf(info->color_principal, sizeof(info->color_principal), "%s",
             (const char *)sqlite3_column_text(stmt, 1));
    snprintf(info->color_secundario, sizeof(info->color_secundario), "%s",
             (const char *)sqlite3_column_text(stmt, 2));
    snprintf(info->marca, sizeof(info->marca), "%s", (const char *)sqlite3_column_text(stmt, 3));
    snprintf(info->modelo, sizeof(info->modelo), "%s", (const char *)sqlite3_column_text(stmt, 4));
    snprintf(info->temporada, sizeof(info->temporada), "%s",
             (const char *)sqlite3_column_text(stmt, 5));
    snprintf(info->estado_fisico, sizeof(info->estado_fisico), "%s",
             (const char *)sqlite3_column_text(stmt, 6));
    snprintf(info->fecha_compra, sizeof(info->fecha_compra), "%s",
             (const char *)sqlite3_column_text(stmt, 7));
    info->costo_centavos = sqlite3_column_int(stmt, 8);
    snprintf(info->observaciones, sizeof(info->observaciones), "%s",
             (const char *)sqlite3_column_text(stmt, 9));
    snprintf(info->proveedor, sizeof(info->proveedor), "%s",
             (const char *)sqlite3_column_text(stmt, 10));
    info->fue_regalo = sqlite3_column_int(stmt, 11) == 1;
    snprintf(info->regalo_de, sizeof(info->regalo_de), "%s",
             (const char *)sqlite3_column_text(stmt, 12));
    info->activa = sqlite3_column_int(stmt, 13) == 1;

    sqlite3_finalize(stmt);
    return 1;
}

static int camiseta_necesita_completar_info(const CamisetaInfoDetalle *info)
{
    if (!info)
    {
        return 0;
    }

    return info->color_principal[0] == '\0' && info->color_secundario[0] == '\0' &&
           info->marca[0] == '\0' && info->modelo[0] == '\0' && info->temporada[0] == '\0' &&
           info->estado_fisico[0] == '\0' && info->fecha_compra[0] == '\0' &&
           info->costo_centavos == 0 && info->observaciones[0] == '\0' &&
           info->proveedor[0] == '\0' && info->fue_regalo == 0 && info->regalo_de[0] == '\0';
}

static int completar_informacion_camiseta(int id)
{
    char color_principal[50];
    char color_secundario[50];
    char marca[60];
    char modelo[80];
    char temporada[40];
    char estado_fisico[40];
    char fecha_compra[20];
    int costo_centavos;
    char observaciones[240];
    char proveedor[120];
    int fue_regalo;
    char regalo_de[100] = {0};

    solicitar_campo_no_vacio("Color principal: ", color_principal, sizeof(color_principal));
    solicitar_campo_no_vacio("Color secundario: ", color_secundario, sizeof(color_secundario));
    solicitar_campo_no_vacio("Marca: ", marca, sizeof(marca));
    solicitar_campo_no_vacio("Modelo: ", modelo, sizeof(modelo));
    solicitar_campo_no_vacio("Temporada (ej: 2026): ", temporada, sizeof(temporada));
    solicitar_estado_fisico(estado_fisico, sizeof(estado_fisico));
    solicitar_campo_no_vacio("Fecha de compra (ej: 2026-04-22): ", fecha_compra,
                             sizeof(fecha_compra));
    costo_centavos = solicitar_costo_centavos("Costo de compra: ");
    input_string_extended("Observaciones: ", observaciones, sizeof(observaciones));
    trim_whitespace(observaciones);
    solicitar_campo_no_vacio("Proveedor: ", proveedor, sizeof(proveedor));
    fue_regalo = solicitar_si_no("Fue un regalo?");
    if (fue_regalo)
    {
        solicitar_campo_no_vacio("Regalo de (ej: Ivan): ", regalo_de, sizeof(regalo_de));
    }
    if (feof(stdin))
    {
        return 0;
    }

    sqlite3_stmt *stmt;
    if (!preparar_stmt(&stmt, "UPDATE camiseta SET color_principal = ?, color_secundario = "
                       "?, marca = ?, modelo = ?, "
                       "temporada = ?, estado_fisico = ?, fecha_compra = ?, "
                       "costo_centavos = ?, observaciones = ?, "
                       "proveedor = ?, fue_regalo = ?, regalo_de = ? WHERE id = ?"))
    {
        return 0;
    }

    sqlite3_bind_text(stmt, 1, color_principal, -1, // NOLINTNEXTLINE(performance-no-int-to-ptr)
                      DB_TRANSIENT);
    sqlite3_bind_text(stmt, 2, color_secundario, -1, // NOLINTNEXTLINE(performance-no-int-to-ptr)
                      DB_TRANSIENT);
    sqlite3_bind_text(stmt, 3, marca, -1, // NOLINTNEXTLINE(performance-no-int-to-ptr)
                      DB_TRANSIENT);
    sqlite3_bind_text(stmt, 4, modelo, -1, // NOLINTNEXTLINE(performance-no-int-to-ptr)
                      DB_TRANSIENT);
    sqlite3_bind_text(stmt, 5, temporada, -1, // NOLINTNEXTLINE(performance-no-int-to-ptr)
                      DB_TRANSIENT);
    sqlite3_bind_text(stmt, 6, estado_fisico, -1, // NOLINTNEXTLINE(performance-no-int-to-ptr)
                      DB_TRANSIENT);
    sqlite3_bind_text(stmt, 7, fecha_compra, -1, // NOLINTNEXTLINE(performance-no-int-to-ptr)
                      DB_TRANSIENT);
    sqlite3_bind_int(stmt, 8, costo_centavos);
    sqlite3_bind_text(stmt, 9, observaciones, -1, // NOLINTNEXTLINE(performance-no-int-to-ptr)
                      DB_TRANSIENT);
    sqlite3_bind_text(stmt, 10, proveedor, -1, // NOLINTNEXTLINE(performance-no-int-to-ptr)
                      DB_TRANSIENT);
    sqlite3_bind_int(stmt, 11, fue_regalo ? 1 : 0); // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 12, regalo_de, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 13, id);

    int flag = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return flag;
}

static void imprimir_info_camiseta_detalle(int id, const CamisetaInfoDetalle *info)
{
    int uso_partidos = contar_partidos_por_camiseta(id);
    if (uso_partidos < 0)
    {
        uso_partidos = 0;
    }

    printf("========================================\n");
    printf("ID                 : %d\n", id);
    printf("Nombre             : %s\n", texto_o_defecto(info->nombre, "(sin dato)"));
    printf("Color Principal    : %s\n", texto_o_defecto(info->color_principal, "(sin dato)"));
    printf("Color Secundario   : %s\n", texto_o_defecto(info->color_secundario, "(sin dato)"));
    printf("Marca              : %s\n", texto_o_defecto(info->marca, "(sin dato)"));
    printf("Modelo             : %s\n", texto_o_defecto(info->modelo, "(sin dato)"));
    printf("Temporada          : %s\n", texto_o_defecto(info->temporada, "(sin dato)"));
    printf("Estado Fisico      : %s\n", texto_o_defecto(info->estado_fisico, "(sin dato)"));
    printf("Fecha Compra       : %s\n", texto_o_defecto(info->fecha_compra, "(sin dato)"));
    printf("Costo Compra       : %.2f\n", (double)info->costo_centavos / 100.0);
    printf("Uso Acumulado      : %d partido(s)\n", uso_partidos);
    printf("Observaciones      : %s\n", texto_o_defecto(info->observaciones, "(sin dato)"));
    printf("Proveedor          : %s\n", texto_o_defecto(info->proveedor, "(sin dato)"));
    printf("Regalo             : %s\n", info->fue_regalo ? "SI" : "NO");
    if (info->fue_regalo)
    {
        printf("Regalo De          : %s\n", texto_o_defecto(info->regalo_de, "(sin dato)"));
    }
    printf("Estado             : %s\n", info->activa ? "ACTIVA" : "INACTIVA");
    printf("========================================\n");
}

static int listar_camisetas_con_info_pendiente(void)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt(&stmt, "SELECT id, nombre FROM camiseta ORDER BY id"))
    {
        ui_error("Error al consultar la base de datos.\n");
        return -1;
    }

    int pendientes = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int id = sqlite3_column_int(stmt, 0);
        const char *nombre = (const char *)sqlite3_column_text(stmt, 1);

        CamisetaInfoDetalle info;
        if (!cargar_info_camiseta_detalle(id, &info))
        {
            continue;
        }

        if (camiseta_necesita_completar_info(&info))
        {
            ui_printf_centered_line("%d - %s", id, nombre);
            pendientes++;
        }
    }

    sqlite3_finalize(stmt);
    return pendientes;
}

static void listar_camisetas_simple(void)
{
    sqlite3_stmt *stmt;

    if (!preparar_stmt(&stmt, "SELECT id, nombre, IFNULL(activa, 1) FROM camiseta ORDER BY id"))
    {
        ui_error("Error al consultar la base de datos.\n");
        return;
    }

    int hay = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *estado = sqlite3_column_int(stmt, 2) == 1 ? "ACTIVA" : "INACTIVA";
        ui_printf_centered_line("%d - %s [%s]", sqlite3_column_int(stmt, 0),
                                sqlite3_column_text(stmt, 1), estado);
        hay = 1;
    }

    if (!hay)
    {
        mostrar_no_hay_registros("camisetas cargadas");
    }
    sqlite3_finalize(stmt);
}

static void crear_camiseta_simple(void)
{
    char nombre[50];
    solicitar_nombre_camiseta("Nombre y Numero: ", nombre, sizeof(nombre));
    if (nombre[0] == '\0')
    {
        return;
    }

    long long id = obtener_siguiente_id("camiseta");

    sqlite3_stmt *stmt;
    if (!preparar_stmt(&stmt, "INSERT INTO camiseta(id, nombre) VALUES(?, ?)"))
    {
        ui_error("Error al crear la camiseta.\n");
        pause_console();
        return;
    }
    sqlite3_bind_int64(stmt, 1, id);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 2, nombre, -1, DB_TRANSIENT);
    int flag = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (flag == SQLITE_DONE)
    {
        char log_msg[256];
        snprintf(log_msg, sizeof(log_msg), "Creada camiseta id=%lld nombre=%.180s (simple)", id,
                 nombre);
        app_log_event("CAMISETA", log_msg);

        if (confirmar("Desea cargar imagen para esta camiseta ahora?") &&
                !cargar_imagen_para_camiseta_id((int)id))
        {
            ui_error("No se pudo cargar la imagen en este momento.\n");
        }

        mostrar_alerta_operacion("Camiseta", "Creada (Simple)", nombre);
    }
    else
    {
        char log_msg[256];
        snprintf(log_msg, sizeof(log_msg), "Error al crear camiseta nombre=%.180s (simple)",
                 nombre);
        app_log_event("CAMISETA", log_msg);
        ui_error("\nError al crear la camiseta en la base de datos.\n");
        pause_console();
    }
}

static void crear_camiseta_avanzada(void)
{
    CamisetaInfoDetalle info;

    char nombre[50];
    solicitar_nombre_camiseta("Nombre y Numero: ", nombre, sizeof(nombre));
    snprintf(info.nombre, sizeof(info.nombre), "%s", nombre);

    solicitar_campo_no_vacio("Color principal: ", info.color_principal,
                             sizeof(info.color_principal));
    solicitar_campo_no_vacio("Color secundario: ", info.color_secundario,
                             sizeof(info.color_secundario));
    solicitar_campo_no_vacio("Marca: ", info.marca, sizeof(info.marca));
    solicitar_campo_no_vacio("Modelo: ", info.modelo, sizeof(info.modelo));
    solicitar_campo_no_vacio("Temporada (ej: 2026): ", info.temporada, sizeof(info.temporada));
    solicitar_estado_fisico(info.estado_fisico, sizeof(info.estado_fisico));
    solicitar_campo_no_vacio("Fecha de compra (ej: 2026-04-22): ", info.fecha_compra,
                             sizeof(info.fecha_compra));
    info.costo_centavos = solicitar_costo_centavos("Costo de compra: ");
    input_string_extended("Observaciones: ", info.observaciones, sizeof(info.observaciones));
    trim_whitespace(info.observaciones);
    solicitar_campo_no_vacio("Proveedor: ", info.proveedor, sizeof(info.proveedor));
    info.fue_regalo = solicitar_si_no("Fue un regalo?");
    info.regalo_de[0] = '\0';
    if (info.fue_regalo)
    {
        solicitar_campo_no_vacio("Regalo de (ej: Ivan): ", info.regalo_de, sizeof(info.regalo_de));
    }
    if (feof(stdin))
    {
        return;
    }

    long long id = obtener_siguiente_id("camiseta");

    sqlite3_stmt *stmt;
    if (!preparar_stmt(&stmt, "INSERT INTO camiseta(id, nombre, color_principal, "
                       "color_secundario, marca, modelo, temporada, "
                       "estado_fisico, fecha_compra, costo_centavos, "
                       "observaciones, proveedor, fue_regalo, regalo_de) "
                       "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"))
    {
        ui_error("Error al crear la camiseta.\n");
        pause_console();
        return;
    }
    sqlite3_bind_int64(stmt, 1, id);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 2, info.nombre, -1, DB_TRANSIENT);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 3, info.color_principal, -1, DB_TRANSIENT);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 4, info.color_secundario, -1, DB_TRANSIENT);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 5, info.marca, -1, DB_TRANSIENT);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 6, info.modelo, -1, DB_TRANSIENT);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 7, info.temporada, -1, DB_TRANSIENT);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 8, info.estado_fisico, -1, DB_TRANSIENT);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 9, info.fecha_compra, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 10, info.costo_centavos);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 11, info.observaciones, -1, DB_TRANSIENT);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 12, info.proveedor, -1, DB_TRANSIENT);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_int(stmt, 13, info.fue_regalo ? 1 : 0);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    sqlite3_bind_text(stmt, 14, info.regalo_de, -1, DB_TRANSIENT);
    int flag = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (flag == SQLITE_DONE)
    {
        char log_msg[256];
        snprintf(log_msg, sizeof(log_msg), "Creada camiseta id=%lld nombre=%.180s (avanzada)", id,
                 nombre);
        app_log_event("CAMISETA", log_msg);

        int desea_cargar_imagen = confirmar("Desea cargar imagen para esta camiseta ahora?");
        if (desea_cargar_imagen)
        {
            if (!cargar_imagen_para_camiseta_id((int)id))
            {
                ui_error("No se pudo cargar la imagen en este momento.\n");
                snprintf(log_msg, sizeof(log_msg),
                         "Camiseta id=%lld creada, pero fallo carga de imagen inicial", id);
                app_log_event("CAMISETA", log_msg);
            }
            else
            {
                snprintf(log_msg, sizeof(log_msg), "Camiseta id=%lld creada con imagen inicial",
                         id);
                app_log_event("CAMISETA", log_msg);
            }
        }
        else
        {
            snprintf(log_msg, sizeof(log_msg),
                     "Camiseta id=%lld creada sin imagen inicial (opcional)", id);
            app_log_event("CAMISETA", log_msg);
        }

        mostrar_alerta_operacion("Camiseta", "Creada", nombre);
    }
    else
    {
        char log_msg[256];
        snprintf(log_msg, sizeof(log_msg), "Error al crear camiseta nombre=%.180s", nombre);
        app_log_event("CAMISETA", log_msg);
        ui_error("\nError al crear la camiseta en la base de datos.\n");
        pause_console();
    }
}

void crear_camiseta(void)
{
    clear_screen();
    print_header("CREAR CAMISETA");

    printf("Seleccione modo de carga:\n");
    printf("1) Carga Simple (Solo nombre y numero)\n");
    printf("2) Carga Avanzada (Nombre y todos los datos)\n");
    printf("0) Cancelar\n");
    int opcion = input_int("Opcion: ");
    if (opcion == 0)
    {
        return;
    }
    if (opcion == 1)
    {
        crear_camiseta_simple();
    }
    else if (opcion == 2)
    {
        crear_camiseta_avanzada();
    }
    else
    {
        ui_error("Opcion invalida.\n");
    }
}

static int cargar_imagen_para_camiseta_id(int id)
{
    return app_cargar_imagen_entidad(id, "camiseta", "mifutbol_imagen_sel.txt");
}

typedef struct
{
    const char *sep;
    int filtro_estado;
    int mejor_id;
    const char *where;
    const char *filtro_texto;
    /* Configuracion modificable con la opcion 6 del listado. */
    int orden;
    char *where_buf;
    size_t where_tam;
    char *sql_conteo;
    size_t conteo_tam;
    char *sql_pagina;
    size_t pagina_tam;
} CamisetaListadoCtx;

static const char *camiseta_order_clause(int orden)
{
    switch (orden)
    {
    case 2:
        return "ORDER BY c.nombre ASC, c.id ASC";
    case 3:
        return "ORDER BY total_partidos DESC, c.id ASC";
    case 4:
        return "ORDER BY total_goles DESC, c.id ASC";
    case 5:
        return "ORDER BY victorias DESC, c.id ASC";
    default:
        return "ORDER BY c.id ASC";
    }
}

static int camiseta_mejor_efectiva_id(const char *where_clause, const char *filtro_texto)
{
    char sql[1024];
    sqlite3_stmt *stmt = NULL;
    int id = -1;

    snprintf(sql, sizeof(sql),
             "SELECT c.id FROM camiseta c LEFT JOIN partido p ON c.id = p.camiseta_id %s"
             "GROUP BY c.id HAVING COUNT(p.id) > 0 "
             "ORDER BY (IFNULL(SUM(p.goles), 0) + IFNULL(SUM(p.asistencias), 0)) DESC LIMIT 1",
             where_clause);

    if (!preparar_stmt(&stmt, sql))
    {
        return -1;
    }

    if (filtro_texto)
    {
        sqlite3_bind_text(stmt, 1, filtro_texto, -1, DB_TRANSIENT);
    }

    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        id = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);
    return id;
}

static void render_camiseta_fila(sqlite3_stmt *stmt, void *ctx)
{
    const CamisetaListadoCtx *lista = (const CamisetaListadoCtx *)ctx;
    const char *sep = lista && lista->sep ? lista->sep : " | ";
    int id = sqlite3_column_int(stmt, 0);
    const char *nombre = (const char *)sqlite3_column_text(stmt, 1);
    int activa = sqlite3_column_int(stmt, 2);
    int partidos = sqlite3_column_int(stmt, 3);
    int goles = sqlite3_column_int(stmt, 4);
    int asistencias = sqlite3_column_int(stmt, 5);
    int victorias = sqlite3_column_int(stmt, 6);
    int empates = sqlite3_column_int(stmt, 7);
    int derrotas = sqlite3_column_int(stmt, 8);
    double pv = partidos > 0 ? (double)victorias * 100.0 / partidos : 0.0;
    double pe = partidos > 0 ? (double)empates * 100.0 / partidos : 0.0;
    double pd = partidos > 0 ? (double)derrotas * 100.0 / partidos : 0.0;
    double prom = partidos > 0 ? (double)(goles + asistencias) / partidos : 0.0;
    const char *etiqueta = "";

    if (!activa)
    {
        etiqueta = " [INACTIVA]";
    }
    else if (partidos == 0)
    {
        etiqueta = " (sin uso)";
    }

    ui_printf_centered_line("%2d - %-22s%s%sPartidos: %2d%sGoles: %2d%sAsist: %2d", id,
                            nombre ? nombre : "(sin nombre)", etiqueta, sep, partidos, sep, goles,
                            sep, asistencias);
    const char *fin = estilo_fin();
    ui_printf_centered_line("%sVictoria: %2d (%.1f%%)%s%s%sEmpate: %2d (%.1f%%)%s%s"
                            "%sDerrota: %2d (%.1f%%)%s%sProm (Goles+Asist)/Partido: %.2f",
                            estilo(estilo_de_resultado(1)), victorias, pv, fin, sep,
                            estilo(estilo_de_resultado(2)), empates, pe, fin, sep,
                            estilo(estilo_de_resultado(3)), derrotas, pd, fin, sep, prom);
    if (lista && id == lista->mejor_id)
    {
        ui_printf_centered_line("     %s>>> MAS EFECTIVA (mayor goles+asistencias) <<<%s",
                                estilo(ESTILO_DESTACADO), fin);
    }
    ui_printf_centered_line("======================================================================"
                            "==========================");
}

static int camiseta_listado_resumen(void *ctx)
{
    const CamisetaListadoCtx *lista = (const CamisetaListadoCtx *)ctx;
    sqlite3_stmt *stmt = NULL;
    char sql[1200];

    if (!lista)
    {
        return 1;
    }

    printf("\n");
    ui_printf_centered_line("---- RESUMEN ----");

    snprintf(sql, sizeof(sql),
             "SELECT COUNT(*), IFNULL(SUM(tp), 0), IFNULL(SUM(tg), 0), IFNULL(SUM(ta), 0), "
             "IFNULL(SUM(v), 0), IFNULL(SUM(e), 0), IFNULL(SUM(d), 0) FROM ("
             "SELECT COUNT(p.id) AS tp, IFNULL(SUM(p.goles), 0) AS tg, "
             "IFNULL(SUM(p.asistencias), 0) AS ta, "
             "IFNULL(SUM(CASE WHEN p.resultado = 1 THEN 1 ELSE 0 END), 0) AS v, "
             "IFNULL(SUM(CASE WHEN p.resultado = 2 THEN 1 ELSE 0 END), 0) AS e, "
             "IFNULL(SUM(CASE WHEN p.resultado = 3 THEN 1 ELSE 0 END), 0) AS d "
             "FROM camiseta c LEFT JOIN partido p ON c.id = p.camiseta_id %s GROUP BY c.id)",
             lista->where);

    if (db_prepare_stmt(&stmt, sql))
    {
        if (lista->filtro_texto)
        {
            sqlite3_bind_text(stmt, 1, lista->filtro_texto, -1, DB_TRANSIENT);
        }

        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            int camisetas = sqlite3_column_int(stmt, 0);
            int partidos = sqlite3_column_int(stmt, 1);
            int goles = sqlite3_column_int(stmt, 2);
            int asistencias = sqlite3_column_int(stmt, 3);
            int victorias = sqlite3_column_int(stmt, 4);
            int empates = sqlite3_column_int(stmt, 5);
            int derrotas = sqlite3_column_int(stmt, 6);
            ui_printf_centered_line("Camisetas: %d | Partidos: %d | Goles: %d | Asistencias: %d",
                                    camisetas, partidos, goles, asistencias);
            const char *fin = estilo_fin();
            ui_printf_centered_line(
                "%sV: %d (%.1f%%)%s | %sE: %d (%.1f%%)%s | %sD: %d (%.1f%%)%s",
                estilo(estilo_de_resultado(1)), victorias,
                partidos > 0 ? (double)victorias * 100.0 / partidos : 0.0, fin,
                estilo(estilo_de_resultado(2)), empates,
                partidos > 0 ? (double)empates * 100.0 / partidos : 0.0, fin,
                estilo(estilo_de_resultado(3)), derrotas,
                partidos > 0 ? (double)derrotas * 100.0 / partidos : 0.0, fin);
        }
        db_stmt_release(stmt);
    }

    return 1;
}

static int camiseta_listado_detalle(int id, [[maybe_unused]] void *ctx)
{

    if (!existe_id("camiseta", id))
    {
        mostrar_no_existe("camiseta");
        pause_console();
        return 1;
    }

    CamisetaInfoDetalle info;
    if (!cargar_info_camiseta_detalle(id, &info))
    {
        ui_error("No se pudo recuperar la informacion de la camiseta.\n");
        pause_console();
        return 1;
    }

    clear_screen();
    print_header("INFORMACION DE CAMISETA");
    imprimir_info_camiseta_detalle(id, &info);
    pause_console();
    return 1;
}

static int camiseta_listado_exportar(void *ctx)
{
    const CamisetaListadoCtx *lista = (const CamisetaListadoCtx *)ctx;
    int filtro_estado = lista ? lista->filtro_estado : 0;
    const char *filtro_texto = lista ? lista->filtro_texto : NULL;

    exportar_camisetas_filtrado_all(filtro_estado, filtro_texto);
    mostrar_alerta_operacion("Camiseta", "Listado Exportado", NULL);
    return 1;
}

static int camiseta_pedir_filtro_estado(int *filtro_estado)
{
    int opcion;

    mostrar_pantalla("FILTRAR CAMISETAS");
    printf("1) Todas las camisetas\n");
    printf("2) Solo activas\n");
    printf("3) Solo inactivas\n");
    printf("0) Cancelar\n");

    opcion = input_int("Opcion: ");
    if (opcion == 0 || opcion == -1)
    {
        return 0;
    }
    if (opcion < 1 || opcion > 3)
    {
        ui_error("Opcion invalida.\n");
        pause_console();
        return 0;
    }

    *filtro_estado = opcion - 1;
    return 1;
}

static int camiseta_pedir_orden(int *orden)
{
    int opcion;

    mostrar_pantalla("ORDENAR CAMISETAS");
    printf("1) Por ID\n");
    printf("2) Por nombre\n");
    printf("3) Por partidos jugados\n");
    printf("4) Por goles\n");
    printf("5) Por victorias\n");
    printf("0) Cancelar\n");

    opcion = input_int("Opcion: ");
    if (opcion == 0 || opcion == -1)
    {
        return 0;
    }
    if (opcion < 1 || opcion > 5)
    {
        ui_error("Opcion invalida.\n");
        pause_console();
        return 0;
    }

    *orden = opcion;
    return 1;
}

static void camiseta_construir_where(int filtro_estado, char *where_clause, size_t tam)
{
    if (filtro_estado == 1)
    {
        snprintf(where_clause, tam, "WHERE IFNULL(c.activa, 1) = 1 ");
    }
    else if (filtro_estado == 2)
    {
        snprintf(where_clause, tam, "WHERE IFNULL(c.activa, 1) = 0 ");
    }
    else
    {
        where_clause[0] = '\0';
    }
}

static void camiseta_construir_sql(const char *where_clause, int orden, char *sql_conteo,
                                   size_t conteo_tam, char *sql_pagina, size_t pagina_tam)
{
    snprintf(sql_conteo, conteo_tam, "SELECT COUNT(*) FROM camiseta c %s;", where_clause);
    snprintf(sql_pagina, pagina_tam,
             "SELECT c.id, c.nombre, IFNULL(c.activa, 1), "
             "COUNT(p.id) AS total_partidos, "
             "IFNULL(SUM(p.goles), 0) AS total_goles, "
             "IFNULL(SUM(p.asistencias), 0) AS total_asistencias, "
             "IFNULL(SUM(CASE WHEN p.resultado = 1 THEN 1 ELSE 0 END), 0) AS victorias, "
             "IFNULL(SUM(CASE WHEN p.resultado = 2 THEN 1 ELSE 0 END), 0) AS empates, "
             "IFNULL(SUM(CASE WHEN p.resultado = 3 THEN 1 ELSE 0 END), 0) AS derrotas "
             "FROM camiseta c LEFT JOIN partido p ON c.id = p.camiseta_id %s"
             "GROUP BY c.id, c.nombre %s LIMIT ? OFFSET ?",
             where_clause, camiseta_order_clause(orden));
}

/* Reconstruye el WHERE, las consultas y la mejor camiseta segun el filtro y
 * el orden guardados en el contexto. */
static void camiseta_listado_aplicar(CamisetaListadoCtx *lista)
{
    camiseta_construir_where(lista->filtro_estado, lista->where_buf, lista->where_tam);
    camiseta_construir_sql(lista->where_buf, lista->orden, lista->sql_conteo, lista->conteo_tam,
                           lista->sql_pagina, lista->pagina_tam);
    lista->mejor_id = camiseta_mejor_efectiva_id(lista->where_buf, NULL);
}

/* Opcion 6 del listado: pide filtro y orden. Cancelar cualquiera de los dos
 * deja la configuracion como estaba. */
static int camiseta_listado_reconfigurar(void *ctx)
{
    CamisetaListadoCtx *lista = (CamisetaListadoCtx *)ctx;
    int filtro_estado;
    int orden;

    if (!lista || !camiseta_pedir_filtro_estado(&filtro_estado) || !camiseta_pedir_orden(&orden))
    {
        return 0;
    }

    lista->filtro_estado = filtro_estado;
    lista->orden = orden;
    camiseta_listado_aplicar(lista);
    return 1;
}

static void listar_camisetas_con_stats(void)
{
    char where_clause[600];
    char sql_conteo[700];
    char sql_pagina[1600];
    char sep[8];
    int filas;

    if (!hay_registros("camiseta"))
    {
        mostrar_no_hay_registros("camisetas cargadas");
        pause_console();
        return;
    }

    snprintf(sep, sizeof(sep), "%s", consola_soporta_unicode() ? " \u2502 " : " | ");

    /* Siempre abre con todas las camisetas ordenadas por ID; la opcion 6 del
     * listado permite cambiar filtro y orden. */
    CamisetaListadoCtx lista = {sep, 0, -1, where_clause, NULL, 1,
                                where_clause, sizeof(where_clause),
                                sql_conteo, sizeof(sql_conteo),
                                sql_pagina, sizeof(sql_pagina)
                               };
    camiseta_listado_aplicar(&lista);

    ListadoConfig cfg = {"LISTADO DE CAMISETAS",
                         sql_conteo,
                         sql_pagina,
                         render_camiseta_fila,
                         camiseta_listado_resumen,
                         camiseta_listado_detalle,
                         camiseta_listado_exportar,
                         &lista,
                         NULL,
                         camiseta_listado_reconfigurar
                        };

    filas = listado_paginado_config(&cfg);
    if (filas == 0)
    {
        mostrar_no_hay_registros("camisetas con ese filtro");
        pause_console();
    }
}

void listar_camisetas(void)
{
    app_log_event("CAMISETA", "Listado de camisetas consultado");

    listar_camisetas_con_stats();
}

static void mostrar_grafico_uso_camisetas(void)
{
    enum
    {
        CAMISETA_GRAFICO_MAX = 12
    };
    double valores[CAMISETA_GRAFICO_MAX];
    const char *etiquetas[CAMISETA_GRAFICO_MAX];
    static char etiquetas_buf[CAMISETA_GRAFICO_MAX][40];
    sqlite3_stmt *stmt = NULL;
    int n = 0;

    clear_screen();
    print_header("GRAFICO DE USO DE CAMISETAS");

    if (!preparar_stmt(&stmt, "SELECT c.nombre, COUNT(p.id) AS uso "
                       "FROM camiseta c LEFT JOIN partido p ON c.id = p.camiseta_id "
                       "GROUP BY c.id, c.nombre ORDER BY uso DESC, c.nombre ASC LIMIT 12"))
    {
        ui_error("Error al consultar la base de datos.\n");
        pause_console();
        return;
    }

    while (n < CAMISETA_GRAFICO_MAX && sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *nombre = (const char *)sqlite3_column_text(stmt, 0);
        snprintf(etiquetas_buf[n], sizeof(etiquetas_buf[n]), "%s",
                 nombre ? nombre : "(sin nombre)");
        etiquetas[n] = etiquetas_buf[n];
        valores[n] = (double)sqlite3_column_int(stmt, 1);
        n++;
    }
    sqlite3_finalize(stmt);

    if (n == 0)
    {
        mostrar_no_hay_registros("camisetas");
        pause_console();
        return;
    }

    printf("\n");
    dibujar_grafico_barras(valores, etiquetas, n, "Partidos por camiseta", 40);
    pause_console();
}

void editar_camiseta(void)
{
    clear_screen();
    print_header("EDITAR CAMISETA");

    if (!hay_registros("camiseta"))
    {
        mostrar_no_hay_registros("camisetas para editar");
        pause_console();
        return;
    }

    ui_printf_centered_line("Camisetas disponibles:");
    ui_printf("\n");
    listar_camisetas_simple();

    int id = input_int("\nID a editar (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }
    if (!existe_id("camiseta", id))
    {
        ui_error("ID inexistente\n");
        pause_console();
        return;
    }

    CamisetaInfoDetalle info;
    if (cargar_info_camiseta_detalle(id, &info))
    {
        imprimir_info_camiseta_detalle(id, &info);
        printf("Actual: %s\n", info.nombre);
    }

    char nombre[100];
    solicitar_nombre_camiseta("Nuevo nombre (0 para cancelar): ", nombre, sizeof(nombre));
    if (nombre[0] == '\0' || strcmp(nombre, "0") == 0)
    {
        return;
    }

    if (!db_actualizar_texto_por_id("UPDATE camiseta SET nombre=? WHERE id=?", nombre, id))
    {
        ui_error("Error al actualizar la camiseta.\n");
        pause_console();
        return;
    }

    char log_msg[256];
    snprintf(log_msg, sizeof(log_msg), "Editada camiseta id=%d nuevo_nombre=%.180s", id, nombre);
    app_log_event("CAMISETA", log_msg);

    mostrar_alerta_operacion("Camiseta", "Modificada", nombre);
}

void cargar_imagen_camiseta(void)
{
    clear_screen();
    print_header("CARGAR IMAGEN DE CAMISETA");

    if (!hay_registros("camiseta"))
    {
        mostrar_no_hay_registros("camisetas");
        pause_console();
        return;
    }

    listar_camisetas_simple();
    int id = input_int("\nID de camiseta (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }

    if (!existe_id("camiseta", id))
    {
        ui_error("ID inexistente.\n");
        pause_console();
        return;
    }

    if (!cargar_imagen_para_camiseta_id(id))
    {
        ui_error("No se pudo completar la carga de imagen.\n");
    }

    pause_console();
}

void ver_imagen_camiseta(void)
{
    clear_screen();
    print_header("VER IMAGEN DE CAMISETA");

    char ruta_absoluta[1200] = {0};
    if (!pedir_imagen_camiseta_y_resolver_ruta(ruta_absoluta, sizeof(ruta_absoluta)))
    {
        pause_console();
        return;
    }

    if (!abrir_imagen_en_sistema(ruta_absoluta))
    {
        ui_error("No se pudo abrir la imagen en el sistema.\n");
        pause_console();
        return;
    }

    printf("Abriendo imagen...\n");
    pause_console();
}

static void procesar_eliminacion_reasignando_partidos(int id, int partidos_asociados, int lesiones)
{
    int total_camisetas = contar_registros_activos("camiseta");
    if (total_camisetas <= 1)
    {
        printf("No hay otra camiseta activa disponible para reasignar partidos.\n");
        pause_console();
        return;
    }

    printf("\nCamisetas activas disponibles para reasignar:\n");
    listar_camisetas_excluyendo(id);
    printf("\n");

    int camiseta_destino = input_int("ID camiseta destino (0 para cancelar): ");
    if (camiseta_destino == 0)
    {
        return;
    }

    if (camiseta_destino == id || !existe_id("camiseta", camiseta_destino) ||
            !camiseta_esta_activa(camiseta_destino))
    {
        ui_error("Camiseta destino invalida.\n");
        pause_console();
        return;
    }

    char detalle[180] = {0};
    snprintf(detalle, sizeof(detalle),
             "Se reasignaran %d partido(s) y %d lesion(es) a la camiseta %d y se eliminara la "
             "camiseta %d.",
             partidos_asociados, lesiones, camiseta_destino, id);
    if (!confirmar_borrado_irreversible_camiseta(id, detalle))
    {
        return;
    }

    if (!eliminar_camiseta_en_transaccion(id, camiseta_destino, 0))
    {
        ui_error("No se pudo completar la reasignacion y eliminacion: %s\n", g_motivo_borrado);
        pause_console();
        return;
    }

    char log_msg[256];
    snprintf(log_msg, sizeof(log_msg), "Eliminada camiseta id=%d con reasignacion a id=%d", id,
             camiseta_destino);
    app_log_event("CAMISETA", log_msg);

    mostrar_alerta_operacion("Camiseta", "Reasignada y Eliminada", NULL);
}

static void procesar_eliminacion_con_partidos_asociados(int id, int partidos_asociados,
        int lesiones)
{
    char detalle[180] = {0};
    snprintf(detalle, sizeof(detalle),
             "Se eliminara la camiseta %d con TODOS sus %d partido(s) y %d lesion(es).", id,
             partidos_asociados, lesiones);
    if (!confirmar_borrado_irreversible_camiseta(id, detalle))
    {
        return;
    }

    int borrar_gastos = partido_preguntar_borrar_gastos_por("camiseta_id", id);
    if (borrar_gastos < 0)
    {
        ui_error("No se pudieron revisar los gastos en Finanzas. No se elimino nada.\n");
        pause_console();
        return;
    }

    if (!eliminar_camiseta_en_transaccion(id, 0, borrar_gastos))
    {
        ui_error("No se pudo eliminar la camiseta y sus partidos asociados: %s\n",
                 g_motivo_borrado);
        pause_console();
        return;
    }

    char log_msg[256];
    snprintf(log_msg, sizeof(log_msg), "Eliminada camiseta id=%d junto a partidos asociados", id);
    app_log_event("CAMISETA", log_msg);

    mostrar_alerta_operacion("Camiseta", "Eliminada con Partidos Asociados", NULL);
}

static void procesar_retiro_camiseta(int id)
{
    if (!confirmar("Se retirara la camiseta: no aparecera para partidos nuevos, "
                   "pero conservara historial. Continuar?"))
    {
        return;
    }

    if (!actualizar_estado_camiseta(id, 0))
    {
        ui_error("No se pudo marcar la camiseta como inactiva.\n");
        pause_console();
        return;
    }

    char log_msg[256];
    snprintf(log_msg, sizeof(log_msg), "Retirada camiseta id=%d (inactiva)", id);
    app_log_event("CAMISETA", log_msg);

    mostrar_alerta_operacion("Camiseta", "Retirada (Inactiva)", NULL);
}

static void procesar_camiseta_con_partidos(int id, int partidos_asociados, int lesiones)
{
    printf("La camiseta tiene %d partido(s) y %d lesion(es): no se puede eliminar sola.\n",
           partidos_asociados, lesiones);
    printf("Elija una opcion:\n");
    printf("1) Reasignar sus partidos y lesiones a otra camiseta y eliminar esta camiseta\n");
    printf("2) Eliminar esta camiseta con TODOS sus partidos y lesiones\n");
    printf("3) Retirar camiseta (marcar INACTIVA y conservar historial)\n");
    printf("0) Cancelar\n");

    int opcion = input_int("Opcion: ");
    if (opcion == 0)
    {
        return;
    }

    switch (opcion)
    {
    case 1:
        procesar_eliminacion_reasignando_partidos(id, partidos_asociados, lesiones);
        return;
    case 2:
        procesar_eliminacion_con_partidos_asociados(id, partidos_asociados, lesiones);
        return;
    case 3:
        procesar_retiro_camiseta(id);
        return;
    default:
        ui_error("Opcion invalida.\n");
        pause_console();
        return;
    }
}

static void eliminar_camiseta_sin_partidos(int id)
{
    if (!confirmar_borrado_irreversible_camiseta(id, "Se eliminara la camiseta seleccionada."))
    {
        return;
    }

    if (!eliminar_camiseta_en_transaccion(id, 0, 0))
    {
        ui_error("Error al eliminar la camiseta: %s\n", g_motivo_borrado);
        pause_console();
        return;
    }

    char log_msg[256];
    snprintf(log_msg, sizeof(log_msg), "Eliminada camiseta id=%d", id);
    app_log_event("CAMISETA", log_msg);

    mostrar_alerta_operacion("Camiseta", "Eliminada", NULL);
}

void eliminar_camiseta(void)
{
    clear_screen();
    print_header("ELIMINAR CAMISETA");

    if (!hay_registros("camiseta"))
    {
        mostrar_no_hay_registros("camisetas para eliminar");
        pause_console();
        return;
    }

    ui_printf_centered_line("Camisetas disponibles:");
    ui_printf("\n");
    listar_camisetas_simple();

    int id = input_int("\nID a eliminar (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }
    if (!existe_id("camiseta", id))
    {
        ui_error("ID inexistente\n");
        pause_console();
        return;
    }

    if (!camiseta_esta_activa(id))
    {
        printf("La camiseta seleccionada ya esta inactiva.\n");
        pause_console();
        return;
    }

    int partidos_asociados = contar_partidos_por_camiseta(id);
    int lesiones = contar_lesiones_por_camiseta(id);
    if (partidos_asociados < 0 || lesiones < 0)
    {
        ui_error("No se pudo verificar si la camiseta tiene partidos o lesiones.\n");
        pause_console();
        return;
    }

    if (partidos_asociados > 0 || lesiones > 0)
    {
        procesar_camiseta_con_partidos(id, partidos_asociados, lesiones);
        return;
    }

    eliminar_camiseta_sin_partidos(id);
}

static void reactivar_camiseta(void)
{
    clear_screen();
    print_header("REACTIVAR / DESACTIVAR CAMISETA");

    if (!hay_registros("camiseta"))
    {
        mostrar_no_hay_registros("camisetas");
        pause_console();
        return;
    }

    listar_camisetas_simple();
    printf("\n");

    int id = input_int("ID de camiseta (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }
    if (!existe_id("camiseta", id))
    {
        ui_error("ID inexistente\n");
        pause_console();
        return;
    }

    int esta_activa = camiseta_esta_activa(id);
    int nuevo_estado = esta_activa ? 0 : 1;

    if (esta_activa)
    {
        if (!confirmar("Desea desactivar esta camiseta?"))
        {
            return;
        }
    }
    else
    {
        if (!confirmar("Desea reactivar esta camiseta?"))
        {
            return;
        }
    }

    if (!actualizar_estado_camiseta(id, nuevo_estado))
    {
        ui_error("No se pudo actualizar el estado de la camiseta.\n");
        pause_console();
        return;
    }

    char log_msg[256];
    if (nuevo_estado == 1)
    {
        snprintf(log_msg, sizeof(log_msg), "Reactivada camiseta id=%d", id);
        app_log_event("CAMISETA", log_msg);
        mostrar_alerta_operacion("Camiseta", "Reactivada", NULL);
    }
    else
    {
        snprintf(log_msg, sizeof(log_msg), "Desactivada camiseta id=%d", id);
        app_log_event("CAMISETA", log_msg);
        mostrar_alerta_operacion("Camiseta", "Desactivada (Inactiva)", NULL);
    }
}

static void ver_informacion_camiseta(void)
{
    clear_screen();
    print_header("INFORMACION DE CAMISETA");

    if (!hay_registros("camiseta"))
    {
        mostrar_no_hay_registros("camisetas");
        pause_console();
        return;
    }

    listar_camisetas_simple();
    printf("\n");

    int id = input_int("ID Camiseta para ver informacion (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }

    if (!existe_id("camiseta", id))
    {
        ui_error("ID inexistente\n");
        pause_console();
        return;
    }

    CamisetaInfoDetalle info;
    if (!cargar_info_camiseta_detalle(id, &info))
    {
        ui_error("No se pudo recuperar la informacion de la camiseta.\n");
        pause_console();
        return;
    }

    imprimir_info_camiseta_detalle(id, &info);
    pause_console();
}

static void cargar_informacion_camiseta(void)
{
    clear_screen();
    print_header("CARGAR INFORMACION DE CAMISETA");

    if (!hay_registros("camiseta"))
    {
        mostrar_no_hay_registros("camisetas");
        pause_console();
        return;
    }

    printf("Camisetas con informacion pendiente:\n");
    int pendientes = listar_camisetas_con_info_pendiente();
    if (pendientes < 0)
    {
        pause_console();
        return;
    }

    if (pendientes == 0)
    {
        printf("No hay camisetas con informacion pendiente.\n");
        pause_console();
        return;
    }

    printf("\n");
    int id = input_int("ID Camiseta para cargar informacion (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }

    if (!existe_id("camiseta", id))
    {
        ui_error("ID inexistente\n");
        pause_console();
        return;
    }

    CamisetaInfoDetalle info;
    if (!cargar_info_camiseta_detalle(id, &info))
    {
        ui_error("No se pudo recuperar la informacion actual de la camiseta.\n");
        pause_console();
        return;
    }

    if (!camiseta_necesita_completar_info(&info))
    {
        printf("La camiseta seleccionada no tiene informacion pendiente.\n");
        pause_console();
        return;
    }

    if (!completar_informacion_camiseta(id))
    {
        ui_error("No se pudo completar la informacion de la camiseta.\n");
        pause_console();
        return;
    }

    mostrar_alerta_operacion("Camiseta", "Informacion Cargada", info.nombre);
}

/* Permite al usuario reiniciar manualmente el ciclo de sorteo (opcion 2 del submenu) */
static void reiniciar_sorteo_camiseta(void)
{
    clear_screen();
    print_header("REINICIAR SORTEO");

    int activas = contar_registros_activos("camiseta");
    if (activas == 0)
    {
        printf("No hay camisetas activas para reiniciar el sorteo.\n");
        pause_console();
        return;
    }

    int sorteadas = sorteo_contar("camiseta", 1);

    printf("Camisetas activas  : %d\n", activas);
    printf("Camisetas sorteadas: %d\n\n", sorteadas);

    if (sorteadas == 0)
    {
        printf("El sorteo ya esta en su estado inicial: todas las camisetas estan disponibles.\n");
        pause_console();
        return;
    }

    if (!confirmar("Desea reiniciar el sorteo? Todas las camisetas volveran a estar disponibles."))
    {
        ui_aviso("Operacion cancelada. El sorteo continua como estaba.\n");
        pause_console();
        return;
    }

    if (sorteo_reiniciar("camiseta") < 0)
    {
        ui_error("No se pudo reiniciar el sorteo: %s\n", sqlite3_errmsg(db));
        app_log_event("CAMISETA", "Error al reiniciar el sorteo");
        pause_console();
        return;
    }

    app_log_event("CAMISETA", "Sorteo de camisetas reiniciado");
    mostrar_alerta_operacion("Sorteo", "Reiniciado", NULL);
}

static void realizar_sorteo_camiseta(void)
{
    clear_screen();
    print_header("SORTEO DE CAMISETAS");

    int activas = contar_registros_activos("camiseta");
    if (activas == 0)
    {
        printf("No hay camisetas para sortear.\n");
        pause_console();
        return;
    }

    int disponibles = sorteo_contar("camiseta", 0);

    if (disponibles == 0)
    {
        sorteo_reiniciar("camiseta");
        printf("Todas las camisetas han sido sorteadas. Reiniciando sorteo...\n\n");
        disponibles = activas;
    }

    char nombre[256] = "";
    int seleccionado = sorteo_tomar_pendiente("camiseta", nombre, (int)sizeof(nombre));

    if (seleccionado < 0)
    {
        ui_error("Error al seleccionar camiseta aleatoria.\n");
        pause_console();
        return;
    }

    printf("CAMISETA SORTEADA!\n\n");
    printf("La camiseta seleccionada es: %s\n", nombre);
    printf("Quedan %d camisetas por sortear.\n", disponibles - 1);

    if (disponibles - 1 == 0)
    {
        printf(
            "Todas las camisetas fueron sorteadas. Puedes reiniciar el sorteo con la opcion 2.\n");
    }

    char log_msg[320];
    snprintf(log_msg, sizeof(log_msg), "Sorteada camiseta id=%d nombre=%.180s", seleccionado,
             nombre);
    app_log_event("CAMISETA", log_msg);

    pause_console();
}

/*
 * Punto de entrada del menu (opcion 5). Muestra un submenu que permite
 * sortear una camiseta o reiniciar el sorteo para habilitar todas de nuevo.
 */
void sortear_camiseta(void)
{
    MenuItem items[] = {{1, "Sortear camiseta", &realizar_sorteo_camiseta},
        {2, "Reiniciar sorteo", &reiniciar_sorteo_camiseta},
        {0, "Volver", NULL}
    };
    ejecutar_menu("SORTEO DE CAMISETAS", items, 3);
}

void menu_camisetas(void)
{
    MenuItem items[] = {{1, "Crear", &crear_camiseta},
        {2, "Listar", &listar_camisetas},
        {3, "Modificar", &editar_camiseta},
        {4, "Eliminar", &eliminar_camiseta},
        {5, "Sortear", &sortear_camiseta},
        {6, "Cargar Imagen", &cargar_imagen_camiseta},
        {7, "Ver Camiseta", &ver_imagen_camiseta},
        {8, "Ajustes Imagen", &menu_ajustes_imagen_camiseta},
        {9, "Ver Informacion", &ver_informacion_camiseta},
        {10, "Cargar Informacion", &cargar_informacion_camiseta},
        {11, "Reactivar/Desactivar", &reactivar_camiseta},
        {12, "Grafico de Uso", &mostrar_grafico_uso_camisetas},
        {0, "Volver", NULL}
    };
    ejecutar_menu("CAMISETAS", items, 13);
}
