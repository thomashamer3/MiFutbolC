/* Modificar Partido: ficha, cambio de cada campo y cambio de los datos principales juntos. */

#include "partido.h"
#include "partido_internal.h"
#include "clima_diferido.h"
#include "db.h"
#include "financiamiento.h"
#include "menu.h"
#include "settings.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>


static void modificar_campo_texto_partido(const char *campo, const char *prompt,
        const char *mensaje_exito, int buffer_size);
static void menu_modificar_rendimiento_y_estado_partido(void);
static void menu_modificar_detalle_ampliado_partido(void);
static void modificar_detalle_evento_partido(const char *campo, const char *etiqueta,
        int es_asistencia, const char *mensaje_exito);

static int current_partido_id;

int partido_diferencia_con_signo(int resultado, int diferencia)
{
    int d = abs(diferencia);
    if (resultado == 1)
    {
        return d;
    }
    if (resultado == 3)
    {
        return -d;
    }
    return 0;
}

/*
 * Ejecuta un UPDATE de partido ya enlazado y lo libera. Devuelve 1 solo si
 * guardo la fila; si no, muestra el motivo real.
 */
static int ejecutar_update_partido(sqlite3_stmt *stmt)
{
    int ok = sqlite3_step(stmt) == SQLITE_DONE;
    if (!ok)
    {
        ui_error("No se pudo guardar el cambio: %s\n", sqlite3_errmsg(db));
    }
    else if (sqlite3_changes(db) == 0)
    {
        ok = 0;
        ui_error("No se pudo guardar el cambio: el partido ya no existe.\n");
    }
    sqlite3_finalize(stmt);
    return ok;
}

static int preparar_update_partido(const char *sql, sqlite3_stmt **stmt)
{
    if (preparar_stmt(sql, stmt))
    {
        return 1;
    }
    ui_error("No se pudo guardar el cambio: %s\n", sqlite3_errmsg(db));
    return 0;
}

static int actualizar_int_partido(long long partido_id, const char *campo, int valor)
{
    char sql[256];
    snprintf(sql, sizeof(sql), "UPDATE partido SET %s=? WHERE id=?", campo);

    sqlite3_stmt *stmt;
    if (!preparar_update_partido(sql, &stmt))
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, valor);
    sqlite3_bind_int64(stmt, 2, partido_id);
    return ejecutar_update_partido(stmt);
}

static int leer_int_partido(long long partido_id, const char *campo, int *valor)
{
    char sql[160];
    snprintf(sql, sizeof(sql), "SELECT IFNULL(%s, 0) FROM partido WHERE id=?", campo);

    sqlite3_stmt *stmt;
    if (!preparar_stmt(sql, &stmt))
    {
        ui_error("No se pudo leer el partido: %s\n", sqlite3_errmsg(db));
        return 0;
    }
    sqlite3_bind_int64(stmt, 1, partido_id);
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW)
    {
        *valor = sqlite3_column_int(stmt, 0);
    }
    else
    {
        ui_error("No se pudo leer el partido: %s\n",
                 rc == SQLITE_DONE ? "el partido ya no existe" : sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
    return rc == SQLITE_ROW;
}

int partido_reencolar_clima(long long partido_id)
{
    int cancha_id = 0;
    /* Sin coordenadas el clima no se puede volver a pedir: se conserva el actual. */
    if (!leer_int_partido(partido_id, "cancha_id", &cancha_id) ||
            !clima_diferido_cancha_tiene_coordenadas(cancha_id))
    {
        return 0;
    }

    sqlite3_stmt *stmt;
    if (!preparar_update_partido("UPDATE partido SET temperatura_c=NULL, apparent_temp_c=NULL, "
                                 "precip_mm=NULL, wind_kmh=NULL, weather_code=NULL, "
                                 "clima_json=NULL WHERE id=?",
                                 &stmt))
    {
        return 0;
    }
    sqlite3_bind_int64(stmt, 1, partido_id);
    return ejecutar_update_partido(stmt) && clima_diferido_encolar(partido_id);
}

/* Tras cambiar fecha o cancha: el clima real guardado ya no corresponde. */
static void reencolar_clima_partido_modificado(void)
{
    if (settings_get()->mode != MODE_SIMPLE && partido_reencolar_clima(current_partido_id))
    {
        printf("El clima real se volvera a consultar en segundo plano.\n");
        clima_diferido_procesar();
    }
}

/* input_int devuelve -1 en EOF o tras agotar intentos: eso cancela. */
static int pedir_entero_cancelable(const char *prompt, int min_val, int max_val, int *valor)
{
    int v = input_int(prompt);
    while (v != -1 && (v < min_val || v > max_val))
    {
        char prompt_error[128];
        snprintf(prompt_error, sizeof(prompt_error), "Valor invalido. Ingrese entre %d y %d: ",
                 min_val, max_val);
        v = input_int(prompt_error);
    }
    if (v == -1)
    {
        ui_aviso("Operacion cancelada\n");
        return 0;
    }
    *valor = v;
    return 1;
}

static void mostrar_valor_actual_partido(const char *campo)
{
    char sql[160];
    snprintf(sql, sizeof(sql), "SELECT %s FROM partido WHERE id=?", campo);

    sqlite3_stmt *stmt;
    if (!preparar_stmt(sql, &stmt))
    {
        return;
    }
    sqlite3_bind_int(stmt, 1, current_partido_id);
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const unsigned char *actual = sqlite3_column_text(stmt, 0);
        printf("Actual: %s\n", actual && actual[0] ? (const char *)actual : "(vacio)");
    }
    sqlite3_finalize(stmt);
}

/* Pide y guarda un campo entero del partido actual, sin pausar. */
static int guardar_campo_partido(const char *campo, const char *prompt, int min_val, int max_val,
                                 int *valor)
{
    mostrar_valor_actual_partido(campo);
    return pedir_entero_cancelable(prompt, min_val, max_val, valor) &&
           actualizar_int_partido(current_partido_id, campo, *valor);
}

