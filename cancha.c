#include "cancha.h"
#include "cJSON.h"
#include "db.h"
#include "export.h"
#include "estilo.h"
#include "menu.h"
#include "partido.h"
#include "pdfgen.h"
#include "settings.h"
#include "utils.h"
#include <ctype.h>
#include <locale.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Devuelve 0 si @p str no es un numero completo (texto sobrante o vacio). */
static int parse_double_c_locale(const char *str, double *out)
{
    double val = 0.0;
    int ok = 0;
    char const *saved = setlocale(LC_NUMERIC, NULL);
    char buf[64];
    if (saved)
    {
        char *fin = NULL;
        strncpy_s(buf, sizeof(buf), saved, _TRUNCATE);
        buf[sizeof(buf) - 1] = '\0';
        setlocale(LC_NUMERIC, "C");
        val = strtod(str, &fin);
        ok = fin != str && *fin == '\0';
        if (buf[0])
        {
            setlocale(LC_NUMERIC, buf);
        }
    }
    *out = round(val * 1000000.0) / 1000000.0;
    return ok;
}

#define ROUND6(v) (round((v) * 1000000.0) / 1000000.0)

static void listar_canchas_simple(void);
static void solicitar_nombre_cancha(const char *prompt, char *buffer, int size);
static int cancha_export_solicitar_formato_especifico(void);
static int cancha_export_ejecutar_formato(int formato, int exportar_todas, int cancha_id,
        int filtro_estado);
typedef void (*CanchaInputReader)(const char *prompt, char *buffer, int size);
typedef int (*CanchaInputValidator)(const char *buffer);

static int cancha_valor_no_vacio(const char *buffer)
{
    return buffer && buffer[0] != '\0';
}

static int cancha_telefono_valido(const char *buffer)
{
    if (!cancha_valor_no_vacio(buffer))
    {
        return 0;
    }

    for (int i = 0; buffer[i] != '\0'; i++)
    {
        if (isdigit((unsigned char)buffer[i]))
        {
            return 1;
        }
    }
    return 0;
}

static void solicitar_texto_validado(const char *prompt, char *buffer, int size,
                                     CanchaInputReader reader, CanchaInputValidator validator,
                                     const char *error_message)
{
    while (1) // NOSONAR
    {
        reader(prompt, buffer, size);
        trim_whitespace(buffer);

        if (validator(buffer))
        {
            return;
        }
        if (feof(stdin))
        {
            buffer[0] = '\0';
            return;
        }

        printf("%s\n", error_message);
    }
}

static void solicitar_campo_no_vacio(const char *prompt, char *buffer, int size)
{
    solicitar_texto_validado(prompt, buffer, size, input_string_extended, cancha_valor_no_vacio,
                             "El campo no puede estar vacio.");
}

static void solicitar_telefono_no_vacio(const char *prompt, char *buffer, int size)
{
    solicitar_texto_validado(prompt, buffer, size, input_string_extended, cancha_telefono_valido,
                             "El telefono debe contener al menos un numero.");
}

#define TIPO_CANCHA_MULTI_BASE 1000
#define SUPERFICIE_MULTI_BASE 2000

static int tipo_cancha_bit_desde_codigo(int codigo)
{
    switch (codigo)
    {
    case 5:
        return 1 << 0;
    case 7:
        return 1 << 1;
    case 8:
        return 1 << 2;
    case 11:
        return 1 << 3;
    case 99:
        return 1 << 4;
    default:
        return 0;
    }
}

static int tipo_cancha_codigo_unico_desde_mask(int mask)
{
    switch (mask)
    {
    case (1 << 0):
        return 5;
    case (1 << 1):
        return 7;
    case (1 << 2):
        return 8;
    case (1 << 3):
        return 11;
    case (1 << 4):
        return 99;
    default:
        return 0;
    }
}

static void agregar_texto_tipo_en_buffer(char *buffer, size_t size, const char *texto)
{
    if (!buffer || !texto || size == 0)
    {
        return;
    }

    size_t buffer_len = strlen_s(buffer, size);
    if (buffer_len >= size)
    {
        buffer[size - 1] = '\0';
        return;
    }

    const char *separador = (buffer_len > 0) ? ", " : "";
    (void)strncat_s(buffer, size, separador, _TRUNCATE);
    (void)strncat_s(buffer, size, texto, _TRUNCATE);
}

/* Une los nombres de los bits activos; NULL si ninguno aplica, para caer al codigo simple. */
static const char *texto_desde_mask(int mask, const char *const *nombres, size_t cantidad,
                                    char *buffer, size_t size)
{
    buffer[0] = '\0';
    for (size_t i = 0; i < cantidad; i++)
    {
        if (mask & (1 << i))
        {
            agregar_texto_tipo_en_buffer(buffer, size, nombres[i]);
        }
    }
    return buffer[0] != '\0' ? buffer : NULL;
}

static int es_separador_lista(int separador)
{
    return separador == ' ' || separador == ',' || separador == ';' || separador == '/' ||
           separador == '-' || separador == '\t';
}

static int caracter_valido_tras_numero(int caracter)
{
    return caracter == '\0' || es_separador_lista((unsigned char)caracter);
}

static int parsear_seleccion_tipo_cancha(const char *entrada, int *out_mask, int *out_count)
{
    if (!entrada || !out_mask || !out_count)
    {
        return 0;
    }

    int mask = 0;
    int count = 0;
    const char *flag = entrada;

    while (*flag)
    {
        while (*flag && es_separador_lista((unsigned char)*flag))
        {
            flag++;
        }

        if (!*flag)
        {
            break;
        }

        if (!isdigit((unsigned char)*flag))
        {
            return 0;
        }

        int codigo = 0;
        while (*flag && isdigit((unsigned char)*flag))
        {
            codigo = codigo * 10 + (*flag - '0');
            flag++;
        }

        int bit = tipo_cancha_bit_desde_codigo(codigo);
        if (bit == 0)
        {
            return 0;
        }

        if ((mask & bit) == 0)
        {
            mask |= bit;
            count++;
        }

        if (!caracter_valido_tras_numero((unsigned char)*flag))
        {
            return 0;
        }
    }

    if (count == 0)
    {
        return 0;
    }

    *out_mask = mask;
    *out_count = count;
    return 1;
}

static int solicitar_tipo_cancha_codigo(void)
{
    char entrada[64];

    while (1)
    {
        printf("Tipo de cancha:\n");
        printf("5) Futbol 5\n");
        printf("7) Futbol 7\n");
        printf("8) Futbol 8\n");
        printf("11) Futbol 11\n");
        printf("99) Otro\n");

        input_string_extended("Codigos (ej: 5 o 5-7-8-11): ", entrada, sizeof(entrada));
        trim_whitespace(entrada);
        if (entrada[0] == '\0')
        {
            if (feof(stdin))
            {
                return 0;
            }
            ui_error("Opcion invalida.\n");
            continue;
        }

        int mask = 0;
        int count = 0;
        if (!parsear_seleccion_tipo_cancha(entrada, &mask, &count))
        {
            ui_error("Opcion invalida.\n");
            continue;
        }

        if (count == 1)
        {
            int codigo_unico = tipo_cancha_codigo_unico_desde_mask(mask);
            if (codigo_unico != 0)
            {
                return codigo_unico;
            }
        }

        return TIPO_CANCHA_MULTI_BASE + mask;
    }
}

static const char *texto_tipo_cancha(int codigo)
{
    if (codigo >= TIPO_CANCHA_MULTI_BASE)
    {
        static const char *const nombres[] = {"Futbol 5", "Futbol 7", "Futbol 8", "Futbol 11",
                                              "Otro"
                                             };
        static char buffer[100];
        const char *texto = texto_desde_mask(codigo - TIPO_CANCHA_MULTI_BASE, nombres,
                                             sizeof(nombres) / sizeof(nombres[0]), buffer,
                                             sizeof(buffer));
        if (texto)
        {
            return texto;
        }
    }

    switch (codigo)
    {
    case 5:
        return "Futbol 5";
    case 7:
        return "Futbol 7";
    case 8:
        return "Futbol 8";
    case 11:
        return "Futbol 11";
    case 99:
        return "Otro";
    default:
        return "No especificado";
    }
}

static int superficie_bit_desde_opcion(int opcion)
{
    switch (opcion)
    {
    case 1:
        return 1 << 0;
    case 2:
        return 1 << 1;
    case 3:
        return 1 << 2;
    case 4:
        return 1 << 3;
    default:
        return 0;
    }
}

static int contar_bits_superficie(int mask)
{
    int count = 0;
    for (int i = 0; i < 4; i++)
    {
        if (mask & (1 << i))
        {
            count++;
        }
    }
    return count;
}

static const char *saltar_separadores_lista(const char *cursor)
{
    const char *punt = cursor;
    while (*punt && es_separador_lista((unsigned char)*punt))
    {
        punt++;
    }
    return punt;
}

static int parsear_codigo_lista(const char **cursor, int *out_codigo)
{
    if (!cursor || !*cursor || !out_codigo)
    {
        return 0;
    }

    const char *punt = *cursor;
    if (!isdigit((unsigned char)*punt))
    {
        return 0;
    }

    int codigo = 0;
    while (*punt && isdigit((unsigned char)*punt))
    {
        codigo = codigo * 10 + (*punt - '0');
        punt++;
    }

    if (!caracter_valido_tras_numero((unsigned char)*punt))
    {
        return 0;
    }

    *out_codigo = codigo;
    *cursor = punt;
    return 1;
}

static int aplicar_opcion_superficie(int opcion, int *mask, int *no_se)
{
    if (!mask || !no_se)
    {
        return 0;
    }

    if (opcion == 5)
    {
        *no_se = 1;
        return 1;
    }

    int bit = superficie_bit_desde_opcion(opcion);
    if (bit == 0)
    {
        return 0;
    }

    *mask |= bit;
    return 1;
}

static int parsear_seleccion_superficie(const char *entrada, int *out_mask, int *out_count,
                                        int *out_no_se)
{
    if (!entrada || !out_mask || !out_count || !out_no_se)
    {
        return 0;
    }

    int mask = 0;
    int no_se = 0;
    const char *punt = entrada;

    while (*punt)
    {
        punt = saltar_separadores_lista(punt);

        if (!*punt)
        {
            break;
        }

        int opcion = 0;
        if (!parsear_codigo_lista(&punt, &opcion))
        {
            return 0;
        }

        if (!aplicar_opcion_superficie(opcion, &mask, &no_se))
        {
            return 0;
        }
    }

    if (no_se && mask != 0)
    {
        return 0;
    }

    int count = no_se ? 1 : contar_bits_superficie(mask);
    if (count == 0)
    {
        return 0;
    }

    *out_mask = mask;
    *out_count = count;
    *out_no_se = no_se;
    return 1;
}

static int solicitar_superficie_codigo(void)
{
    char entrada[64];

    while (1)
    {
        printf("Tipo de superficie:\n");
        printf("1) Natural\n");
        printf("2) Sintetico\n");
        printf("3) Cemento\n");
        printf("4) Otra\n");
        printf("5) No se\n");

        input_string_extended("Opciones (ej: 1 o 1-2-3, 5=No se): ", entrada, sizeof(entrada));
        trim_whitespace(entrada);
        if (entrada[0] == '\0')
        {
            if (feof(stdin))
            {
                return 0;
            }
            ui_error("Opcion invalida.\n");
            continue;
        }

        int mask = 0;
        int count = 0;
        int no_se = 0;
        if (!parsear_seleccion_superficie(entrada, &mask, &count, &no_se))
        {
            ui_error("Opcion invalida.\n");
            continue;
        }

        if (no_se)
        {
            return 0;
        }

        if (count == 1)
        {
            if (mask == (1 << 0))
            {
                return 1;
            }
            if (mask == (1 << 1))
            {
                return 2;
            }
            if (mask == (1 << 2))
            {
                return 3;
            }
            if (mask == (1 << 3))
            {
                return 4;
            }
        }

        return SUPERFICIE_MULTI_BASE + mask;
    }
}

static const char *texto_superficie(int codigo)
{
    if (codigo >= SUPERFICIE_MULTI_BASE)
    {
        static const char *const nombres[] = {"Natural", "Sintetico", "Cemento", "Otra"};
        static char buffer[80];
        const char *texto = texto_desde_mask(codigo - SUPERFICIE_MULTI_BASE, nombres,
                                             sizeof(nombres) / sizeof(nombres[0]), buffer,
                                             sizeof(buffer));
        if (texto)
        {
            return texto;
        }
    }

    switch (codigo)
    {
    case 1:
        return "Natural";
    case 2:
        return "Sintetico";
    case 3:
        return "Cemento";
    case 4:
        return "Otra";
    default:
        return "No especificada";
    }
}

static int solicitar_estado_techada_codigo(void)
{
    while (1)
    {
        printf("Cancha techada:\n");
        printf("1) Si\n");
        printf("2) No\n");
        printf("3) No se\n");

        int opcion = input_int("Opcion: ");
        switch (opcion)
        {
        case 1:
            return 1;
        case 2:
            return 0;
        case 3:
            return 2;
        default:
            if (opcion == -1 && feof(stdin))
            {
                return 2;
            }
            ui_error("Opcion invalida.\n");
            break;
        }
    }
}

static const char *texto_estado_techada(int estado)
{
    switch (estado)
    {
    case 1:
        return "SI";
    case 0:
        return "NO";
    default:
        return "NO SE";
    }
}

const char *cancha_texto_tipo(int codigo)
{
    return texto_tipo_cancha(codigo);
}

const char *cancha_texto_superficie(int codigo)
{
    return texto_superficie(codigo);
}

