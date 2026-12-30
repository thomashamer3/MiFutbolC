#include "mock_sistema.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h> // NOSONAR: Windows no distingue mayusculas
#include <commdlg.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/stat.h>
#include <time.h>
#endif

MockSistema mock_sistema;

static char g_sandbox[600];

void mock_sandbox_fijar(const char *dir)
{
    snprintf(g_sandbox, sizeof(g_sandbox), "%s", dir);
#ifdef _WIN32
    /* El registro de usuarios se ubica con la variable, no con SHGetFolderPathA. */
    char variable[640];
    snprintf(variable, sizeof(variable), "LOCALAPPDATA=%s\\AppData", g_sandbox);
    _putenv(variable);
#endif
}

/* Antes de main: vale tambien para los tests que no abren un entorno. */
[[gnu::constructor]] static void encerrar(void)
{
    char dir[sizeof(g_sandbox)];
    snprintf(dir, sizeof(dir), "%s", mock_sandbox());
    mock_sandbox_fijar(dir);
}

void mock_sistema_reiniciar(void)
{
    memset(&mock_sistema, 0, sizeof(mock_sistema));
}

static void anotar(const char *texto)
{
    snprintf(mock_sistema.ultimo, sizeof(mock_sistema.ultimo), "%s", texto ? texto : "");
}

#ifdef _WIN32

const char *mock_sandbox(void)
{
    if (g_sandbox[0] == '\0')
    {
        char actual[MAX_PATH];
        if (!getcwd(actual, sizeof(actual)))
        {
            actual[0] = '.';
            actual[1] = '\0';
        }
        snprintf(g_sandbox, sizeof(g_sandbox), "%s\\sandbox", actual);
        mkdir(g_sandbox);
    }
    return g_sandbox;
}

/* La app solo pide AppData\Local (0x1c) y Documentos (0x05). */
int SHGetFolderPathA([[maybe_unused]] void *hwnd, int carpeta, [[maybe_unused]] void *token,
                     [[maybe_unused]] unsigned long flags, char *ruta)
{
    if (mock_sistema.carpeta_falla)
    {
        return -1;
    }
    snprintf(ruta, MAX_PATH, "%s\\%s", mock_sandbox(), carpeta == 0x1c ? "AppData" : "Documentos");
    mkdir(ruta);
    return 0;
}
void *__imp_SHGetFolderPathA = (void *)&SHGetFolderPathA;

HINSTANCE WINAPI mock_ShellExecuteA([[maybe_unused]] HWND hwnd, [[maybe_unused]] LPCSTR verbo,
                                    LPCSTR archivo, [[maybe_unused]] LPCSTR parametros,
                                    [[maybe_unused]] LPCSTR dir, [[maybe_unused]] INT mostrar)
{
    mock_sistema.abiertos++;
    anotar(archivo);
    /* ShellExecute informa error con un valor de 32 o menos. */
    return (HINSTANCE)(INT_PTR)(mock_sistema.abrir_ok ? 42 : 2);
}
void *__imp_ShellExecuteA = (void *)&mock_ShellExecuteA;

BOOL WINAPI mock_GetOpenFileNameA(LPOPENFILENAMEA datos)
{
    if (!mock_sistema.dialogo)
    {
        return FALSE;
    }
    snprintf(datos->lpstrFile, datos->nMaxFile, "%s", mock_sistema.dialogo);
    return TRUE;
}
void *__imp_GetOpenFileNameA = (void *)&mock_GetOpenFileNameA;

/* Kernel32 real, para los tests que si necesitan un proceso o una espera. */
static FARPROC real_kernel32(const char *nombre)
{
    return GetProcAddress(GetModuleHandleA("kernel32.dll"), nombre);
}

typedef BOOL(WINAPI *CreateProcessAFn)(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES,
                                       BOOL, DWORD, LPVOID, LPCSTR, LPSTARTUPINFOA,
                                       LPPROCESS_INFORMATION);

/* El simbolo tambien se define sin __imp_: si no, la biblioteca del sistema
 * agregaria su propia copia. */
WINBOOL WINAPI mock_CreateProcessA(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES,
                                   WINBOOL, DWORD, LPVOID, LPCSTR, LPSTARTUPINFOA,
                                   LPPROCESS_INFORMATION) __asm__("CreateProcessA");
HMODULE WINAPI mock_LoadLibraryExA(LPCSTR, HANDLE, DWORD) __asm__("LoadLibraryExA");
void WINAPI mock_Sleep(DWORD) __asm__("Sleep");
WINBOOL WINAPI mock_FlushFileBuffers(HANDLE) __asm__("FlushFileBuffers");

WINBOOL WINAPI mock_CreateProcessA(LPCSTR app, // NOSONAR: la firma es la de Windows
                              LPSTR linea, LPSECURITY_ATTRIBUTES sp,
                              LPSECURITY_ATTRIBUTES sh, WINBOOL heredar, DWORD flags, LPVOID entorno,
                              LPCSTR dir, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi)
{
    mock_sistema.procesos++;
    anotar(linea);
    if (mock_sistema.bloquear)
    {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return FALSE;
    }
    CreateProcessAFn fn = (CreateProcessAFn)(void *)real_kernel32("CreateProcessA");
    char otra[256];
    if (mock_sistema.en_lugar)
    {
        snprintf(otra, sizeof(otra), "%s", mock_sistema.en_lugar);
        linea = otra;
    }
    return fn(app, linea, sp, sh, heredar, flags, entorno, dir, si, pi);
}
void *__imp_CreateProcessA = (void *)&mock_CreateProcessA;