static void modificar_campo_partido(const char *campo, const char *prompt,
                                    const char *mensaje_exito, int min_val, int max_val,
                                    void (*mostrar_lista)(void))
{
    if (mostrar_lista)
    {
        mostrar_lista();
    }

    int valor = 0;
    if (guardar_campo_partido(campo, prompt, min_val, max_val, &valor))
    {
        printf("%s\n", mensaje_exito);
    }
    pause_console();
}

static void modificar_campo_texto_partido(const char *campo, const char *prompt,
        const char *mensaje_exito, int buffer_size)
{
    if (buffer_size <= 0)
    {
        ui_error("Tamaño de buffer invalido\n");
        return;
    }

    char *valor = (char *)malloc((size_t)buffer_size);
    if (!valor)
    {
        ui_error("Error de memoria\n");
        return;
    }

    mostrar_valor_actual_partido(campo);
    printf("%s", prompt);
    size_t valor_size = (size_t)buffer_size;
    if (valor_size > (size_t)INT_MAX)
    {
        free(valor);
        return;
    }

    /* En EOF se cancela: guardar "" borraria el texto actual. */
    if (fgets(valor, (int)valor_size, stdin) == NULL)
    {
        ui_aviso("Operacion cancelada\n");
        free(valor);
        pause_console();
        return;
    }
    valor[strcspn(valor, "\n")] = '\0';

    char sql[256];
    snprintf(sql, sizeof(sql), "UPDATE partido SET %s=? WHERE id=?", campo);

    sqlite3_stmt *stmt;
    if (!preparar_update_partido(sql, &stmt))
    {
        free(valor);
        pause_console();
        return;
    }
    sqlite3_bind_text(stmt, 1, valor, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 2, current_partido_id);
    if (ejecutar_update_partido(stmt))
    {
        printf("%s\n", mensaje_exito);
    }
    free(valor);
    pause_console();
}

static void modificar_cancha_partido(void)
{
    listar_canchas_disponibles();
    int cancha = 0;
    while (1)
    {
        cancha = input_int("Nuevo ID Cancha (0 para cancelar): ");
        /* -1 es EOF o intentos agotados: sin esto el bucle no termina. */
        if (cancha <= 0)
        {
            return;
        }
        if (existe_id("cancha", cancha) && entidad_esta_activa("cancha", cancha))
        {
            break;
        }
        ui_error("La cancha no existe o esta inactiva. Intente nuevamente.\n");
    }

    if (!actualizar_int_partido(current_partido_id, "cancha_id", cancha))
    {
        pause_console();
        return;
    }
    reencolar_clima_partido_modificado();
    mostrar_alerta_operacion("Partido", "Cancha Modificada", NULL);
}

static int guardar_fecha_hora_partido(long long partido_id, const char *fecha, int dia)
{
    sqlite3_stmt *stmt;
    if (!preparar_update_partido("UPDATE partido SET fecha_hora=?1, dia=?2, "
                                 "mes_anio=substr(?1, 1, 7) WHERE id=?3",
                                 &stmt))
    {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, fecha, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 2, dia);
    sqlite3_bind_int64(stmt, 3, partido_id);
    return ejecutar_update_partido(stmt);
}

/* Pide la fecha/hora (formato de almacenamiento) y calcula la franja. 0 si se cancelo. */
static int pedir_fecha_hora_y_dia(char *fecha, size_t fecha_size, int *dia)
{
    if (!solicitar_fecha_hora_partido(fecha, fecha_size) || !calcular_dia_desde_fecha_hora(fecha, dia))
    {
        ui_aviso("Operacion cancelada\n");
        return 0;
    }
    printf("Franja horaria calculada automaticamente: %s\n", dia_to_text(*dia));
    return 1;
}

static void modificar_fecha_hora_partido(void)
{
    char fecha[32];
    int dia = 0;
    if (!pedir_fecha_hora_y_dia(fecha, sizeof(fecha), &dia) ||
            !guardar_fecha_hora_partido(current_partido_id, fecha, dia))
    {
        pause_console();
        return;
    }
    reencolar_clima_partido_modificado();
    mostrar_alerta_operacion("Partido", "Fecha y Hora Modificadas", NULL);
}

static void modificar_detalle_evento_partido(const char *campo, const char *etiqueta,
        int es_asistencia, const char *mensaje_exito);

static void limpiar_detalle_evento_partido(const char *campo, const char *campo_detalle)
{
    char sql[96];
    snprintf(sql, sizeof(sql), "UPDATE partido SET %s='' WHERE id=?", campo_detalle);
    sqlite3_stmt *stmt;
    if (!preparar_update_partido(sql, &stmt))
    {
        return;
    }
    sqlite3_bind_int(stmt, 1, current_partido_id);
    if (ejecutar_update_partido(stmt))
    {
        printf("Se limpio el detalle de %s.\n", campo);
    }
}

/* Cambia goles o asistencias y mantiene el detalle acorde a la nueva cantidad. */
static void modificar_cantidad_evento_partido(int es_asistencia)
{
    const char *campo = es_asistencia ? "asistencias" : "goles";
    const char *campo_detalle = es_asistencia ? "asistencias_detalle" : "goles_detalle";
    char hay_detalle_expr[48];
    snprintf(hay_detalle_expr, sizeof(hay_detalle_expr), "%s <> ''", campo_detalle);

    int anterior = 0;
    int tenia_detalle = 0;
    int valor = 0;
    if (!leer_int_partido(current_partido_id, campo, &anterior) ||
            !leer_int_partido(current_partido_id, hay_detalle_expr, &tenia_detalle) ||
            !guardar_campo_partido(campo,
                                   es_asistencia ? "Nuevas asistencias (0-99): "
                                   : "Nuevos goles (0-99): ",
                                   0, 99, &valor))
    {
        pause_console();
        return;
    }
    printf("%s\n", es_asistencia ? "Asistencias modificadas correctamente"
           : "Goles modificados correctamente");

    if (valor == 0 && tenia_detalle)
    {
        limpiar_detalle_evento_partido(campo, campo_detalle);
    }
    else if (valor != anterior && tenia_detalle &&
             confirmar("Desea actualizar el detalle para la nueva cantidad?"))
    {
        /* modificar_detalle_evento_partido ya pausa al terminar. */
        modificar_detalle_evento_partido(campo_detalle, campo, es_asistencia,
                                         es_asistencia ? "Detalle de asistencias modificado correctamente"
                                         : "Detalle de goles modificado correctamente");
        return;
    }
    pause_console();
}