const char *cancha_texto_techada(int estado)
{
    return texto_estado_techada(estado);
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

static int parsear_dos_digitos(const char *texto, int *out_valor)
{
    if (!texto || !out_valor)
    {
        return 0;
    }

    if (!isdigit((unsigned char)texto[0]) || !isdigit((unsigned char)texto[1]))
    {
        return 0;
    }

    *out_valor = (texto[0] - '0') * 10 + (texto[1] - '0');
    return 1;
}

static int parsear_hora_formato_corto(const char *texto, int *out_hh, int *out_mm)
{
    if (!isdigit((unsigned char)texto[0]) || !parsear_dos_digitos(&texto[2], out_mm))
    {
        return 0;
    }

    *out_hh = (texto[0] - '0');
    return 1;
}

static int parsear_hora_formato_largo(const char *texto, int *out_hh, int *out_mm)
{
    if (!parsear_dos_digitos(texto, out_hh) || !parsear_dos_digitos(&texto[3], out_mm))
    {
        return 0;
    }

    return 1;
}

static int hora_hhmm_en_rango(int hora, int minutos)
{
    return (hora >= 0 && hora <= 23 && minutos >= 0 && minutos <= 59);
}

static int parsear_hora_hhmm(const char *texto, int *out_minutos)
{
    if (!texto || !out_minutos)
    {
        return 0;
    }

    size_t len = strlen_s(texto, 6);
    if (!((len == 4 && texto[1] == ':') || (len == 5 && texto[2] == ':')))
    {
        return 0;
    }

    int hora = 0;
    int minutos = 0;

    if (len == 4 && texto[1] == ':')
    {
        if (!parsear_hora_formato_corto(texto, &hora, &minutos))
        {
            return 0;
        }
    }
    else if (len == 5 && texto[2] == ':')
    {
        if (!parsear_hora_formato_largo(texto, &hora, &minutos))
        {
            return 0;
        }
    }
    else
    {
        return 0;
    }

    if (!hora_hhmm_en_rango(hora, minutos))
    {
        return 0;
    }

    *out_minutos = hora * 60 + minutos;
    return 1;
}

static int solicitar_hora_minutos(const char *prompt)
{
    char hora[16];
    int minutos = -1;
    while (1)
    {
        input_string_extended(prompt, hora, sizeof(hora));
        trim_whitespace(hora);
        if (parsear_hora_hhmm(hora, &minutos))
        {
            return minutos;
        }
        if (feof(stdin))
        {
            return -1;
        }
        ui_error("Formato invalido. Use H:MM o HH:MM (ejemplo 8:00 o 09:30).\n");
    }
}

static void formatear_hora_minutos(int minutos, char *buffer, size_t size)
{
    if (!buffer || size == 0)
    {
        return;
    }

    if (minutos < 0 || minutos > (23 * 60 + 59))
    {
        snprintf(buffer, size, "--:--");
        return;
    }

    int hora = minutos / 60;
    int minutos_restantes = minutos % 60;
    snprintf(buffer, size, "%02d:%02d", hora, minutos_restantes);
}

static int solicitar_precio_centavos(const char *prompt)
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

typedef struct
{
    int vestuarios;
    int duchas;
    int buffet;
    int estacionamiento;
} CanchaServicios;

typedef struct
{
    double latitud;
    double longitud;
} CanchaCoordenadas;

enum
{
    CANCHA_FLAG_ACTIVADA = 1 << 0,
    CANCHA_FLAG_GRABACION = 1 << 1,
    CANCHA_FLAG_MARCADOR = 1 << 2,
};

typedef struct
{
    char nombre[100];
    char telefono[40];
    char direccion[200];
    char localidad[100];
    int tipo_cancha_codigo;
    int superficie_codigo;
    int techada_estado;
    int tiene_iluminacion;
    int horario_apertura_min;
    int horario_cierre_min;
    int precio_hora_dia_centavos;
    int precio_hora_noche_centavos;
    CanchaServicios servicios;
    int cantidad_canchas;
    char estado[50];
    char descripcion[200];
    char contacto_alt[120];
    uint8_t flags;
    CanchaCoordenadas coordenadas;
} CanchaInfoDetalle;

/* Devuelve 1 si las coordenadas son numeros en rango; si no, las deja en 0,0
 * (sin coordenadas) y avisa. */
static int cancha_pedir_coordenadas(CanchaCoordenadas *out)
{
    char coords[128];
    char *comma;
    double lat = 0.0;
    double lon = 0.0;
    int ok = 1;

    input_string_extended("Coordenadas (lat, lon) ej: -34.7252, -58.3941: ", coords, sizeof(coords));
    comma = strchr(coords, ',');
    if (!comma)
    {
        lat = ROUND6(input_double("Latitud: "));
        lon = ROUND6(input_double("Longitud: "));
    }
    else
    {
        *comma = '\0';
        trim_whitespace(coords);
        trim_whitespace(comma + 1);
        ok = parse_double_c_locale(coords, &lat) && parse_double_c_locale(comma + 1, &lon);
    }

    ok = ok && lat >= -90.0 && lat <= 90.0 && lon >= -180.0 && lon <= 180.0;
    if (!ok && !feof(stdin))
    {
        ui_error("Coordenadas invalidas (latitud de -90 a 90, longitud de -180 a 180): "
                 "no se guardan.\n");
    }
    out->latitud = ok ? lat : 0.0;
    out->longitud = ok ? lon : 0.0;
    return ok;
}

/* Datos de la cancha que piden el alta completa y la modificacion, salvo
 * nombre y coordenadas. */
static void cancha_pedir_datos_basicos(CanchaInfoDetalle *info)
{
    int marcador_val;

    solicitar_telefono_no_vacio("Numero de telefono: ", info->telefono, sizeof(info->telefono));
    solicitar_campo_no_vacio("Direccion: ", info->direccion, sizeof(info->direccion));
    solicitar_campo_no_vacio("Localidad/Zona: ", info->localidad, sizeof(info->localidad));
    info->tipo_cancha_codigo = solicitar_tipo_cancha_codigo();
    info->superficie_codigo = solicitar_superficie_codigo();
    info->techada_estado = solicitar_estado_techada_codigo();
    info->tiene_iluminacion = solicitar_si_no("Tiene iluminacion?");
    info->horario_apertura_min = solicitar_hora_minutos("Horario de apertura (HH:MM): ");
    info->horario_cierre_min = solicitar_hora_minutos("Horario de cierre (HH:MM): ");
    info->precio_hora_dia_centavos = solicitar_precio_centavos("Precio por hora (Dia): ");
    info->precio_hora_noche_centavos = solicitar_precio_centavos("Precio por hora (Noche): ");
    info->servicios.vestuarios = solicitar_si_no("Tiene vestuarios?");
    info->servicios.duchas = solicitar_si_no("Tiene duchas?");
    info->servicios.buffet = solicitar_si_no("Tiene buffet?");
    info->servicios.estacionamiento = solicitar_si_no("Tiene estacionamiento?");
    info->cantidad_canchas = input_int("Cantidad de canchas del complejo: ");
    if (info->cantidad_canchas <= 0)
    {
        info->cantidad_canchas = 1;
    }
    solicitar_campo_no_vacio("Estado (ej: habilitada, en mantenimiento): ", info->estado,
                             sizeof(info->estado));
    input_string("Descripcion breve: ", info->descripcion, sizeof(info->descripcion));
    trim_whitespace(info->descripcion);
    solicitar_campo_no_vacio("Contacto alternativo (WhatsApp/Instagram): ", info->contacto_alt,
                             sizeof(info->contacto_alt));
    if (solicitar_si_no("Grabacion de partido?"))
    {
        info->flags |= CANCHA_FLAG_GRABACION;
    }
    marcador_val = input_int("Tiene marcador? (1=SI, 2=NO): ");
    if (marcador_val == 1)
    {
        info->flags |= CANCHA_FLAG_MARCADOR;
    }
}

/* Devuelve 1 si se pidieron coordenadas y son validas (hay que guardarlas). */
static int solicitar_datos_comunes_cancha(CanchaInfoDetalle *info, int incluir_nombre)
{
    if (!info)
    {
        return 0;
    }

    if (incluir_nombre)
    {
        solicitar_nombre_cancha("Nombre de la cancha: ", info->nombre, sizeof(info->nombre));
    }

    cancha_pedir_datos_basicos(info);

    if (settings_get()->mode != MODE_SIMPLE)
    {
        return cancha_pedir_coordenadas(&info->coordenadas);
    }
    return 0;
}

static const char *texto_o_defecto(const char *valor, const char *defecto)
{
    if (valor && valor[0] != '\0')
    {
        return valor;
    }
    return defecto;
}

static int cargar_info_cancha_detalle(int id, CanchaInfoDetalle *info)
{
    if (!info)
    {
        return 0;
    }

    sqlite3_stmt *stmt;
    if (!db_prepare_stmt(
                &stmt,
                "SELECT nombre, IFNULL(telefono, ''), IFNULL(direccion, ''), IFNULL(localidad, ''), "
                "IFNULL(tipo_cancha_codigo, 0), IFNULL(superficie_codigo, 0), "
                "IFNULL(techada_estado_codigo, 2), "
                "IFNULL(tiene_iluminacion, 0), IFNULL(horario_apertura_min, -1), "
                "IFNULL(horario_cierre_min, -1), "
                "IFNULL(precio_hora_dia_centavos, 0), IFNULL(precio_hora_noche_centavos, 0), "
                "IFNULL(tiene_vestuarios, 0), IFNULL(tiene_duchas, 0), IFNULL(tiene_buffet, 0), "
                "IFNULL(tiene_estacionamiento, 0), IFNULL(cantidad_canchas, 1), IFNULL(estado, ''), "
                "IFNULL(descripcion, ''), IFNULL(contacto_alt, ''), IFNULL(activa, 1), "
                "IFNULL(tiene_grabacion, 0), "
                "IFNULL(tiene_marcador, 2), "
                "latitud, longitud "
                "FROM cancha WHERE id = ?"))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, id);
    if (sqlite3_step(stmt) != SQLITE_ROW)
    {
        db_stmt_release(stmt);
        return 0;
    }

    snprintf(info->nombre, sizeof(info->nombre), "%s", (const char *)sqlite3_column_text(stmt, 0));
    snprintf(info->telefono, sizeof(info->telefono), "%s",
             (const char *)sqlite3_column_text(stmt, 1));
    snprintf(info->direccion, sizeof(info->direccion), "%s",
             (const char *)sqlite3_column_text(stmt, 2));
    snprintf(info->localidad, sizeof(info->localidad), "%s",
             (const char *)sqlite3_column_text(stmt, 3));
    info->tipo_cancha_codigo = sqlite3_column_int(stmt, 4);
    info->superficie_codigo = sqlite3_column_int(stmt, 5);
    info->techada_estado = sqlite3_column_int(stmt, 6);
    info->tiene_iluminacion = sqlite3_column_int(stmt, 7) ? 1 : 0;
    info->horario_apertura_min = sqlite3_column_int(stmt, 8);
    info->horario_cierre_min = sqlite3_column_int(stmt, 9);
    info->precio_hora_dia_centavos = sqlite3_column_int(stmt, 10);
    info->precio_hora_noche_centavos = sqlite3_column_int(stmt, 11);
    info->servicios.vestuarios = sqlite3_column_int(stmt, 12) ? 1 : 0;
    info->servicios.duchas = sqlite3_column_int(stmt, 13) ? 1 : 0;
    info->servicios.buffet = sqlite3_column_int(stmt, 14) ? 1 : 0;
    info->servicios.estacionamiento = sqlite3_column_int(stmt, 15) ? 1 : 0;
    info->cantidad_canchas = sqlite3_column_int(stmt, 16);
    if (info->cantidad_canchas <= 0)
    {
        info->cantidad_canchas = 1;
    }
    snprintf(info->estado, sizeof(info->estado), "%s", (const char *)sqlite3_column_text(stmt, 17));
    snprintf(info->descripcion, sizeof(info->descripcion), "%s",
             (const char *)sqlite3_column_text(stmt, 18));
    snprintf(info->contacto_alt, sizeof(info->contacto_alt), "%s",
             (const char *)sqlite3_column_text(stmt, 19));
    info->flags = 0;
    if (sqlite3_column_int(stmt, 20) == 1)
        info->flags |= CANCHA_FLAG_ACTIVADA;
    if (sqlite3_column_int(stmt, 21))
        info->flags |= CANCHA_FLAG_GRABACION;
    if (sqlite3_column_int(stmt, 22) == 1)
        info->flags |= CANCHA_FLAG_MARCADOR;
    info->coordenadas.latitud = sqlite3_column_double(stmt, 23);
    info->coordenadas.longitud = sqlite3_column_double(stmt, 24);

    db_stmt_release(stmt);
    return 1;
}

/* El detalle y el menu de modificar muestran los mismos campos; solo cambia el rotulo. */
static void imprimir_precios_servicios_cancha(const CanchaInfoDetalle *info,
        const char *const etiquetas[10])
{
    printf("%s%.2f\n", etiquetas[0], (double)info->precio_hora_dia_centavos / 100.0);
    printf("%s%.2f\n", etiquetas[1], (double)info->precio_hora_noche_centavos / 100.0);
    printf("%s%s\n", etiquetas[2], info->servicios.vestuarios ? "SI" : "NO");
    printf("%s%s\n", etiquetas[3], info->servicios.duchas ? "SI" : "NO");
    printf("%s%s\n", etiquetas[4], info->servicios.buffet ? "SI" : "NO");
    printf("%s%s\n", etiquetas[5], info->servicios.estacionamiento ? "SI" : "NO");
    printf("%s%d\n", etiquetas[6], info->cantidad_canchas);
    printf("%s%s\n", etiquetas[7], texto_o_defecto(info->estado, "(sin dato)"));
    printf("%s%s\n", etiquetas[8], texto_o_defecto(info->descripcion, "(sin dato)"));
    printf("%s%s\n", etiquetas[9], texto_o_defecto(info->contacto_alt, "(sin dato)"));
}

static void imprimir_info_cancha_detalle(int id, const CanchaInfoDetalle *info)
{
    char hora_apertura[16];
    char hora_cierre[16];
    formatear_hora_minutos(info->horario_apertura_min, hora_apertura, sizeof(hora_apertura));
    formatear_hora_minutos(info->horario_cierre_min, hora_cierre, sizeof(hora_cierre));

    printf("========================================\n");
    printf("ID                 : %d\n", id);
    printf("Nombre             : %s\n", texto_o_defecto(info->nombre, "(sin dato)"));
    printf("Telefono           : %s\n", texto_o_defecto(info->telefono, "(sin dato)"));
    printf("Direccion          : %s\n", texto_o_defecto(info->direccion, "(sin dato)"));
    printf("Localidad          : %s\n", texto_o_defecto(info->localidad, "(sin dato)"));
    printf("Tipo de Cancha     : %s\n", texto_tipo_cancha(info->tipo_cancha_codigo));
    printf("Superficie         : %s\n", texto_superficie(info->superficie_codigo));
    printf("Techada            : %s\n", texto_estado_techada(info->techada_estado));
    printf("Iluminacion        : %s\n", info->tiene_iluminacion ? "SI" : "NO");
    printf("Horario            : %s - %s\n", hora_apertura, hora_cierre);
    static const char *const etiquetas[] =
    {
        "Precio Hora Dia    : ", "Precio Hora Noche  : ", "Vestuarios         : ",
        "Duchas             : ", "Buffet             : ", "Estacionamiento    : ",
        "Cantidad Canchas   : ", "Estado Pasto       : ", "Descripcion        : ",
        "Contacto Alterno   : "
    };
    imprimir_precios_servicios_cancha(info, etiquetas);
    if (info->coordenadas.latitud != 0.0 || info->coordenadas.longitud != 0.0)
    {
        char lat_str[32];
        char lon_str[32];
        format_double_es(info->coordenadas.latitud, lat_str, sizeof(lat_str), 6);
        format_double_es(info->coordenadas.longitud, lon_str, sizeof(lon_str), 6);
        printf("Coordenadas        : %s, %s\n", lat_str, lon_str);
    }
    printf("Grabacion Partido  : %s\n", (info->flags & CANCHA_FLAG_GRABACION) ? "SI" : "NO");
    printf("Marcador           : %s\n", (info->flags & CANCHA_FLAG_MARCADOR) ? "SI" : "NO");
    printf("Estado             : %s\n",
           (info->flags & CANCHA_FLAG_ACTIVADA) ? "ACTIVA" : "INACTIVA");
    printf("========================================\n");
}