/* El curl de la sincronizacion pasa por el CRT, no por CreateProcessA. */
intptr_t __cdecl mock__spawnvp(int modo, const char *programa, const char *const *argv)
{
    mock_sistema.procesos++;
    anotar(programa);
    if (mock_sistema.bloquear)
    {
        return -1;
    }
    return mock_sistema.en_lugar ? system(mock_sistema.en_lugar) : _spawnvpe(modo, programa, argv, NULL);
}
void *__imp__spawnvp = (void *)&mock__spawnvp;

typedef HMODULE(WINAPI *LoadLibraryExAFn)(LPCSTR, HANDLE, DWORD);

/* urlmon.dll es la descarga del actualizador: con bloquear en 1 no hay red. Si se pide
 * sin limitarla a System32, falla: podria cargarse una falsa junto al programa. */
HMODULE WINAPI mock_LoadLibraryExA(LPCSTR nombre, HANDLE archivo, DWORD flags)
{
    if (flags != LOAD_LIBRARY_SEARCH_SYSTEM32)
    {
        return NULL;
    }
    if (mock_sistema.descargar)
    {
        /* Este ejecutable exporta su propia URLDownloadToFileA. */
        return GetModuleHandleA(NULL);
    }
    if (mock_sistema.bloquear)
    {
        anotar(nombre);
        return NULL;
    }
    LoadLibraryExAFn fn = (LoadLibraryExAFn)(void *)real_kernel32("LoadLibraryExA");
    return fn(nombre, archivo, flags);
}
void *__imp_LoadLibraryExA = (void *)&mock_LoadLibraryExA;

__declspec(dllexport) HRESULT WINAPI URLDownloadToFileA([[maybe_unused]] LPUNKNOWN quien, LPCSTR url,
        LPCSTR destino, [[maybe_unused]] DWORD reservado, [[maybe_unused]] LPBINDSTATUSCALLBACK aviso)
{
    const char *datos = mock_sistema.descargar(url);
    FILE *f = NULL;
    if (!datos || fopen_s(&f, destino, "wb") != 0 || !f)
    {
        return E_FAIL;
    }
    fputs(datos, f);
    fclose(f);
    return S_OK;
}

void WINAPI mock_Sleep(DWORD ms)
{
    if (mock_sistema.al_dormir)
    {
        mock_sistema.al_dormir();
    }
    if (!mock_sistema.bloquear)
    {
        SleepEx(ms, FALSE);
    }
}
void *__imp_Sleep = (void *)&mock_Sleep;

/* SQLite espera la escritura fisica en cada COMMIT. Eso protege de un corte de
 * luz, que ningun test simula, y en un disco mecanico multiplica los tiempos. */
WINBOOL WINAPI mock_FlushFileBuffers([[maybe_unused]] HANDLE archivo)
{
    return TRUE;
}
void *__imp_FlushFileBuffers = (void *)&mock_FlushFileBuffers;

void mock_visor_instalar(void)
{
    /* En Windows abre ShellExecuteA, que ya esta simulada. */
}

#else

const char *mock_sandbox(void)
{
    if (g_sandbox[0] == '\0')
    {
        char actual[512];
        snprintf(g_sandbox, sizeof(g_sandbox), "%s/sandbox",
                 getcwd(actual, sizeof(actual)) ? actual : ".");
        mkdir(g_sandbox, 0700);
    }
    return g_sandbox;
}

void mock_visor_instalar(void)
{
    char ruta[700];
    char carpetas[8192];
    snprintf(ruta, sizeof(ruta), "%s/xdg-open", mock_sandbox());
    int fd = open(ruta, O_CREAT | O_WRONLY, 0700);
    if (fd >= 0)
    {
        dprintf(fd, "#!/bin/sh\n");
        close(fd);
    }
    const char *previas = getenv("PATH");
    snprintf(carpetas, sizeof(carpetas), "%s:%s", mock_sandbox(), previas ? previas : "");
    setenv("PATH", carpetas, 1);
}

int __real_posix_spawnp(pid_t *pid, const char *archivo, const posix_spawn_file_actions_t *acciones,
                        const posix_spawnattr_t *attr, char *const argv[], char *const envp[]);

int __wrap_posix_spawnp(pid_t *pid, const char *archivo, const posix_spawn_file_actions_t *acciones,
                        const posix_spawnattr_t *attr, char *const argv[], char *const envp[])
{
    mock_sistema.procesos++;
    anotar(archivo);
    if (mock_sistema.bloquear && mock_sistema.abrir_ok && strcmp(archivo, "xdg-open") == 0)
    {
        /* La app espera a que el visor termine bien. */
        char nada[] = "true";
        char *const sin_efecto[] = {nada, NULL};
        mock_sistema.abiertos++;
        return __real_posix_spawnp(pid, nada, NULL, NULL, sin_efecto, envp);
    }
    if (mock_sistema.bloquear)
    {
        return ENOENT;
    }
    return __real_posix_spawnp(pid, archivo, acciones, attr, argv, envp);
}

unsigned int __real_sleep(unsigned int segundos);

unsigned int __wrap_sleep(unsigned int segundos)
{
    return mock_sistema.bloquear ? 0 : __real_sleep(segundos);
}

int __real_usleep(useconds_t us);

int __wrap_fsync([[maybe_unused]] int fd) /* ver mock_FlushFileBuffers */
{
    return 0;
}

int __wrap_fdatasync([[maybe_unused]] int fd)
{
    return 0;
}

int __wrap_usleep(useconds_t us)
{
    return mock_sistema.bloquear ? 0 : __real_usleep(us);
}

int __real_nanosleep(const struct timespec *pedido, struct timespec *resto);

int __wrap_nanosleep(const struct timespec *pedido, struct timespec *resto) /* Sleep() de compat_windows.h */
{
    return mock_sistema.bloquear ? 0 : __real_nanosleep(pedido, resto);
}
#endif