static void modificar_goles_partido(void)
{
    modificar_cantidad_evento_partido(0);
}

static void modificar_asistencias_partido(void)
{
    modificar_cantidad_evento_partido(1);
}

/* Guarda el resultado y reajusta el signo de la diferencia de gol existente. */
static int guardar_resultado_partido(long long partido_id, int resultado)
{
    int diferencia = 0;
    if (!leer_int_partido(partido_id, "diferencia_gol", &diferencia))
    {
        return 0;
    }

    sqlite3_stmt *stmt;
    if (!preparar_update_partido("UPDATE partido SET resultado=?, diferencia_gol=? WHERE id=?",
                                 &stmt))
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, resultado);
    sqlite3_bind_int(stmt, 2, partido_diferencia_con_signo(resultado, diferencia));
    sqlite3_bind_int64(stmt, 3, partido_id);
    return ejecutar_update_partido(stmt);
}

static void modificar_resultado_partido(void)
{
    int resultado = 0;
    if (pedir_entero_cancelable("Nuevo resultado (1=VICTORIA, 2=EMPATE, 3=DERROTA): ", 1, 3,
                                &resultado) &&
            guardar_resultado_partido(current_partido_id, resultado))
    {
        ui_exito("Resultado modificado correctamente\n");
    }
    pause_console();
}

static void modificar_diferencia_gol_partido(void)
{
    int diferencia = 0;
    int resultado = 0;
    if (!pedir_entero_cancelable("Nueva diferencia de gol (0-99): ", 0, 99, &diferencia))
    {
        pause_console();
        return;
    }
    if (!leer_int_partido(current_partido_id, "resultado", &resultado) ||
            !actualizar_int_partido(current_partido_id, "diferencia_gol",
                                    partido_diferencia_con_signo(resultado, diferencia)))
    {
        pause_console();
        return;
    }
    mostrar_alerta_operacion("Partido", "Diferencia de Gol Modificada", NULL);
}

static void modificar_camiseta_partido(void)
{
    listar_camisetas_disponibles();
    int camiseta = 0;
    while (1)
    {
        camiseta = input_int("Nuevo ID camiseta (0 para cancelar): ");
        if (camiseta <= 0)
        {
            return;
        }
        if (existe_id("camiseta", camiseta) && entidad_esta_activa("camiseta", camiseta))
        {
            break;
        }
        ui_error("La camiseta no existe o esta inactiva. Intente nuevamente.\n");
    }

    if (!actualizar_int_partido(current_partido_id, "camiseta_id", camiseta))
    {
        pause_console();
        return;
    }
    mostrar_alerta_operacion("Partido", "Camiseta Modificada", NULL);
}

static void modificar_botin_partido(void)
{
    mostrar_valor_actual_partido(
        "IFNULL((SELECT nombre FROM botin WHERE botin.id = partido.botin_id), 'N/A')");
    listar_entidades_disponibles("botin", "Botines disponibles");
    int botin = 0;
    while (1)
    {
        /* 0 cancela y -1 llega por EOF o intentos agotados: tambien cancela. */
        botin = input_int("Nuevo ID botin (0 para cancelar): ");
        if (botin <= 0)
        {
            return;
        }
        if (existe_id("botin", botin) && entidad_esta_activa("botin", botin))
        {
            break;
        }
        ui_error("El botin no existe o esta inactivo. Intente nuevamente.\n");
    }

    if (!actualizar_int_partido(current_partido_id, "botin_id", botin))
    {
        pause_console();
        return;
    }
    mostrar_alerta_operacion("Partido", "Botin Modificado", NULL);
}

static void modificar_clima_partido(void)
{
    modificar_campo_partido("clima", "Nuevo clima (1-12): ", "Clima modificado correctamente", 1,
                            12, mostrar_opciones_clima_partido);
}

static void modificar_dia_partido(void)
{
    mostrar_opciones_dia_partido();
    modificar_campo_partido("dia", "Nuevo dia (1-6): ", "Dia modificado correctamente", 1, 6, NULL);
}

static void modificar_comentario_partido(void)
{
    modificar_campo_texto_partido("comentario_personal", "Nuevo comentario personal: ",
                                  "Comentario modificado correctamente", 256);
}

static void modificar_precio_partido(void)
{
    int precio = 0;
    if (guardar_campo_partido("precio", "Nuevo precio del partido (0-1000000): ", 0, 1000000,
                              &precio))
    {
        if (partido_sincronizar_transaccion(current_partido_id, precio))
        {
            ui_exito("Precio modificado correctamente\n");
        }
        else
        {
            printf("El precio se guardo, pero no se pudo actualizar su transaccion en Finanzas.\n");
        }
    }
    pause_console();
}

static void modificar_rendimiento_general_partido(void)
{
    modificar_campo_partido("rendimiento_general", "Nuevo rendimiento general (1-10): ",
                            "Rendimiento general modificado correctamente", 1, 10, NULL);
}

static void modificar_cansancio_partido(void)
{
    modificar_campo_partido(
        "cansancio", "Nuevo cansancio (0-10): ", "Cansancio modificado correctamente", 0, 10, NULL);
}