static int cancha_necesita_completar_info(const CanchaInfoDetalle *info)
{
    if (!info)
    {
        return 0;
    }

    const char *textos[] = {info->telefono, info->direccion,   info->localidad,
                            info->estado,   info->descripcion, info->contacto_alt
                           };

    for (size_t i = 0; i < sizeof(textos) / sizeof(textos[0]); i++)
    {
        if (textos[i][0] != '\0')
        {
            return 0;
        }
    }

    const int condiciones[] =
    {
        info->tipo_cancha_codigo == 0,       info->superficie_codigo == 0,
        info->techada_estado == 2,           info->tiene_iluminacion == 0,
        info->horario_apertura_min < 0,      info->horario_cierre_min < 0,
        info->precio_hora_dia_centavos == 0, info->precio_hora_noche_centavos == 0,
        info->servicios.vestuarios == 0,     info->servicios.duchas == 0,
        info->servicios.buffet == 0,         info->servicios.estacionamiento == 0,
        info->cantidad_canchas <= 1,         !(info->flags & CANCHA_FLAG_MARCADOR)
    };

    for (size_t i = 0; i < sizeof(condiciones) / sizeof(condiciones[0]); i++)
    {
        if (!condiciones[i])
        {
            return 0;
        }
    }

    return 1;
}

static int actualizar_campo_texto_cancha(int id, const char *campo, const char *valor)
{
    char sql[192];
    sqlite3_stmt *stmt;

    /* Con la entrada cerrada el valor no lo eligio el usuario: no se guarda. */
    if (feof(stdin))
    {
        return 0;
    }

    snprintf(sql, sizeof(sql), "UPDATE cancha SET %s = ? WHERE id = ?", campo);
    if (!db_prepare_stmt(&stmt, sql))
    {
        return 0;
    }

    sqlite3_bind_text(stmt, 1, valor, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 2, id);
    int flag = sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(db) > 0;
    db_stmt_release(stmt);
    return flag;
}

static int actualizar_campo_entero_cancha(int id, const char *campo, int valor)
{
    char sql[192];
    sqlite3_stmt *stmt;

    /* Con la entrada cerrada el valor no lo eligio el usuario: no se guarda. */
    if (feof(stdin))
    {
        return 0;
    }

    snprintf(sql, sizeof(sql), "UPDATE cancha SET %s = ? WHERE id = ?", campo);
    if (!db_prepare_stmt(&stmt, sql))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, valor);
    sqlite3_bind_int(stmt, 2, id);
    int flag = sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(db) > 0;
    db_stmt_release(stmt);
    return flag;
}

static int completar_informacion_cancha(int id)
{
    CanchaInfoDetalle info = {0};
    int guardar_coordenadas = solicitar_datos_comunes_cancha(&info, 0);
    if (feof(stdin))
    {
        return 0;
    }

    sqlite3_stmt *stmt;
    if (!db_prepare_stmt(
                &stmt,
                "UPDATE cancha "
                "SET telefono = ?, direccion = ?, localidad = ?, tipo_cancha_codigo = ?, "
                "superficie_codigo = ?, techada_estado_codigo = ?, tiene_iluminacion = ?, "
                "horario_apertura_min = ?, horario_cierre_min = ?, precio_hora_dia_centavos = ?, "
                "precio_hora_noche_centavos = ?, tiene_vestuarios = ?, tiene_duchas = ?, tiene_buffet "
                "= ?, "
                "tiene_estacionamiento = ?, cantidad_canchas = ?, estado = ?, descripcion = ?, "
                "contacto_alt = ?, "
                "tiene_grabacion = ?, "
                "tiene_marcador = ?, "
                "latitud = COALESCE(?, latitud), longitud = COALESCE(?, longitud) "
                "WHERE id = ?"))
    {
        return 0;
    }

    sqlite3_bind_text(stmt, 1, info.telefono, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 2, info.direccion, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 3, info.localidad, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 4, info.tipo_cancha_codigo);
    sqlite3_bind_int(stmt, 5, info.superficie_codigo);
    sqlite3_bind_int(stmt, 6, info.techada_estado);
    sqlite3_bind_int(stmt, 7, info.tiene_iluminacion);
    sqlite3_bind_int(stmt, 8, info.horario_apertura_min);
    sqlite3_bind_int(stmt, 9, info.horario_cierre_min);
    sqlite3_bind_int(stmt, 10, info.precio_hora_dia_centavos);
    sqlite3_bind_int(stmt, 11, info.precio_hora_noche_centavos);
    sqlite3_bind_int(stmt, 12, info.servicios.vestuarios);
    sqlite3_bind_int(stmt, 13, info.servicios.duchas);
    sqlite3_bind_int(stmt, 14, info.servicios.buffet);
    sqlite3_bind_int(stmt, 15, info.servicios.estacionamiento);
    sqlite3_bind_int(stmt, 16, info.cantidad_canchas);
    sqlite3_bind_text(stmt, 17, info.estado, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 18, info.descripcion, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 19, info.contacto_alt, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 20, (info.flags & CANCHA_FLAG_GRABACION) ? 1 : 0);
    sqlite3_bind_int(stmt, 21, (info.flags & CANCHA_FLAG_MARCADOR) ? 1 : 2);
    /* NULL conserva las coordenadas actuales (no se pidieron o eran invalidas). */
    if (guardar_coordenadas)
    {
        sqlite3_bind_double(stmt, 22, info.coordenadas.latitud);
        sqlite3_bind_double(stmt, 23, info.coordenadas.longitud);
    }
    else
    {
        sqlite3_bind_null(stmt, 22);
        sqlite3_bind_null(stmt, 23);
    }
    sqlite3_bind_int(stmt, 24, id);

    int ok = sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(db) > 0;
    db_stmt_release(stmt);
    return ok;
}

static int contar_partidos_por_cancha(int cancha_id)
{
    sqlite3_stmt *stmt;
    if (!db_prepare_stmt(&stmt, "SELECT COUNT(*) FROM partido WHERE cancha_id = ?"))
    {
        return -1;
    }

    sqlite3_bind_int(stmt, 1, cancha_id);
    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        count = sqlite3_column_int(stmt, 0);
    }
    db_stmt_release(stmt);
    return count;
}

static int contar_total_canchas_activas(void)
{
    sqlite3_stmt *stmt;
    if (!db_prepare_stmt(&stmt, "SELECT COUNT(*) FROM cancha WHERE IFNULL(activa, 1) = 1"))
    {
        return -1;
    }

    int total = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        total = sqlite3_column_int(stmt, 0);
    }
    db_stmt_release(stmt);
    return total;
}

static int cancha_esta_activa(int cancha_id)
{
    sqlite3_stmt *stmt;
    if (!db_prepare_stmt(&stmt, "SELECT IFNULL(activa, 1) FROM cancha WHERE id = ?"))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, cancha_id);
    int activa = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        activa = sqlite3_column_int(stmt, 0) == 1;
    }
    db_stmt_release(stmt);
    return activa;
}

static int actualizar_estado_cancha(int cancha_id, int activa)
{
    sqlite3_stmt *stmt;
    if (!db_prepare_stmt(&stmt, "UPDATE cancha SET activa = ? WHERE id = ?"))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, activa ? 1 : 0);
    sqlite3_bind_int(stmt, 2, cancha_id);
    int flag = sqlite3_step(stmt) == SQLITE_DONE;
    db_stmt_release(stmt);
    return flag;
}

static void listar_canchas_excluyendo(int cancha_excluida)
{
    sqlite3_stmt *stmt;
    if (!db_prepare_stmt(
                &stmt,
                "SELECT id, nombre FROM cancha WHERE id <> ? AND IFNULL(activa, 1) = 1 ORDER BY id"))
    {
        ui_error("Error al consultar la base de datos.\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, cancha_excluida);

    int hay = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        ui_printf_centered_line("%d - %s", sqlite3_column_int(stmt, 0),
                                sqlite3_column_text(stmt, 1));
        hay = 1;
    }

    if (!hay)
    {
        mostrar_no_hay_registros("canchas destino");
    }

    db_stmt_release(stmt);
}

static int ejecutar_sql_simple(const char *sql)
{
    char *errmsg = NULL;
    if (sqlite3_exec(db, sql, NULL, NULL, &errmsg) != SQLITE_OK)
    {
        if (errmsg)
        {
            ui_error("Error SQL: %s\n", errmsg);
            sqlite3_free(errmsg);
        }
        return 0;
    }
    return 1;
}

static int confirmar_borrado_irreversible_cancha(int cancha_id, const char *detalle)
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

    snprintf(esperado, sizeof(esperado), "BORRAR CANCHA %d", cancha_id);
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

static int reasignar_partidos_y_eliminar_cancha(int cancha_origen, int cancha_destino)
{
    if (!ejecutar_sql_simple("BEGIN IMMEDIATE TRANSACTION;"))
    {
        return 0;
    }

    sqlite3_stmt *stmt_update = NULL;
    sqlite3_stmt *stmt_delete = NULL;

    if (!db_prepare_stmt(&stmt_update, "UPDATE partido SET cancha_id = ? WHERE cancha_id = ?"))
    {
        ejecutar_sql_simple("ROLLBACK;");
        return 0;
    }
    sqlite3_bind_int(stmt_update, 1, cancha_destino);
    sqlite3_bind_int(stmt_update, 2, cancha_origen);
    if (sqlite3_step(stmt_update) != SQLITE_DONE)
    {
        db_stmt_release(stmt_update);
        ejecutar_sql_simple("ROLLBACK;");
        return 0;
    }
    db_stmt_release(stmt_update);

    if (!db_prepare_stmt(&stmt_delete, "DELETE FROM cancha WHERE id = ?"))
    {
        ejecutar_sql_simple("ROLLBACK;");
        return 0;
    }
    sqlite3_bind_int(stmt_delete, 1, cancha_origen);
    if (sqlite3_step(stmt_delete) != SQLITE_DONE)
    {
        db_stmt_release(stmt_delete);
        ejecutar_sql_simple("ROLLBACK;");
        return 0;
    }
    db_stmt_release(stmt_delete);

    if (!ejecutar_sql_simple("COMMIT;"))
    {
        ejecutar_sql_simple("ROLLBACK;");
        return 0;
    }

    return 1;
}

/* Borra la cancha y sus partidos (y sus gastos si @p borrar_gastos) en un
 * SAVEPOINT: si algo falla no se borra nada. @p motivo recibe el error antes
 * del ROLLBACK, que pisa el mensaje de sqlite3_errmsg. */
static int eliminar_cancha_y_partidos_asociados(int cancha_id, int borrar_gastos, char *motivo,
        size_t tam_motivo)
{
    motivo[0] = '\0';
    if (sqlite3_exec(db, "SAVEPOINT cancha_eliminar", NULL, NULL, NULL) != SQLITE_OK)
    {
        snprintf(motivo, tam_motivo, "%s", sqlite3_errmsg(db));
        return 0;
    }

    int ok = partido_eliminar_todos_por("cancha_id", cancha_id, borrar_gastos);
    if (!ok)
    {
        snprintf(motivo, tam_motivo, "%s", partido_error_eliminar());
    }
    else
    {
        sqlite3_stmt *stmt = NULL;
        int rc = SQLITE_ERROR;
        if (db_prepare_stmt(&stmt, "DELETE FROM cancha WHERE id = ?"))
        {
            sqlite3_bind_int(stmt, 1, cancha_id);
            rc = sqlite3_step(stmt);
            ok = rc == SQLITE_DONE && sqlite3_changes(db) > 0;
            db_stmt_release(stmt);
        }
        else
        {
            ok = 0;
        }
        if (!ok)
        {
            snprintf(motivo, tam_motivo, "%s",
                     rc == SQLITE_DONE ? "la cancha no existe" : sqlite3_errmsg(db));
        }
    }

    if (!ok)
    {
        sqlite3_exec(db, "ROLLBACK TO cancha_eliminar", NULL, NULL, NULL);
    }
    sqlite3_exec(db, "RELEASE cancha_eliminar", NULL, NULL, NULL);
    return ok;
}

static int abrir_imagen_en_sistema(const char *ruta)
{
    if (!ruta || ruta[0] == '\0')
    {
        return 0;
    }

    if (!app_is_path_safe_for_shell(ruta) || !app_validate_file_exists(ruta))
    {
        return 0;
    }

    return app_open_with_default_app(ruta);
}

static int obtener_ruta_imagen_cancha_db(int id, char *ruta, size_t size)
{
    if (!ruta || size == 0)
    {
        return 0;
    }

    sqlite3_stmt *stmt;
    if (!db_prepare_stmt(&stmt, "SELECT imagen_ruta FROM cancha WHERE id=?"))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, id);
    int flag = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const unsigned char *valor = sqlite3_column_text(stmt, 0);
        if (valor && valor[0] != '\0' && strncpy_s(ruta, size, (const char *)valor, _TRUNCATE) == 0)
        {
            flag = 1;
        }
    }

    db_stmt_release(stmt);
    return flag;
}

static int construir_ruta_absoluta_imagen_cancha_por_id(int id, char *ruta_absoluta, size_t size)
{
    if (!ruta_absoluta || size == 0)
    {
        return 0;
    }

    char ruta_db[300] = {0};
    if (!obtener_ruta_imagen_cancha_db(id, ruta_db, sizeof(ruta_db)))
    {
        return 0;
    }

    return db_resolve_image_absolute_path(ruta_db, ruta_absoluta, size);
}

static void solicitar_nombre_cancha(const char *prompt, char *buffer, int size)
{
    solicitar_texto_validado(prompt, buffer, size, input_string, cancha_valor_no_vacio,
                             "El nombre no puede estar vacio.");
}

static int cargar_imagen_para_cancha_id(int id)
{
    return app_cargar_imagen_entidad(id, "cancha", "mifutbol_imagen_sel_cancha.txt");
}

