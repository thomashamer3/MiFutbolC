#include "mock_consola.h"

#ifdef _WIN32
#include <string.h>

MockConsola mock_consola;

void mock_consola_iniciar(void)
{
    memset(&mock_consola, 0, sizeof(mock_consola));
    mock_consola.activa = 1;
    mock_consola.cp_salida = CP_UTF8;
    mock_consola.cp_entrada = CP_UTF8;
    mock_consola.pantalla.dwSize = (COORD) {100, 300};
    mock_consola.pantalla.srWindow = (SMALL_RECT) {0, 270, 99, 299};
    mock_consola.pantalla.wAttributes = 7;
    mock_consola.letra.cbSize = sizeof(mock_consola.letra);
    mock_consola.letra.FontFamily = 0x04; /* TMPF_TRUETYPE */
    mock_consola.letra.dwFontSize = (COORD) {8, 16};
}

static BOOL responder(void)
{
    mock_consola.llamadas++;
    return mock_consola.llamadas != mock_consola.fallar_en;
}

/* La respuesta del sistema, sin pasar otra vez por aca. */
#define REAL(nombre)                                                                               \
    ((__typeof__(&nombre))(void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), #nombre))

static WINBOOL WINAPI mock_GetConsoleMode(HANDLE h, LPDWORD modo)
{
    if (!mock_consola.activa)
    {
        return REAL(GetConsoleMode)(h, modo);
    }
    *modo = mock_consola.modo;
    return TRUE;
}
void *__imp_GetConsoleMode = (void *)&mock_GetConsoleMode;

static WINBOOL WINAPI mock_SetConsoleMode(HANDLE h, DWORD modo)
{
    if (!mock_consola.activa)
    {
        return REAL(SetConsoleMode)(h, modo);
    }
    mock_consola.modo = modo;
    return TRUE;
}
void *__imp_SetConsoleMode = (void *)&mock_SetConsoleMode;

static UINT WINAPI mock_GetConsoleOutputCP(void)
{
    return mock_consola.activa ? mock_consola.cp_salida : REAL(GetConsoleOutputCP)();
}
void *__imp_GetConsoleOutputCP = (void *)&mock_GetConsoleOutputCP;

static UINT WINAPI mock_GetConsoleCP(void)
{
    return mock_consola.activa ? mock_consola.cp_entrada : REAL(GetConsoleCP)();
}
void *__imp_GetConsoleCP = (void *)&mock_GetConsoleCP;

static WINBOOL WINAPI mock_SetConsoleOutputCP(UINT cp)
{
    if (!mock_consola.activa)
    {
        return REAL(SetConsoleOutputCP)(cp);
    }
    mock_consola.cp_salida = cp;
    return TRUE;
}
void *__imp_SetConsoleOutputCP = (void *)&mock_SetConsoleOutputCP;

static WINBOOL WINAPI mock_SetConsoleCP(UINT cp)
{
    if (!mock_consola.activa)
    {
        return REAL(SetConsoleCP)(cp);
    }
    mock_consola.cp_entrada = cp;
    return TRUE;
}
void *__imp_SetConsoleCP = (void *)&mock_SetConsoleCP;

static WINBOOL WINAPI mock_GetCurrentConsoleFontEx(HANDLE h, WINBOOL maxima, PCONSOLE_FONT_INFOEX letra)
{
    if (!mock_consola.activa)
    {
        return REAL(GetCurrentConsoleFontEx)(h, maxima, letra);
    }
    *letra = mock_consola.letra;
    return responder();
}
void *__imp_GetCurrentConsoleFontEx = (void *)&mock_GetCurrentConsoleFontEx;

static WINBOOL WINAPI mock_SetCurrentConsoleFontEx(HANDLE h, WINBOOL maxima, PCONSOLE_FONT_INFOEX letra)
{
    if (!mock_consola.activa)
    {
        return REAL(SetCurrentConsoleFontEx)(h, maxima, letra);
    }
    mock_consola.letra = *letra;
    return TRUE;
}
void *__imp_SetCurrentConsoleFontEx = (void *)&mock_SetCurrentConsoleFontEx;

static WINBOOL WINAPI mock_GetConsoleScreenBufferInfo(HANDLE h, PCONSOLE_SCREEN_BUFFER_INFO info)
{
    if (!mock_consola.activa)
    {
        return REAL(GetConsoleScreenBufferInfo)(h, info);
    }
    *info = mock_consola.pantalla;
    return responder();
}
void *__imp_GetConsoleScreenBufferInfo = (void *)&mock_GetConsoleScreenBufferInfo;

static WINBOOL WINAPI mock_SetConsoleCursorPosition(HANDLE h, COORD donde)
{
    if (!mock_consola.activa)
    {
        return REAL(SetConsoleCursorPosition)(h, donde);
    }
    mock_consola.pantalla.dwCursorPosition = donde;
    return responder();
}
void *__imp_SetConsoleCursorPosition = (void *)&mock_SetConsoleCursorPosition;

static WINBOOL WINAPI mock_SetConsoleWindowInfo(HANDLE h, WINBOOL absoluta, const SMALL_RECT *ventana)
{
    if (!mock_consola.activa)
    {
        return REAL(SetConsoleWindowInfo)(h, absoluta, ventana);
    }
    mock_consola.pantalla.srWindow = *ventana;
    return TRUE;
}
void *__imp_SetConsoleWindowInfo = (void *)&mock_SetConsoleWindowInfo;

static WINBOOL WINAPI mock_SetConsoleScreenBufferSize(HANDLE h, COORD medida)
{
    if (!mock_consola.activa)
    {
        return REAL(SetConsoleScreenBufferSize)(h, medida);
    }
    mock_consola.pantalla.dwSize = medida;
    return TRUE;
}
void *__imp_SetConsoleScreenBufferSize = (void *)&mock_SetConsoleScreenBufferSize;

static WINBOOL WINAPI mock_SetConsoleTextAttribute(HANDLE h, WORD color)
{
    if (!mock_consola.activa)
    {
        return REAL(SetConsoleTextAttribute)(h, color);
    }
    mock_consola.color = color;
    return TRUE;
}
void *__imp_SetConsoleTextAttribute = (void *)&mock_SetConsoleTextAttribute;

static WINBOOL WINAPI mock_FillConsoleOutputCharacterA(HANDLE h, CHAR c, DWORD n, COORD donde,
        LPDWORD escritas)
{
    if (!mock_consola.activa)
    {
        return REAL(FillConsoleOutputCharacterA)(h, c, n, donde, escritas);
    }
    *escritas = c == ' ' ? n : 0;
    mock_consola.borradas = *escritas;
    return responder();
}
void *__imp_FillConsoleOutputCharacterA = (void *)&mock_FillConsoleOutputCharacterA;

static WINBOOL WINAPI mock_FillConsoleOutputAttribute(HANDLE h, WORD color, DWORD n, COORD donde,
        LPDWORD escritas)
{
    if (!mock_consola.activa)
    {
        return REAL(FillConsoleOutputAttribute)(h, color, n, donde, escritas);
    }
    *escritas = n;
    return responder();
}
void *__imp_FillConsoleOutputAttribute = (void *)&mock_FillConsoleOutputAttribute;
#endif