static void modificar_estado_animo_partido(void)
{
    modificar_campo_partido("estado_animo", "Nuevo estado de animo (0-10): ",
                            "Estado de animo modificado correctamente", 0, 10, NULL);
}

static void modificar_minutos_jugados_partido(void)
{
    modificar_campo_partido("minutos_jugados", "Nuevos minutos jugados (0-180): ",
                            "Minutos jugados modificados correctamente", 0, 180, NULL);
}

static void modificar_intensidad_partido(void)
{
    modificar_campo_partido("intensidad",
                            "Nueva intensidad (1-10): ", "Intensidad modificada correctamente", 1,
                            10, NULL);
}

static void modificar_dolor_fisico_partido(void)
{
    mostrar_opciones_dolor_fisico_partido();
    modificar_campo_partido("dolor_fisico", "Nuevo dolor/molestia fisica (0-3): ",
                            "Dolor fisico modificado correctamente", 0, 3, NULL);
}

static void modificar_rating_tecnico_partido(void)
{
    modificar_campo_partido("rating_tecnico", "Nuevo rating tecnico (1-10): ",
                            "Rating tecnico modificado correctamente", 1, 10, NULL);
}

static void modificar_rating_fisico_partido(void)
{
    modificar_campo_partido("rating_fisico", "Nuevo rating fisico (1-10): ",
                            "Rating fisico modificado correctamente", 1, 10, NULL);
}

static void modificar_rating_mental_partido(void)
{
    modificar_campo_partido("rating_mental", "Nuevo rating mental (1-10): ",
                            "Rating mental modificado correctamente", 1, 10, NULL);
}

static void modificar_tipo_partido_partido(void)
{
    printf("Modo de carga:\n");
    printf("1) Carga rapida\n");
    printf("2) Carga completa\n");
    printf("3) Entrenamiento\n");
    modificar_campo_partido("tipo_partido",
                            "Nuevo modo de carga (1-3): ", "Modo de carga modificado correctamente",
                            1, 3, NULL);
}

static void modificar_rival_nombre_partido(void)
{
    modificar_campo_texto_partido("rival_nombre", "Nuevo rival: ", "Rival modificado correctamente",
                                  100);
}

static void modificar_tipo_rival_partido(void)
{
    modificar_campo_texto_partido(
        "tipo_rival", "Nuevo tipo de rival: ", "Tipo de rival modificado correctamente", 40);
}

static void modificar_posicion_jugada_partido(void)
{
    modificar_campo_texto_partido(
        "posicion_jugada", "Nueva posicion jugada: ", "Posicion modificada correctamente", 40);
}

static void modificar_estado_cancha_partido(void)
{
    mostrar_opciones_estado_cancha_partido();
    int estado_cancha = 0;
    if (!pedir_entero_cancelable("Nuevo estado de cancha (1-5): ", 1, 5, &estado_cancha))
    {
        pause_console();
        return;
    }

    sqlite3_stmt *stmt;
    if (!preparar_update_partido("UPDATE partido SET estado_cancha=?, condicion_cancha=? WHERE id=?",
                                 &stmt))
    {
        pause_console();
        return;
    }

    sqlite3_bind_int(stmt, 1, estado_cancha);
    sqlite3_bind_text(stmt, 2, estado_cancha_to_text(estado_cancha), -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 3, current_partido_id);
    if (!ejecutar_update_partido(stmt))
    {
        pause_console();
        return;
    }
    mostrar_alerta_operacion("Partido", "Estado de Cancha Modificado", NULL);
}

static void modificar_condicion_cancha_partido(void)
{
    modificar_campo_texto_partido("condicion_cancha", "Nueva condicion de cancha: ",
                                  "Condicion de cancha modificada correctamente", 60);
}

static void modificar_marcador_global_partido(void)
{
    int goles_equipo = input_int("Nuevos goles de tu equipo (-1 sin dato): ");
    while (goles_equipo < -1)
    {
        goles_equipo = input_int("Valor invalido. Ingrese -1 o un numero mayor: ");
    }

    int goles_rival = input_int("Nuevos goles del rival (-1 sin dato): ");
    while (goles_rival < -1)
    {
        goles_rival = input_int("Valor invalido. Ingrese -1 o un numero mayor: ");
    }
    /* Sin entrada, input_int devuelve -1 y se borraria el marcador. */
    if (feof(stdin))
    {
        return;
    }

    sqlite3_stmt *stmt;
    if (!preparar_update_partido("UPDATE partido SET goles_equipo=?, goles_rival=? WHERE id=?",
                                 &stmt))
    {
        pause_console();
        return;
    }

    sqlite3_bind_int(stmt, 1, goles_equipo);
    sqlite3_bind_int(stmt, 2, goles_rival);
    sqlite3_bind_int(stmt, 3, current_partido_id);
    if (!ejecutar_update_partido(stmt))
    {
        pause_console();
        return;
    }
    mostrar_alerta_operacion("Partido", "Marcador Global Modificado", NULL);
}

static void modificar_formato_partido_partido(void)
{
    char futbol[24];
    if (!solicitar_futbol_partido(futbol, (int)sizeof(futbol), 1))
    {
        return;
    }

    sqlite3_stmt *stmt;
    if (!preparar_update_partido("UPDATE partido SET formato_partido=? WHERE id=?", &stmt))
    {
        pause_console();
        return;
    }

    sqlite3_bind_text(stmt, 1, futbol, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 2, current_partido_id);
    if (!ejecutar_update_partido(stmt))
    {
        pause_console();
        return;
    }
    mostrar_alerta_operacion("Partido", "Futbol Modificado", NULL);
}

static void modificar_tarjeta_partido(void)
{
    mostrar_opciones_tarjeta_partido();
    modificar_campo_partido("tarjeta", "Nueva tarjeta (1-3): ", "Tarjeta modificada correctamente",
                            1, 3, NULL);
}