void cargar_imagen_cancha(void)
{
    mostrar_pantalla("CARGAR IMAGEN DE CANCHA");

    if (!hay_registros("cancha"))
    {
        mostrar_no_hay_registros("canchas");
        pause_console();
        return;
    }

    listar_canchas_simple();
    int id = input_int("\nID de cancha (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }

    if (!existe_id("cancha", id))
    {
        ui_error("ID inexistente.\n");
        pause_console();
        return;
    }

    if (!cargar_imagen_para_cancha_id(id))
    {
        ui_error("No se pudo completar la carga de imagen.\n");
    }

    pause_console();
}

void ver_imagen_cancha(void)
{
    mostrar_pantalla("VER IMAGEN DE CANCHA");

    if (!hay_registros("cancha"))
    {
        mostrar_no_hay_registros("canchas");
        pause_console();
        return;
    }

    listar_canchas_simple();
    int id = input_int("\nID de cancha (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }

    if (!existe_id("cancha", id))
    {
        ui_error("ID inexistente.\n");
        pause_console();
        return;
    }

    char ruta_absoluta[1200] = {0};
    if (!construir_ruta_absoluta_imagen_cancha_por_id(id, ruta_absoluta, sizeof(ruta_absoluta)))
    {
        printf("No se encontro imagen cargada para esa cancha.\n");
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

static int cancha_elegir_modo(void)
{
    int modo = 0;

    while (modo < 1 || modo > 2)
    {
        clear_screen();
        print_header("CREAR CANCHA");
        printf("Seleccione el modo de carga:\n");
        printf("1. Simple (Nombre y Direccion)\n");
        printf("2. Completo (Todos los datos)\n");
        printf("0. Volver\n");
        modo = input_int("Opcion: ");
        if (modo == 0 || (modo == -1 && feof(stdin)))
        {
            return 0;
        }
    }

    return modo;
}

static void cancha_pedir_datos_simples(CanchaInfoDetalle *info)
{
    solicitar_campo_no_vacio("Direccion: ", info->direccion, sizeof(info->direccion));
}

static void cancha_pedir_datos_completos(CanchaInfoDetalle *info)
{
    cancha_pedir_datos_basicos(info);
    cancha_pedir_coordenadas(&info->coordenadas);
}

static int cancha_guardar(const CanchaInfoDetalle *info, long long id)
{
    sqlite3_stmt *stmt;
    int resultado;

    if (!db_prepare_stmt(
                &stmt,
                "INSERT INTO cancha(id, nombre, telefono, direccion, localidad, tipo_cancha_codigo, "
                "superficie_codigo, techada_estado_codigo, tiene_iluminacion, horario_apertura_min, "
                "horario_cierre_min, precio_hora_dia_centavos, precio_hora_noche_centavos, "
                "tiene_vestuarios, tiene_duchas, tiene_buffet, tiene_estacionamiento, "
                "cantidad_canchas, "
                "estado, descripcion, contacto_alt, "
                "latitud, longitud, tiene_marcador, tiene_grabacion) "
                "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"))
    {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, (int)id);
    sqlite3_bind_text(stmt, 2, info->nombre, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 3, info->telefono, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 4, info->direccion, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 5, info->localidad, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 6, info->tipo_cancha_codigo);
    sqlite3_bind_int(stmt, 7, info->superficie_codigo);
    sqlite3_bind_int(stmt, 8, info->techada_estado);
    sqlite3_bind_int(stmt, 9, info->tiene_iluminacion);
    sqlite3_bind_int(stmt, 10, info->horario_apertura_min);
    sqlite3_bind_int(stmt, 11, info->horario_cierre_min);
    sqlite3_bind_int(stmt, 12, info->precio_hora_dia_centavos);
    sqlite3_bind_int(stmt, 13, info->precio_hora_noche_centavos);
    sqlite3_bind_int(stmt, 14, info->servicios.vestuarios);
    sqlite3_bind_int(stmt, 15, info->servicios.duchas);
    sqlite3_bind_int(stmt, 16, info->servicios.buffet);
    sqlite3_bind_int(stmt, 17, info->servicios.estacionamiento);
    /* El alta simple no la pregunta. */
    sqlite3_bind_int(stmt, 18, info->cantidad_canchas > 0 ? info->cantidad_canchas : 1);
    sqlite3_bind_text(stmt, 19, info->estado, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 20, info->descripcion, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 21, info->contacto_alt, -1, DB_TRANSIENT);
    sqlite3_bind_double(stmt, 22, info->coordenadas.latitud);
    sqlite3_bind_double(stmt, 23, info->coordenadas.longitud);
    sqlite3_bind_int(stmt, 24, (info->flags & CANCHA_FLAG_MARCADOR) ? 1 : 2);
    sqlite3_bind_int(stmt, 25, (info->flags & CANCHA_FLAG_GRABACION) ? 1 : 0);

    resultado = sqlite3_step(stmt);
    db_stmt_release(stmt);
    return resultado == SQLITE_DONE;
}

static void cancha_informar_creacion(const CanchaInfoDetalle *info, long long id, int creada)
{
    char log_msg[256];

    if (creada)
    {
        snprintf(log_msg, sizeof(log_msg), "Creada cancha id=%lld nombre=%.180s", id, info->nombre);
        app_log_event("CANCHA", log_msg);
        if (confirmar("Desea cargar imagen para esta cancha ahora?") &&
                !cargar_imagen_para_cancha_id((int)id))
        {
            ui_error("No se pudo cargar la imagen en este momento.\n");
        }
        mostrar_alerta_operacion("Cancha", "Creada", info->nombre);
        return;
    }

    snprintf(log_msg, sizeof(log_msg), "Error al crear cancha nombre=%.180s", info->nombre);
    app_log_event("CANCHA", log_msg);
    ui_error("Error al crear la cancha.\n");
    pause_console();
}

void crear_cancha(void)
{
    CanchaInfoDetalle info = {0};
    long long id = obtener_siguiente_id("cancha");
    int modo = cancha_elegir_modo();

    if (modo == 0)
    {
        return;
    }

    solicitar_nombre_cancha("Nombre de la cancha: ", info.nombre, sizeof(info.nombre));
    if (modo == 1)
    {
        cancha_pedir_datos_simples(&info);
    }
    else
    {
        cancha_pedir_datos_completos(&info);
    }
    if (feof(stdin))
    {
        printf("Entrada cerrada: no se creo la cancha.\n");
        return;
    }

    cancha_informar_creacion(&info, id, cancha_guardar(&info, id));
}

typedef struct
{
    const char *sep;
    int filtro_estado;
    /* Configuracion modificable con la opcion 6 del listado. */
    int orden;
    char *sql_conteo;
    size_t conteo_tam;
    char *sql_pagina;
    size_t pagina_tam;
} CanchaListadoCtx;

static const char *cancha_filtro_where(int filtro_estado)
{
    if (filtro_estado == 1)
    {
        return "WHERE IFNULL(c.activa, 1) = 1 ";
    }
    if (filtro_estado == 2)
    {
        return "WHERE IFNULL(c.activa, 1) = 0 ";
    }
    return "";
}

static void render_cancha_fila(sqlite3_stmt *stmt, void *ctx)
{
    const CanchaListadoCtx *lista = (const CanchaListadoCtx *)ctx;
    const char *sep = lista && lista->sep ? lista->sep : " | ";
    int id = sqlite3_column_int(stmt, 0);
    const char *nombre = (const char *)sqlite3_column_text(stmt, 1);
    int partidos = sqlite3_column_int(stmt, 2);
    int goles = sqlite3_column_int(stmt, 3);
    int asistencias = sqlite3_column_int(stmt, 4);
    int victorias = sqlite3_column_int(stmt, 5);
    int empates = sqlite3_column_int(stmt, 6);
    int derrotas = sqlite3_column_int(stmt, 7);
    double prom_v = partidos > 0 ? (double)victorias / partidos : 0.0;
    double prom_e = partidos > 0 ? (double)empates / partidos : 0.0;
    double prom_d = partidos > 0 ? (double)derrotas / partidos : 0.0;

    ui_printf_centered_line("%2d - %-24s%sPartidos: %2d%sGoles: %2d%sAsistencias: %2d", id,
                            nombre ? nombre : "(sin nombre)", sep, partidos, sep, goles, sep,
                            asistencias);
    const char *fin = estilo_fin();
    ui_printf_centered_line("     %sVictorias: %2d (%.1f%%)%s%s%sEmpates: %2d (%.1f%%)%s%s"
                            "%sDerrotas: %2d (%.1f%%)%s",
                            estilo(estilo_de_resultado(1)), victorias, prom_v * 100.0, fin, sep,
                            estilo(estilo_de_resultado(2)), empates, prom_e * 100.0, fin, sep,
                            estilo(estilo_de_resultado(3)), derrotas, prom_d * 100.0, fin);
    ui_printf_centered_line(
        "==========================================================================");
}

static int cancha_listado_resumen([[maybe_unused]] void *ctx)
{
    sqlite3_stmt *stmt = NULL;

    printf("\n");
    ui_printf_centered_line("---- RESUMEN ----");

    if (db_prepare_stmt(&stmt, "SELECT COUNT(*), "
                        "IFNULL(SUM(CASE WHEN IFNULL(activa, 1) = 1 THEN 1 ELSE 0 END), 0), "
                        "IFNULL(SUM(CASE WHEN IFNULL(activa, 1) = 0 THEN 1 ELSE 0 END), 0) "
                        "FROM cancha"))
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            ui_printf_centered_line("Canchas: %d | Activas: %d | Inactivas: %d",
                                    sqlite3_column_int(stmt, 0), sqlite3_column_int(stmt, 1),
                                    sqlite3_column_int(stmt, 2));
        }
        db_stmt_release(stmt);
    }

    stmt = NULL;
    if (db_prepare_stmt(&stmt,
                        "SELECT COUNT(*), IFNULL(SUM(goles), 0), IFNULL(SUM(asistencias), 0), "
                        "IFNULL(SUM(CASE WHEN resultado = 1 THEN 1 ELSE 0 END), 0), "
                        "IFNULL(SUM(CASE WHEN resultado = 2 THEN 1 ELSE 0 END), 0), "
                        "IFNULL(SUM(CASE WHEN resultado = 3 THEN 1 ELSE 0 END), 0) "
                        "FROM partido"))
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            int partidos = sqlite3_column_int(stmt, 0);
            int goles = sqlite3_column_int(stmt, 1);
            int asistencias = sqlite3_column_int(stmt, 2);
            int victorias = sqlite3_column_int(stmt, 3);
            int empates = sqlite3_column_int(stmt, 4);
            int derrotas = sqlite3_column_int(stmt, 5);
            ui_printf_centered_line("Partidos: %d | Goles: %d | Asistencias: %d", partidos, goles,
                                    asistencias);
            const char *fin = estilo_fin();
            ui_printf_centered_line(
                "%sVictorias: %d (%.1f%%)%s | %sEmpates: %d (%.1f%%)%s | %sDerrotas: %d (%.1f%%)%s",
                estilo(estilo_de_resultado(1)), victorias,
                partidos > 0 ? (double)victorias * 100.0 / partidos : 0.0, fin,
                estilo(estilo_de_resultado(2)), empates,
                partidos > 0 ? (double)empates * 100.0 / partidos : 0.0, fin,
                estilo(estilo_de_resultado(3)), derrotas,
                partidos > 0 ? (double)derrotas * 100.0 / partidos : 0.0, fin);
            if (partidos > 0)
            {
                ui_printf_centered_line("Promedio goles/partido: %.2f", (double)goles / partidos);
            }
        }
        db_stmt_release(stmt);
    }

    return 1;
}

static int cancha_listado_detalle(int id, [[maybe_unused]] void *ctx)
{
    if (!existe_id("cancha", id))
    {
        mostrar_no_existe("cancha");
        pause_console();
        return 1;
    }

    CanchaInfoDetalle info;
    if (!cargar_info_cancha_detalle(id, &info))
    {
        ui_error("No se pudo recuperar la informacion de la cancha.\n");
        pause_console();
        return 1;
    }

    clear_screen();
    print_header("INFORMACION DE CANCHA");
    imprimir_info_cancha_detalle(id, &info);
    pause_console();
    return 1;
}

static int cancha_listado_exportar(void *ctx)
{
    const CanchaListadoCtx *lista = (const CanchaListadoCtx *)ctx;
    int filtro_estado = lista ? lista->filtro_estado : 0;

    int formato = cancha_export_solicitar_formato_especifico();
    if (formato == 0)
    {
        return 1;
    }

    if (cancha_export_ejecutar_formato(formato, 1, 0, filtro_estado) > 0)
    {
        mostrar_alerta_operacion("Cancha", "Listado Exportado", NULL);
    }
    else
    {
        ui_error("No se pudo completar la exportacion.\n");
        pause_console();
    }

    return 1;
}

static const char *cancha_order_clause(int orden)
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

/* Reconstruye las consultas segun el filtro y el orden guardados. */
static void cancha_listado_aplicar(CanchaListadoCtx *lista)
{
    const char *where = cancha_filtro_where(lista->filtro_estado);
    snprintf(lista->sql_conteo, lista->conteo_tam, "SELECT COUNT(*) FROM cancha c %s;", where);
    snprintf(lista->sql_pagina, lista->pagina_tam,
             "SELECT c.id, c.nombre, COUNT(p.id) AS total_partidos, "
             "IFNULL(SUM(p.goles), 0) AS total_goles, "
             "IFNULL(SUM(p.asistencias), 0), "
             "IFNULL(SUM(CASE WHEN p.resultado = 1 THEN 1 ELSE 0 END), 0) AS victorias, "
             "IFNULL(SUM(CASE WHEN p.resultado = 2 THEN 1 ELSE 0 END), 0), "
             "IFNULL(SUM(CASE WHEN p.resultado = 3 THEN 1 ELSE 0 END), 0) FROM cancha c "
             "LEFT JOIN partido p ON c.id = p.cancha_id %s"
             "GROUP BY c.id, c.nombre %s LIMIT ? OFFSET ?",
             where, cancha_order_clause(lista->orden));
}

