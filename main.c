#include "db.h"
#include "clima_diferido.h"
#include "menu.h"
#include "utils.h"
#include "settings.h"
#include "carrera.h"
#include "import.h"
#include "undo.h"
#include "sync.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define UPDATE_CHECK_INTERVALO_SEG (24LL * 60LL * 60LL)
#define UPDATE_CHECK_ARCHIVO "update_check.stamp"

/* La consulta de actualizaciones es una llamada de red que bloquea el
 * arranque. Se limita a una vez por dia guardando la hora del ultimo intento
 * en el directorio de datos; la opcion Actualizar de Ajustes consulta siempre. */
static int actualizacion_corresponde_verificar(void)
{
    char ruta[1200];
    char linea[32] = {0};
    FILE *f = NULL;
    long long ahora = (long long)time(NULL);
    long long ultimo = 0;

    app_build_path(ruta, sizeof(ruta), get_data_dir(), UPDATE_CHECK_ARCHIVO);

    if (fopen_s(&f, ruta, "r") == 0 && f)
    {
        if (fgets(linea, sizeof(linea), f))
        {
            ultimo = strtoll(linea, NULL, 10);
        }
        fclose(f);
    }

    if (ultimo > 0 && ahora >= ultimo && ahora - ultimo < UPDATE_CHECK_INTERVALO_SEG)
    {
        return 0;
    }

    f = NULL;
    if (fopen_s(&f, ruta, "w") == 0 && f)
    {
        fprintf(f, "%lld\n", ahora);
        fclose(f);
    }
    return 1;
}

#ifndef _WIN32
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>

static int g_lock_fd = -1;
static char g_lock_path[1024];

static void release_single_instance_lock(void)
{
    if (g_lock_fd >= 0)
    {
        flock(g_lock_fd, LOCK_UN);
        close(g_lock_fd);
        g_lock_fd = -1;
    }

    if (g_lock_path[0] != '\0')
    {
        unlink(g_lock_path);
        g_lock_path[0] = '\0';
    }
}

static int acquire_single_instance_lock(void)
{
    const char *runtime_dir = getenv("XDG_RUNTIME_DIR");
    if (!runtime_dir || runtime_dir[0] == '\0')
    {
        runtime_dir = "/tmp";
    }

    snprintf(g_lock_path, sizeof(g_lock_path), "%s/%s", runtime_dir,
             "mifutbolc.lock");

    g_lock_fd = open(g_lock_path, O_CREAT | O_RDWR, 0644);
    if (g_lock_fd < 0)
    {
        fprintf(stderr, "No se pudo crear lockfile (%s): %s\n", g_lock_path,
                strerror(errno));
        return 0;
    }

    if (flock(g_lock_fd, LOCK_EX | LOCK_NB) != 0)
    {
        if (errno == EWOULDBLOCK)
        {
            fprintf(stderr,
                    "MiFutbolC ya esta en ejecucion. Cierra la otra instancia e intenta nuevamente.\n");
        }
        else
        {
            fprintf(stderr, "No se pudo bloquear lockfile (%s): %s\n",
                    g_lock_path, strerror(errno));
        }

        close(g_lock_fd);
        g_lock_fd = -1;
        g_lock_path[0] = '\0';
        return 0;
    }

    atexit(release_single_instance_lock);
    return 1;
}
#endif

int main(void)
{
#ifndef _WIN32
    if (!acquire_single_instance_lock())
    {
        return 1;
    }
#endif

    /* Antes del inicio de sesion, que ya escribe en pantalla. */
    estilo_iniciar();

    if (!iniciar_sesion_multiusuario_local())
    {
        return 0;
    }

    initialize_application();
    handle_user_name();

    // Verificar actualizaciones al inicio (modo silencioso - solo muestra si hay actualización)
    if (actualizacion_corresponde_verificar())
    {
        verificar_actualizacion_disponible(0);
    }

    // Aviso opcional de recuerdos historicos para abrir Modo Retro
    carrera_notificar_modo_retro_inicio();

    // Inicializar sistema de deshacer
    undo_init();

    // Sincronizacion incremental desde el movil (si esta activada).
    sincronizar_partidos_pendientes();

    // Cola local + envio automatico a PocketBase (si esta configurado).
    sync_init_db();
    // Clima de partidos pendiente de sesiones anteriores (curl en segundo plano).
    clima_diferido_init();
    {
        SyncConfig sync_cfg;
        sync_config_load(&sync_cfg);
        if (sync_cfg.auto_sync && sync_cfg.token[0])
        {
            SyncResultado sync_resultado;
            sync_ejecutar(&sync_resultado);
        }
    }

    int count;
    MenuItem* filtered_items = create_filtered_menu(&count);

    run_menu(filtered_items, count);

    clima_diferido_finalizar();
    app_log_event("APP", "Aplicacion finalizada");
    db_close();
    return 0;
}