static void modificar_goles_en_contra_partido(void)
{
    int goles_en_contra = 0;
    if (!pedir_entero_cancelable("Nuevos goles en contra (0-99): ", 0, 99, &goles_en_contra) ||
            !actualizar_int_partido(current_partido_id, "goles_en_contra", goles_en_contra))
    {
        pause_console();
        return;
    }
    mostrar_alerta_operacion("Partido", "Goles en Contra Modificados", NULL);
}

static void modificar_temperatura_partido(void)
{
    char buffer[64];
    input_string_extended("Nueva temperatura C (Enter para dejar vacio): ", buffer,
                          (int)sizeof(buffer));
    trim_whitespace(buffer);

    sqlite3_stmt *stmt;
    if (buffer[0] == '\0')
    {
        if (feof(stdin))
        {
            return;
        }
        if (!preparar_update_partido("UPDATE partido SET temperatura_c=NULL WHERE id=?", &stmt))
        {
            pause_console();
            return;
        }

        sqlite3_bind_int(stmt, 1, current_partido_id);
        if (!ejecutar_update_partido(stmt))
        {
            pause_console();
            return;
        }
        mostrar_alerta_operacion("Partido", "Temperatura Limpiada", NULL);
        return;
    }

    char *endptr = NULL;
    double temperatura = strtod(buffer, &endptr);
    while (isspace((unsigned char)*endptr))
    {
        endptr++;
    }

    if (*endptr != '\0' || temperatura < -30.0 || temperatura > 60.0)
    {
        ui_error("Temperatura invalida. Ingrese un valor numerico entre -30 y 60, o "
                 "Enter para vaciar.\n");
        pause_console();
        return;
    }

    if (!preparar_update_partido("UPDATE partido SET temperatura_c=? WHERE id=?", &stmt))
    {
        pause_console();
        return;
    }

    sqlite3_bind_double(stmt, 1, temperatura);
    sqlite3_bind_int(stmt, 2, current_partido_id);
    if (!ejecutar_update_partido(stmt))
    {
        pause_console();
        return;
    }
    mostrar_alerta_operacion("Partido", "Temperatura Modificada", NULL);
}

static void modificar_arbitraje_score_partido(void)
{
    mostrar_opciones_arbitraje_partido();
    int arbitraje_score = 0;
    if (!pedir_entero_cancelable("Nuevo arbitraje (1-5): ", 1, 5, &arbitraje_score))
    {
        pause_console();
        return;
    }

    sqlite3_stmt *stmt;
    if (!preparar_update_partido("UPDATE partido SET arbitraje_score=?, arbitraje=? WHERE id=?",
                                 &stmt))
    {
        pause_console();
        return;
    }

    sqlite3_bind_int(stmt, 1, arbitraje_score);
    sqlite3_bind_text(stmt, 2, arbitraje_score_to_text(arbitraje_score), -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 3, current_partido_id);
    if (!ejecutar_update_partido(stmt))
    {
        pause_console();
        return;
    }
    mostrar_alerta_operacion("Partido", "Arbitraje Modificado", NULL);
}

static void modificar_arbitraje_texto_partido(void)
{
    modificar_campo_texto_partido("arbitraje", "Nuevo texto de arbitraje: ",
                                  "Texto de arbitraje modificado correctamente", 60);
}

static void modificar_eventos_clave_partido(void)
{
    modificar_campo_texto_partido(
        "eventos_clave", "Nuevos eventos clave: ", "Eventos clave modificados correctamente", 300);
}

static void modificar_detalle_evento_partido(const char *campo, const char *etiqueta,
        int es_asistencia, const char *mensaje_exito)
{
    sqlite3_stmt *stmt;
    int cantidad = 0;
    char detalle_actual[512] = {0};

    if (!preparar_stmt("SELECT goles, asistencias, IFNULL(goles_detalle, ''), "
                       "IFNULL(asistencias_detalle, '') "
                       "FROM partido WHERE id = ?",
                       &stmt))
    {
        pause_console();
        return;
    }
    sqlite3_bind_int(stmt, 1, current_partido_id);
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        cantidad = sqlite3_column_int(stmt, es_asistencia ? 1 : 0);
        const char *det = (const char *)sqlite3_column_text(stmt, es_asistencia ? 3 : 2);
        if (det)
        {
            strncpy_s(detalle_actual, sizeof(detalle_actual), det, sizeof(detalle_actual) - 1);
        }
    }
    sqlite3_finalize(stmt);

    printf("Detalle actual de %s: %s\n", etiqueta,
           detalle_actual[0] ? detalle_actual : "(sin detalle)");

    if (cantidad <= 0)
    {
        printf("No se puede modificar el detalle: el partido no tiene %s "
               "registrados.\n",
               es_asistencia ? "asistencias" : "goles");
        printf("Modifique primero el numero de %s.\n", es_asistencia ? "asistencias" : "goles");
        pause_console();
        return;
    }

    char nuevo_detalle[512] = {0};
    pedir_detalle_evento(cantidad, es_asistencia, nuevo_detalle, sizeof(nuevo_detalle));

    if (nuevo_detalle[0] == '\0' && detalle_actual[0] == '\0')
    {
        printf("No se realizo ningun cambio.\n");
        pause_console();
        return;
    }

    char sql[256];
    snprintf(sql, sizeof(sql), "UPDATE partido SET %s=? WHERE id=?", campo);

    if (!preparar_update_partido(sql, &stmt))
    {
        pause_console();
        return;
    }
    sqlite3_bind_text(stmt, 1, nuevo_detalle, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 2, current_partido_id);
    if (ejecutar_update_partido(stmt))
    {
        printf("%s\n", mensaje_exito);
    }
    pause_console();
}

static void modificar_goles_detalle_partido(void)
{
    modificar_detalle_evento_partido("goles_detalle", "goles", 0,
                                     "Detalle de goles modificado correctamente");
}

