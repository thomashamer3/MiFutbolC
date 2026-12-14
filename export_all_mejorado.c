
#include "export_all_mejorado.h"
#include "export_camisetas.h"
#include "export_camisetas_mejorado.h"
#include "export_lesiones.h"
#include "export_lesiones_mejorado.h"
#include "menu.h"
#include "utils.h"
#include <stdio.h>

static void exportar_camisetas_mejoradas(void)
{
    exportar_camisetas_csv_mejorado();
    exportar_camisetas_txt_mejorado();
    exportar_camisetas_json_mejorado();
    exportar_camisetas_html_mejorado();
}

static void exportar_lesiones_mejoradas(void)
{
    exportar_lesiones_csv_mejorado();
    exportar_lesiones_txt_mejorado();
    exportar_lesiones_json_mejorado();
    exportar_lesiones_html_mejorado();
}

static void exportar_camisetas_basicas(void)
{
    exportar_camisetas_csv();
    exportar_camisetas_txt();
    exportar_camisetas_json();
    exportar_camisetas_html();
}

static void exportar_lesiones_basicas(void)
{
    exportar_lesiones_csv();
    exportar_lesiones_txt();
    exportar_lesiones_json();
    exportar_lesiones_html();
}

void exportar_camisetas_todo_mejorado(void)
{
    printf("Exportando camisetas con analisis avanzado...\n");
    int fallidas_antes = app_exportaciones_fallidas();
    exportar_camisetas_mejoradas();
    app_informar_fin_exportacion(fallidas_antes, "Exportacion de camisetas con analisis avanzado completada.");
    pause_console();
}

void exportar_lesiones_todo_mejorado(void)
{
    printf("Exportando lesiones con analisis avanzado...\n");
    int fallidas_antes = app_exportaciones_fallidas();
    exportar_lesiones_mejoradas();
    app_informar_fin_exportacion(fallidas_antes, "Exportacion de lesiones con analisis avanzado completada.");
    pause_console();
}

void exportar_todo_mejorado(void)
{
    printf("Exportando todo con analisis avanzado...\n");
    int fallidas_antes = app_exportaciones_fallidas();

    // Exportar datos mejorados
    progreso_paso("Camisetas con analisis", 1, 4);
    exportar_camisetas_mejoradas();
    progreso_paso("Lesiones con analisis", 2, 4);
    exportar_lesiones_mejoradas();

    // Exportar datos originales para compatibilidad
    progreso_paso("Camisetas", 3, 4);
    exportar_camisetas_basicas();
    progreso_paso("Lesiones", 4, 4);
    exportar_lesiones_basicas();
    barra_imprimir(100.0, 20, ESTILO_EXITO);

    app_informar_fin_exportacion(fallidas_antes, "Exportacion de todo con analisis avanzado completada.");
    pause_console();
}

void menu_exportar_mejorado(void)
{
    MenuItem items[] = {{1, "Camisetas con Analisis Avanzado", &exportar_camisetas_todo_mejorado},
        {2, "Lesiones con Analisis de Impacto", &exportar_lesiones_todo_mejorado},
        {3, "Todo con Analisis Avanzado", &exportar_todo_mejorado},
        {0, "Volver", NULL}
    };
    ejecutar_menu("EXPORTAR DATOS MEJORADOS", items, 4);
}