static int cancha_pedir_filtro_estado(int *filtro_estado)
{
    mostrar_pantalla("FILTRAR CANCHAS");
    printf("1) Todas las canchas\n");
    printf("2) Solo activas\n");
    printf("3) Solo inactivas\n");
    printf("0) Cancelar\n");

    int opcion = input_int("Opcion: ");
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

static int cancha_pedir_orden(int *orden)
{
    mostrar_pantalla("ORDENAR CANCHAS");
    printf("1) Por ID\n");
    printf("2) Por nombre\n");
    printf("3) Por partidos jugados\n");
    printf("4) Por goles\n");
    printf("5) Por victorias\n");
    printf("0) Cancelar\n");

    int opcion = input_int("Opcion: ");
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

/* Opcion 6 del listado: pide filtro y orden. Cancelar cualquiera de los dos
 * deja la configuracion como estaba. */
static int cancha_listado_reconfigurar(void *ctx)
{
    CanchaListadoCtx *lista = (CanchaListadoCtx *)ctx;
    int filtro_estado;
    int orden;

    if (!lista || !cancha_pedir_filtro_estado(&filtro_estado) || !cancha_pedir_orden(&orden))
    {
        return 0;
    }

    lista->filtro_estado = filtro_estado;
    lista->orden = orden;
    cancha_listado_aplicar(lista);
    return 1;
}

void listar_canchas(void)
{
    app_log_event("CANCHA", "Listado de canchas consultado");

    if (!hay_registros("cancha"))
    {
        mostrar_no_hay_registros("canchas cargadas");
        pause_console();
        return;
    }

    int usar_unicode = consola_soporta_unicode();
    char sep[8];
    snprintf(sep, sizeof(sep), "%s", usar_unicode ? " \u2502 " : " | ");

    char sql_conteo[160];
    char sql_pagina[900];

    /* Siempre abre con todas las canchas ordenadas por ID; la opcion 6 del
     * listado permite cambiar filtro y orden. */
    CanchaListadoCtx lista = {sep, 0, 1, sql_conteo, sizeof(sql_conteo), sql_pagina,
                              sizeof(sql_pagina)
                             };
    cancha_listado_aplicar(&lista);

    ListadoConfig cfg = {"LISTADO DE CANCHAS",
                         sql_conteo,
                         sql_pagina,
                         render_cancha_fila,
                         cancha_listado_resumen,
                         cancha_listado_detalle,
                         cancha_listado_exportar,
                         &lista,
                         NULL,
                         cancha_listado_reconfigurar
                        };

    int filas = listado_paginado_config(&cfg);
    if (filas == 0)
    {
        mostrar_no_hay_registros("canchas con ese filtro");
        pause_console();
    }
}

static void listar_canchas_simple(void)
{
    sqlite3_stmt *stmt;
    if (!db_prepare_stmt(&stmt, "SELECT id, nombre, IFNULL(activa, 1), IFNULL(tipo_cancha_codigo, "
                         "0) FROM cancha ORDER BY id"))
    {
        ui_error("Error al consultar la base de datos.\n");
        return;
    }

    int hay = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *estado = sqlite3_column_int(stmt, 2) == 1 ? "ACTIVA" : "INACTIVA";
        int tipo_codigo = sqlite3_column_int(stmt, 3);
        ui_printf_centered_line("%d - %s [%s] Tipo: %s", sqlite3_column_int(stmt, 0),
                                sqlite3_column_text(stmt, 1), estado,
                                texto_tipo_cancha(tipo_codigo));
        hay = 1;
    }

    if (!hay)
    {
        mostrar_no_hay_registros("canchas cargadas");
    }

    db_stmt_release(stmt);
}

static void procesar_eliminacion_reasignando_partidos_cancha(int id, int partidos_asociados)
{
    int total_canchas = contar_total_canchas_activas();
    if (total_canchas <= 1)
    {
        printf("No hay otra cancha disponible para reasignar partidos.\n");
        pause_console();
        return;
    }

    printf("\nCanchas disponibles para reasignar:\n");
    listar_canchas_excluyendo(id);
    printf("\n");

    int cancha_destino = input_int("ID cancha destino (0 para cancelar): ");
    if (cancha_destino == 0)
    {
        return;
    }

    if (cancha_destino == id || !existe_id("cancha", cancha_destino) ||
            !cancha_esta_activa(cancha_destino))
    {
        ui_error("Cancha destino invalida.\n");
        pause_console();
        return;
    }

    char detalle[160] = {0};
    snprintf(detalle, sizeof(detalle),
             "Se reasignaran %d partido(s) a la cancha %d y se eliminara la cancha %d.",
             partidos_asociados, cancha_destino, id);
    if (!confirmar_borrado_irreversible_cancha(id, detalle))
    {
        return;
    }

    if (!reasignar_partidos_y_eliminar_cancha(id, cancha_destino))
    {
        ui_error("No se pudo completar la reasignacion y eliminacion.\n");
        pause_console();
        return;
    }

    mostrar_alerta_operacion("Cancha", "Reasignada y Eliminada", NULL);
}

static void procesar_eliminacion_con_partidos_asociados_cancha(int id, int partidos_asociados)
{
    char detalle[160] = {0};
    snprintf(detalle, sizeof(detalle),
             "Se eliminara la cancha %d y TODOS sus %d partido(s) asociados.", id,
             partidos_asociados);
    if (!confirmar_borrado_irreversible_cancha(id, detalle))
    {
        return;
    }

    int borrar_gastos = partido_preguntar_borrar_gastos_por("cancha_id", id);
    if (borrar_gastos < 0)
    {
        ui_error("No se pudieron revisar los gastos en Finanzas. No se elimino nada.\n");
        pause_console();
        return;
    }

    char motivo[256];
    if (!eliminar_cancha_y_partidos_asociados(id, borrar_gastos, motivo, sizeof(motivo)))
    {
        ui_error("No se pudo eliminar la cancha y sus partidos asociados: %s\n", motivo);
        pause_console();
        return;
    }

    mostrar_alerta_operacion("Cancha", "Eliminada con Partidos Asociados", NULL);
}

static void procesar_retiro_cancha(int id)
{
    if (!confirmar("Se retirara la cancha: no aparecera para partidos nuevos, pero conservara "
                   "historial. Continuar?"))
    {
        return;
    }

    if (!actualizar_estado_cancha(id, 0))
    {
        ui_error("No se pudo marcar la cancha como inactiva.\n");
        pause_console();
        return;
    }

    mostrar_alerta_operacion("Cancha", "Retirada (Inactiva)", NULL);
}

static void procesar_cancha_con_partidos_asociados(int id, int partidos_asociados)
{
    printf("La cancha esta asociada a %d partido(s).\n", partidos_asociados);
    printf("Elija una opcion:\n");
    printf("1) Reasignar esos partidos a otra cancha y eliminar esta cancha\n");
    printf("2) Eliminar esta cancha y TODOS los partidos asociados\n");
    printf("3) Retirar cancha (marcar INACTIVA y conservar historial)\n");
    printf("0) Cancelar\n");

    int opcion = input_int("Opcion: ");
    if (opcion == 0)
    {
        return;
    }

    switch (opcion)
    {
    case 1:
        procesar_eliminacion_reasignando_partidos_cancha(id, partidos_asociados);
        return;
    case 2:
        procesar_eliminacion_con_partidos_asociados_cancha(id, partidos_asociados);
        return;
    case 3:
        procesar_retiro_cancha(id);
        return;
    default:
        ui_error("Opcion invalida.\n");
        pause_console();
        return;
    }
}

static void eliminar_cancha_sin_partidos_asociados(int id)
{
    if (!confirmar_borrado_irreversible_cancha(id, "Se eliminara la cancha seleccionada."))
    {
        return;
    }

    sqlite3_stmt *stmt;
    if (!db_prepare_stmt(&stmt, "DELETE FROM cancha WHERE id = ?"))
    {
        ui_error("Error al eliminar la cancha.\n");
        pause_console();
        return;
    }

    sqlite3_bind_int(stmt, 1, id);
    int rc = sqlite3_step(stmt);
    int ok = rc == SQLITE_DONE && sqlite3_changes(db) > 0;
    if (!ok)
    {
        ui_error("Error al eliminar la cancha: %s\n",
                 rc == SQLITE_DONE ? "la cancha no existe" : sqlite3_errmsg(db));
    }
    db_stmt_release(stmt);
    if (!ok)
    {
        pause_console();
        return;
    }

    mostrar_alerta_operacion("Cancha", "Eliminada", NULL);
}

void eliminar_cancha(void)
{
    mostrar_pantalla("ELIMINAR CANCHA");

    if (!hay_registros("cancha"))
    {
        mostrar_no_hay_registros("canchas");
        pause_console();
        return;
    }

    listar_canchas_simple();
    printf("\n");

    int id = input_int("ID Cancha a Eliminar (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }

    if (!existe_id("cancha", id))
    {
        mostrar_no_existe("cancha");
        pause_console();
        return;
    }

    if (!cancha_esta_activa(id))
    {
        printf("La cancha seleccionada ya esta inactiva.\n");
        pause_console();
        return;
    }

    int partidos_asociados = contar_partidos_por_cancha(id);
    if (partidos_asociados < 0)
    {
        ui_error("No se pudo verificar si la cancha esta asociada a partidos.\n");
        pause_console();
        return;
    }

    if (partidos_asociados > 0)
    {
        procesar_cancha_con_partidos_asociados(id, partidos_asociados);
        return;
    }

    eliminar_cancha_sin_partidos_asociados(id);
}

static void imprimir_menu_modificar_cancha(const CanchaInfoDetalle *info,
        int mostrar_completar_info)
{
    char hora_apertura[16];
    char hora_cierre[16];
    formatear_hora_minutos(info->horario_apertura_min, hora_apertura, sizeof(hora_apertura));
    formatear_hora_minutos(info->horario_cierre_min, hora_cierre, sizeof(hora_cierre));

    clear_screen();
    print_header("MODIFICAR CANCHA");
    printf("Cancha seleccionada: %s\n\n", info->nombre);
    printf("1) Nombre: %s\n", texto_o_defecto(info->nombre, "(sin dato)"));
    printf("2) Numero de telefono: %s\n", texto_o_defecto(info->telefono, "(sin dato)"));
    printf("3) Direccion: %s\n", texto_o_defecto(info->direccion, "(sin dato)"));
    printf("4) Localidad/Zona: %s\n", texto_o_defecto(info->localidad, "(sin dato)"));
    printf("5) Tipo de cancha: %s\n", texto_tipo_cancha(info->tipo_cancha_codigo));
    printf("6) Superficie: %s\n", texto_superficie(info->superficie_codigo));
    printf("7) Estado Techada: %s\n", texto_estado_techada(info->techada_estado));
    printf("8) Iluminacion: %s\n", info->tiene_iluminacion ? "SI" : "NO");
    printf("9) Horario apertura: %s\n", hora_apertura);
    printf("10) Horario cierre: %s\n", hora_cierre);
    static const char *const etiquetas[] =
    {
        "11) Precio hora (Dia): ", "12) Precio hora (Noche): ", "13) Tiene vestuarios: ",
        "14) Tiene duchas: ",      "15) Tiene buffet: ",        "16) Tiene estacionamiento: ",
        "17) Cantidad de canchas: ", "18) Estado: ",            "19) Descripcion: ",
        "20) Contacto alternativo: "
    };
    imprimir_precios_servicios_cancha(info, etiquetas);
    printf("21) Grabacion Partido: %s\n", (info->flags & CANCHA_FLAG_GRABACION) ? "SI" : "NO");
    printf("22) Marcador: %s\n", (info->flags & CANCHA_FLAG_MARCADOR) ? "SI" : "NO");
    if (info->coordenadas.latitud != 0.0 || info->coordenadas.longitud != 0.0)
    {
        char lat_str[32];
        char lon_str[32];
        format_double_es(info->coordenadas.latitud, lat_str, sizeof(lat_str), 6);
        format_double_es(info->coordenadas.longitud, lon_str, sizeof(lon_str), 6);
        printf("23) Coordenadas: %s, %s\n", lat_str, lon_str);
    }
    else
    {
        printf("23) Coordenadas: (sin coordenadas)\n");
    }
    if (mostrar_completar_info)
    {
        printf("24) Completar Informacion\n");
    }
    printf("0) Volver\n\n");
}

enum
{
    TAM_VALOR_OPCION_CANCHA = 200
};

struct CanchaTextoDesc
{
    int opcion;
    const char *campo;
    void (*prompt)(const char *, char *, int);
    const char *mensaje;
    void (*post)(char *);
};

static int cancha_texto_compare(const void *punt_a, const void *punt_b)
{
    return ((const struct CanchaTextoDesc *)punt_a)->opcion -
           ((const struct CanchaTextoDesc *)punt_b)->opcion;
}

static const struct CanchaTextoDesc cancha_texto_campos[] =
{
    {1, "nombre", solicitar_nombre_cancha, "Nuevo nombre: ", NULL},
    {2, "telefono", solicitar_telefono_no_vacio, "Nuevo numero de telefono: ", NULL},
    {3, "direccion", solicitar_campo_no_vacio, "Nueva direccion: ", NULL},
    {4, "localidad", solicitar_campo_no_vacio, "Nueva localidad/zona: ", NULL},
    {18, "estado", solicitar_campo_no_vacio, "Estado (ej: habilitada, en mantenimiento): ", NULL},
    {19, "descripcion", input_string, "Descripcion breve: ", trim_whitespace},
    {20, "contacto_alt", solicitar_campo_no_vacio, "Nuevo contacto alternativo: ", NULL}
};

static int solicitar_texto_y_campo_cancha(int opcion, char *valor, const char **campo)
{
    if (!valor || !campo)
    {
        return 0;
    }

    struct CanchaTextoDesc key = {.opcion = opcion};
    const struct CanchaTextoDesc *found = bsearch(
            &key, cancha_texto_campos, sizeof(cancha_texto_campos) / sizeof(cancha_texto_campos[0]),
            sizeof(cancha_texto_campos[0]), cancha_texto_compare);

    if (!found)
    {
        return 0;
    }

    found->prompt(found->mensaje, valor, TAM_VALOR_OPCION_CANCHA);
    if (found->post)
    {
        found->post(valor);
    }
    *campo = found->campo;
    return 1;
}

static int procesar_opcion_texto_cancha(int id, int opcion, int *actualizado)
{
    char valor[TAM_VALOR_OPCION_CANCHA] = {0};
    const char *campo = NULL;

    if (!actualizado)
    {
        return 0;
    }

    if (!solicitar_texto_y_campo_cancha(opcion, valor, &campo))
    {
        return 0;
    }

    *actualizado = actualizar_campo_texto_cancha(id, campo, valor);
    return 1;
}

static int procesar_opcion_entero_cancha(int id, int opcion, int *actualizado)
{
    if (!actualizado)
    {
        return 0;
    }

    switch (opcion)
    {
    case 5:
        *actualizado = actualizar_campo_entero_cancha(id, "tipo_cancha_codigo",
                       solicitar_tipo_cancha_codigo());
        return 1;
    case 6:
        *actualizado =
            actualizar_campo_entero_cancha(id, "superficie_codigo", solicitar_superficie_codigo());
        return 1;
    case 7:
        *actualizado = actualizar_campo_entero_cancha(id, "techada_estado_codigo",
                       solicitar_estado_techada_codigo());
        return 1;
    case 8:
        *actualizado = actualizar_campo_entero_cancha(id, "tiene_iluminacion",
                       solicitar_si_no("Tiene iluminacion?"));
        return 1;
    case 9:
        *actualizado = actualizar_campo_entero_cancha(
                           id, "horario_apertura_min", solicitar_hora_minutos("Horario de apertura (HH:MM): "));
        return 1;
    case 10:
        *actualizado = actualizar_campo_entero_cancha(
                           id, "horario_cierre_min", solicitar_hora_minutos("Horario de cierre (HH:MM): "));
        return 1;
    case 11:
        *actualizado = actualizar_campo_entero_cancha(
                           id, "precio_hora_dia_centavos", solicitar_precio_centavos("Precio por hora (Dia): "));
        return 1;
    case 12:
        *actualizado =
            actualizar_campo_entero_cancha(id, "precio_hora_noche_centavos",
                                           solicitar_precio_centavos("Precio por hora (Noche): "));
        return 1;
    case 13:
        *actualizado = actualizar_campo_entero_cancha(id, "tiene_vestuarios",
                       solicitar_si_no("Tiene vestuarios?"));
        return 1;
    case 14:
        *actualizado =
            actualizar_campo_entero_cancha(id, "tiene_duchas", solicitar_si_no("Tiene duchas?"));
        return 1;
    case 15:
        *actualizado =
            actualizar_campo_entero_cancha(id, "tiene_buffet", solicitar_si_no("Tiene buffet?"));
        return 1;
    case 16:
        *actualizado = actualizar_campo_entero_cancha(id, "tiene_estacionamiento",
                       solicitar_si_no("Tiene estacionamiento?"));
        return 1;
    case 21:
        *actualizado = actualizar_campo_entero_cancha(id, "tiene_grabacion",
                       solicitar_si_no("Grabacion de partido?"));
        return 1;
    case 22:
        /* tiene_marcador guarda 1=SI y 2=NO. */
        *actualizado = actualizar_campo_entero_cancha(id, "tiene_marcador",
                       solicitar_si_no("Tiene marcador?") ? 1 : 2);
        return 1;
    default:
        return 0;
    }
}

static int procesar_opcion_cantidad_cancha(int id, int opcion, int *actualizado)
{
    if (!actualizado || opcion != 17)
    {
        return 0;
    }

    int cantidad = input_int("Cantidad de canchas del complejo: ");
    while (cantidad <= 0 && !feof(stdin))
    {
        printf("La cantidad debe ser mayor a 0.\n");
        cantidad = input_int("Cantidad de canchas del complejo: ");
    }

    *actualizado = actualizar_campo_entero_cancha(id, "cantidad_canchas", cantidad);
    return 1;
}

static int procesar_opcion_coordenadas_cancha(int id, int opcion, int *actualizado)
{
    if (!actualizado || opcion != 23)
    {
        return 0;
    }

    CanchaCoordenadas coords;
    if (!cancha_pedir_coordenadas(&coords) || feof(stdin))
    {
        return 1;
    }

    sqlite3_stmt *stmt;
    if (db_prepare_stmt(&stmt, "UPDATE cancha SET latitud = ?, longitud = ? WHERE id = ?"))
    {
        sqlite3_bind_double(stmt, 1, coords.latitud);
        sqlite3_bind_double(stmt, 2, coords.longitud);
        sqlite3_bind_int(stmt, 3, id);
        *actualizado = sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(db) > 0;
        db_stmt_release(stmt);
    }
    return 1;
}

static int procesar_opcion_completar_info_cancha(int id, int opcion, int mostrar_completar_info,
        int *actualizado)
{
    if (!actualizado || opcion != 24)
    {
        return 0;
    }

    if (mostrar_completar_info)
    {
        *actualizado = completar_informacion_cancha(id);
        return 1;
    }

    printf("La cancha ya tiene informacion suficiente para editar campo por campo.\n");
    pause_console();
    return 0;
}

static int procesar_opcion_modificar_cancha(int id, int opcion, int mostrar_completar_info,
        int *actualizado)
{
    if (!actualizado)
    {
        return 0;
    }

    *actualizado = 0;

    if (procesar_opcion_texto_cancha(id, opcion, actualizado))
    {
        return 1;
    }

    if (procesar_opcion_entero_cancha(id, opcion, actualizado))
    {
        return 1;
    }

    if (procesar_opcion_cantidad_cancha(id, opcion, actualizado))
    {
        return 1;
    }

    if (procesar_opcion_coordenadas_cancha(id, opcion, actualizado))
    {
        return 1;
    }

    if (opcion == 24)
    {
        return procesar_opcion_completar_info_cancha(id, opcion, mostrar_completar_info,
                actualizado);
    }

    ui_error("Opcion invalida.\n");
    pause_console();
    return 0;
}

void modificar_cancha(void)
{
    mostrar_pantalla("MODIFICAR CANCHA");

    if (!hay_registros("cancha"))
    {
        mostrar_no_hay_registros("canchas");
        pause_console();
        return;
    }

    listar_canchas_simple();
    printf("\n");

    int id = input_int("ID Cancha a Modificar (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }

    if (!existe_id("cancha", id))
    {
        mostrar_no_existe("cancha");
        pause_console();
        return;
    }

    while (1)
    {
        CanchaInfoDetalle info;
        if (!cargar_info_cancha_detalle(id, &info))
        {
            ui_error("No se pudo cargar la informacion actual de la cancha.\n");
            pause_console();
            return;
        }

        int mostrar_completar_info = cancha_necesita_completar_info(&info);
        imprimir_menu_modificar_cancha(&info, mostrar_completar_info);

        int opcion = input_int("Opcion: ");
        if (opcion == 0 || (opcion == -1 && feof(stdin)))
        {
            return;
        }

        int actualizado = 0;
        int procesada =
            procesar_opcion_modificar_cancha(id, opcion, mostrar_completar_info, &actualizado);
        if (feof(stdin))
        {
            printf("Entrada cerrada: no se guardo el cambio.\n");
            return;
        }
        if (!procesada)
        {
            continue;
        }

        if (actualizado)
        {
            ui_exito("Campo actualizado correctamente.\n");
        }
        else
        {
            ui_error("No se pudo actualizar el campo seleccionado.\n");
        }
        pause_console();
    }
}

static void ver_informacion_cancha(void)
{
    mostrar_pantalla("INFORMACION DE CANCHA");

    if (!hay_registros("cancha"))
    {
        mostrar_no_hay_registros("canchas");
        pause_console();
        return;
    }

    listar_canchas_simple();
    printf("\n");

    int id = input_int("ID Cancha para ver informacion (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }

    if (!existe_id("cancha", id))
    {
        mostrar_no_existe("cancha");
        return;
    }

    CanchaInfoDetalle info;
    if (!cargar_info_cancha_detalle(id, &info))
    {
        ui_error("No se pudo recuperar la informacion de la cancha.\n");
        pause_console();
        return;
    }

    imprimir_info_cancha_detalle(id, &info);
    pause_console();
}

static void reactivar_cancha(void)
{
    mostrar_pantalla("REACTIVAR / DESACTIVAR CANCHA");

    if (!hay_registros("cancha"))
    {
        mostrar_no_hay_registros("canchas");
        pause_console();
        return;
    }

    listar_canchas_simple();
    printf("\n");

    int id = input_int("ID Cancha (0 para cancelar): ");
    if (id == 0)
    {
        return;
    }

    if (!existe_id("cancha", id))
    {
        mostrar_no_existe("cancha");
        return;
    }

    int esta_activa = cancha_esta_activa(id);
    int nuevo_estado = esta_activa ? 0 : 1;

    if (esta_activa)
    {
        if (!confirmar("Desea desactivar esta cancha?"))
        {
            return;
        }
    }
    else
    {
        if (!confirmar("Desea reactivar esta cancha?"))
        {
            return;
        }
    }

    if (!actualizar_estado_cancha(id, nuevo_estado))
    {
        ui_error("No se pudo actualizar el estado de la cancha.\n");
        pause_console();
        return;
    }

    if (nuevo_estado == 1)
    {
        mostrar_alerta_operacion("Cancha", "Reactivada", NULL);
    }
    else
    {
        mostrar_alerta_operacion("Cancha", "Desactivada (Inactiva)", NULL);
    }
}

static const char *cancha_export_col_text(sqlite3_stmt *stmt, int col)
{
    const unsigned char *value = sqlite3_column_text(stmt, col);
    return value ? (const char *)value : "";
}

static const char *cancha_export_select_cols =
    "SELECT id, nombre, IFNULL(telefono, ''), IFNULL(direccion, ''), IFNULL(localidad, ''), "
    "IFNULL(tipo_cancha_codigo, 0), IFNULL(superficie_codigo, 0), "
    "IFNULL(techada_estado_codigo, 2), "
    "IFNULL(tiene_iluminacion, 0), IFNULL(horario_apertura_min, -1), "
    "IFNULL(horario_cierre_min, -1), "
    "IFNULL(precio_hora_dia_centavos, 0), IFNULL(precio_hora_noche_centavos, 0), "
    "IFNULL(tiene_vestuarios, 0), IFNULL(tiene_duchas, 0), IFNULL(tiene_buffet, 0), "
    "IFNULL(tiene_estacionamiento, 0), IFNULL(cantidad_canchas, 1), IFNULL(estado, ''), "
    "IFNULL(descripcion, ''), IFNULL(contacto_alt, ''), IFNULL(activa, 1), "
    "IFNULL(tiene_grabacion, 0), "
    "IFNULL(tiene_marcador, 2) ";

static int cancha_export_preparar_stmt(sqlite3_stmt **stmt, int exportar_todas, int cancha_id,
                                       int filtro_estado)
{
    char sql[1024];

    if (!stmt)
    {
        return 0;
    }

    if (exportar_todas)
    {
        const char *where = "";
        if (filtro_estado == 1)
        {
            where = "WHERE IFNULL(activa, 1) = 1 ";
        }
        else if (filtro_estado == 2)
        {
            where = "WHERE IFNULL(activa, 1) = 0 ";
        }

        snprintf(sql, sizeof(sql), "%sFROM cancha %sORDER BY id", cancha_export_select_cols, where);
        return db_prepare_stmt(stmt, sql);
    }

    snprintf(sql, sizeof(sql), "%sFROM cancha WHERE id = ? ORDER BY id", cancha_export_select_cols);
    if (!db_prepare_stmt(stmt, sql))
    {
        return 0;
    }

    sqlite3_bind_int(*stmt, 1, cancha_id);
    return 1;
}

static void cancha_export_cargar_desde_stmt(sqlite3_stmt *stmt, int *out_id,
        CanchaInfoDetalle *info)
{
    if (!stmt || !out_id || !info)
    {
        return;
    }

    memset(info, 0, sizeof(*info));
    *out_id = sqlite3_column_int(stmt, 0);

    snprintf(info->nombre, sizeof(info->nombre), "%s", cancha_export_col_text(stmt, 1));
    snprintf(info->telefono, sizeof(info->telefono), "%s", cancha_export_col_text(stmt, 2));
    snprintf(info->direccion, sizeof(info->direccion), "%s", cancha_export_col_text(stmt, 3));
    snprintf(info->localidad, sizeof(info->localidad), "%s", cancha_export_col_text(stmt, 4));

    info->tipo_cancha_codigo = sqlite3_column_int(stmt, 5);
    info->superficie_codigo = sqlite3_column_int(stmt, 6);
    info->techada_estado = sqlite3_column_int(stmt, 7);
    info->tiene_iluminacion = sqlite3_column_int(stmt, 8) ? 1 : 0;
    info->horario_apertura_min = sqlite3_column_int(stmt, 9);
    info->horario_cierre_min = sqlite3_column_int(stmt, 10);
    info->precio_hora_dia_centavos = sqlite3_column_int(stmt, 11);
    info->precio_hora_noche_centavos = sqlite3_column_int(stmt, 12);
    info->servicios.vestuarios = sqlite3_column_int(stmt, 13) ? 1 : 0;
    info->servicios.duchas = sqlite3_column_int(stmt, 14) ? 1 : 0;
    info->servicios.buffet = sqlite3_column_int(stmt, 15) ? 1 : 0;
    info->servicios.estacionamiento = sqlite3_column_int(stmt, 16) ? 1 : 0;
    info->cantidad_canchas = sqlite3_column_int(stmt, 17);
    if (info->cantidad_canchas <= 0)
    {
        info->cantidad_canchas = 1;
    }

    snprintf(info->estado, sizeof(info->estado), "%s", cancha_export_col_text(stmt, 18));
    snprintf(info->descripcion, sizeof(info->descripcion), "%s", cancha_export_col_text(stmt, 19));
    snprintf(info->contacto_alt, sizeof(info->contacto_alt), "%s",
             cancha_export_col_text(stmt, 20));
    info->flags = 0;
    if (sqlite3_column_int(stmt, 21) == 1)
        info->flags |= CANCHA_FLAG_ACTIVADA;
    if (sqlite3_column_int(stmt, 22))
        info->flags |= CANCHA_FLAG_GRABACION;
    if (sqlite3_column_int(stmt, 23) == 1)
        info->flags |= CANCHA_FLAG_MARCADOR;
}

static void cancha_export_generar_nombre_archivo(char *dest, size_t size, const char *ext,
        int exportar_todas, int cancha_id,
        int filtro_estado)
{
    if (!dest || size == 0 || !ext)
    {
        return;
    }

    if (exportar_todas)
    {
        const char *sufijo = "";
        if (filtro_estado == 1)
        {
            sufijo = "_activas";
        }
        else if (filtro_estado == 2)
        {
            sufijo = "_inactivas";
        }
        snprintf(dest, size, "canchas%s_informacion.%s", sufijo, ext);
    }
    else
    {
        snprintf(dest, size, "cancha_%d_informacion.%s", cancha_id, ext);
    }
}

static void cancha_export_write_csv_field(FILE *file, const char *value)
{
    const char *safe = value ? value : "";
    fputc('"', file);
    while (*safe)
    {
        if (*safe == '"')
        {
            fputs("\"\"", file);
        }
        else
        {
            fputc(*safe, file);
        }
        safe++;
    }
    fputc('"', file);
}

static void cancha_export_write_html_text(FILE *file, const char *value)
{
    fputs(html_texto(value), file);
}

static const char *cancha_export_estado_texto(int activa)
{
    return activa ? "ACTIVA" : "INACTIVA";
}

static int cancha_export_info_txt(int exportar_todas, int cancha_id, int filtro_estado)
{
    sqlite3_stmt *stmt = NULL;
    char filename[128];
    cancha_export_generar_nombre_archivo(filename, sizeof(filename), "txt", exportar_todas,
                                         cancha_id, filtro_estado);

    FILE *file = abrir_archivo_exportacion(filename, "Error al crear archivo TXT de canchas.");
    if (!file)
    {
        return 0;
    }

    if (!cancha_export_preparar_stmt(&stmt, exportar_todas, cancha_id, filtro_estado))
    {
        (void)app_fclose_escritura(file);
        ui_error("Error al consultar canchas para exportar.\n");
        return 0;
    }

    int total = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int id = 0;
        CanchaInfoDetalle info = {0};
        char hora_apertura[16];
        char hora_cierre[16];

        cancha_export_cargar_desde_stmt(stmt, &id, &info);
        formatear_hora_minutos(info.horario_apertura_min, hora_apertura, sizeof(hora_apertura));
        formatear_hora_minutos(info.horario_cierre_min, hora_cierre, sizeof(hora_cierre));

        fprintf(file, "========================================\n");
        fprintf(file, "ID                 : %d\n", id);
        fprintf(file, "Nombre             : %s\n", texto_o_defecto(info.nombre, "(sin dato)"));
        fprintf(file, "Telefono           : %s\n", texto_o_defecto(info.telefono, "(sin dato)"));
        fprintf(file, "Direccion          : %s\n", texto_o_defecto(info.direccion, "(sin dato)"));
        fprintf(file, "Localidad          : %s\n", texto_o_defecto(info.localidad, "(sin dato)"));
        fprintf(file, "Tipo de Cancha     : %s\n", texto_tipo_cancha(info.tipo_cancha_codigo));
        fprintf(file, "Superficie         : %s\n", texto_superficie(info.superficie_codigo));
        fprintf(file, "Techada            : %s\n", texto_estado_techada(info.techada_estado));
        fprintf(file, "Iluminacion        : %s\n", info.tiene_iluminacion ? "SI" : "NO");
        fprintf(file, "Horario            : %s - %s\n", hora_apertura, hora_cierre);
        fprintf(file, "Precio Hora Dia    : %.2f\n", (double)info.precio_hora_dia_centavos / 100.0);
        fprintf(file, "Precio Hora Noche  : %.2f\n",
                (double)info.precio_hora_noche_centavos / 100.0);
        fprintf(file, "Vestuarios         : %s\n", info.servicios.vestuarios ? "SI" : "NO");
        fprintf(file, "Duchas             : %s\n", info.servicios.duchas ? "SI" : "NO");
        fprintf(file, "Buffet             : %s\n", info.servicios.buffet ? "SI" : "NO");
        fprintf(file, "Estacionamiento    : %s\n", info.servicios.estacionamiento ? "SI" : "NO");
        fprintf(file, "Cantidad Canchas   : %d\n", info.cantidad_canchas);
        fprintf(file, "Estado Pasto       : %s\n", texto_o_defecto(info.estado, "(sin dato)"));
        fprintf(file, "Descripcion        : %s\n", texto_o_defecto(info.descripcion, "(sin dato)"));
        fprintf(file, "Contacto Alterno   : %s\n",
                texto_o_defecto(info.contacto_alt, "(sin dato)"));
        fprintf(file, "Grabacion Partido  : %s\n",
                (info.flags & CANCHA_FLAG_GRABACION) ? "SI" : "NO");
        fprintf(file, "Marcador           : %s\n",
                (info.flags & CANCHA_FLAG_MARCADOR) ? "SI" : "NO");
        fprintf(file, "Estado             : %s\n",
                cancha_export_estado_texto((info.flags & CANCHA_FLAG_ACTIVADA) ? 1 : 0));
        fprintf(file, "========================================\n\n");
        total++;
    }

    db_stmt_release(stmt);
    if (!app_fclose_escritura(file))
    {
        ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path(filename));
        return 0;
    }

    if (total == 0)
    {
        printf("No se encontraron canchas para exportar.\n");
        return 0;
    }

    printf("Exportado TXT: %s\n", filename);
    return 1;
}

static int cancha_export_info_csv(int exportar_todas, int cancha_id, int filtro_estado)
{
    sqlite3_stmt *stmt = NULL;
    char filename[128];
    cancha_export_generar_nombre_archivo(filename, sizeof(filename), "csv", exportar_todas,
                                         cancha_id, filtro_estado);

    FILE *file = abrir_archivo_exportacion(filename, "Error al crear archivo CSV de canchas.");
    if (!file)
    {
        return 0;
    }

    if (!cancha_export_preparar_stmt(&stmt, exportar_todas, cancha_id, filtro_estado))
    {
        (void)app_fclose_escritura(file);
        ui_error("Error al consultar canchas para exportar.\n");
        return 0;
    }

    fprintf(file,
            "id,nombre,telefono,direccion,localidad,tipo_cancha,superficie,techada,iluminacion,"
            "horario_apertura,horario_cierre,precio_hora_dia,precio_hora_noche,vestuarios,"
            "duchas,buffet,estacionamiento,cantidad_canchas,estado_pasto,descripcion,contacto_"
            "alterno,grabacion_partido,marcador,estado\n");

    int total = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int id = 0;
        CanchaInfoDetalle info = {0};
        char hora_apertura[16];
        char hora_cierre[16];

        cancha_export_cargar_desde_stmt(stmt, &id, &info);
        formatear_hora_minutos(info.horario_apertura_min, hora_apertura, sizeof(hora_apertura));
        formatear_hora_minutos(info.horario_cierre_min, hora_cierre, sizeof(hora_cierre));

        fprintf(file, "%d,", id);
        cancha_export_write_csv_field(file, texto_o_defecto(info.nombre, ""));
        fprintf(file, ",");
        cancha_export_write_csv_field(file, texto_o_defecto(info.telefono, ""));
        fprintf(file, ",");
        cancha_export_write_csv_field(file, texto_o_defecto(info.direccion, ""));
        fprintf(file, ",");
        cancha_export_write_csv_field(file, texto_o_defecto(info.localidad, ""));
        fprintf(file, ",");
        cancha_export_write_csv_field(file, texto_tipo_cancha(info.tipo_cancha_codigo));
        fprintf(file, ",");
        cancha_export_write_csv_field(file, texto_superficie(info.superficie_codigo));
        fprintf(file, ",");
        cancha_export_write_csv_field(file, texto_estado_techada(info.techada_estado));
        fprintf(file, ",");
        cancha_export_write_csv_field(file, info.tiene_iluminacion ? "SI" : "NO");
        fprintf(file, ",");
        cancha_export_write_csv_field(file, hora_apertura);
        fprintf(file, ",");
        cancha_export_write_csv_field(file, hora_cierre);
        fprintf(file, ",%.2f,%.2f,%d,%d,%d,%d,%d,", (double)info.precio_hora_dia_centavos / 100.0,
                (double)info.precio_hora_noche_centavos / 100.0, info.servicios.vestuarios,
                info.servicios.duchas, info.servicios.buffet, info.servicios.estacionamiento,
                info.cantidad_canchas);
        cancha_export_write_csv_field(file, texto_o_defecto(info.estado, ""));
        fprintf(file, ",");
        cancha_export_write_csv_field(file, texto_o_defecto(info.descripcion, ""));
        fprintf(file, ",");
        cancha_export_write_csv_field(file, texto_o_defecto(info.contacto_alt, ""));
        fprintf(file, ",");
        cancha_export_write_csv_field(file, (info.flags & CANCHA_FLAG_GRABACION) ? "SI" : "NO");
        fprintf(file, ",");
        cancha_export_write_csv_field(file, (info.flags & CANCHA_FLAG_MARCADOR) ? "SI" : "NO");
        fprintf(file, ",");
        cancha_export_write_csv_field(
            file, cancha_export_estado_texto((info.flags & CANCHA_FLAG_ACTIVADA) ? 1 : 0));
        fprintf(file, "\n");

        total++;
    }

    db_stmt_release(stmt);
    if (!app_fclose_escritura(file))
    {
        ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path(filename));
        return 0;
    }

    if (total == 0)
    {
        printf("No se encontraron canchas para exportar.\n");
        return 0;
    }

    printf("Exportado CSV: %s\n", filename);
    return 1;
}