static void modificar_asistencias_detalle_partido(void)
{
    modificar_detalle_evento_partido("asistencias_detalle", "asistencias", 1,
                                     "Detalle de asistencias modificado correctamente");
}

static void modificar_lo_mejor_partido(void)
{
    modificar_campo_texto_partido(
        "lo_mejor", "Nuevo 'Lo mejor': ", "Campo 'Lo mejor' modificado correctamente", 300);
}

static void modificar_que_mejorar_partido(void)
{
    modificar_campo_texto_partido("que_mejorar", "Nuevo 'Que mejorar': ",
                                  "Campo 'Que mejorar' modificado correctamente", 300);
}

static void modificar_tags_partido(void)
{
    modificar_campo_texto_partido(
        "tags", "Nuevos tags (separados por coma): ", "Tags modificados correctamente", 300);
}

static void menu_modificar_rendimiento_y_estado_partido(void)
{
    MenuItem items[] = {{1, "Rendimiento General", &modificar_rendimiento_general_partido},
        {2, "Cansancio", &modificar_cansancio_partido},
        {3, "Estado de Animo", &modificar_estado_animo_partido},
        {4, "Minutos Jugados", &modificar_minutos_jugados_partido},
        {5, "Intensidad", &modificar_intensidad_partido},
        {6, "Dolor Fisico", &modificar_dolor_fisico_partido},
        {7, "Rating Tecnico", &modificar_rating_tecnico_partido},
        {8, "Rating Fisico", &modificar_rating_fisico_partido},
        {9, "Rating Mental", &modificar_rating_mental_partido},
        {0, "Volver", NULL}
    };

    ejecutar_menu("MODIFICAR RENDIMIENTO/ESTADO", items, 10);
}

static void menu_modificar_detalle_ampliado_partido(void)
{
    MenuItem items[] = {{1, "Tipo de Carga", &modificar_tipo_partido_partido},
        {2, "Rival", &modificar_rival_nombre_partido},
        {3, "Tipo de Rival", &modificar_tipo_rival_partido},
        {4, "Posicion Jugada", &modificar_posicion_jugada_partido},
        {5, "Estado de Cancha", &modificar_estado_cancha_partido},
        {6, "Condicion de Cancha (Texto)", &modificar_condicion_cancha_partido},
        {7, "Marcador Global", &modificar_marcador_global_partido},
        {8, "Futbol", &modificar_formato_partido_partido},
        {9, "Tarjeta", &modificar_tarjeta_partido},
        {10, "Goles en Contra", &modificar_goles_en_contra_partido},
        {11, "Temperatura", &modificar_temperatura_partido},
        {12, "Arbitraje (Escala 1-5)", &modificar_arbitraje_score_partido},
        {13, "Arbitraje (Texto)", &modificar_arbitraje_texto_partido},
        {14, "Eventos Clave", &modificar_eventos_clave_partido},
        {15, "Lo Mejor", &modificar_lo_mejor_partido},
        {16, "Que Mejorar", &modificar_que_mejorar_partido},
        {17, "Tags", &modificar_tags_partido},
        {18, "Detalle Goles", &modificar_goles_detalle_partido},
        {19, "Detalle Asistencias", &modificar_asistencias_detalle_partido},
        {0, "Volver", NULL}
    };

    ejecutar_menu("MODIFICAR DETALLE AMPLIADO", items, 20);
}

static void cargar_detalle_partido_actual(char *goles_detalle, size_t goles_size,
        char *asist_detalle, size_t asist_size)
{
    sqlite3_stmt *stmt;
    if (goles_detalle && goles_size > 0)
    {
        goles_detalle[0] = '\0';
    }
    if (asist_detalle && asist_size > 0)
    {
        asist_detalle[0] = '\0';
    }
    if (!preparar_stmt("SELECT IFNULL(goles_detalle, ''), IFNULL(asistencias_detalle, '') "
                       "FROM partido WHERE id = ?",
                       &stmt))
    {
        return;
    }
    sqlite3_bind_int(stmt, 1, current_partido_id);
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const char *g = (const char *)sqlite3_column_text(stmt, 0);
        const char *a = (const char *)sqlite3_column_text(stmt, 1);
        if (goles_detalle && goles_size > 0)
        {
            strncpy_s(goles_detalle, goles_size, g ? g : "", goles_size - 1);
        }
        if (asist_detalle && asist_size > 0)
        {
            strncpy_s(asist_detalle, asist_size, a ? a : "", asist_size - 1);
        }
    }
    sqlite3_finalize(stmt);
}

/* Muestra el detalle guardado y ofrece volver a cargarlo. Con 0 lo vacia, porque
 * ya no describe nada. */
static void actualizar_detalle_evento(int cantidad, int es_asistencia, char *detalle, size_t tam)
{
    const char *nombre = es_asistencia ? "asistencias" : "goles";
    char pregunta[96];

    if (cantidad == 0)
    {
        detalle[0] = '\0';
    }
    if (cantidad <= 0)
    {
        return;
    }
    printf("Detalle actual de %s: %s\n", nombre, detalle[0] ? detalle : "(sin detalle)");
    snprintf(pregunta, sizeof(pregunta), "Desea modificar el detalle de %s %s?",
             es_asistencia ? "las" : "los", nombre);
    if (confirmar(pregunta))
    {
        pedir_detalle_evento(cantidad, es_asistencia, detalle, tam);
    }
}

