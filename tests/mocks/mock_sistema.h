/*
 * Reemplazos de lo que la app le pide al sistema operativo: carpetas del
 * usuario, abrir archivos con otro programa, dialogos y procesos. Se enlazan
 * con todos los tests, asi ninguno escribe en AppData ni en Documentos reales.
 *
 * No hace falta tocar el codigo de la app: el enlazador usa estas definiciones
 * antes que las de las bibliotecas del sistema.
 */
#ifndef MOCK_SISTEMA_H
#define MOCK_SISTEMA_H

typedef struct
{
    int bloquear;         /* 1: no se lanza ningun programa ni se duerme */
    int abrir_ok;         /* respuesta de ShellExecuteA o xdg-open con bloquear en 1 */
    int abiertos;         /* cuantas veces se pidio abrir algo */
    int procesos;         /* cuantos procesos se quisieron lanzar */
    int carpeta_falla;    /* 1: SHGetFolderPathA devuelve error */
    char ultimo[2048];    /* ultimo archivo o linea de comandos pedida */
    const char *dialogo;  /* ruta que "elige" el usuario; NULL = cancela */
    /* Windows: contenido de cada descarga del actualizador (NULL: esa falla). Sin
     * esto no se puede cargar urlmon.dll. */
    const char *(*descargar)(const char *url);
    const char *en_lugar; /* Windows: orden a ejecutar en vez de la pedida */
    void (*al_dormir)(void); /* Windows: se llama en cada Sleep, antes de dormir */
} MockSistema;

extern MockSistema mock_sistema;

void mock_sistema_reiniciar(void);

/* Carpeta de trabajo del test: "<directorio actual>/sandbox". */
const char *mock_sandbox(void);

/* Cambia el sandbox a @p dir (ya creada): cada test usa el suyo y pueden correr
 * en paralelo. */
void mock_sandbox_fijar(const char *dir);

/* Linux: hace que exista un "xdg-open", que con bloquear y abrir_ok en 1 se cuenta en
 * `abiertos` sin abrir nada. En Windows ya lo hace el reemplazo de ShellExecuteA. */
void mock_visor_instalar(void);

#endif