static cJSON *cancha_export_json_build_item(sqlite3_stmt *stmt)
{
    int id = 0;
    CanchaInfoDetalle info = {0};
    char hora_apertura[16];
    char hora_cierre[16];
    cJSON *item = cJSON_CreateObject();

    if (!item)
    {
        return NULL;
    }

    cancha_export_cargar_desde_stmt(stmt, &id, &info);
    formatear_hora_minutos(info.horario_apertura_min, hora_apertura, sizeof(hora_apertura));
    formatear_hora_minutos(info.horario_cierre_min, hora_cierre, sizeof(hora_cierre));

    cJSON_AddNumberToObject(item, "id", id);
    cJSON_AddStringToObject(item, "nombre", texto_o_defecto(info.nombre, ""));
    cJSON_AddStringToObject(item, "telefono", texto_o_defecto(info.telefono, ""));
    cJSON_AddStringToObject(item, "direccion", texto_o_defecto(info.direccion, ""));
    cJSON_AddStringToObject(item, "localidad", texto_o_defecto(info.localidad, ""));
    cJSON_AddStringToObject(item, "tipo_cancha", texto_tipo_cancha(info.tipo_cancha_codigo));
    cJSON_AddStringToObject(item, "superficie", texto_superficie(info.superficie_codigo));
    cJSON_AddStringToObject(item, "techada", texto_estado_techada(info.techada_estado));
    cJSON_AddBoolToObject(item, "tiene_iluminacion", info.tiene_iluminacion);
    cJSON_AddStringToObject(item, "horario_apertura", hora_apertura);
    cJSON_AddStringToObject(item, "horario_cierre", hora_cierre);
    cJSON_AddNumberToObject(item, "precio_hora_dia", (double)info.precio_hora_dia_centavos / 100.0);
    cJSON_AddNumberToObject(item, "precio_hora_noche",
                            (double)info.precio_hora_noche_centavos / 100.0);
    cJSON_AddBoolToObject(item, "tiene_vestuarios", info.servicios.vestuarios);
    cJSON_AddBoolToObject(item, "tiene_duchas", info.servicios.duchas);
    cJSON_AddBoolToObject(item, "tiene_buffet", info.servicios.buffet);
    cJSON_AddBoolToObject(item, "tiene_estacionamiento", info.servicios.estacionamiento);
    cJSON_AddNumberToObject(item, "cantidad_canchas", info.cantidad_canchas);
    cJSON_AddStringToObject(item, "estado_pasto", texto_o_defecto(info.estado, ""));
    cJSON_AddStringToObject(item, "descripcion", texto_o_defecto(info.descripcion, ""));
    cJSON_AddStringToObject(item, "contacto_alterno", texto_o_defecto(info.contacto_alt, ""));
    cJSON_AddBoolToObject(item, "tiene_grabacion", (info.flags & CANCHA_FLAG_GRABACION) != 0);
    cJSON_AddBoolToObject(item, "tiene_marcador", (info.flags & CANCHA_FLAG_MARCADOR) != 0);
    cJSON_AddStringToObject(
        item, "estado", cancha_export_estado_texto((info.flags & CANCHA_FLAG_ACTIVADA) ? 1 : 0));

    return item;
}