/* Cada ID se pide una vez: si no sirve, se cancela la modificacion. */
static int pedir_camiseta_y_botin(DatosPartido *datos)
{
    listar_camisetas_disponibles();
    datos->camiseta = input_int("Nuevo ID camiseta: ");
    if (!existe_id("camiseta", datos->camiseta) ||
            !entidad_esta_activa("camiseta", datos->camiseta))
    {
        ui_error("La camiseta no existe o esta inactiva\n");
        return 0;
    }
    /* El botin es opcional en el partido (al crearlo, 0 se guarda como NULL). */
    listar_entidades_disponibles("botin", "Botines disponibles");
    datos->botin = input_int("Nuevo ID botin (0 = sin botin): ");
    if (datos->botin != 0 &&
            (!existe_id("botin", datos->botin) || !entidad_esta_activa("botin", datos->botin)))
    {
        ui_error("El botin no existe o esta inactivo\n");
        return 0;
    }
    return 1;
}

static int recopilar_datos_completos_partido(DatosPartido *datos, char *fecha, size_t fecha_size)
{
    if (!datos)
    {
        return 0;
    }

    memset(datos, 0, sizeof(*datos));

    listar_canchas_disponibles();
    datos->cancha_id = input_int("Nuevo ID Cancha: ");
    if (!existe_id("cancha", datos->cancha_id) || !entidad_esta_activa("cancha", datos->cancha_id))
    {
        ui_error("La cancha no existe o esta inactiva\n");
        return 0;
    }
    if (!pedir_fecha_hora_y_dia(fecha, fecha_size, &datos->dia) ||
            !pedir_entero_cancelable("Nuevos goles (0-99): ", 0, 99, &datos->goles) ||
            !pedir_entero_cancelable("Nuevas asistencias (0-99): ", 0, 99, &datos->asistencias))
    {
        return 0;
    }

    cargar_detalle_partido_actual(datos->goles_detalle, sizeof(datos->goles_detalle),
                                  datos->asistencias_detalle, sizeof(datos->asistencias_detalle));
    actualizar_detalle_evento(datos->goles, 0, datos->goles_detalle, sizeof(datos->goles_detalle));
    actualizar_detalle_evento(datos->asistencias, 1, datos->asistencias_detalle,
                              sizeof(datos->asistencias_detalle));

    if (!pedir_entero_cancelable("Nuevo resultado (1=VICTORIA, 2=EMPATE, 3=DERROTA): ", 1, 3,
                                 &datos->resultado))
    {
        return 0;
    }
    /* En empate la diferencia siempre es 0: no se pregunta. */
    if (datos->resultado != 2)
    {
        int diferencia = 0;
        if (!pedir_entero_cancelable("Nueva diferencia de gol (0-99): ", 0, 99, &diferencia))
        {
            return 0;
        }
        datos->formal.marcador.diferencia_gol =
            partido_diferencia_con_signo(datos->resultado, diferencia);
    }
    if (!pedir_camiseta_y_botin(datos))
    {
        return 0;
    }
    mostrar_opciones_clima_partido();
    if (!pedir_entero_cancelable("Nuevo clima (1-12): ", 1, 12, &datos->clima) ||
            !pedir_entero_cancelable("Nuevo precio del partido (0-1000000): ", 0, 1000000,
                                     &datos->precio))
    {
        return 0;
    }
    printf("Atajaste Todo el Partido:\n");
    printf("  0) No especificado\n");
    printf("  1) SI\n");
    printf("  2) NO\n");
    return pedir_entero_cancelable("Opcion (0-2): ", 0, 2, &datos->atajaste_todo_el_partido);
}