static int cancha_export_info_json(int exportar_todas, int cancha_id, int filtro_estado)
{
    sqlite3_stmt *stmt = NULL;
    char filename[128];
    cancha_export_generar_nombre_archivo(filename, sizeof(filename), "json", exportar_todas,
                                         cancha_id, filtro_estado);

    FILE *file = abrir_archivo_exportacion(filename, "Error al crear archivo JSON de canchas.");
    if (!file)
    {
        return 0;
    }

    if (!cancha_export_preparar_stmt(&stmt, exportar_todas, cancha_id, filtro_estado))
    {
        (void)app_fclose_escritura(file);
        ui_error("Error al consultar canchas para exportar.\n");
        return 0;
    }

    cJSON *root = cJSON_CreateObject();
    cJSON *array = cJSON_CreateArray();
    if (!root || !array)
    {
        if (root)
        {
            cJSON_Delete(root);
        }
        if (array)
        {
            cJSON_Delete(array);
        }
        db_stmt_release(stmt);
        (void)app_fclose_escritura(file);
        ui_error("Error al construir el JSON de canchas.\n");
        return 0;
    }

    cJSON_AddStringToObject(root, "tipo_exportacion", "canchas_informacion");
    cJSON_AddStringToObject(root, "alcance", exportar_todas ? "todas" : "una");
    if (!exportar_todas)
    {
        cJSON_AddNumberToObject(root, "cancha_id", cancha_id);
    }
    cJSON_AddItemToObject(root, "canchas", array);

    int total = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        cJSON *item = cancha_export_json_build_item(stmt);
        if (!item)
        {
            continue;
        }

        cJSON_AddItemToArray(array, item);
        total++;
    }

    db_stmt_release(stmt);

    if (total == 0)
    {
        cJSON_Delete(root);
        (void)app_fclose_escritura(file);
        printf("No se encontraron canchas para exportar.\n");
        return 0;
    }

    cJSON_AddNumberToObject(root, "total", total);
    char *json_str = cJSON_Print(root);
    if (!json_str)
    {
        cJSON_Delete(root);
        (void)app_fclose_escritura(file);
        ui_error("Error al serializar el JSON de canchas.\n");
        return 0;
    }

    fprintf(file, "%s", json_str);
    free(json_str);
    cJSON_Delete(root);
    if (!app_fclose_escritura(file))
    {
        ui_error("Error: no se pudo escribir el archivo %s\n", filename);
        return 0;
    }

    printf("Exportado JSON: %s\n", filename);
    return 1;
}

static int cancha_export_info_html(int exportar_todas, int cancha_id, int filtro_estado)
{
    sqlite3_stmt *stmt = NULL;
    char filename[128];
    cancha_export_generar_nombre_archivo(filename, sizeof(filename), "html", exportar_todas,
                                         cancha_id, filtro_estado);

    FILE *file = abrir_archivo_exportacion(filename, "Error al crear archivo HTML de canchas.");
    if (!file)
    {
        return 0;
    }

    if (!cancha_export_preparar_stmt(&stmt, exportar_todas, cancha_id, filtro_estado))
    {
        (void)app_fclose_escritura(file);
        ui_error("Error al consultar canchas para exportar.\n");
        return 0;
    }

    export_write_html_begin(file, "Informacion de Canchas");
    fprintf(file, "<div class=\"section-card\"><h2>Canchas Registradas</h2><table><thead><tr>");
    fprintf(file, "<th>ID</th><th>Nombre</th><th>Telefono</th><th>Direccion</th><th>Localidad</"
            "th><th>Tipo</th><th>Superficie</th><th>Techada</th><th>Iluminacion</"
            "th><th>Apertura</th><th>Cierre</th><th>Precio Dia</th><th>Precio "
            "Noche</th><th>Vestuarios</th><th>Duchas</th><th>Buffet</th><th>Estacionamiento</"
            "th><th>Cantidad</th><th>Estado Pasto</th><th>Descripcion</th><th>Contacto "
            "Alterno</th><th>Grabacion</th><th>Marcador</th><th>Estado</th>");
    fprintf(file, "</tr></thead><tbody>\n");

    int total = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int id = 0;
        CanchaInfoDetalle info = {0};
        char hora_apertura[16];
        char hora_cierre[16];

        cancha_export_cargar_desde_stmt(stmt, &id, &info);
        formatear_hora_minutos(info.horario_apertura_min, hora_apertura, sizeof(hora_apertura));
        formatear_hora_minutos(info.horario_cierre_min, hora_cierre, sizeof(hora_cierre));

        fprintf(file, "<tr><td>%d</td><td>", id);
        cancha_export_write_html_text(file, texto_o_defecto(info.nombre, ""));
        fprintf(file, "</td><td>");
        cancha_export_write_html_text(file, texto_o_defecto(info.telefono, ""));
        fprintf(file, "</td><td>");
        cancha_export_write_html_text(file, texto_o_defecto(info.direccion, ""));
        fprintf(file, "</td><td>");
        cancha_export_write_html_text(file, texto_o_defecto(info.localidad, ""));
        fprintf(file, "</td><td>");
        cancha_export_write_html_text(file, texto_tipo_cancha(info.tipo_cancha_codigo));
        fprintf(file, "</td><td>");
        cancha_export_write_html_text(file, texto_superficie(info.superficie_codigo));
        fprintf(file, "</td><td>");
        cancha_export_write_html_text(file, texto_estado_techada(info.techada_estado));
        fprintf(file, "</td><td>%s</td>", info.tiene_iluminacion ? "SI" : "NO");
        fprintf(file, "<td>%s</td><td>%s</td>", html_texto(hora_apertura), html_texto(hora_cierre));
        fprintf(file, "<td>%.2f</td><td>%.2f</td>", (double)info.precio_hora_dia_centavos / 100.0,
                (double)info.precio_hora_noche_centavos / 100.0);
        fprintf(file, "<td>%s</td><td>%s</td><td>%s</td><td>%s</td>",
                info.servicios.vestuarios ? "SI" : "NO", info.servicios.duchas ? "SI" : "NO",
                info.servicios.buffet ? "SI" : "NO", info.servicios.estacionamiento ? "SI" : "NO");
        fprintf(file, "<td>%d</td><td>", info.cantidad_canchas);
        cancha_export_write_html_text(file, texto_o_defecto(info.estado, ""));
        fprintf(file, "</td><td>");
        cancha_export_write_html_text(file, texto_o_defecto(info.descripcion, ""));
        fprintf(file, "</td><td>");
        cancha_export_write_html_text(file, texto_o_defecto(info.contacto_alt, ""));
        fprintf(file, "</td><td>%s</td>", (info.flags & CANCHA_FLAG_GRABACION) ? "SI" : "NO");
        fprintf(file, "<td>%s</td>", (info.flags & CANCHA_FLAG_MARCADOR) ? "SI" : "NO");
        fprintf(file, "<td>%s</td></tr>\n",
                cancha_export_estado_texto((info.flags & CANCHA_FLAG_ACTIVADA) ? 1 : 0));

        total++;
    }

    db_stmt_release(stmt);

    fprintf(file, "</tbody></table></div>");
    export_write_html_footer(file, NULL);
    if (!app_fclose_escritura(file))
    {
        ui_error("Error: no se pudo escribir el archivo %s\n", get_export_path(filename));
        return 0;
    }

    if (total == 0)
    {
        printf("No se encontraron canchas para exportar.\n");
        return 0;
    }

    printf("Exportado HTML: %s\n", filename);
    return 1;
}

static void cancha_export_pdf_ascii(const char *src, char *dst, size_t dst_size)
{
    sanitizar_ascii_basico(src, dst, dst_size);
}

typedef struct
{
    struct pdf_doc *pdf;
    struct pdf_object *page;
    float y;
    int warned;
    float margin;
} CanchaExportPdfCtx;

static CanchaExportPdfCtx cancha_export_pdf_add_line(CanchaExportPdfCtx ctx, const char *text,
        float size, float leading)
{
    if (!ctx.pdf || !ctx.page || !text)
    {
        return ctx;
    }

    if (ctx.y < ctx.margin + leading)
    {
        ctx.page = pdf_append_page(ctx.pdf);
        if (!ctx.page)
        {
            return ctx;
        }
        pdf_page_set_size(ctx.pdf, ctx.page, PDF_A4_WIDTH, PDF_A4_HEIGHT);
        ctx.y = pdf_page_height(ctx.page) - ctx.margin;
    }

    int result = pdf_add_text(ctx.pdf, ctx.page, text, size, ctx.margin, ctx.y, PDF_BLACK);
    if (result < 0)
    {
        char ascii_text[1024];
        cancha_export_pdf_ascii(text, ascii_text, sizeof(ascii_text));
        result = pdf_add_text(ctx.pdf, ctx.page, ascii_text, size, ctx.margin, ctx.y, PDF_BLACK);
        if (result < 0 && !ctx.warned)
        {
            int errval = 0;
            const char *err = pdf_get_err(ctx.pdf, &errval);
            ui_aviso("Advertencia PDF: no se pudo escribir texto (%d): %s\n", errval,
                     err ? err : "error desconocido");
            ctx.warned = 1;
        }
    }

    ctx.y -= leading;
    return ctx;
}

static CanchaExportPdfCtx cancha_export_pdf_print_fila(CanchaExportPdfCtx ctx, int id,
        CanchaInfoDetalle const *detalle,
        const char *hora_apertura,
        const char *hora_cierre)
{
    char line[512];

    snprintf(line, sizeof(line), "----------------------------------------");
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);

    snprintf(line, sizeof(line), "ID: %d", id);
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);

    snprintf(line, sizeof(line), "Nombre: %s", texto_o_defecto(detalle->nombre, "(sin dato)"));
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Telefono: %s", texto_o_defecto(detalle->telefono, "(sin dato)"));
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Direccion: %s",
             texto_o_defecto(detalle->direccion, "(sin dato)"));
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Localidad: %s",
             texto_o_defecto(detalle->localidad, "(sin dato)"));
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Tipo de Cancha: %s",
             texto_tipo_cancha(detalle->tipo_cancha_codigo));
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Superficie: %s", texto_superficie(detalle->superficie_codigo));
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Techada: %s", texto_estado_techada(detalle->techada_estado));
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Iluminacion: %s", detalle->tiene_iluminacion ? "SI" : "NO");
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);

    snprintf(line, sizeof(line), "Horario: %s - %s", hora_apertura, hora_cierre);
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);

    snprintf(line, sizeof(line), "Precio Hora Dia: $%.2f",
             (double)detalle->precio_hora_dia_centavos / 100.0);
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Precio Hora Noche: $%.2f",
             (double)detalle->precio_hora_noche_centavos / 100.0);
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);

    snprintf(line, sizeof(line), "Vestuarios: %s | Duchas: %s | Buffet: %s | Estacionamiento: %s",
             detalle->servicios.vestuarios ? "SI" : "NO", detalle->servicios.duchas ? "SI" : "NO",
             detalle->servicios.buffet ? "SI" : "NO",
             detalle->servicios.estacionamiento ? "SI" : "NO");
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);

    snprintf(line, sizeof(line), "Cantidad Canchas: %d", detalle->cantidad_canchas);
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Estado Pasto: %s",
             texto_o_defecto(detalle->estado, "(sin dato)"));
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Descripcion: %s",
             texto_o_defecto(detalle->descripcion, "(sin dato)"));
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Contacto Alterno: %s",
             texto_o_defecto(detalle->contacto_alt, "(sin dato)"));
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Grabacion Partido: %s",
             (detalle->flags & CANCHA_FLAG_GRABACION) ? "SI" : "NO");
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 12.0f);
    snprintf(line, sizeof(line), "Estado: %s",
             cancha_export_estado_texto((detalle->flags & CANCHA_FLAG_ACTIVADA) ? 1 : 0));
    ctx = cancha_export_pdf_add_line(ctx, line, 10.0f, 14.0f);

    return ctx;
}

static int cancha_export_info_pdf(int exportar_todas, int cancha_id, int filtro_estado)
{
    sqlite3_stmt *stmt = NULL;
    char filename[128];
    cancha_export_generar_nombre_archivo(filename, sizeof(filename), "pdf", exportar_todas,
                                         cancha_id, filtro_estado);

    if (!cancha_export_preparar_stmt(&stmt, exportar_todas, cancha_id, filtro_estado))
    {
        ui_error("Error al consultar canchas para exportar.\n");
        return 0;
    }

    struct pdf_info info;
    memset(&info, 0, sizeof(info));
    snprintf(info.creator, sizeof(info.creator), "MiFutbolC");
    snprintf(info.producer, sizeof(info.producer), "MiFutbolC");
    snprintf(info.title, sizeof(info.title), "Informacion de Canchas");
    snprintf(info.author, sizeof(info.author), "MiFutbolC");
    snprintf(info.subject, sizeof(info.subject), "Exportacion de canchas");
    get_datetime(info.date, (int)sizeof(info.date));

    struct pdf_doc *pdf = pdf_create(PDF_A4_WIDTH, PDF_A4_HEIGHT, &info);
    if (!pdf)
    {
        db_stmt_release(stmt);
        ui_error("Error al crear documento PDF.\n");
        return 0;
    }

    struct pdf_object *page = pdf_append_page(pdf);
    if (!page)
    {
        db_stmt_release(stmt);
        pdf_destroy(pdf);
        ui_error("Error al crear pagina PDF.\n");
        return 0;
    }

    pdf_page_set_size(pdf, page, PDF_A4_WIDTH, PDF_A4_HEIGHT);
    pdf_set_font(pdf, "Helvetica");

    float y = pdf_page_height(page) - 40.0f;
    CanchaExportPdfCtx pdf_ctx = {pdf, page, y, 0, 40.0f};

    pdf_ctx = cancha_export_pdf_add_line(pdf_ctx, "INFORMACION DE CANCHAS", 14.0f, 18.0f);
    pdf_ctx = cancha_export_pdf_add_line(
                  pdf_ctx, exportar_todas ? "Alcance: Todas las canchas" : "Alcance: Una cancha", 10.0f,
                  14.0f);
    if (!exportar_todas)
    {
        char alcance_line[64];
        snprintf(alcance_line, sizeof(alcance_line), "Cancha ID: %d", cancha_id);
        pdf_ctx = cancha_export_pdf_add_line(pdf_ctx, alcance_line, 10.0f, 14.0f);
    }
    pdf_ctx = cancha_export_pdf_add_line(pdf_ctx, "", 10.0f, 10.0f);

    int total = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int id = 0;
        CanchaInfoDetalle detalle = {0};
        char hora_apertura[16];
        char hora_cierre[16];

        cancha_export_cargar_desde_stmt(stmt, &id, &detalle);
        formatear_hora_minutos(detalle.horario_apertura_min, hora_apertura, sizeof(hora_apertura));
        formatear_hora_minutos(detalle.horario_cierre_min, hora_cierre, sizeof(hora_cierre));

        pdf_ctx = cancha_export_pdf_print_fila(pdf_ctx, id, &detalle, hora_apertura, hora_cierre);
        total++;
    }

    db_stmt_release(stmt);

    if (total == 0)
    {
        pdf_destroy(pdf);
        printf("No se encontraron canchas para exportar.\n");
        return 0;
    }

    const char *pdf_path = get_export_path(filename);
    if (pdf_save(pdf, pdf_path) < 0)
    {
        int errval = 0;
        const char *err = pdf_get_err(pdf, &errval);
        ui_error("Error al guardar PDF (%d): %s\n", errval, err ? err : "error desconocido");
        pdf_destroy(pdf);
        return 0;
    }

    pdf_destroy(pdf);
    printf("Exportado PDF: %s\n", filename);
    return 1;
}

static int cancha_export_solicitar_alcance(int *exportar_todas, int *cancha_id)
{
    if (!exportar_todas || !cancha_id)
    {
        return 0;
    }

    while (1)
    {
        printf("\nQue desea exportar?\n");
        printf("1) Todas las canchas\n");
        printf("2) Solo una cancha\n");
        printf("0) Cancelar\n");

        int opcion = input_int("Opcion: ");
        if (opcion == 0 || (opcion == -1 && feof(stdin)))
        {
            return 0;
        }

        if (opcion == 1)
        {
            *exportar_todas = 1;
            *cancha_id = 0;
            return 1;
        }

        if (opcion == 2)
        {
            listar_canchas_simple();
            printf("\n");
            int id = input_int("ID de cancha a exportar (0 para cancelar): ");
            if (id == 0)
            {
                return 0;
            }

            if (!existe_id("cancha", id))
            {
                mostrar_no_existe("cancha");
                continue;
            }

            *exportar_todas = 0;
            *cancha_id = id;
            return 1;
        }

        ui_error("Opcion invalida.\n");
    }
}

static int cancha_export_solicitar_formato_especifico(void)
{
    while (1)
    {
        printf("\nFormato a exportar:\n");
        printf("1) TXT\n");
        printf("2) CSV\n");
        printf("3) JSON\n");
        printf("4) HTML\n");
        printf("5) PDF\n");
        printf("0) Cancelar\n");

        int formato = input_int("Formato: ");
        if (formato >= 0 && formato <= 5)
        {
            return formato;
        }
        if (feof(stdin))
        {
            return 0;
        }
        ui_error("Opcion invalida.\n");
    }
}

static int cancha_export_ejecutar_formato(int formato, int exportar_todas, int cancha_id,
        int filtro_estado)
{
    switch (formato)
    {
    case 1:
        return cancha_export_info_txt(exportar_todas, cancha_id, filtro_estado);
    case 2:
        return cancha_export_info_csv(exportar_todas, cancha_id, filtro_estado);
    case 3:
        return cancha_export_info_json(exportar_todas, cancha_id, filtro_estado);
    case 4:
        return cancha_export_info_html(exportar_todas, cancha_id, filtro_estado);
    case 5:
        return cancha_export_info_pdf(exportar_todas, cancha_id, filtro_estado);
    default:
        return -1;
    }
}

static int cancha_export_ejecutar_todos(int exportar_todas, int cancha_id, int filtro_estado)
{
    int exitos = 0;
    exitos += cancha_export_info_txt(exportar_todas, cancha_id, filtro_estado);
    exitos += cancha_export_info_csv(exportar_todas, cancha_id, filtro_estado);
    exitos += cancha_export_info_json(exportar_todas, cancha_id, filtro_estado);
    exitos += cancha_export_info_html(exportar_todas, cancha_id, filtro_estado);
    exitos += cancha_export_info_pdf(exportar_todas, cancha_id, filtro_estado);
    return exitos;
}

static int cancha_export_ejecutar_por_modo(int modo, int exportar_todas, int cancha_id,
        int filtro_estado)
{
    if (modo == 1)
    {
        int formato = cancha_export_solicitar_formato_especifico();
        if (formato == 0)
        {
            return -2;
        }

        return cancha_export_ejecutar_formato(formato, exportar_todas, cancha_id, filtro_estado);
    }

    if (modo == 2)
    {
        return cancha_export_ejecutar_todos(exportar_todas, cancha_id, filtro_estado);
    }

    return -1;
}

static void cancha_export_construir_detalle(int exportar_todas, int cancha_id, char *detalle,
        size_t detalle_size)
{
    if (exportar_todas)
    {
        snprintf(detalle, detalle_size, "Todas las canchas");
        return;
    }

    snprintf(detalle, detalle_size, "Cancha ID %d", cancha_id);
}

static void exportar_informacion_canchas(void)
{
    mostrar_pantalla("EXPORTAR INFORMACION DE CANCHAS");

    if (!hay_registros("cancha"))
    {
        mostrar_no_hay_registros("canchas");
        pause_console();
        return;
    }

    int exportar_todas = 1;
    int cancha_id = 0;
    if (!cancha_export_solicitar_alcance(&exportar_todas, &cancha_id))
    {
        return;
    }

    printf("\nComo desea exportar?\n");
    printf("1) En un formato especifico\n");
    printf("2) En todos los formatos\n");
    printf("0) Cancelar\n");

    int modo = input_int("Opcion: ");
    if (modo == 0)
    {
        return;
    }

    int exitos = cancha_export_ejecutar_por_modo(modo, exportar_todas, cancha_id, 0);
    if (exitos == -2)
    {
        return;
    }

    if (exitos == -1)
    {
        ui_error("Opcion invalida.\n");
        pause_console();
        return;
    }

    if (exitos > 0)
    {
        char detalle[64];
        cancha_export_construir_detalle(exportar_todas, cancha_id, detalle, sizeof(detalle));
        mostrar_alerta_operacion("Cancha", "Informacion Exportada", detalle);
    }
    else
    {
        ui_error("No se pudo completar la exportacion.\n");
        pause_console();
    }
}

void menu_canchas(void)
{
    MenuItem items[] = {{1, "Crear", &crear_cancha},
        {2, "Listar", &listar_canchas},
        {3, "Modificar", &modificar_cancha},
        {4, "Eliminar", &eliminar_cancha},
        {5, "Cargar Imagen", &cargar_imagen_cancha},
        {6, "Ver Imagen", &ver_imagen_cancha},
        {7, "Ver Informacion", &ver_informacion_cancha},
        {8, "Reactivar/Desactivar Cancha", &reactivar_cancha},
        {9, "Exportar Informacion", &exportar_informacion_canchas},
        {0, "Volver", NULL}
    };

    ejecutar_menu("CANCHAS", items, 10);
}