/* 1 si la cancha o la fecha nuevas difieren de las guardadas (o no se pudo leer). */
static int cambia_cancha_o_fecha_partido(int cancha_id, const char *fecha)
{
    sqlite3_stmt *stmt;
    int cambia = 1;
    if (preparar_stmt("SELECT cancha_id = ? AND fecha_hora = ? FROM partido WHERE id = ?", &stmt))
    {
        sqlite3_bind_int(stmt, 1, cancha_id);
        sqlite3_bind_text(stmt, 2, fecha, -1, DB_TRANSIENT);
        sqlite3_bind_int(stmt, 3, current_partido_id);
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            cambia = !sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    return cambia;
}

/* fecha_hora llega en formato de almacenamiento (solicitar_fecha_hora_partido). */
static int actualizar_partido_completo(DatosPartido const *datos, char const *fecha_hora)
{
    sqlite3_stmt *stmt;
    if (!preparar_update_partido("UPDATE partido "
                                 "SET cancha_id=?, fecha_hora=?, goles=?, asistencias=?, "
                                 "camiseta_id=?, resultado=?, clima=?, dia=?, precio=?, "
                                 "goles_detalle=?, asistencias_detalle=?, "
                                 "atajaste_todo_el_partido=?, diferencia_gol=?, botin_id=?, "
                                 "mes_anio=substr(?2, 1, 7) "
                                 "WHERE id=?",
                                 &stmt))
    {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, datos->cancha_id);
    sqlite3_bind_text(stmt, 2, fecha_hora, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 3, datos->goles);
    sqlite3_bind_int(stmt, 4, datos->asistencias);
    sqlite3_bind_int(stmt, 5, datos->camiseta);
    sqlite3_bind_int(stmt, 6, datos->resultado);
    sqlite3_bind_int(stmt, 7, datos->clima);
    sqlite3_bind_int(stmt, 8, datos->dia);
    sqlite3_bind_int(stmt, 9, datos->precio);
    sqlite3_bind_text(stmt, 10, datos->goles_detalle, -1, DB_TRANSIENT);
    sqlite3_bind_text(stmt, 11, datos->asistencias_detalle, -1, DB_TRANSIENT);
    sqlite3_bind_int(stmt, 12, datos->atajaste_todo_el_partido);
    sqlite3_bind_int(stmt, 13, datos->formal.marcador.diferencia_gol);
    if (datos->botin > 0)
    {
        sqlite3_bind_int(stmt, 14, datos->botin);
    }
    else
    {
        sqlite3_bind_null(stmt, 14);
    }
    sqlite3_bind_int(stmt, 15, current_partido_id);
    return ejecutar_update_partido(stmt);
}

static void modificar_atajaste_partido(void)
{
    modificar_campo_partido("atajaste_todo_el_partido", "Atajaste todo el partido (1=SI, 2=NO): ",
                            "Atajaste todo el partido modificado", 1, 2, NULL);
}

static void modificar_todo_partido(void)
{
    DatosPartido datos;
    char fecha[32];
    if (!recopilar_datos_completos_partido(&datos, fecha, sizeof(fecha)))
    {
        pause_console();
        return;
    }
    int cambia_cancha_o_fecha = cambia_cancha_o_fecha_partido(datos.cancha_id, fecha);
    if (!actualizar_partido_completo(&datos, fecha))
    {
        pause_console();
        return;
    }
    if (!partido_sincronizar_transaccion(current_partido_id, datos.precio))
    {
        printf("El partido se guardo, pero no se pudo actualizar su transaccion en Finanzas.\n");
    }
    if (cambia_cancha_o_fecha)
    {
        reencolar_clima_partido_modificado();
    }
    mostrar_alerta_operacion("Partido", "Modificado", NULL);
}

/* ejecutar_menu limpia la pantalla, asi que la ficha se muestra antes y con pausa. */
static void mostrar_ficha_partido(int id)
{
    sqlite3_stmt *stmt;
    if (!preparar_stmt("SELECT IFNULL(can.nombre, 'N/A'), p.fecha_hora, p.goles, p.asistencias, "
                       "p.resultado, IFNULL(p.diferencia_gol, 0), IFNULL(cam.nombre, 'N/A'), "
                       "p.clima, p.dia, p.precio, IFNULL(p.comentario_personal, ''), "
                       "p.temperatura_c, p.weather_code, IFNULL(b.nombre, 'N/A') "
                       "FROM partido p LEFT JOIN cancha can ON can.id = p.cancha_id "
                       "LEFT JOIN camiseta cam ON cam.id = p.camiseta_id "
                       "LEFT JOIN botin b ON b.id = p.botin_id WHERE p.id = ?",
                       &stmt))
    {
        return;
    }
    sqlite3_bind_int(stmt, 1, id);
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        char fecha[32] = "N/A";
        format_date_for_display((const char *)sqlite3_column_text(stmt, 1), fecha,
                                (int)sizeof(fecha));

        printf("\n--- Partido %d (valores actuales) ---\n", id);
        printf("Cancha: %s\n", (const char *)sqlite3_column_text(stmt, 0));
        printf("Fecha y hora: %s\n", fecha);
        printf("Goles: %d | Asistencias: %d\n", sqlite3_column_int(stmt, 2),
               sqlite3_column_int(stmt, 3));
        printf("Resultado: %s | Diferencia de gol: %+d\n",
               resultado_con_color(sqlite3_column_int(stmt, 4)), sqlite3_column_int(stmt, 5));
        printf("Camiseta: %s\n", (const char *)sqlite3_column_text(stmt, 6));
        printf("Botin: %s\n", (const char *)sqlite3_column_text(stmt, 13));
        printf("Clima percibido: %s\n", clima_to_text(sqlite3_column_int(stmt, 7)));
        if (sqlite3_column_type(stmt, 11) != SQLITE_NULL)
        {
            printf("Clima real: %.1f C, %s\n", sqlite3_column_double(stmt, 11),
                   sqlite3_column_type(stmt, 12) != SQLITE_NULL
                   ? wmo_code_to_text(sqlite3_column_int(stmt, 12))
                   : "N/A");
        }
        printf("Franja: %s\n", dia_to_text(sqlite3_column_int(stmt, 8)));
        printf("Precio: %d\n", sqlite3_column_int(stmt, 9));
        printf("Comentario: %s\n", (const char *)sqlite3_column_text(stmt, 10));
    }
    sqlite3_finalize(stmt);
    pause_console();
}

void modificar_partido(void)
{
    print_header("MODIFICAR PARTIDO");

    if (!hay_registros("partido"))
    {
        mostrar_no_hay_registros("partidos");
        pause_console();
        return;
    }

    listar_partidos();
    printf("\n");

    int id = input_int("ID Partido a Modificar (0 para cancelar): ");

    if (id == 0)
    {
        return;
    }

    if (!existe_id("partido", id))
    {
        printf("El Partido no Existe\n");
        pause_console();
        return;
    }

    current_partido_id = id;
    mostrar_ficha_partido(id);

    MenuItem items[] = {{1, "Cancha", &modificar_cancha_partido},
        {2, "Fecha y Hora", &modificar_fecha_hora_partido},
        {3, "Goles", &modificar_goles_partido},
        {4, "Asistencias", &modificar_asistencias_partido},
        {5, "Resultado", &modificar_resultado_partido},
        {6, "Diferencia de Gol", &modificar_diferencia_gol_partido},
        {7, "Camiseta", &modificar_camiseta_partido},
        {8, "Clima", &modificar_clima_partido},
        {9, "Dia", &modificar_dia_partido},
        {10, "Comentario", &modificar_comentario_partido},
        {11, "Precio", &modificar_precio_partido},
        {12, "Rendimiento y Estado", &menu_modificar_rendimiento_y_estado_partido},
        {13, "Detalle Ampliado", &menu_modificar_detalle_ampliado_partido},
        {14, "Atajaste Todo el Partido", &modificar_atajaste_partido},
        {15, "Modificar Todo (datos principales)", &modificar_todo_partido},
        {16, "Botin", &modificar_botin_partido},
        {0, "Volver", NULL}
    };

    ejecutar_menu("MODIFICAR PARTIDO", items, 17);
}

#ifdef UNIT_TEST
int partido_test_actualizar_int(long long partido_id, const char *campo, int valor)
{
    return actualizar_int_partido(partido_id, campo, valor);
}

int partido_test_guardar_resultado(long long partido_id, int resultado)
{
    return guardar_resultado_partido(partido_id, resultado);
}
#endif
