# Matriz de cobertura

Generada por `go run -C tests/qa . -pasos cobertura` el 2026-12-24 en windows, commit d73a091.
No se edita a mano: copiar `build/qa/TEST_COVERAGE_MATRIX.md`.

Total: líneas 90.7 % (35838 de 39532), ramas 74.2 % (13913 de 18745), funciones 98.7 % (3216 de 3260).

Una X significa que la suite **ejecuta** la función, no que compruebe todo su resultado: para eso están las
pruebas de mutación. Las suites `stress` y `performance` recorren las mismas pantallas y no se miden acá.

## Módulos

| Módulo | Líneas % | Ramas % | Funciones | Sin ejecutar | Tests que lo incluyen |
|---|---|---|---|---|---|
| [analisis.c](#analisisc) | 92.3 | 78.4 | 57 | 0 | test_analisis_flujos, test_rendimiento, test_regresiones |
| [ascii_charts.c](#ascii_chartsc) | 79.7 | 64.3 | 20 | 2 | test_regresiones, test_ascii_charts_flujos |
| [backup.c](#backupc) | 81.5 | 65.8 | 34 | 0 | test_caminos_criticos, test_regresiones, test_entradas_maliciosas, test_backup |
| [bienestar.c](#bienestarc) | 90.3 | 72.4 | 134 | 2 | test_bienestar_entrenamiento, test_bienestar_salud, test_regresiones |
| [botin.c](#botinc) | 92.7 | 82.7 | 30 | 0 | test_borrados, test_botin, test_modificar_eof, test_modificar_guardado, test_modificar_ux |
| [busqueda.c](#busquedac) | 89.3 | 68.7 | 35 | 0 | test_busqueda_flujos, test_entradas_maliciosas |
| [calendario.c](#calendarioc) | 92.9 | 67.4 | 30 | 0 | test_caminos_criticos, test_calendario, test_estilo, test_calendario_pantalla |
| [camiseta.c](#camisetac) | 88.2 | 75.8 | 68 | 0 | test_dos_procesos, test_camiseta_flujos, test_entradas_maliciosas, test_borrados, test_camiseta, test_estilo, test_modificar_eof, test_modificar_guardado, test_modificar_ux, test_utils |
| [cancha.c](#canchac) | 89.5 | 74.7 | 124 | 1 | test_cancha_flujos, test_regresiones, test_borrados, test_cancha, test_estilo, test_modificar_eof, test_modificar_guardado, test_modificar_ux, test_utils |
| [carrera.c](#carrerac) | 92.4 | 68.1 | 87 | 0 | test_caminos_criticos, test_carrera_flujos, test_estadisticas_anio |
| [clima_diferido.c](#clima_diferidoc) | 86.5 | 72.7 | 31 | 1 | fuzz_clima, entorno, test_casos_limite, test_clima_diferido, test_partido_modificar |
| [colecciones.c](#coleccionesc) | 83.0 | 70.0 | 41 | 2 | fuzz_guardados |
| [compat_port.h](#compat_porth) | 70.0 | 50.0 | 1 | 0 | por los menús (system) |
| [db.c](#dbc) | 80.6 | 65.9 | 84 | 2 | fuzz_clima, fuzz_guardados, fuzz_import_json, fuzz_import_texto, test_bienestar_salud, test_caminos_criticos, test_camiseta_flujos, test_carrera_flujos, test_casos_limite, test_db_flujos, test_entrenador_ia_flujos, test_equipo_alta, test_export_common_flujos, test_export_flujos, test_export_recordatorios_flujos, test_financiamiento_flujos, test_recordatorios_flujos, test_temporada_flujos, test_torneo_fixture, test_undo, test_utils_usuarios, test_backup, test_db_integridad, test_utils_archivos |
| [db_integridad.c](#db_integridadc) | 91.7 | 77.8 | 10 | 0 | test_caminos_criticos |
| [entrenador_ia.c](#entrenador_iac) | 91.3 | 74.5 | 51 | 0 | test_entrenador_ia_flujos, test_fechas, test_utils |
| [equipamiento_historial.c](#equipamiento_historialc) | 92.3 | 70.4 | 14 | 0 | por los menús (system) |
| [equipo.c](#equipoc) | 90.9 | 80.8 | 98 | 0 | test_casos_limite, test_equipo_alta, test_equipo_gestion, test_regresiones, test_equipo, test_utils |
| [estadisticas.c](#estadisticasc) | 96.0 | 100.0 | 6 | 0 | test_estadisticas_clima, test_utils |
| [estadisticas_anio.c](#estadisticas_anioc) | 98.5 | 82.9 | 11 | 0 | test_estadisticas_anio |
| [estadisticas_canchas.c](#estadisticas_canchasc) | 100.0 | 86.4 | 24 | 0 | test_estadisticas_canchas |
| [estadisticas_generales.c](#estadisticas_generalesc) | 82.0 | 73.2 | 29 | 1 | test_rendimiento, test_fechas |
| [estadisticas_lesiones.c](#estadisticas_lesionesc) | 100.0 | 95.2 | 12 | 0 | test_fechas |
| [estadisticas_mes.c](#estadisticas_mesc) | 100.0 | 79.2 | 3 | 0 | test_fechas |
| [estadisticas_meta.c](#estadisticas_metac) | 93.9 | 76.6 | 27 | 0 | test_estadisticas_clima, test_fechas, test_resumen_anio |
| [estilo.c](#estiloc) | 79.3 | 58.2 | 28 | 2 | test_settings_flujos, test_estilo |
| [export.c](#exportc) | 92.8 | 68.7 | 55 | 0 | test_export_common_flujos, test_export_flujos, test_regresiones, test_entradas_maliciosas |
| [export_all.c](#export_allc) | 99.0 | 89.3 | 38 | 0 | test_regresiones, test_entradas_maliciosas, test_utils |
| [export_all_mejorado.c](#export_all_mejoradoc) | 100.0 | 100.0 | 8 | 0 | test_utils |
| [export_bienestar.c](#export_bienestarc) | 100.0 | 80.8 | 14 | 0 | test_exportaciones_directas |
| [export_calendario.c](#export_calendarioc) | 93.6 | 70.4 | 18 | 0 | test_exportaciones_directas |
| [export_camisetas.c](#export_camisetasc) | 93.2 | 63.9 | 15 | 0 | test_regresiones, test_camiseta |
| [export_camisetas_mejorado.c](#export_camisetas_mejoradoc) | 92.5 | 84.6 | 6 | 0 | por los menús (system) |
| [export_carrera.c](#export_carrerac) | 93.1 | 69.0 | 26 | 0 | test_exportaciones_directas |
| [export_colecciones.c](#export_coleccionesc) | 90.6 | 59.2 | 21 | 0 | test_exportaciones_directas |
| [export_common.c](#export_commonc) | 94.1 | 87.9 | 9 | 0 | por los menús (system) |
| [export_equipo.c](#export_equipoc) | 89.6 | 80.0 | 17 | 0 | test_exportaciones_directas |
| [export_estadisticas.c](#export_estadisticasc) | 96.9 | 82.5 | 36 | 0 | test_exportaciones_directas |
| [export_estadisticas_generales.c](#export_estadisticas_generalesc) | 96.7 | 82.1 | 29 | 0 | test_export_estadisticas_generales_flujos, test_exportaciones_directas, test_regresiones, test_fechas |
| [export_lesiones.c](#export_lesionesc) | 94.1 | 75.0 | 13 | 0 | test_regresiones |
| [export_lesiones_mejorado.c](#export_lesiones_mejoradoc) | 98.5 | 95.0 | 8 | 0 | test_fechas |
| [export_ods.c](#export_odsc) | 95.4 | 73.8 | 61 | 0 | test_casos_limite, test_exportaciones_directas, test_regresiones |
| [export_partidos.c](#export_partidosc) | 95.0 | 90.9 | 27 | 2 | test_exportaciones_directas, test_rendimiento, test_regresiones |
| [export_partidos_helpers.h](#export_partidos_helpersh) | 87.0 | 72.2 | 8 | 0 | por los menús (system) |
| [export_pdf.c](#export_pdfc) | 85.3 | 59.3 | 37 | 1 | test_fechas |
| [export_recordatorios.c](#export_recordatoriosc) | 91.3 | 84.5 | 7 | 0 | test_export_recordatorios_flujos, test_regresiones |
| [export_records_rankings.c](#export_records_rankingsc) | 97.5 | 94.0 | 25 | 0 | test_fechas |
| [export_temporada.c](#export_temporadac) | 100.0 | 90.0 | 13 | 0 | test_exportaciones_directas, test_regresiones |
| [export_torneo.c](#export_torneoc) | 97.0 | 85.7 | 13 | 0 | test_exportaciones_directas |
| [filtros.c](#filtrosc) | 100.0 | 93.2 | 10 | 0 | test_filtros, test_regresiones |
| [financiamiento.c](#financiamientoc) | 91.1 | 74.3 | 63 | 2 | test_casos_limite, test_financiamiento_flujos, test_partido_modificar, test_utils |
| [import.c](#importc) | 95.3 | 82.2 | 127 | 0 | fuzz_import_json, fuzz_import_texto, fuzz_textos, test_import_json, test_import_texto, test_rendimiento, test_plataforma, test_regresiones, test_entradas_maliciosas, test_import, test_utils |
| [lang.c](#langc) | 77.4 | 67.7 | 10 | 2 | fuzz_guardados, entorno, test_regresiones, test_lang_flujos |
| [lesion.c](#lesionc) | 93.8 | 81.8 | 35 | 0 | test_fechas, test_lesion, test_modificar_eof, test_modificar_guardado, test_modificar_ux, test_utils |
| [logros.c](#logrosc) | 95.9 | 88.7 | 19 | 0 | test_regresiones, test_utils |
| [main.c](#mainc) | 0.0 | 0.0 | 1 | 1 | por los menús (system) |
| [media.c](#mediac) | 93.7 | 76.9 | 12 | 0 | test_regresiones |
| [menu.c](#menuc) | 88.8 | 63.9 | 43 | 0 | test_base_falla, test_consulta_falla, test_sin_memoria, mono, test_caminos_criticos, test_fugas, test_carga, test_recorrido_menus, test_botin, test_camiseta, test_cancha, test_equipo, test_estadisticas_canchas, test_estadisticas_clima, test_lesion, test_modo_personalizado, test_partido, test_resumen_compartible, test_temporada, test_torneo, test_utils |
| [notificaciones.c](#notificacionesc) | 77.6 | 67.2 | 14 | 0 | test_utils |
| [openmeteo_client.c](#openmeteo_clientc) | 90.8 | 71.2 | 15 | 0 | fuzz_clima, test_clima_diferido, test_openmeteo |
| [partido.c](#partidoc) | 91.0 | 77.5 | 101 | 4 | test_caminos_criticos, test_casos_limite, test_partido_flujos, test_partido_listado_flujos, test_partido_modificar_flujos, test_rendimiento, test_regresiones, test_carga, test_clima_diferido, test_estilo, test_partido, test_partido_modificar, test_utils |
| [partido_internal.h](#partido_internalh) | 100.0 | 100.0 | 2 | 0 | por los menús (system) |
| [partido_listado.c](#partido_listadoc) | 95.1 | 81.4 | 67 | 0 | por los menús (system) |
| [partido_modificar.c](#partido_modificarc) | 88.8 | 72.1 | 72 | 0 | por los menús (system) |
| [partido_simulador.c](#partido_simuladorc) | 91.3 | 77.0 | 13 | 0 | por los menús (system) |
| [partido_tags.c](#partido_tagsc) | 96.4 | 82.7 | 21 | 0 | por los menús (system) |
| [partido_ultimo.c](#partido_ultimoc) | 62.2 | 44.3 | 13 | 2 | por los menús (system) |
| [pbkdf2_sha256.c](#pbkdf2_sha256c) | 99.2 | 81.0 | 9 | 0 | test_utils_usuarios, test_password |
| [posiciones.c](#posicionesc) | 90.5 | 83.3 | 1 | 0 | por los menús (system) |
| [progresion.c](#progresionc) | 96.2 | 89.1 | 10 | 0 | por los menús (system) |
| [random_utils.c](#random_utilsc) | 83.3 | 60.0 | 2 | 0 | test_password |
| [ranking_amigos.c](#ranking_amigosc) | 88.9 | 74.3 | 20 | 2 | por los menús (system) |
| [recordatorios.c](#recordatoriosc) | 89.8 | 74.6 | 58 | 0 | fuzz_guardados, test_caminos_criticos, test_casos_limite, test_export_flujos, test_recordatorios_flujos, test_regresiones |
| [records_rankings.c](#records_rankingsc) | 98.3 | 89.3 | 26 | 0 | test_fechas, test_utils |
| [reportes.c](#reportesc) | 97.6 | 83.3 | 13 | 0 | por los menús (system) |
| [resumen_compartible.c](#resumen_compartiblec) | 95.0 | 78.0 | 210 | 1 | test_fechas, test_resumen_anio, test_resumen_compartible, test_resumen_general |
| [settings.c](#settingsc) | 91.8 | 76.1 | 132 | 0 | entorno, test_actualizador, test_caminos_criticos, test_casos_limite, test_settings_flujos, test_regresiones, test_entradas_maliciosas, test_clima_diferido, test_estilo, test_modificar_guardado, test_modo_personalizado, test_partido_modificar, test_resumen_general, test_utils |
| [sync.c](#syncc) | 83.9 | 72.2 | 25 | 0 | fuzz_sync, fuzz_textos, entorno, test_sync_flujos, test_sync |
| [sync_entidades.c](#sync_entidadesc) | 91.2 | 75.0 | 72 | 2 | por los menús (system) |
| [sync_http.c](#sync_httpc) | 68.2 | 49.6 | 25 | 3 | por los menús (system) |
| [sync_queue.c](#sync_queuec) | 83.3 | 64.4 | 19 | 1 | por los menús (system) |
| [temporada.c](#temporadac) | 94.6 | 72.1 | 37 | 0 | test_casos_limite, test_temporada_flujos, test_regresiones, test_fechas, test_temporada, test_utils |
| [tienda.c](#tiendac) | 97.0 | 84.2 | 14 | 0 | test_tienda |
| [torneo.c](#torneoc) | 93.0 | 74.7 | 75 | 0 | test_casos_limite, test_torneo_alta, test_torneo_fixture, test_regresiones, test_torneo, test_utils |
| [tutorial.c](#tutorialc) | 93.4 | 80.8 | 10 | 1 | por los menús (system) |
| [undo.c](#undoc) | 91.8 | 80.7 | 31 | 0 | fuzz_guardados, test_casos_limite, test_undo, test_regresiones, test_entradas_maliciosas, test_carga |
| [utils.c](#utilsc) | 87.1 | 73.7 | 239 | 7 | fuzz_comun, fuzz_textos, mono, test_actualizador, test_caminos_criticos, test_casos_limite, test_exportaciones_directas, test_inicio_sesion, test_utils_usuarios, test_rendimiento, test_plataforma, test_regresiones, test_entradas_maliciosas, test_borrados, test_estadisticas_canchas, test_estilo, test_modificar_guardado, test_openmeteo, test_password, test_sync, test_utils, test_utils_archivos, test_utils_texto |
| [utils.h](#utilsh) | 100.0 | 100.0 | 1 | 0 | por los menús (system) |

## Funciones

### analisis.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X | X |  | X | X |  |  |  |  |
| `preparar_stmt_con_mensaje` |  | X | X | X |  | X | X |  |  |  |  |
| `iniciar_pantalla_analisis` |  | X | X | X |  | X | X |  |  |  |  |
| `normalizar_no_negativo` |  |  | X |  |  | X | X |  |  |  |  |
| `migrar_columna_duplicable` |  |  | X |  |  | X | X |  |  |  |  |
| `existe_id_entidad` |  |  | X |  |  | X | X |  |  |  |  |
| `solicitar_fecha_yyyy_mm_dd` |  |  | X |  |  | X | X |  |  |  |  |
| `calcular_estadisticas_generales` |  | X | X |  |  | X | X |  |  |  |  |
| `calcular_estadisticas_ultimos5` |  | X | X |  |  | X | X |  |  |  |  |
| `calcular_rachas` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_ultimos5_partidos` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_comparacion_estadisticas` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rachas` |  |  | X |  |  | X | X |  |  |  |  |
| `mensaje_motivacional` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_analisis_basico` |  | X | X |  |  | X | X |  |  |  |  |
| `asegurar_tabla_quimica_jugador_estadistica` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_partidos_para_quimica` |  |  | X |  |  | X | X |  |  |  |  |
| `seleccionar_partido_para_quimica` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_mejor_quimica_jugadores` |  |  | X |  |  | X | X |  |  |  |  |
| `validar_rating` |  |  | X |  |  | X | X |  |  |  |  |
| `capturar_datos_quimica_jugador` |  |  | X |  |  | X | X |  |  |  |  |
| `bind_datos_quimica_jugador` |  |  | X |  |  | X | X |  |  |  |  |
| `crear_estadistica_quimica_jugador` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_estadisticas_quimica_jugador` |  |  | X |  |  | X | X |  |  |  |  |
| `editar_estadistica_quimica_jugador` |  |  | X |  |  | X | X |  |  |  |  |
| `eliminar_estadistica_quimica_jugador` |  |  | X |  |  | X | X |  |  |  |  |
| `analizar_quimica_jugadores` |  |  | X |  |  | X | X |  |  |  |  |
| `determinar_ganador` |  |  | X |  |  | X | X |  |  |  |  |
| `enlazar_parametro_metricas` |  |  | X |  |  | X | X |  |  |  |  |
| `calcular_metricas_preparadas` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_comparacion_dos_metricas` |  |  | X |  |  | X | X |  |  |  |  |
| `comparar_y_mostrar_metricas_preparadas` |  |  | X |  |  | X | X |  |  |  |  |
| `comparar_entidades_por_tabla` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_y_seleccionar_dos_entidades` |  |  | X |  |  | X | X |  |  |  |  |
| `comparar_camisetas` |  |  | X |  |  | X | X |  |  |  |  |
| `comparar_torneos` |  |  | X |  |  | X | X |  |  |  |  |
| `comparar_periodos` |  |  | X |  |  | X | X |  |  |  |  |
| `comparar_condiciones` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_comparador_avanzado` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_analisis` |  | X | X |  |  | X | X |  |  |  |  |
| `mes_to_text` |  | X |  | X |  |  |  |  |  |  |  |
| `calcular_estadisticas_mensuales` |  | X |  |  |  |  |  |  |  |  |  |
| `mostrar_evolucion_mensual` |  | X |  |  |  |  |  |  |  |  |  |
| `encontrar_mes_historico` |  | X |  | X |  |  |  |  |  |  |  |
| `comparar_inicio_fin_anio` |  | X |  | X |  |  |  |  |  |  |  |
| `comparar_meses_frios_calidos` |  | X |  |  |  |  |  |  |  |  |  |
| `mostrar_tendencia` |  | X |  |  |  |  |  |  |  |  |  |
| `calcular_progreso_total` |  | X |  | X |  |  |  |  |  |  |  |
| `mostrar_evolucion_temporal` |  | X |  |  |  |  |  |  |  |  |  |
| `evolucion_mensual_goles` |  | X |  |  |  |  |  |  |  |  |  |
| `evolucion_mensual_asistencias` |  | X |  |  |  |  |  |  |  |  |  |
| `evolucion_mensual_rendimiento` |  | X |  |  |  |  |  |  |  |  |  |
| `mejor_mes_historico` |  | X |  | X |  |  |  |  |  |  |  |
| `peor_mes_historico` |  | X |  |  |  |  |  |  |  |  |  |
| `inicio_vs_fin_anio` |  | X |  | X |  |  |  |  |  |  |  |
| `meses_frios_vs_calidos` |  | X |  |  |  |  |  |  |  |  |  |
| `progreso_total_jugador` |  | X |  | X |  |  |  |  |  |  |  |

### ascii_charts.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| **sin test** `sparkline_char` |  |  |  |  |  |  |  |  |  |  |  |
| `round_to_int` | X |  | X | X |  | X | X |  |  |  |  |
| `estilo_de_serie` | X |  | X |  |  | X | X |  |  |  |  |
| `print_line_char` | X |  |  | X |  |  |  |  |  |  |  |
| **sin test** `caracter_conexion_medio` |  |  |  |  |  |  |  |  |  |  |  |
| `elegir_caracter_linea` |  |  |  | X |  |  |  |  |  |  |  |
| `chart_min` | X |  | X | X |  | X | X |  |  |  |  |
| `chart_max` | X |  | X | X |  | X | X |  |  |  |  |
| `dibujar_grafico_barras` |  |  | X |  |  | X | X |  |  |  |  |
| `calcular_rows_grafico_lineas` |  |  |  | X |  |  |  |  |  |  |  |
| `imprimir_fila_grafico_lineas` |  |  |  | X |  |  |  |  |  |  |  |
| `dibujar_grafico_lineas` |  |  |  | X |  |  |  |  |  |  |  |
| `imprimir_fila_histograma` | X |  |  |  |  |  |  |  |  |  |  |
| `calcular_bins_histograma` | X |  |  |  |  |  |  |  |  |  |  |
| `dibujar_histograma` | X |  |  |  |  |  |  |  |  |  |  |
| `imprimir_fila_pastel` | X |  |  |  |  |  |  |  |  |  |  |
| `dibujar_grafico_pastel` | X |  |  |  |  |  |  |  |  |  |  |
| `dibujar_sparkline_sin_variacion` | X |  |  |  |  | X |  |  |  |  |  |
| `dibujar_sparkline_interpolar` | X |  | X | X |  | X | X |  |  |  |  |
| `dibujar_minigrafico` | X |  | X | X |  | X | X |  |  |  |  |

### backup.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `asegurar_backup_dir` |  | X | X | X |  | X | X |  |  |  |  |
| `get_backup_dir` |  | X | X | X |  | X | X | X |  |  |  |
| `get_timestamp_seconds` |  | X | X | X |  | X | X |  |  |  |  |
| `sanitizar_descripcion` |  | X | X | X |  |  | X |  |  |  |  |
| `construir_ruta_db` |  | X | X | X |  | X | X |  |  |  |  |
| `file_exists_regular` |  | X | X | X |  | X | X | X |  |  |  |
| `build_backup_path` |  | X | X | X |  | X | X | X |  |  |  |
| `obtener_tamano_archivo` |  | X | X | X |  | X | X |  |  |  |  |
| `leer_manifest` |  | X | X | X |  | X | X |  |  |  |  |
| `guardar_manifest` |  | X | X | X |  | X | X |  |  |  |  |
| `backup_existe_en_manifest` |  |  | X |  |  | X | X |  |  |  |  |
| `obtener_fecha_actual` |  | X | X | X |  | X | X |  |  |  |  |
| `preparar_backup_paths` |  | X | X | X |  | X | X |  |  |  |  |
| `ejecutar_backup_db` |  | X | X | X |  | X | X |  |  |  |  |
| `agregar_entrada_manifest` |  | X | X | X |  | X | X |  |  |  |  |
| `crear_backup` |  | X | X | X |  | X | X |  |  |  |  |
| `listar_backups` |  |  | X |  |  | X | X |  |  |  |  |
| `restaurar_base_desde` |  | X | X | X |  | X | X |  |  |  |  |
| `restaurar_backup` |  |  | X |  |  | X | X | X |  |  |  |
| `eliminar_backup` |  |  | X |  |  | X | X | X |  |  |  |
| `mostrar_lista_backups` |  |  | X |  |  | X | X |  |  |  |  |
| `pedir_y_crear_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_backups_validos` |  |  | X |  |  | X | X |  |  |  |  |
| `seleccionar_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `pedir_y_restaurar_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `pedir_y_eliminar_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `configurar_auto_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_estado_auto_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `desactivar_auto_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_auto_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `verificar_backup_programado` |  | X | X | X |  | X | X |  |  |  |  |
| `importar_db_externa` |  | X | X | X |  | X | X |  |  |  |  |
| `menu_backup_restore` |  | X | X | X |  | X | X |  |  |  |  |
| `backup_test_restaurar_base_desde` |  | X |  |  |  |  |  |  |  |  |  |

### bienestar.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X |  |  | X | X |  |  |  |  |
| **sin test** `menuimg_abrir_imagen_en_sistema` |  |  |  |  |  |  |  |  |  |  |  |
| **sin test** `menuimg_guardar_ruta_menu` |  |  |  |  |  |  |  |  |  |  |  |
| `menuimg_obtener_ruta_menu` |  |  | X |  |  | X | X |  |  |  |  |
| `menuimg_construir_ruta_absoluta` |  |  | X |  |  | X | X |  |  |  |  |
| `menuimg_cargar_para_menu_key` |  |  | X |  |  | X | X |  |  |  |  |
| `menuimg_cargar_menu` |  |  | X |  |  | X | X |  |  |  |  |
| `menuimg_ver_menu` |  |  | X |  |  | X | X |  |  |  |  |
| `cargar_imagen_menu_entrenamiento` |  |  | X |  |  | X | X |  |  |  |  |
| `ver_imagen_menu_entrenamiento` |  |  | X |  |  | X | X |  |  |  |  |
| `cargar_imagen_menu_alimentacion` |  |  | X |  |  | X | X |  |  |  |  |
| `ver_imagen_menu_alimentacion` |  |  | X |  |  | X | X |  |  |  |  |
| `cargar_imagen_menu_salud` |  |  | X |  |  | X | X |  |  |  |  |
| `ver_imagen_menu_salud` |  |  | X |  |  | X | X |  |  |  |  |
| `clamp_double` |  | X | X |  |  | X | X |  |  |  |  |
| `clamp_int` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_double` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_int` |  | X | X |  |  | X | X |  |  |  |  |
| `append_text` |  | X | X |  |  | X | X |  |  |  |  |
| `preparar_stmt_con_mensaje` |  | X | X |  |  | X | X |  |  |  |  |
| `preparar_consulta` |  | X | X |  |  | X | X |  |  |  |  |
| `finalizar_ejecucion` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_campo_fecha` |  | X |  |  |  | X |  |  |  |  |  |
| `actualizar_campo_entero` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_campo_bool` |  | X |  |  |  | X |  |  |  |  |  |
| `actualizar_campo_texto` |  | X |  |  |  |  |  |  |  |  |  |
| `validar_fecha` |  | X | X |  |  | X | X |  |  |  |  |
| `fecha_hoy` |  | X | X |  |  | X | X |  |  |  |  |
| `convertir_fecha_iso` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_fecha` |  | X | X |  |  | X | X |  |  |  |  |
| `input_bool` |  | X | X |  |  | X | X |  |  |  |  |
| `input_rango` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_habito_input` |  | X | X |  |  | X | X |  |  |  |  |
| `bind_habito` |  | X | X |  |  | X |  |  |  |  |  |
| `format_fecha_mostrar` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_objetivos_simple` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_objetivos` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_objetivo` |  | X | X |  |  | X | X |  |  |  |  |
| `cambiar_estado_objetivo` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_planes_entrenamiento` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_plan_entrenamiento` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_planificacion_personal` |  | X | X |  |  | X | X |  |  |  |  |
| `registrar_habitos` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_habitos_simple` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_habitos` |  |  | X |  |  | X | X |  |  |  |  |
| `actualizar_habito_todo` |  | X | X |  |  | X |  |  |  |  |  |
| `actualizar_habito_fecha` |  | X |  |  |  | X |  |  |  |  |  |
| `actualizar_habito_entero` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_habito_bool` |  | X |  |  |  | X |  |  |  |  |  |
| `actualizar_habito_texto` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizar_habito_aspecto` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_habito` |  | X | X |  |  | X | X |  |  |  |  |
| `eliminar_habito` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_mentalidad_habitos` |  | X | X |  |  | X | X |  |  |  |  |
| `tipo_sesion_texto` |  | X | X |  |  | X |  |  |  |  |  |
| `momento_sesion_texto` |  | X | X |  |  | X |  |  |  |  |  |
| `pedir_partido_id_validado` |  | X | X |  |  | X |  |  |  |  |  |
| `pedir_sesion_mental_input` |  | X | X |  |  | X | X |  |  |  |  |
| `bind_sesion_mental` |  | X | X |  |  | X |  |  |  |  |  |
| `registrar_sesion_mental` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_sesiones_mentales` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_id_fecha_textos` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_fila_sesion_simple` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_sesiones_mentales_simple` |  | X | X |  |  | X | X |  |  |  |  |
| `ver_detalle_sesion_mental` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_sesion_mental_todo` |  | X | X |  |  | X |  |  |  |  |  |
| `actualizar_sesion_mental_fecha` |  | X |  |  |  | X |  |  |  |  |  |
| `actualizar_sesion_mental_tipo` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizar_sesion_mental_momento` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizar_sesion_mental_partido` |  | X | X |  |  | X |  |  |  |  |  |
| `actualizar_sesion_mental_entero` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_sesion_mental_texto` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizar_sesion_mental_aspecto` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_sesion_mental` |  | X | X |  |  | X | X |  |  |  |  |
| `eliminar_sesion_mental` |  | X | X |  |  | X | X |  |  |  |  |
| `sesiones_antes_despues_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `tendencias_mentales` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_mental_deportivo` |  | X | X |  |  | X | X |  |  |  |  |
| `parse_mes_anio` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_mes_anio` |  | X | X |  |  | X | X |  |  |  |  |
| `informe_personal_mensual_pdf` |  | X | X |  |  | X | X |  |  |  |  |
| `tipo_entrenamiento_texto` |  | X | X |  |  | X | X |  |  |  |  |
| `registrar_entrenamiento` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_entrenamientos_simple` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_entrenamientos` |  |  | X |  |  | X | X |  |  |  |  |
| `marcar_entrenamiento_omitido` |  | X | X |  |  | X | X |  |  |  |  |
| `registrar_ejercicio` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_ejercicios` |  | X | X |  |  | X | X |  |  |  |  |
| `asociar_ejercicio` |  | X | X |  |  | X | X |  |  |  |  |
| `comparar_entrenamiento_vs_rendimiento` |  |  | X |  |  | X | X |  |  |  |  |
| `alertas_entrenamiento` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_entrenamiento_expandido` |  | X | X |  |  | X | X |  |  |  |  |
| `tipo_comida_texto` |  | X | X |  |  | X | X |  |  |  |  |
| `calidad_comida_texto` |  | X | X |  |  | X | X |  |  |  |  |
| `hidratacion_texto` |  | X | X |  |  | X |  |  |  |  |  |
| `registrar_comida` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_comidas` |  | X | X |  |  | X | X |  |  |  |  |
| `registrar_dia_nutricional` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_dias_nutricionales` |  | X | X |  |  | X | X |  |  |  |  |
| `estadisticas_alimentacion` |  | X | X |  |  | X | X |  |  |  |  |
| `comparacion_alimentacion_vs_rendimiento` |  |  | X |  |  | X | X |  |  |  |  |
| `flags_alimentacion` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_alimentacion_expandido` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_salud_perfil` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_salud_perfil` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_control_medico_input` |  | X | X |  |  | X | X |  |  |  |  |
| `bind_control_medico` |  | X | X |  |  | X | X |  |  |  |  |
| `registrar_control_medico` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_controles_medicos` |  | X | X |  |  | X | X |  |  |  |  |
| `editar_control_medico` |  | X | X |  |  | X | X |  |  |  |  |
| `eliminar_control_medico` |  | X | X |  |  | X | X |  |  |  |  |
| `estudio_arch_es_imagen` |  | X |  |  |  |  |  |  |  |  |  |
| `estudio_arch_extension_soportada` |  | X |  |  |  |  |  |  |  |  |  |
| `estudio_arch_seleccionar_archivo` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_fila_control_id` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_controles_medicos_ids` |  | X | X |  |  | X | X |  |  |  |  |
| `adjuntar_archivo_control` |  | X | X |  |  | X | X |  |  |  |  |
| `ver_archivos_control` |  | X | X |  |  | X | X |  |  |  |  |
| `eliminar_archivo_control` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_salud` |  | X | X |  |  | X | X |  |  |  |  |
| `guardar_recomendacion` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_recomendaciones_entrenamiento` |  |  | X |  |  | X | X |  |  |  |  |
| `construir_rutina_texto` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_metricas_habitos` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_metricas_nutricion` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_metricas_entrenamiento` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_metricas_mentales` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_objetivo_activo` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_metricas_asistente` |  | X | X |  |  | X | X |  |  |  |  |
| `calcular_score_entrenamiento` |  | X | X |  |  | X | X |  |  |  |  |
| `calcular_asistente_scores` |  | X | X |  |  | X | X |  |  |  |  |
| `generar_asistente_entrenamiento` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_asistente_entrenamiento` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_bienestar` |  | X | X |  |  | X | X |  |  |  |  |

### botin.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X | X |  | X | X |  |  |  |  |
| `obtener_botin_predeterminado` |  | X | X | X |  | X | X |  |  |  |  |
| `botin_obtener_predeterminado` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_botines_simple` |  | X | X | X |  | X | X |  |  |  |  |
| `contar_partidos_por_botin` |  | X | X | X |  | X | X |  |  |  |  |
| `imprimir_ficha_botin` |  | X | X | X |  | X | X |  |  |  |  |
| `crear_botin` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_botines` |  |  | X |  |  | X | X |  |  |  |  |
| `editar_botin` |  | X | X | X |  | X | X |  |  |  |  |
| `ejecutar_paso_borrado` |  | X | X |  |  | X |  |  |  |  |  |
| `eliminar_botin_en_transaccion` |  | X | X |  |  | X |  |  |  |  |  |
| `eliminar_botin` |  | X | X |  |  | X | X |  |  |  |  |
| `guardar_botin_predeterminado` |  | X | X |  |  | X | X |  |  |  |  |
| `fijar_botin_predeterminado` |  | X | X |  |  | X | X |  |  |  |  |
| `construir_ruta_absoluta_imagen_por_id` |  |  | X |  |  | X | X |  |  |  |  |
| `pedir_imagen_botin_y_resolver_ruta` |  |  | X |  |  | X | X |  |  |  |  |
| `botin_esta_activo` |  |  | X |  |  | X | X |  |  |  |  |
| `actualizar_estado_botin` |  |  | X |  |  | X |  |  |  |  |  |
| `realizar_sorteo_botin` |  |  | X |  |  | X | X |  |  |  |  |
| `reiniciar_sorteo_botin` |  |  | X |  |  | X | X |  |  |  |  |
| `sortear_botin` | X |  | X |  |  | X | X |  |  |  |  |
| `cargar_imagen_botin` |  |  | X |  |  | X | X |  |  |  |  |
| `ver_imagen_botin` |  |  | X |  |  | X | X |  |  |  |  |
| `ver_informacion_botin` |  |  | X |  |  | X | X |  |  |  |  |
| `cargar_informacion_botin` |  |  | X |  |  | X | X |  |  |  |  |
| `reactivar_botin` |  |  | X |  |  | X | X |  |  |  |  |
| `configurar_visor_preferido_imagen` |  |  | X |  |  | X | X |  |  |  |  |
| `probar_visor_imagen_actual` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_ajustes_imagen_botin` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_botines` | X |  | X |  |  | X | X |  |  |  |  |

### busqueda.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X |  |  | X | X | X |  |  |  |
| `copiar_cadena_segura` |  | X | X |  |  | X | X | X |  |  |  |
| `longitud_segura` |  | X | X |  |  | X | X |  |  |  |  |
| `to_lowercase` |  | X | X |  |  | X | X | X |  |  |  |
| `linea_separadora_busqueda` |  | X | X |  |  | X | X | X |  |  |  |
| `construir_patron_busqueda` |  | X | X |  |  | X | X | X |  |  |  |
| `texto_sqlite_o_default` |  | X | X |  |  | X | X | X |  |  |  |
| `busqueda_imprimir_titulo` |  | X | X |  |  | X | X | X |  |  |  |
| `busqueda_contar_total` |  | X | X |  |  | X | X | X |  |  |  |
| `busqueda_mostrar_pagina` |  | X | X |  |  | X | X | X |  |  |  |
| `busqueda_leer_movimiento` |  | X |  |  |  |  |  |  |  |  |  |
| `ejecutar_busqueda_generica` |  | X | X |  |  | X | X | X |  |  |  |
| `modalidad_to_texto` |  |  | X |  |  | X | X | X |  |  |  |
| `imprimir_fila_partido` |  | X |  |  |  |  |  | X |  |  |  |
| `imprimir_fila_equipo` |  |  | X |  |  | X | X | X |  |  |  |
| `imprimir_fila_camiseta` |  |  | X |  |  | X | X | X |  |  |  |
| `imprimir_fila_cancha` |  | X | X |  |  | X | X | X |  |  |  |
| `imprimir_fila_jugador` |  | X | X |  |  | X | X | X |  |  |  |
| `imprimir_fila_lesion` |  | X | X |  |  | X | X | X |  |  |  |
| `imprimir_fila_torneo` |  | X | X |  |  | X | X | X |  |  |  |
| `imprimir_fila_temporada` |  | X | X |  |  | X | X | X |  |  |  |
| `imprimir_fila_financiamiento` |  | X | X |  |  | X | X | X |  |  |  |
| `imprimir_fila_bienestar` |  |  | X |  |  | X | X | X |  |  |  |
| `buscar_en_partidos` |  | X | X |  |  | X | X | X |  |  |  |
| `buscar_en_equipos` |  | X | X |  |  | X | X | X |  |  |  |
| `buscar_en_camisetas` |  | X | X |  |  | X | X | X |  |  |  |
| `buscar_en_canchas` |  | X | X |  |  | X | X | X |  |  |  |
| `buscar_en_jugadores` |  | X | X |  |  | X | X | X |  |  |  |
| `buscar_en_lesiones` |  | X | X |  |  | X | X | X |  |  |  |
| `buscar_en_torneos` |  | X | X |  |  | X | X | X |  |  |  |
| `buscar_en_temporadas` |  | X | X |  |  | X | X | X |  |  |  |
| `buscar_en_financiamiento` |  | X | X |  |  | X | X | X |  |  |  |
| `buscar_en_bienestar` |  | X | X |  |  | X | X | X |  |  |  |
| `buscar_global` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_busqueda_global` |  | X | X |  |  | X | X |  |  |  |  |

### calendario.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` | X | X | X |  |  | X | X |  |  |  |  |
| `obtener_tiempo_local` | X | X | X |  |  | X | X |  |  |  |  |
| `linea_division_eventos` | X | X |  |  |  |  |  |  |  |  |  |
| `dias_en_mes` | X | X | X |  |  | X | X |  |  |  |  |
| `primer_dia_semana` | X | X | X |  |  | X | X |  |  |  |  |
| `enlazar_prefijo` | X | X | X |  |  | X | X |  |  |  |  |
| `cargar_eventos_mes` | X | X | X |  |  | X | X |  |  |  |  |
| `obtener_icono_dia` | X | X | X |  |  | X | X |  |  |  |  |
| `mostrar_eventos_partidos` | X | X |  |  |  |  |  |  |  |  |  |
| `mostrar_eventos_finanzas` | X | X |  |  |  |  |  |  |  |  |  |
| `imprimir_linea_recuadro` | X | X | X |  |  | X | X |  |  |  |  |
| `imprimir_titulo_recuadro` | X | X | X |  |  | X | X |  |  |  |  |
| `imprimir_encabezado_calendario_mes` | X | X | X |  |  | X | X |  |  |  |  |
| `es_dia_hoy` | X | X | X |  |  | X | X |  |  |  |  |
| `imprimir_celda_dia` | X | X | X |  |  | X | X |  |  |  |  |
| `imprimir_fin_de_semana` | X | X | X |  |  | X | X |  |  |  |  |
| `imprimir_salto_semana_si_corresponde` | X | X | X |  |  | X | X |  |  |  |  |
| `completar_ultima_semana` | X | X | X |  |  | X | X |  |  |  |  |
| `imprimir_pie_calendario_mes` | X | X | X |  |  | X | X |  |  |  |  |
| `mostrar_calendario_mes` | X | X | X |  |  | X | X |  |  |  |  |
| `mostrar_eventos_dia` | X | X |  |  |  |  |  |  |  |  |  |
| `mostrar_calendario` | X |  |  |  |  |  |  |  |  |  |  |
| `avanzar_mes` |  | X | X |  |  |  | X |  |  |  |  |
| `retroceder_mes` |  | X |  |  |  |  |  |  |  |  |  |
| `volver_a_hoy` |  | X |  |  |  |  |  |  |  |  |  |
| `ver_eventos_mes_actual` |  | X |  |  |  |  |  |  |  |  |  |
| `menu_calendario` |  | X | X |  |  | X | X |  |  |  |  |
| `calendario_test_dias_partido` |  | X |  |  |  |  |  |  |  |  |  |
| `calendario_test_partidos_del_dia` |  | X |  |  |  |  |  |  |  |  |  |
| `calendario_test_sql_mes` |  | X |  |  |  |  |  |  |  |  |  |

### camiseta.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `asegurar_fila_settings` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_visor_preferido` |  | X | X |  |  | X | X |  |  |  |  |
| `guardar_visor_preferido` |  | X |  |  |  |  |  |  |  |  |  |
| `construir_ruta_absoluta_imagen_por_id` |  | X | X |  |  | X | X |  |  |  |  |
| `abrir_con_visor_configurado_windows` |  | X |  |  |  |  |  |  |  |  |  |
| `abrir_imagen_en_sistema` |  | X |  |  |  |  |  |  |  |  |  |
| `configurar_visor_preferido_imagen` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_imagen_camiseta_y_resolver_ruta` |  | X | X |  |  | X | X |  |  |  |  |
| `previsualizar_imagen_camiseta_consola` |  |  | X |  |  | X | X |  |  |  |  |
| `probar_visor_imagen_actual` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_ajustes_imagen_camiseta` |  | X | X |  |  | X | X |  |  |  |  |
| `preparar_stmt` | X | X | X | X |  | X | X |  |  |  |  |
| `contar_por_camiseta` |  | X | X | X |  | X | X |  |  |  |  |
| `contar_partidos_por_camiseta` |  | X | X | X |  | X | X |  |  |  |  |
| `contar_lesiones_por_camiseta` |  | X | X |  |  | X | X |  |  |  |  |
| `camiseta_esta_activa` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_estado_camiseta` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_camisetas_excluyendo` |  | X |  |  |  |  |  |  |  |  |  |
| `confirmar_borrado_irreversible_camiseta` |  | X | X |  |  |  |  |  |  |  |  |
| `anotar_motivo_borrado` |  | X |  |  |  |  |  |  |  |  |  |
| `ejecutar_paso_borrado` |  | X |  |  |  |  |  |  |  |  |  |
| `eliminar_camiseta_en_transaccion` |  | X |  |  |  |  |  |  |  |  |  |
| `solicitar_nombre_camiseta` |  | X | X | X |  | X | X |  |  |  |  |
| `texto_o_defecto` |  | X | X | X |  | X | X |  |  |  |  |
| `solicitar_campo_no_vacio` |  | X | X |  |  | X |  |  |  |  |  |
| `solicitar_si_no` |  | X | X |  |  | X |  |  |  |  |  |
| `solicitar_estado_fisico` |  | X | X |  |  | X |  |  |  |  |  |
| `cargar_info_camiseta_detalle` |  | X | X | X |  | X | X |  |  |  |  |
| `camiseta_necesita_completar_info` |  | X | X |  |  | X | X |  |  |  |  |
| `completar_informacion_camiseta` |  | X |  |  |  |  |  |  |  |  |  |
| `imprimir_info_camiseta_detalle` |  | X | X | X |  | X | X |  |  |  |  |
| `listar_camisetas_con_info_pendiente` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_camisetas_simple` |  | X | X | X |  | X | X |  |  |  |  |
| `crear_camiseta_simple` |  | X | X |  |  |  |  |  |  |  |  |
| `crear_camiseta_avanzada` |  | X | X |  |  | X |  |  |  |  |  |
| `crear_camiseta` |  | X | X |  |  | X | X | X | X |  |  |
| `cargar_imagen_para_camiseta_id` |  |  | X |  |  | X | X |  |  |  |  |
| `camiseta_order_clause` | X | X | X | X |  | X | X |  |  |  |  |
| `camiseta_mejor_efectiva_id` | X | X | X | X |  | X | X |  |  |  |  |
| `render_camiseta_fila` | X | X | X | X |  | X | X |  |  |  |  |
| `camiseta_listado_resumen` | X | X | X | X |  | X | X |  |  |  |  |
| `camiseta_listado_detalle` |  |  | X |  |  | X | X |  |  |  |  |
| `camiseta_listado_exportar` |  |  | X |  |  | X | X |  |  |  |  |
| `camiseta_pedir_filtro_estado` |  |  | X |  |  | X | X |  |  |  |  |
| `camiseta_pedir_orden` |  |  | X |  |  | X | X |  |  |  |  |
| `camiseta_construir_where` | X | X | X | X |  | X | X |  |  |  |  |
| `camiseta_construir_sql` | X | X | X | X |  | X | X |  |  |  |  |
| `camiseta_listado_aplicar` | X | X | X | X |  | X | X |  |  |  |  |
| `camiseta_listado_reconfigurar` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_camisetas_con_stats` | X | X | X | X |  | X | X |  |  |  |  |
| `listar_camisetas` | X | X | X | X |  | X | X |  |  |  |  |
| `mostrar_grafico_uso_camisetas` |  |  | X |  |  | X | X |  |  |  |  |
| `editar_camiseta` |  | X | X | X |  | X | X |  |  |  |  |
| `cargar_imagen_camiseta` |  |  | X |  |  | X | X |  |  |  |  |
| `ver_imagen_camiseta` |  | X | X |  |  | X | X |  |  |  |  |
| `procesar_eliminacion_reasignando_partidos` |  | X |  |  |  |  |  |  |  |  |  |
| `procesar_eliminacion_con_partidos_asociados` |  | X | X |  |  |  |  |  |  |  |  |
| `procesar_retiro_camiseta` |  |  | X |  |  | X |  |  |  |  |  |
| `procesar_camiseta_con_partidos` |  | X | X |  |  | X | X |  |  |  |  |
| `eliminar_camiseta_sin_partidos` |  | X | X |  |  |  |  |  |  |  |  |
| `eliminar_camiseta` |  | X | X |  |  | X | X |  |  |  |  |
| `reactivar_camiseta` |  | X | X |  |  | X | X |  |  |  |  |
| `ver_informacion_camiseta` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_informacion_camiseta` |  | X | X |  |  | X | X |  |  |  |  |
| `reiniciar_sorteo_camiseta` |  |  | X |  |  | X | X |  |  |  |  |
| `realizar_sorteo_camiseta` |  | X | X |  |  | X | X |  |  |  |  |
| `sortear_camiseta` | X | X | X |  |  | X | X |  |  |  |  |
| `menu_camisetas` | X | X | X |  |  | X | X |  |  |  |  |

### cancha.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `parse_double_c_locale` |  | X | X | X |  | X |  |  |  |  |  |
| `cancha_valor_no_vacio` |  | X | X | X |  | X | X |  |  |  |  |
| `cancha_telefono_valido` |  | X | X | X |  | X | X |  |  |  |  |
| `solicitar_texto_validado` |  | X | X | X |  | X | X |  |  |  |  |
| `solicitar_campo_no_vacio` |  | X | X |  |  | X | X |  |  |  |  |
| `solicitar_telefono_no_vacio` |  | X | X | X |  | X | X |  |  |  |  |
| `tipo_cancha_bit_desde_codigo` |  | X | X |  |  | X |  |  |  |  |  |
| `tipo_cancha_codigo_unico_desde_mask` |  | X | X |  |  | X |  |  |  |  |  |
| `agregar_texto_tipo_en_buffer` |  | X |  |  |  |  |  |  |  |  |  |
| `texto_desde_mask` |  | X |  |  |  |  |  |  |  |  |  |
| `es_separador_lista` |  | X | X |  |  | X | X |  |  |  |  |
| `caracter_valido_tras_numero` |  | X | X |  |  | X | X |  |  |  |  |
| `parsear_seleccion_tipo_cancha` |  | X | X |  |  | X |  |  |  |  |  |
| `solicitar_tipo_cancha_codigo` |  | X | X |  |  | X |  |  |  |  |  |
| `texto_tipo_cancha` |  | X | X | X |  | X | X | X |  |  |  |
| `superficie_bit_desde_opcion` |  | X | X |  |  | X | X |  |  |  |  |
| `contar_bits_superficie` |  | X | X |  |  | X | X |  |  |  |  |
| `saltar_separadores_lista` |  | X | X |  |  | X | X |  |  |  |  |
| `parsear_codigo_lista` |  | X | X |  |  | X | X |  |  |  |  |
| `aplicar_opcion_superficie` |  | X | X |  |  | X | X |  |  |  |  |
| `parsear_seleccion_superficie` |  | X | X |  |  | X | X |  |  |  |  |
| `solicitar_superficie_codigo` |  | X | X |  |  | X | X |  |  |  |  |
| `texto_superficie` |  | X | X | X |  | X | X | X |  |  |  |
| `solicitar_estado_techada_codigo` |  | X | X | X |  | X |  |  |  |  |  |
| `texto_estado_techada` |  | X | X | X |  | X | X | X |  |  |  |
| `cancha_texto_tipo` |  | X | X |  |  | X | X | X |  |  |  |
| `cancha_texto_superficie` |  | X | X |  |  | X | X | X |  |  |  |
| `cancha_texto_techada` |  | X | X |  |  | X | X | X |  |  |  |
| `solicitar_si_no` |  | X | X | X |  | X |  |  |  |  |  |
| `parsear_dos_digitos` |  | X | X | X |  | X | X |  |  |  |  |
| `parsear_hora_formato_corto` |  | X |  |  |  |  |  |  |  |  |  |
| `parsear_hora_formato_largo` |  | X | X | X |  | X | X |  |  |  |  |
| `hora_hhmm_en_rango` |  | X | X | X |  | X | X |  |  |  |  |
| `parsear_hora_hhmm` |  | X | X | X |  | X | X |  |  |  |  |
| `solicitar_hora_minutos` |  | X | X | X |  | X | X |  |  |  |  |
| `formatear_hora_minutos` |  | X | X | X |  | X | X |  |  |  |  |
| `cancha_pedir_grados` |  |  | X | X |  | X |  |  |  |  |  |
| `cancha_pedir_coordenadas` |  | X | X | X |  | X |  |  |  |  |  |
| `cancha_pedir_datos_basicos` |  | X | X |  |  | X |  |  |  |  |  |
| `solicitar_datos_comunes_cancha` |  | X |  |  |  |  |  |  |  |  |  |
| `texto_o_defecto` |  | X | X | X |  | X | X |  |  |  |  |
| `cargar_info_cancha_detalle` |  | X | X | X |  | X | X |  |  |  |  |
| `imprimir_precios_servicios_cancha` |  | X | X | X |  | X | X |  |  |  |  |
| `imprimir_info_cancha_detalle` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_necesita_completar_info` |  | X | X | X |  | X | X |  |  |  |  |
| `actualizar_campo_texto_cancha` |  | X | X | X |  | X | X |  |  |  |  |
| `actualizar_campo_entero_cancha` |  | X | X | X |  | X | X |  |  |  |  |
| `completar_informacion_cancha` |  | X |  |  |  |  |  |  |  |  |  |
| `contar_partidos_por_cancha` |  | X | X |  |  | X | X |  |  |  |  |
| `contar_total_canchas_activas` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_esta_activa` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_estado_cancha` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_canchas_excluyendo` |  | X | X |  |  | X | X |  |  |  |  |
| `ejecutar_sql_simple` |  | X |  |  |  |  |  |  |  |  |  |
| `confirmar_borrado_irreversible_cancha` |  | X | X |  |  | X | X |  |  |  |  |
| `reasignar_partidos_y_eliminar_cancha` |  | X |  |  |  |  |  |  |  |  |  |
| `eliminar_cancha_y_partidos_asociados` |  | X |  |  |  |  |  |  |  |  |  |
| **sin test** `abrir_imagen_en_sistema` |  |  |  |  |  |  |  |  |  |  |  |
| `obtener_ruta_imagen_cancha_db` |  |  | X |  |  | X | X |  |  |  |  |
| `construir_ruta_absoluta_imagen_cancha_por_id` |  |  | X |  |  | X | X |  |  |  |  |
| `solicitar_nombre_cancha` |  | X | X | X |  | X | X |  |  |  |  |
| `cargar_imagen_para_cancha_id` |  |  | X |  |  | X | X |  |  |  |  |
| `cargar_imagen_cancha` |  |  | X |  |  | X | X |  |  |  |  |
| `ver_imagen_cancha` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_elegir_modo` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_pedir_datos_simples` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_pedir_datos_completos` |  | X | X |  |  | X |  |  |  |  |  |
| `cancha_guardar` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_informar_creacion` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_cancha` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_filtro_where` | X |  | X |  |  | X | X |  |  |  |  |
| `render_cancha_fila` | X |  | X |  |  | X | X |  |  |  |  |
| `cancha_listado_resumen` | X |  | X |  |  | X | X |  |  |  |  |
| `cancha_listado_detalle` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_listado_exportar` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_order_clause` | X |  | X |  |  | X | X |  |  |  |  |
| `cancha_listado_aplicar` | X |  | X |  |  | X | X |  |  |  |  |
| `cancha_pedir_filtro_estado` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_pedir_orden` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_listado_reconfigurar` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_canchas` | X |  | X |  |  | X | X |  |  |  |  |
| `listar_canchas_simple` |  | X | X | X |  | X | X |  |  |  |  |
| `procesar_eliminacion_reasignando_partidos_cancha` |  | X | X |  |  | X | X |  |  |  |  |
| `procesar_eliminacion_con_partidos_asociados_cancha` |  | X |  |  |  |  |  |  |  |  |  |
| `procesar_retiro_cancha` |  | X |  |  |  | X |  |  |  |  |  |
| `procesar_cancha_con_partidos_asociados` |  | X | X |  |  | X | X |  |  |  |  |
| `eliminar_cancha_sin_partidos_asociados` |  | X | X |  |  | X |  |  |  |  |  |
| `eliminar_cancha` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_menu_modificar_cancha` |  | X | X | X |  | X | X |  |  |  |  |
| `cancha_texto_compare` |  | X | X | X |  | X | X |  |  |  |  |
| `solicitar_texto_y_campo_cancha` |  | X | X | X |  | X | X |  |  |  |  |
| `procesar_opcion_texto_cancha` |  | X | X | X |  | X | X |  |  |  |  |
| `procesar_opcion_entero_cancha` |  | X | X | X |  | X | X |  |  |  |  |
| `procesar_opcion_cantidad_cancha` |  | X | X | X |  | X |  |  |  |  |  |
| `procesar_opcion_coordenadas_cancha` |  | X | X | X |  |  |  |  |  |  |  |
| `procesar_opcion_completar_info_cancha` |  | X |  |  |  |  |  |  |  |  |  |
| `procesar_opcion_modificar_cancha` |  | X | X | X |  | X | X |  |  |  |  |
| `modificar_cancha` |  | X | X | X |  | X | X |  |  |  |  |
| `ver_informacion_cancha` |  |  | X |  |  | X | X |  |  |  |  |
| `reactivar_cancha` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_col_text` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_preparar_stmt` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_cargar_desde_stmt` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_generar_nombre_archivo` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_write_csv_field` |  | X | X |  |  | X |  |  |  |  |  |
| `cancha_export_write_html_text` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_estado_texto` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_info_txt` |  | X | X |  |  | X |  |  |  |  |  |
| `cancha_export_info_csv` |  | X | X |  |  | X |  |  |  |  |  |
| `cancha_export_json_build_item` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_info_json` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_info_html` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_pdf_ascii` |  |  |  |  |  | X |  |  |  |  |  |
| `cancha_export_pdf_add_line` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_pdf_print_fila` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_info_pdf` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_solicitar_alcance` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_solicitar_formato_especifico` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_ejecutar_formato` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_ejecutar_todos` |  |  | X |  |  | X |  |  |  |  |  |
| `cancha_export_ejecutar_por_modo` |  | X | X |  |  | X | X |  |  |  |  |
| `cancha_export_construir_detalle` |  | X | X |  |  | X |  |  |  |  |  |
| `exportar_informacion_canchas` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_canchas` | X | X | X |  |  | X | X |  |  |  |  |

### carrera.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X |  |  | X | X |  |  |  |  |
| `preparar_stmt_msg` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_titulo_carrera_usuario` |  | X | X |  |  | X | X |  |  |  |  |
| `iniciar_vista_carrera` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_racha_actual` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_racha_actual` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_racha_actual` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_resumen_carrera` |  | X | X |  |  | X | X |  |  |  |  |
| `identidad_set_defaults` |  |  | X |  |  | X | X |  |  |  |  |
| `copiar_texto_limited` |  |  | X |  |  | X | X |  |  |  |  |
| `identidad_cargar_fila` |  |  | X |  |  | X | X |  |  |  |  |
| `identidad_completar_desde_salud` |  |  | X |  |  | X | X |  |  |  |  |
| `cargar_identidad` |  |  | X |  |  | X | X |  |  |  |  |
| `guardar_identidad` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_ficha_identidad` |  |  | X |  |  | X | X |  |  |  |  |
| `identidad_editar_texto_campo` |  |  | X |  |  | X | X |  |  |  |  |
| `identidad_editar_entero_campo` |  |  | X |  |  | X | X |  |  |  |  |
| `identidad_editar_decimal_campo` |  |  | X |  |  | X | X |  |  |  |  |
| `editar_ficha_identidad` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_identidad_jugador` |  |  | X |  |  | X | X |  |  |  |  |
| `calcular_momentum_delta` |  |  | X |  |  | X | X |  |  |  |  |
| `perfil_dinamico_cargar_totales` |  |  | X |  |  | X | X |  |  |  |  |
| `perfil_dinamico_cargar_dispersion` |  |  | X |  |  | X | X |  |  |  |  |
| `perfil_dinamico_definir_etiqueta` |  |  | X |  |  | X | X |  |  |  |  |
| `calcular_perfil_dinamico` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_perfil_dinamico` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_partidos_simple` |  | X | X |  |  | X | X |  |  |  |  |
| `seleccionar_tipo_hito` |  | X |  |  |  |  |  |  |  |  |  |
| `guardar_hito_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_partidos_hito` |  |  | X |  |  | X | X |  |  |  |  |
| `eliminar_hito_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_partidos_hito` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_timeline_carrera` |  |  | X |  |  | X | X |  |  |  |  |
| `hof_mostrar_partido_destacado` |  |  | X |  |  | X | X |  |  |  |  |
| `hof_mostrar_mejor_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `hof_mostrar_peor_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `hof_mostrar_mejor_temporada` |  |  | X |  |  | X | X |  |  |  |  |
| `hof_mostrar_camiseta_legendaria` |  |  | X |  |  | X | X |  |  |  |  |
| `hof_mostrar_records_personales` |  |  | X |  |  | X | X |  |  |  |  |
| `hof_mostrar_hitos_registrados` |  |  | X |  |  | X | X |  |  |  |  |
| `hof_mostrar_top_rendimientos` |  |  | X |  |  | X | X |  |  |  |  |
| `hof_mostrar_vitrina_trofeos` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_hall_of_fame_personal` |  |  | X |  |  | X | X |  |  |  |  |
| `resumen_narrativo_cargar_periodo` |  |  | X |  |  | X | X |  |  |  |  |
| `resumen_narrativo_consultar_count` |  |  | X |  |  | X | X |  |  |  |  |
| `resumen_narrativo_texto_momentum` |  |  | X |  |  | X | X |  |  |  |  |
| `resumen_narrativo_guardar` |  |  | X |  |  | X | X |  |  |  |  |
| `generar_resumen_narrativo_automatico` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_resumenes_narrativos` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_resumen_narrativo` |  |  | X |  |  | X | X |  |  |  |  |
| `retro_nombre_mes` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_obtener_fecha_actual` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_parse_2d` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_parse_4d` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_fecha_valida` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_fecha_asignar` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_parse_fecha_iso` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_parse_fecha_latam` |  | X |  |  |  |  |  |  |  |  |  |
| `retro_parse_fecha` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_semana_del_anio` |  |  | X |  |  | X | X |  |  |  |  |
| `retro_reset_recuerdo` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_append_hito` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_linea_resultado` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_cargar_partidos_hoy` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_cargar_hito_primer_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_cargar_hito_primer_gol` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_cargar_hito_primera_vez` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_cargar_hito_primer_rival` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_cargar_hito_primera_camiseta` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_cargar_hito_mejor_racha` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_cargar_recuerdos_hoy` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_mostrar_detalle_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_cargar_partido_para_comparacion` |  | X |  |  |  |  |  |  |  |  |  |
| `retro_comparar_partidos` |  | X |  |  |  |  |  |  |  |  |  |
| `retro_ver_recuerdos_mes` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_imprimir_recuerdo` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_mostrar_hoy_sin_recuerdos` |  |  | X |  |  | X |  |  |  |  |  |
| `retro_preparar_lista_menu_hoy` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_mostrar_menu_hoy_y_leer_opcion` |  | X | X |  |  | X | X |  |  |  |  |
| `retro_manejar_detalle_hoy` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_modo_retro_hoy` |  | X | X |  |  | X | X |  |  |  |  |
| `carrera_notificar_modo_retro_inicio` |  | X |  |  |  |  |  |  |  |  |  |
| `mostrar_estadisticas_temporada_visual` |  |  | X |  |  | X | X |  |  |  |  |
| `carrera_contar_sql` |  |  | X |  |  | X | X |  |  |  |  |
| `calcular_mejor_racha_victorias` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_logros_carrera` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_carrera_futbolistica` |  | X | X |  |  | X | X |  |  |  |  |

### clima_diferido.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `clima_log` |  | X | X |  |  | X | X | X |  |  | X |
| `clima_exec` | X | X | X | X | X | X | X | X | X | X | X |
| `asegurar_tabla` | X | X | X | X | X | X | X | X | X | X | X |
| `ya_intentado` |  | X | X |  |  | X | X | X |  |  | X |
| `marcar_intentado` |  | X | X |  |  | X | X |  |  |  |  |
| `desmarcar_intentado` |  | X | X |  |  | X | X |  |  |  | X |
| `borrar_pendiente` |  | X | X |  |  | X | X | X |  |  | X |
| `es_fecha_reciente` |  | X | X |  |  | X | X |  |  |  | X |
| `registrar_fallo` |  | X | X |  |  | X | X |  |  |  | X |
| `calcular_franja_horaria` |  | X |  |  |  |  |  |  |  |  | X |
| `partido_sigue_igual` |  | X |  |  |  |  |  |  |  |  | X |
| `guardar_clima` |  | X |  |  |  |  |  |  |  |  | X |
| `aplicar_resultado` |  | X |  |  |  |  |  |  |  |  | X |
| `limpiar_trabajo` | X | X | X | X | X | X | X | X | X | X | X |
| `descartar_pendientes` |  | X | X | X |  | X | X | X |  |  | X |
| `fila_descartable` |  | X | X |  |  | X | X | X |  |  | X |
| `trabajo_fecha_futura` |  | X | X |  |  | X | X |  |  |  |  |
| `buscar_siguiente` |  | X | X | X |  | X | X | X |  |  | X |
| `lanzar_siguiente` |  | X | X | X |  | X | X | X |  |  | X |
| `clima_diferido_init` | X | X | X | X | X | X | X | X | X | X | X |
| `clima_diferido_encolar` |  | X | X |  |  | X | X |  |  |  | X |
| `clima_diferido_cancha_tiene_coordenadas` |  | X | X |  |  | X | X |  |  |  |  |
| **sin test** `sondear_proceso_en_curso` |  |  |  |  |  |  |  |  |  |  |  |
| `clima_diferido_procesar` |  | X | X | X |  | X | X | X |  |  | X |
| `clima_diferido_finalizar` | X | X | X | X | X | X | X | X | X | X | X |
| `clima_diferido_test_ya_intentado` |  | X |  |  |  |  |  |  |  |  |  |
| `clima_diferido_test_marcar_intentado` |  | X |  |  |  |  |  |  |  |  |  |
| `clima_diferido_test_intentados_cant` |  | X |  |  |  |  |  |  |  |  |  |
| `clima_diferido_test_registrar_fallo` |  | X |  |  |  |  |  |  |  |  |  |
| `clima_diferido_test_buscar_siguiente` |  | X |  |  |  |  |  |  |  |  |  |
| `clima_diferido_test_aplicar_archivo` |  | X |  |  |  |  |  |  |  |  | X |

### colecciones.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  |  | X |  |  | X | X |  |  |  | X |
| `abrir_archivo_lectura` |  |  | X |  |  | X | X |  |  |  | X |
| `abrir_archivo_escritura` |  |  | X |  |  | X | X |  |  |  |  |
| `leer_archivo_completo` |  |  | X |  |  | X | X |  |  |  | X |
| `map_get_new_id` |  |  |  |  |  |  |  |  |  |  | X |
| `cjson_obj_int_or` |  |  |  |  |  |  |  |  |  |  | X |
| `cjson_obj_double_or` |  |  |  |  |  |  |  |  |  |  | X |
| `cjson_obj_string_or` |  |  |  |  |  |  |  |  |  |  | X |
| `obtener_id_coleccion_por_nombre` |  |  |  |  |  |  |  |  |  |  | X |
| `obtener_id_inventario_por_camiseta` |  |  |  |  |  |  |  |  |  |  | X |
| **sin test** `obtener_item_inventario_equivalente` |  |  |  |  |  |  |  |  |  |  |  |
| `guardar_coleccion_importada` |  |  |  |  |  |  |  |  |  |  | X |
| `tipo_inventario_a_texto` |  |  | X |  |  | X | X |  |  |  |  |
| `estado_inventario_a_texto` |  |  | X |  |  | X | X |  |  |  |  |
| `leer_texto_obligatorio` |  |  | X |  |  | X | X |  |  |  |  |
| `existe_item_inventario_para_camiseta` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_camisetas_para_inventario` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_colecciones_simple` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_inventario_simple` |  |  | X |  |  | X | X |  |  |  |  |
| `seleccionar_coleccion_valida` |  |  | X |  |  | X | X |  |  |  |  |
| `crear_item_inventario` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_inventario_completo` |  |  | X |  |  | X | X |  |  |  |  |
| `sincronizar_camisetas_a_inventario` |  |  | X |  |  | X | X |  |  |  |  |
| `crear_coleccion` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_colecciones_completo` |  |  | X |  |  | X | X |  |  |  |  |
| `agregar_item_a_coleccion` |  |  | X |  |  | X | X |  |  |  |  |
| `quitar_item_de_coleccion` |  |  | X |  |  | X | X |  |  |  |  |
| `ver_items_por_coleccion` |  |  | X |  |  | X | X |  |  |  |  |
| `filtrar_buscar_inventario` |  |  | X |  |  | X | X |  |  |  |  |
| `exportar_backup_colecciones_json` |  |  | X |  |  | X | X |  |  |  |  |
| `normalizar_estado_inventario` |  |  |  |  |  |  |  |  |  |  | X |
| `texto_seguro` |  |  |  |  |  |  |  |  |  |  | X |
| `guardar_item_camiseta_importado` |  |  |  |  |  |  |  |  |  |  | X |
| **sin test** `guardar_item_generico_importado` |  |  |  |  |  |  |  |  |  |  |  |
| `guardar_item_inventario_importado` |  |  |  |  |  |  |  |  |  |  | X |
| `importar_colecciones_desde_json` |  |  |  |  |  |  |  |  |  |  | X |
| `importar_inventario_desde_json` |  |  |  |  |  |  |  |  |  |  | X |
| `resolver_id_map_o_existente` |  |  |  |  |  |  |  |  |  |  | X |
| `importar_relaciones_desde_json` |  |  |  |  |  |  |  |  |  |  | X |
| `importar_backup_colecciones_json` |  |  | X |  |  | X | X |  |  |  | X |
| `menu_colecciones_inventario` |  |  | X |  |  | X | X |  |  |  | X |

### compat_port.h

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `snprintf_s` |  | X | X | X |  | X | X | X |  |  |  |

### db.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| **sin test** `directorio_existe` |  |  |  |  |  |  |  |  |  |  |  |
| `sanitize_filename_token` | X | X | X | X | X | X | X | X | X | X | X |
| `generate_salt_hex` | X | X |  |  |  |  |  | X |  |  |  |
| `build_password_hash` | X | X |  |  |  |  |  | X |  |  |  |
| `build_timestamp` | X | X | X | X | X | X | X | X | X | X | X |
| `app_log_init` | X | X | X | X | X | X | X | X | X | X | X |
| `app_log_close` | X | X | X | X | X | X | X | X | X | X | X |
| `app_log_write` | X | X | X | X | X | X | X | X | X | X | X |
| `app_log_event` | X | X | X | X |  | X | X | X |  |  | X |
| `asegurar_directorio` | X | X | X | X | X | X | X | X | X | X | X |
| `app_fopen` | X | X | X | X | X | X | X | X | X | X | X |
| `ejecutar_alter_table_group` | X | X | X | X | X | X | X | X | X | X | X |
| `configurar_directorio_documentos` | X | X | X | X | X | X | X | X | X | X | X |
| `configurar_directorio_usuario` | X | X | X | X | X | X | X | X | X | X | X |
| `copiar_archivo` |  | X |  |  |  |  |  |  |  |  |  |
| `append_str` |  | X | X |  |  | X | X |  |  |  |  |
| `ejecutar_stmt_texto` | X | X | X |  |  | X | X | X |  |  |  |
| `db_query_single_text` | X | X | X | X |  | X | X | X | X |  | X |
| `db_set_active_user` | X | X | X | X | X | X | X | X | X | X | X |
| `db_get_active_user` | X | X | X | X |  | X | X | X |  |  |  |
| `setup_database_paths` | X | X | X | X | X | X | X | X | X | X | X |
| `sql_raiz` |  |  | X | X |  | X | X |  |  |  |  |
| `create_database_connection` | X | X | X | X | X | X | X | X | X | X | X |
| `apply_database_tuning` | X | X | X | X | X | X | X | X | X | X | X |
| `execute_sql_statements` | X | X | X | X | X | X | X | X | X | X | X |
| `get_user_version` | X | X | X | X | X | X | X | X | X | X | X |
| `set_user_version` | X | X | X | X | X | X | X | X | X | X | X |
| `backfill_mes_anio_once` | X | X | X | X | X | X | X | X | X | X | X |
| `marcar_version_actual` | X | X | X | X | X | X | X | X | X | X | X |
| `create_database_schema` | X | X | X | X | X | X | X | X | X | X | X |
| `add_camiseta_columns` | X | X | X | X | X | X | X | X | X | X | X |
| `add_cancha_columns` | X | X | X | X | X | X | X | X | X | X | X |
| `add_partido_columns` | X | X | X | X | X | X | X | X | X | X | X |
| **sin test** `add_missing_columns_legacy` |  |  |  |  |  |  |  |  |  |  |  |
| `add_cancha_clima_real_columns` | X | X | X | X | X | X | X | X | X | X | X |
| `add_botin_columns` | X | X | X | X | X | X | X | X | X | X | X |
| `add_cancha_marcador_column` | X | X | X | X | X | X | X | X | X | X | X |
| `add_partido_diferencia_gol_column` | X | X | X | X | X | X | X | X | X | X | X |
| `add_botin_sorteada_column` | X | X | X | X | X | X | X | X | X | X | X |
| `drop_settings_music_columns` | X | X | X | X | X | X | X | X | X | X | X |
| `drop_removed_module_tables` | X | X | X | X | X | X | X | X | X | X | X |
| `add_missing_columns` | X | X | X | X | X | X | X | X | X | X | X |
| `drop_legacy_mes_anio_triggers` | X | X | X | X | X | X | X | X | X | X | X |
| `run_index_migration` | X | X | X | X | X | X | X | X | X | X | X |
| `create_performance_indexes` | X | X | X | X | X | X | X | X | X | X | X |
| `aplicar_esquema_y_migraciones` | X | X | X | X | X | X | X | X | X | X | X |
| `db_init` | X | X | X | X | X | X | X | X | X | X | X |
| `db_close` | X | X | X | X | X | X | X | X | X | X | X |
| `get_user_name` | X | X | X | X |  | X | X | X | X |  | X |
| `set_user_name` |  | X | X |  |  | X | X |  |  |  |  |
| `user_has_password` |  | X |  |  |  |  |  |  |  |  |  |
| `set_user_password` | X | X |  |  |  |  |  | X |  |  |  |
| `verify_user_password` | X | X |  |  |  |  |  | X |  |  |  |
| `clear_user_password` |  | X |  |  |  |  |  |  |  |  |  |
| `get_data_dir` | X | X | X | X | X | X | X | X | X | X | X |
| `obtener_directorio_publico` | X | X | X | X | X | X | X | X | X | X | X |
| `resolver_directorio_config` | X | X | X | X | X | X | X | X | X | X | X |
| `db_test_fijar_export_dir` |  |  |  | X |  |  |  |  |  |  |  |
| `get_export_dir` | X | X | X | X | X | X | X | X | X | X | X |
| `get_import_dir` | X | X | X | X | X | X | X | X | X | X | X |
| `get_images_dir` | X | X | X | X | X | X | X | X | X | X | X |
| `get_backups_dir` | X | X | X | X | X | X | X | X | X | X | X |
| `db_tiene_datos_usuario` | X | X | X | X | X | X | X | X | X | X | X |
| `mismo_dia` |  | X |  |  | X |  | X |  |  |  | X |
| `rotar_historial_backup` |  | X |  | X | X | X | X |  | X |  | X |
| `backup_al_iniciar` | X | X | X | X | X | X | X | X | X | X | X |
| `db_backup_inicio_para_restaurar` |  |  |  |  | X |  |  |  |  |  |  |
| `db_get_image_path_by_id` |  | X | X |  |  | X | X |  |  |  |  |
| `db_resolve_image_absolute_path` |  | X |  |  | X |  |  |  |  |  |  |
| `copiar_bd_con_backup_api` |  | X | X | X | X | X | X | X | X |  | X |
| `copiar_a_ruta` |  | X | X | X | X | X | X |  | X |  | X |
| `renombrar_reemplazando` |  | X | X | X | X | X | X |  | X |  | X |
| `borrar_con_sufijo` |  | X | X | X | X | X | X |  | X |  | X |
| `borrar_auxiliares` |  | X | X | X | X | X | X |  | X |  | X |
| `db_backup_a_archivo` |  | X | X | X | X | X | X |  | X |  | X |
| `verificar_integridad_conexion` |  | X | X | X | X | X | X |  |  |  |  |
| `conexion_tiene_tabla_partido` |  | X | X | X | X | X | X |  |  |  |  |
| `db_restaurar_desde_archivo` |  | X | X | X | X | X | X |  |  |  |  |
| `exportar_base_datos` |  | X | X |  |  | X | X | X |  |  |  |
| `preparar_directorio_backup` |  | X | X |  |  | X | X |  |  |  |  |
| `construir_ruta_backup` |  | X | X |  |  | X | X |  |  |  |  |
| `copiar_base_a_backup` |  | X | X |  |  | X | X |  |  |  |  |
| `backup_base_datos_automatico` |  | X | X |  |  | X | X |  |  |  |  |
| `importar_base_datos` |  | X | X |  |  | X | X |  |  |  |  |

### db_integridad.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `callback_integridad` |  | X | X |  |  | X | X |  |  |  |  |
| `callback_info` |  |  | X |  |  | X | X |  |  |  |  |
| `ejecutar_pragma` |  | X | X |  |  | X | X |  |  |  |  |
| `verificar_integridad_bd` |  | X | X |  |  | X | X |  |  |  |  |
| `verificar_integridad_rapida` |  |  | X |  |  | X | X |  |  |  |  |
| `reconstruir_bd` |  |  | X |  |  | X | X |  |  |  |  |
| `analizar_bd` |  |  | X |  |  | X | X |  |  |  |  |
| `reparar_bd` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_info_bd` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_integridad_bd` |  |  | X |  |  | X | X |  |  |  |  |

### entrenador_ia.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X | X |  | X | X |  |  |  |  |
| `iniciar_pantalla_ia` |  | X | X | X |  | X | X |  |  |  |  |
| `limpiar_buffer_linea` |  | X | X |  |  | X | X |  |  |  |  |
| `leer_confirmacion_sn` |  | X | X |  |  | X | X |  |  |  |  |
| `formatear_fecha_yyyy_mm_dd` |  | X | X | X |  | X | X |  |  |  |  |
| `bind_rango_fechas_yyyy_mm_dd` |  | X | X | X |  | X | X |  |  |  |  |
| `ejecutar_upsert_perfil` |  | X | X |  |  | X | X |  |  |  |  |
| `parsear_fecha_partido` |  | X | X | X |  | X | X |  |  |  |  |
| `dias_desde_fecha` |  | X | X | X |  | X | X |  |  |  |  |
| `agregar_consejo` |  |  | X |  |  | X | X |  |  |  |  |
| `init_ia_tables` | X | X | X | X | X | X | X | X | X | X | X |
| `nivel_a_string` |  |  | X |  |  | X | X |  |  |  |  |
| `categoria_a_string` |  |  | X |  |  | X | X |  |  |  |  |
| `factor_descanso_por_dias` |  | X | X | X |  | X | X |  |  |  |  |
| `acumular_ultimos_partidos` |  | X | X | X |  | X | X |  |  |  |  |
| `contar_derrotas_consecutivas` |  | X | X | X |  | X | X |  |  |  |  |
| `evaluar_estado_jugador` |  | X | X | X |  | X | X |  |  |  |  |
| `generar_consejos` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_consejos_actuales` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_historial_consejos` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_estadisticas_periodo` |  | X | X | X |  | X | X |  |  |  |  |
| `seleccionar_consejo_historial` |  | X | X | X |  | X | X |  |  |  |  |
| `mostrar_tabla_comparacion` |  | X | X | X |  | X | X |  |  |  |  |
| `evaluar_metricas` |  | X | X | X |  | X | X |  |  |  |  |
| `mostrar_evaluacion_seguido` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_evaluacion_ignorado` |  | X |  |  |  |  |  |  |  |  |  |
| `mostrar_conclusion` |  | X | X | X |  | X | X |  |  |  |  |
| `evaluar_decision_pasada` |  | X | X | X |  | X | X |  |  |  |  |
| `configurar_nivel_intervencion` |  | X | X |  |  | X | X |  |  |  |  |
| `guardar_consejo_historial` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_perfil_usuario` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizar_perfil_usuario` |  | X | X |  |  | X | X |  |  |  |  |
| `umbral_riesgo_para_nivel` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_nivel_intervencion` |  | X | X |  |  | X | X |  |  |  |  |
| `guardar_nivel_intervencion` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_ultima_alerta_ia` |  | X |  |  |  |  |  |  |  |  |  |
| `registrar_alerta_ia` |  | X |  |  |  |  |  |  |  |  |  |
| `activar_ia_antes_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `activar_ia_antes_torneo` |  | X |  |  |  |  |  |  |  |  |  |
| `activar_ia_estadisticas` |  | X |  |  |  |  |  |  |  |  |  |
| `menu_entrenador_ia` | X |  | X |  |  | X | X |  |  |  |  |
| `predecir_resultado_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `recomendar_formacion` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_alertas_rendimiento` |  | X | X | X |  | X | X |  |  |  |  |
| `sugerir_descanso` |  | X | X |  |  | X | X |  |  |  |  |
| `analizar_debilidad_goles` |  | X | X |  |  | X | X |  |  |  |  |
| `analizar_debilidad_asistencias` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_count_desde_sql` |  | X | X |  |  | X | X |  |  |  |  |
| `analizar_debilidad_lesiones` |  | X | X |  |  | X | X |  |  |  |  |
| `analizar_debilidad_consistencia` |  | X | X |  |  | X | X |  |  |  |  |
| `analizar_puntos_debiles` |  | X | X |  |  | X | X |  |  |  |  |

### equipamiento_historial.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  |  | X |  |  | X | X |  |  |  |  |
| `item_tipo_texto` |  |  | X |  |  | X | X |  |  |  |  |
| `estado_fisico_texto` |  |  | X |  |  | X | X |  |  |  |  |
| `equipamiento_historial_crear` |  |  | X |  |  | X | X |  |  |  |  |
| `equipamiento_historial_listar` |  |  | X |  |  | X | X |  |  |  |  |
| `leer_equipamiento_actual` |  |  | X |  |  | X | X |  |  |  |  |
| `pedir_datos_equipamiento` |  |  | X |  |  | X | X |  |  |  |  |
| `actualizar_equipamiento_en_db` |  |  | X |  |  | X | X |  |  |  |  |
| `equipamiento_historial_editar` |  |  | X |  |  | X | X |  |  |  |  |
| `equipamiento_historial_eliminar` |  |  | X |  |  | X | X |  |  |  |  |
| `contar_equipamiento` |  |  | X |  |  | X | X |  |  |  |  |
| `sumar_equipamiento` |  |  | X |  |  | X | X |  |  |  |  |
| `equipamiento_historial_estadisticas` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_equipamiento_historial` |  |  | X |  |  | X | X |  |  |  |  |

### equipo.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X | X |  | X | X |  |  |  |  |
| `abrir_imagen_en_sistema` |  | X |  |  |  |  |  |  |  |  |  |
| `construir_ruta_absoluta_imagen_equipo_por_id` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_imagen_para_equipo_id` |  |  | X |  |  | X | X |  |  |  |  |
| `cargar_imagen_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `ver_imagen_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `ejecutar_update_text` |  | X |  |  |  |  |  |  |  |  |  |
| `ejecutar_update_int` |  | X | X | X |  | X |  |  |  |  |  |
| `ejecutar_update_id` |  | X | X |  |  | X | X |  |  |  |  |
| `solicitar_nombre_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `numero_repetido` |  | X |  | X |  |  |  |  |  |  |  |
| `ya_hay_arquero` |  | X |  |  |  |  |  |  |  |  |  |
| `numero_repetido_en_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `ya_hay_arquero_en_equipo` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_progreso_creacion_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `procesar_opcion_gestion_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `update_player_name` |  | X |  |  |  |  |  |  |  |  |  |
| `update_player_number` |  | X |  | X |  |  |  |  |  |  |  |
| `update_player_position` |  | X |  |  |  |  |  |  |  |  |  |
| `update_player_captain_status` |  | X |  | X |  |  |  |  |  |  |  |
| `hay_arquero_posiciones` |  | X |  |  |  |  |  |  |  |  |  |
| `hay_arquero_en_equipo` |  |  |  |  |  | X |  |  |  |  |  |
| `size_t_to_int_checked` |  | X |  |  |  | X |  |  |  |  |  |
| `input_nombre_jugador` |  | X |  |  |  | X |  |  |  |  |  |
| `seleccionar_posicion_con_check` |  | X |  |  |  | X |  |  |  |  |  |
| `cambiar_capitan_equipo` |  | X |  |  |  | X |  |  |  |  |  |
| `assign_team_to_party` |  | X |  |  |  |  |  |  |  |  |  |
| `remove_team_from_party` |  | X | X |  |  | X | X |  |  |  |  |
| `get_equipo_id_to_modify` |  | X | X | X |  | X | X |  |  |  |  |
| `show_available_teams_for_modification` |  | X | X | X |  | X | X |  |  |  |  |
| `equipo_esta_activo` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_estado_equipo` |  | X | X |  |  | X |  |  |  |  |  |
| `handle_modify_team_name` |  | X |  |  |  |  |  |  |  |  |  |
| `handle_modify_team_type` |  | X |  |  |  | X |  |  |  |  |  |
| `handle_modify_team_assignment` |  | X | X |  |  | X | X |  |  |  |  |
| `handle_modify_players` |  | X |  | X |  | X |  |  |  |  |  |
| `handle_modify_player_name` |  | X |  | X |  |  |  |  |  |  |  |
| `handle_modify_player_number` |  | X |  | X |  |  |  |  |  |  |  |
| `handle_modify_player_position` |  | X |  |  |  |  |  |  |  |  |  |
| `get_player_captain_status` |  | X |  | X |  |  |  |  |  |  |  |
| `handle_toggle_player_captain` |  | X |  | X |  |  |  |  |  |  |  |
| `insert_equipo_record` |  | X | X |  |  | X |  |  |  |  |  |
| `insert_jugadores_for_equipo` |  | X | X |  |  | X |  |  |  |  |  |
| `handle_party_assignment` |  | X | X |  |  | X |  |  |  |  |  |
| `mostrar_cancha_animada` |  |  | X |  |  | X | X |  |  |  |  |
| `get_nombre_posicion` | X | X | X | X |  | X | X |  |  |  |  |
| `get_nombre_tipo_futbol` | X | X | X |  |  | X | X |  |  |  |  |
| `input_jugador_data` |  | X | X |  |  | X | X |  |  |  |  |
| `select_posicion` |  | X | X |  |  | X | X |  |  |  |  |
| `select_capitan` |  | X | X |  |  | X |  |  |  |  |  |
| `save_equipo_to_db` |  | X | X |  |  | X |  |  |  |  |  |
| `input_equipo_basico` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_jugadores_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `seleccionar_tipo_futbol` |  | X | X |  |  | X | X |  |  |  |  |
| `get_num_jugadores_por_tipo` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_jugador_existente` |  | X |  | X |  |  |  |  |  |  |  |
| `agregar_nuevo_jugador` |  | X |  |  |  |  |  |  |  |  |  |
| `agregar_jugador_momentaneo` |  |  |  |  |  | X |  |  |  |  |  |
| `eliminar_jugador_existente` |  | X |  |  |  |  |  |  |  |  |  |
| `mostrar_jugadores_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_equipo_fijo` |  | X | X |  |  | X | X |  |  |  |  |
| `accion_crear_un_equipo_momentaneo` |  | X | X |  |  | X | X |  |  |  |  |
| `accion_crear_dos_equipos_momentaneos` |  |  | X |  |  | X | X |  |  |  |  |
| `crear_equipo_momentaneo` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_un_equipo_momentaneo` |  | X | X |  |  | X | X |  |  |  |  |
| `gestionar_equipo_momentaneo` |  | X | X |  |  | X |  |  |  |  |  |
| `seleccionar_jugador_momentaneo_para_modificar` |  |  | X |  |  | X |  |  |  |  |  |
| `actualizar_posicion_jugador_momentaneo` |  |  |  |  |  | X |  |  |  |  |  |
| `procesar_campo_jugador_momentaneo` |  |  | X |  |  | X |  |  |  |  |  |
| `modificar_jugador_momentaneo` |  |  | X |  |  | X |  |  |  |  |  |
| `eliminar_jugador_momentaneo` |  | X | X |  |  | X |  |  |  |  |  |
| `cambiar_capitan_momentaneo` |  |  | X |  |  | X | X |  |  |  |  |
| `crear_dos_equipos_momentaneos` |  |  | X |  |  | X | X |  |  |  |  |
| `gestionar_dos_equipos_momentaneos` |  |  | X |  |  | X | X |  |  |  |  |
| `gestionar_equipo_individual` |  |  | X |  |  | X | X |  |  |  |  |
| `accion_crear_equipo_fijo` |  | X | X |  |  | X | X |  |  |  |  |
| `accion_crear_equipo_momentaneo` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_equipo` |  | X | X | X |  | X | X |  |  |  |  |
| `listar_equipos` |  | X | X | X |  | X | X |  |  |  |  |
| `modificar_equipo` |  | X | X | X |  | X | X |  |  |  |  |
| `eliminar_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `reactivar_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `inicializar_estadisticas_partido` |  |  | X |  |  | X |  |  |  |  |  |
| `imprimir_alineacion_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_informacion_inicial` |  |  | X |  |  | X |  |  |  |  |  |
| `generar_evento_aleatorio` |  |  | X |  |  | X |  |  |  |  |  |
| `manejar_gol_local` |  | X | X |  |  | X |  |  |  |  |  |
| `manejar_gol_visitante` |  | X | X |  |  | X |  |  |  |  |  |
| `manejar_oportunidad_gol` |  |  | X |  |  | X |  |  |  |  |  |
| `manejar_falta` |  |  | X |  |  | X |  |  |  |  |  |
| `manejar_evento_normal` |  |  | X |  |  | X |  |  |  |  |  |
| `procesar_evento` |  |  | X |  |  | X |  |  |  |  |  |
| `simular_minuto_partido` |  |  | X |  |  | X |  |  |  |  |  |
| `mostrar_resultado_final` |  |  | X |  |  | X |  |  |  |  |  |
| `mostrar_estadisticas_jugadores` |  |  | X |  |  | X |  |  |  |  |  |
| `simular_partido` |  |  | X |  |  | X |  |  |  |  |  |
| `menu_equipos` | X | X | X |  |  | X | X |  |  |  |  |

### estadisticas.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `menu_estadisticas` | X |  | X |  |  | X | X |  |  |  |  |
| `menu_estadisticas_generales` | X |  | X |  |  | X | X |  |  |  |  |
| `menu_estadisticas_partidos` | X |  | X |  |  | X | X |  |  |  |  |
| `menu_estadisticas_goles` | X |  | X |  |  | X | X |  |  |  |  |
| `menu_estadisticas_asistencias` | X |  | X |  |  | X | X |  |  |  |  |
| `menu_estadisticas_rendimiento` | X | X | X |  |  | X | X |  |  |  |  |

### estadisticas_anio.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `valor_texto` |  | X | X |  |  | X | X |  |  |  |  |
| `columna_o_sin_dato` |  | X | X |  |  | X | X |  |  |  |  |
| `preparar_o_avisar` |  | X | X |  |  | X | X |  |  |  |  |
| `finalizar_lectura` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_tabla_anios` |  | X | X |  |  | X | X |  |  |  |  |
| `ver_anio` |  | X | X |  |  | X | X |  |  |  |  |
| `fila_comparacion` |  | X | X |  |  | X | X |  |  |  |  |
| `comparar_camisetas_de_anios` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_comparacion` |  | X | X |  |  | X | X |  |  |  |  |
| `comparar_anios` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_estadisticas_por_anio` |  | X | X |  |  | X | X |  |  |  |  |

### estadisticas_canchas.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `cancha_stats_texto` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_abrir` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_resumen_canchas` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_listar` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_fila_mas_usadas` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_ranking_canchas_mas_usadas` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_fila_menos_usadas` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_canchas_menos_usadas` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_fila_rendimiento` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_por_cancha` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_fila_goles_asistencias` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_goles_asistencias_por_cancha` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_imprimir_por_codigo` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_fila_tipo` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_por_tipo_cancha` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_fila_superficie` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_por_superficie` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_fila_techada` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_canchas_techadas_vs_descubiertas` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_fila_localidad` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partidos_por_localidad` |  |  | X |  |  | X | X |  |  |  |  |
| `cancha_stats_fila_franja` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partidos_por_franja_horaria` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_estadisticas_canchas` | X |  | X |  |  | X | X |  |  |  |  |

### estadisticas_generales.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `estadisticas_generales_strnlen_seguro` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_por_dia_semana` |  |  | X | X |  | X | X |  |  |  |  |
| `query` |  |  | X |  |  | X | X |  |  |  |  |
| `query_to_buf` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_query_simple` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_estadisticas_generales` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_total_partidos_jugados` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_promedio_goles_por_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_promedio_asistencias_por_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_promedio_rendimiento_general` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_promedio_por_clima` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_goles_por_clima` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_asistencias_por_clima` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_clima_mejor_rendimiento` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_clima_peor_rendimiento` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_mejor_dia_semana` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_peor_dia_semana` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_goles_promedio_por_dia` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_asistencias_promedio_por_dia` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_promedio_por_dia` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_por_nivel_cansancio` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_goles_cansancio_alto_vs_bajo` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partidos_cansancio_alto` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_caida_rendimiento_cansancio_acumulado` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_por_estado_animo` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_goles_por_estado_animo` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_asistencias_por_estado_animo` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_estado_animo_ideal` |  |  | X |  |  | X | X |  |  |  |  |
| **sin test** `obtener_dia_semana` |  |  |  |  |  |  |  |  |  |  |  |

### estadisticas_lesiones.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `mes_a_nombre` |  |  | X | X |  | X | X |  |  |  |  |
| `calcular_promedio_rendimiento` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_total_lesiones` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_lesiones_por_tipo` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_lesiones_por_camiseta` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_lesiones_por_mes` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_mes_con_mas_lesiones` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_tiempo_promedio_entre_lesiones` |  |  | X | X |  | X | X |  |  |  |  |
| `calcular_rendimiento_promedio_antes` |  |  | X | X |  | X | X |  |  |  |  |
| `calcular_rendimiento_promedio_despues` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_rendimiento_promedio` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_estadisticas_lesiones` |  |  | X | X |  | X | X |  |  |  |  |

### estadisticas_mes.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_consulta` |  |  | X | X |  | X | X |  |  |  |  |
| `procesar_resultados_a_buf` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_estadisticas_por_mes` |  |  | X | X |  | X | X |  |  |  |  |

### estadisticas_meta.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `resultado_a_texto` |  |  | X |  |  | X | X |  |  |  |  |
| `query` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_consistencia_rendimiento` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partidos_con_sql` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partidos_outliers` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_dependencia_contexto` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_impacto_real_cansancio` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_impacto_real_estado_animo` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_eficiencia_goles_vs_rendimiento` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_eficiencia_asistencias_vs_cansancio` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_por_esfuerzo` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_por_dolor_fisico` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_por_arbitraje` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_por_temperatura` |  |  | X |  |  | X | X |  |  |  |  |
| `iniciar_grupos_clima_real` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_grupos_clima_real` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_cobertura_clima_real` |  | X | X |  |  | X | X |  |  |  |  |
| `elegir_mejor_clima_real` |  | X | X |  |  | X | X |  |  |  |  |
| `calcular_rendimiento_clima_real` |  | X | X |  |  | X | X |  |  |  |  |
| `calcular_rendimiento_clima_real_anio` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_promedio_clima_real` |  |  | X |  |  | X | X |  |  |  |  |
| `imprimir_grupos_clima_real` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_rendimiento_por_clima_real` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partidos_exigentes_bien_rendidos` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partidos_faciles_mal_rendidos` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_tendencia_rendimiento_sparkline` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_efectividad_general` |  |  | X |  |  | X | X |  |  |  |  |

### estilo.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `estilo_test_forzar` | X |  |  |  |  |  |  |  |  |  |  |
| `modo_consola` | X | X | X | X |  | X | X | X | X |  | X |
| **sin test** `restaurar_consola` |  |  |  |  |  |  |  |  |  |  |  |
| `estilo_habilitar_ansi` | X | X | X | X |  | X | X | X | X |  | X |
| `estilo_iniciar` |  | X |  |  |  |  |  |  |  |  |  |
| `estilo_fijar_colores` | X | X | X | X | X | X | X | X | X | X | X |
| `estilo_colores_activos` | X | X | X | X | X | X | X | X | X | X | X |
| `estilo_fijar_base` | X | X | X | X | X | X | X | X | X | X | X |
| `estilo_fijar_acento` | X | X | X | X | X | X | X | X | X | X | X |
| `estilo` | X | X | X | X |  | X | X | X | X |  | X |
| `estilo_fin` | X | X | X | X | X | X | X | X | X | X | X |
| `texto_columnas` | X | X | X |  |  | X | X |  |  |  |  |
| **sin test** `terminal_moderna` |  |  |  |  |  |  |  |  |  |  |  |
| `consola_soporta_unicode` | X | X | X | X |  | X | X | X | X |  | X |
| `consola_soporta_emoji` | X | X | X | X |  | X | X | X |  |  |  |
| `estilo_de_resultado` | X | X | X | X |  | X | X |  |  |  |  |
| `estilo_de_puesto` |  |  | X |  |  | X | X |  |  |  |  |
| `estilo_de_avance` |  | X | X | X |  | X | X | X |  |  | X |
| `imprimir_mensaje` | X | X | X | X |  | X | X | X | X | X | X |
| `ui_exito` | X | X | X | X |  | X | X | X |  | X | X |
| `ui_error` | X | X | X | X |  | X | X | X | X |  | X |
| `ui_aviso` | X | X | X | X |  | X | X | X |  |  | X |
| `barra_armar` | X | X | X | X |  | X | X | X |  |  | X |
| `barra_imprimir` |  | X | X | X |  | X | X | X |  |  | X |
| `porcentaje_de` |  | X | X |  |  | X | X | X |  |  |  |
| `progreso_actualizar` | X | X |  |  |  |  |  |  |  |  |  |
| `progreso_fin` | X | X |  |  |  |  |  |  |  |  |  |
| `progreso_paso` |  | X | X |  |  | X | X | X |  |  |  |

### export.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `get_export_path` | X | X | X | X |  | X | X | X |  |  |  |
| `exportar_archivo_si_hay_registros` |  | X | X | X |  | X | X | X |  |  |  |
| `export_write_json_footer` |  | X | X | X |  | X | X | X |  |  |  |
| `export_html_fecha` |  | X | X | X |  | X | X | X |  |  |  |
| `export_html_anio` |  | X | X | X |  | X | X | X |  |  |  |
| `export_write_html_begin` |  | X | X | X |  | X | X | X |  |  |  |
| `export_write_html_footer` |  | X | X |  |  | X | X | X |  |  |  |
| `export_write_html_table_footer` |  | X | X | X |  | X | X | X |  |  |  |
| `export_json_add_lesion_base_fields` |  |  | X | X |  | X | X | X |  |  |  |
| `has_partido_records` |  | X | X |  |  | X | X | X |  |  |  |
| `calcular_todas_estadisticas` |  | X | X |  |  | X | X | X |  |  |  |
| `calcular_estadisticas_generales` |  | X | X |  |  | X | X | X |  |  |  |
| `calcular_estadisticas_ultimos5` |  | X | X |  |  | X | X | X |  |  |  |
| `calcular_rachas` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_finanzas_resumen_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_ranking_canchas_txt` |  | X | X | X |  | X | X | X |  |  |  |
| `exportar_partidos_por_clima_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_por_tipo_estado_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_rachas_historial_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_estado_animo_cansancio_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `mensaje_motivacional` |  | X | X |  |  | X | X | X |  |  |  |
| `write_analisis_csv` |  | X | X |  |  | X | X | X |  |  |  |
| `write_analisis_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `write_analisis_json` |  | X | X |  |  | X | X | X |  |  |  |
| `write_analisis_table` |  | X | X |  |  | X | X | X |  |  |  |
| `write_analisis_html` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_analisis_csv` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_analisis_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_analisis_json` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_analisis_html` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_analisis_all` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_add_text` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_add_nullable_number` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_fecha_hora_iso` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_clima_mobile` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_categoria_mobile` |  |  | X |  |  | X | X | X |  |  |  |
| `mm_tipo_futbol_mobile` |  |  | X |  |  | X | X | X |  |  |  |
| `mm_exportar_filas` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_item_canchas` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_exportar_canchas` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_item_camisetas` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_exportar_camisetas` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_item_equipos` |  |  | X |  |  | X | X | X |  |  |  |
| `mm_exportar_equipos` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_item_botines` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_exportar_botines` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_item_partidos` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_exportar_partidos` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_item_lesiones` |  |  | X |  |  | X | X | X |  |  |  |
| `mm_exportar_lesiones` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_item_financiamiento` |  |  | X |  |  | X | X | X |  |  |  |
| `mm_exportar_financiamiento` |  | X | X |  |  | X | X | X |  |  |  |
| `mm_item_recordatorio` |  | X | X |  |  |  | X |  |  |  |  |
| `mm_exportar_recordatorios` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_para_mifutbolmobile` |  | X | X |  |  | X | X | X |  |  |  |

### export_all.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `exportar_records_rankings_all` |  |  | X |  |  | X | X | X |  |  |  |
| `ejecutar_pasos` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_recordatorios_all` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_goles_all` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_asistencias_all` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_goles_reciente_all` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_asistencias_reciente_all` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_equipos_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_temporadas_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_torneos_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_bienestar_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_carrera_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_colecciones_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_recordatorios_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_calendario_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `terminar_lectura` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_todo_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_todo_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partidos_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_analisis_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_generales_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_por_mes_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_por_anio_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_records_rankings_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_goles_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_asistencias_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_goles_reciente_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_asistencias_reciente_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_todo` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_informe_total_pdf` |  |  | X |  |  | X | X | X |  |  |  |
| `md_exportar_tabla` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_todo_md` |  |  | X | X |  | X | X | X |  |  |  |
| `menu_exportar_partidos` |  |  | X |  |  | X | X | X |  |  |  |
| `menu_exportar_estadisticas_generales` |  |  | X |  |  | X | X | X |  |  |  |
| `menu_exportar` | X |  | X | X |  | X | X | X |  |  |  |

### export_all_mejorado.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `exportar_camisetas_mejoradas` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_mejoradas` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_basicas` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_basicas` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_todo_mejorado` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_todo_mejorado` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_todo_mejorado` |  |  | X |  |  | X | X | X |  |  |  |
| `menu_exportar_mejorado` | X |  | X |  |  | X | X | X |  |  |  |

### export_bienestar.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `hay_datos_bienestar` |  | X | X |  |  | X | X | X |  |  |  |
| `obtener_datos_bienestar` |  | X | X |  |  | X | X | X |  |  |  |
| `write_csv_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_csv_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_txt_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_txt_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_json_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_html_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_html_row` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_bienestar_csv` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_bienestar_txt` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_bienestar_json` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_bienestar_html` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_bienestar_all` |  |  | X |  |  | X | X | X |  |  |  |

### export_calendario.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `comparar_eventos` |  | X | X |  |  | X | X | X |  |  |  |
| `extraer_campo_calendario` |  |  | X |  |  |  | X |  |  |  |  |
| `procesar_item_recordatorio` |  |  | X |  |  |  | X |  |  |  |  |
| `cargar_json_array_calendario` |  | X | X |  |  | X | X | X |  |  |  |
| `cargar_recordatorios` |  | X | X |  |  | X | X | X |  |  |  |
| `cargar_partidos` |  | X | X |  |  | X | X | X |  |  |  |
| `cargar_eventos` |  | X | X |  |  | X | X | X |  |  |  |
| `calendario_escribir_archivo` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_calendario_base` |  | X |  |  |  |  |  |  |  |  |  |
| `write_csv` |  | X | X |  |  | X | X | X |  |  |  |
| `write_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `write_json_content` |  | X | X |  |  | X | X | X |  |  |  |
| `write_html` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_calendario_csv` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_calendario_txt` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_calendario_json` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_calendario_html` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_calendario_all` |  |  | X |  |  | X | X | X |  |  |  |

### export_camisetas.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `obtener_datos_camisetas` |  |  | X | X |  | X | X | X |  |  |  |
| `write_csv_header` |  |  | X | X |  | X | X | X |  |  |  |
| `write_csv_row` |  |  | X | X |  | X | X | X |  |  |  |
| `write_txt_header` |  |  | X | X |  | X | X | X |  |  |  |
| `write_txt_row` |  |  | X | X |  | X | X | X |  |  |  |
| `write_json_row` |  |  | X | X |  | X | X | X |  |  |  |
| `write_html_header` |  |  | X | X |  | X | X | X |  |  |  |
| `write_html_row` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_camisetas_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_html` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_all` |  |  | X | X |  | X | X | X |  |  |  |
| `obtener_datos_camisetas_filtrado` |  |  | X |  |  | X | X |  |  |  |  |
| `exportar_camisetas_filtrado_all` |  |  | X |  |  | X | X |  |  |  |  |

### export_camisetas_mejorado.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `leer_camiseta_mejorada` |  |  | X |  |  | X | X | X |  |  |  |
| `obtener_datos_camisetas_mejorado` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_csv_mejorado` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_txt_mejorado` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_json_mejorado` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_html_mejorado` |  |  | X |  |  | X | X | X |  |  |  |

### export_carrera.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `escribir_fila_identidad_csv` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_identidad_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_objeto_identidad` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_identidad_html` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_hito_csv` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_hito_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_objeto_hito` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_hito_html` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_resumen_csv` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_resumen_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_objeto_resumen` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_resumen_html` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_carrera_csv` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_carrera_txt` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_carrera_json` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_carrera_html` |  | X |  |  |  |  |  |  |  |  |  |
| `escribir_fila_hito_pdf` |  |  | X |  |  | X | X | X |  |  |  |
| `escribir_fila_resumen_pdf` |  |  | X |  |  | X | X | X |  |  |  |
| `escribir_identidad_pdf` |  |  | X |  |  | X | X | X |  |  |  |
| `escribir_seccion_pdf` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_carrera_pdf` |  |  | X |  |  | X | X | X |  |  |  |
| `carrera_csv_section` |  |  | X |  |  | X | X | X |  |  |  |
| `carrera_txt_section` |  |  | X |  |  | X | X | X |  |  |  |
| `carrera_json_section` |  |  | X |  |  | X | X | X |  |  |  |
| `carrera_html_section` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_carrera_all` |  |  | X |  |  | X | X | X |  |  |  |

### export_colecciones.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `escribir_fila_coleccion_csv` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_coleccion_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_objeto_coleccion` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_coleccion_html` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_item_csv` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_item_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_objeto_item` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_item_html` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_inventario_csv` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_inventario_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_objeto_inventario` |  | X | X |  |  | X | X | X |  |  |  |
| `escribir_fila_inventario_html` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_colecciones_csv` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_colecciones_txt` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_colecciones_json` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_colecciones_html` |  | X |  |  |  |  |  |  |  |  |  |
| `colecciones_csv_section` |  |  | X |  |  | X | X | X |  |  |  |
| `colecciones_txt_section` |  |  | X |  |  | X | X | X |  |  |  |
| `colecciones_html_section` |  |  | X |  |  | X | X | X |  |  |  |
| `colecciones_json_section` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_colecciones_all` |  |  | X |  |  | X | X | X |  |  |  |

### export_common.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `open_export_file` |  | X | X | X |  | X | X | X |  |  |  |
| `export_json_item_id_nombre` |  | X | X | X |  | X | X | X |  |  |  |
| `export_generic_rows` |  | X | X | X |  | X | X | X |  |  |  |
| `export_all_formats` |  |  | X | X |  | X | X | X |  |  |  |
| `export_generic_single` |  | X |  |  |  |  |  |  |  |  |  |
| `escribir_seccion_csv` |  | X |  |  |  |  |  |  |  |  |  |
| `escribir_seccion_txt` |  | X |  |  |  |  |  |  |  |  |  |
| `escribir_seccion_json` |  | X |  |  |  |  |  |  |  |  |  |
| `escribir_seccion_html` |  | X |  |  |  |  |  |  |  |  |  |

### export_equipo.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `obtener_datos_equipos` |  | X | X |  |  | X | X | X |  |  |  |
| `tipo_equipo_to_text` |  | X | X |  |  | X | X | X |  |  |  |
| `tipo_futbol_to_text` |  | X | X |  |  | X | X | X |  |  |  |
| `posicion_to_text` |  | X | X |  |  | X | X | X |  |  |  |
| `posiciones_to_text` |  | X | X |  |  | X | X | X |  |  |  |
| `write_csv_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_csv_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_txt_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_txt_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_json_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_html_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_html_row` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_equipos_csv` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_equipos_txt` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_equipos_json` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_equipos_html` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_equipos_all` |  |  | X |  |  | X | X | X |  |  |  |

### export_estadisticas.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `write_stats_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `write_stats_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `write_stats_html` |  | X |  |  |  |  |  |  |  |  |  |
| `write_stats_json` |  |  | X |  |  | X | X | X |  |  |  |
| `write_stats_anio_txt_header` |  |  | X |  |  | X | X | X |  |  |  |
| `write_stats_anio_txt_row` |  |  | X |  |  | X | X | X |  |  |  |
| `write_stats_anio_html_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_stats_anio_html_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_stats_anio_html_footer` |  | X | X |  |  | X | X | X |  |  |  |
| `write_stats_anio_common` |  | X | X |  |  | X | X | X |  |  |  |
| `write_stats_anio_csv` |  |  | X | X |  | X | X | X |  |  |  |
| `write_stats_anio_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `write_stats_anio_html` |  | X |  |  |  |  |  |  |  |  |  |
| `write_stats_anio_json` |  |  | X |  |  | X | X | X |  |  |  |
| `write_stats_md` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_estadisticas_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_html` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_estadisticas_md` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_estadisticas_por_anio_csv` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_estadisticas_por_anio_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_por_anio_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_por_anio_html` |  | X |  |  |  |  |  |  |  |  |  |
| `stats_camiseta_csv_rows` |  |  | X |  |  | X | X | X |  |  |  |
| `stats_camiseta_txt_rows` |  |  | X |  |  | X | X | X |  |  |  |
| `stats_camiseta_html_rows` |  | X | X |  |  | X | X | X |  |  |  |
| `stats_camiseta_json_rows` |  |  | X |  |  | X | X | X |  |  |  |
| `stats_camiseta_md_rows` |  |  | X |  |  | X | X | X |  |  |  |
| `stats_anio_common_from_stmt` |  |  | X |  |  | X | X | X |  |  |  |
| `stats_anio_csv_rows` |  |  | X |  |  | X | X | X |  |  |  |
| `stats_anio_txt_rows` |  |  | X |  |  | X | X | X |  |  |  |
| `stats_anio_html_rows` |  |  | X |  |  | X | X | X |  |  |  |
| `stats_anio_json_rows` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_all` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_por_anio_all` |  |  | X |  |  | X | X | X |  |  |  |

### export_estadisticas_generales.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `get_top_camiseta` |  | X | X | X |  | X | X | X |  |  |  |
| `read_month_stat_row` |  | X | X |  |  | X | X | X |  |  |  |
| `json_write_stat` |  |  | X |  |  | X | X | X |  |  |  |
| `write_stats_csv` |  |  | X | X |  | X | X | X |  |  |  |
| `write_stats_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `write_stats_html` |  | X |  |  |  |  |  |  |  |  |  |
| `write_stats_md` |  | X |  |  |  |  |  |  |  |  |  |
| `json_build_estadisticas` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_generales_csv` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_estadisticas_generales_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_generales_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_generales_html` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_estadisticas_generales_md` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_estadisticas_por_mes_csv` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_estadisticas_por_mes_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_por_mes_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_por_mes_html` |  | X |  |  |  |  |  |  |  |  |  |
| `cache_all_stats` |  | X | X |  |  | X | X | X |  |  |  |
| `write_cached_csv` |  | X | X |  |  | X | X | X |  |  |  |
| `write_cached_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `write_cached_json` |  | X | X |  |  | X | X | X |  |  |  |
| `write_cached_html` |  | X | X |  |  | X | X | X |  |  |  |
| `write_cached_md` |  | X | X |  |  | X | X | X |  |  |  |
| `stats_mes_csv_rows` |  | X | X | X |  | X | X | X |  |  |  |
| `stats_mes_txt_rows` |  | X | X |  |  | X | X | X |  |  |  |
| `stats_mes_json_rows` |  | X | X |  |  | X | X | X |  |  |  |
| `stats_mes_html_rows` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_generales_all` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_estadisticas_por_mes_all` |  | X | X |  |  | X | X | X |  |  |  |

### export_lesiones.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `write_lesiones_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `write_lesiones_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `write_lesiones_html` |  |  | X |  |  | X | X | X |  |  |  |
| `write_lesiones_json` |  |  | X |  |  | X | X | X |  |  |  |
| `write_lesiones_csv_rows` |  |  | X | X |  | X | X | X |  |  |  |
| `write_lesiones_txt_rows` |  |  | X | X |  | X | X | X |  |  |  |
| `write_lesiones_html_rows` |  |  | X | X |  | X | X | X |  |  |  |
| `write_lesiones_json_rows` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_lesiones_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_html` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_all` |  |  | X | X |  | X | X | X |  |  |  |

### export_lesiones_mejorado.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `write_lesiones_csv` |  |  | X | X |  | X | X | X |  |  |  |
| `write_lesiones_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `write_lesiones_html` |  |  | X |  |  | X | X | X |  |  |  |
| `write_lesiones_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_csv_mejorado` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_lesiones_txt_mejorado` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_json_mejorado` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_html_mejorado` |  |  | X |  |  | X | X | X |  |  |  |

### export_ods.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `crc32_init` |  | X | X | X |  | X | X | X |  |  |  |
| `crc32_buf` |  | X | X | X |  | X | X | X |  |  |  |
| `zip_write_local_header` |  | X | X | X |  | X | X | X |  |  |  |
| `zip_write_central_dir` |  | X | X | X |  | X | X | X |  |  |  |
| `zip_write_end` |  | X | X | X |  | X | X | X |  |  |  |
| `dos_time_now` |  | X | X | X |  | X | X | X |  |  |  |
| `dos_date_now` |  | X | X | X |  | X | X | X |  |  |  |
| `preparar_stmt` |  | X | X | X |  | X | X | X |  |  |  |
| `dynbuf_init` |  | X | X | X |  | X | X | X |  |  |  |
| `dynbuf_write` |  | X | X | X |  | X | X | X |  |  |  |
| `dynbuf_printf` |  | X | X | X |  | X | X |  |  |  |  |
| `dynbuf_free` |  | X | X | X |  | X | X | X |  |  |  |
| `escribir_xml` |  | X | X | X |  | X | X | X |  |  |  |
| `dynbuf_texto` |  | X | X | X |  | X | X | X |  |  |  |
| `guardar_zip` |  | X | X | X |  | X | X | X |  |  |  |
| `parte_texto` |  | X | X | X |  | X | X | X |  |  |  |
| `escribir_celda` |  | X | X | X |  | X | X | X |  |  |  |
| `escribir_filas` |  | X | X | X |  | X | X | X |  |  |  |
| `guardar_ods` |  | X | X | X |  | X | X |  |  |  |  |
| `guardar_xlsx` |  | X | X | X |  | X | X | X |  |  |  |
| `exportar_tabla` |  | X | X | X |  | X | X | X |  |  |  |
| `ods_exportar_tabla` |  | X | X | X |  | X | X |  |  |  |  |
| `xlsx_exportar_tabla` |  | X | X | X |  | X | X | X |  |  |  |
| `exportar_partidos_ods_local` |  | X | X | X |  | X | X |  |  |  |  |
| `exportar_equipos_ods_local` |  | X | X |  |  | X | X |  |  |  |  |
| `exportar_canchas_ods_local` |  | X | X |  |  | X | X |  |  |  |  |
| `exportar_camisetas_ods_local` |  | X | X |  |  | X | X |  |  |  |  |
| `exportar_lesiones_ods_local` |  | X | X |  |  | X | X |  |  |  |  |
| `exportar_torneo_ods_local` |  | X | X |  |  | X | X |  |  |  |  |
| `exportar_partidos_ods` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_equipos_ods` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_canchas_ods` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_camisetas_ods` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_lesiones_ods` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_torneo_ods` |  | X |  |  |  |  |  |  |  |  |  |
| `menu_exportar_partidos_ods_fn` |  |  | X | X |  | X | X |  |  |  |  |
| `menu_exportar_equipos_ods_fn` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_exportar_canchas_ods_fn` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_exportar_camisetas_ods_fn` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_exportar_lesiones_ods_fn` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_exportar_torneo_ods_fn` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_exportar_ods` |  |  | X | X |  | X | X |  |  |  |  |
| `exportar_partidos_xlsx_local` |  | X | X | X |  | X | X | X |  |  |  |
| `exportar_equipos_xlsx_local` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_canchas_xlsx_local` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_camisetas_xlsx_local` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_lesiones_xlsx_local` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_torneo_xlsx_local` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_partidos_xlsx` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_equipos_xlsx` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_canchas_xlsx` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_camisetas_xlsx` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_lesiones_xlsx` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_torneo_xlsx` |  | X |  |  |  |  |  |  |  |  |  |
| `menu_exportar_partidos_xlsx_fn` |  |  | X | X |  | X | X | X |  |  |  |
| `menu_exportar_equipos_xlsx_fn` |  |  | X |  |  | X | X | X |  |  |  |
| `menu_exportar_canchas_xlsx_fn` |  |  | X |  |  | X | X | X |  |  |  |
| `menu_exportar_camisetas_xlsx_fn` |  |  | X |  |  | X | X | X |  |  |  |
| `menu_exportar_lesiones_xlsx_fn` |  |  | X |  |  | X | X | X |  |  |  |
| `menu_exportar_torneo_xlsx_fn` |  |  | X |  |  | X | X | X |  |  |  |
| `menu_exportar_xlsx` |  |  | X | X |  | X | X | X |  |  |  |

### export_partidos.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| **sin test** `has_partido_records` |  |  |  |  |  |  |  |  |  |  |  |
| **sin test** `execute_partido_query` |  |  |  |  |  |  |  |  |  |  |  |
| `write_partido_csv` |  |  | X | X |  | X | X | X |  |  |  |
| `write_partido_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `write_partido_json` |  |  | X |  |  | X | X | X |  |  |  |
| `write_partido_html` |  | X | X | X |  | X | X | X |  |  |  |
| `exportar_partidos_csv` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_partidos_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partidos_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partidos_html` |  | X |  | X |  |  |  |  |  |  |  |
| `exportar_partidos_all` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_goles_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_goles_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_goles_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_goles_html` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_asistencias_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_asistencias_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_asistencias_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_mas_asistencias_html` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_goles_reciente_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_goles_reciente_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_goles_reciente_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_goles_reciente_html` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_asistencias_reciente_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_asistencias_reciente_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_asistencias_reciente_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_menos_asistencias_reciente_html` |  |  | X |  |  | X | X | X |  |  |  |

### export_partidos_helpers.h

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `contar_partidos_total` |  | X | X | X |  | X | X | X |  |  |  |
| `obtener_limite_exportacion_partidos` |  | X | X | X |  | X | X | X |  |  |  |
| `check_partido_records` |  | X | X | X |  | X | X | X |  |  |  |
| `prepare_partido_query` |  | X | X | X |  | X | X | X |  |  |  |
| `open_export_file` |  | X | X | X |  | X | X | X |  |  |  |
| `close_export_file` |  | X | X | X |  | X | X | X |  |  |  |
| `export_partidos_generic` |  | X | X | X |  | X | X | X |  |  |  |
| `export_partido_especifico_generic` |  |  | X |  |  | X | X | X |  |  |  |

### export_pdf.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `export_pdf_strncpy_s` |  | X | X | X |  | X | X | X |  |  |  |
| **sin test** `sanitize_to_ascii` |  |  |  |  |  |  |  |  |  |  |  |
| `pdf_add_text_safe` |  | X | X | X |  | X | X | X |  |  |  |
| `pdf_get_text_width_safe` |  | X | X | X |  | X | X | X |  |  |  |
| `new_page` |  | X | X | X |  | X | X | X |  |  |  |
| `ensure_space` |  | X | X | X |  | X | X | X |  |  |  |
| `write_text_line` |  | X | X | X |  | X | X | X |  |  |  |
| `write_blank_line` |  | X | X | X |  | X | X | X |  |  |  |
| `preparar_stmt_pdf` |  | X | X | X |  | X | X |  |  |  |  |
| `ejecutar_consulta_una_fila` |  | X | X | X |  | X | X |  |  |  |  |
| `format_mes_display` |  | X | X | X |  | X | X |  |  |  |  |
| `manejar_fila_resumen_partidos` |  | X | X | X |  | X | X |  |  |  |  |
| `escribir_resumen_partidos` |  | X | X | X |  | X | X |  |  |  |  |
| `manejar_fila_resumen_entrenamiento` |  | X | X | X |  | X | X |  |  |  |  |
| `escribir_resumen_entrenamiento` |  | X | X | X |  | X | X |  |  |  |  |
| `manejar_fila_resumen_alimentacion` |  | X | X | X |  | X | X |  |  |  |  |
| `manejar_fila_resumen_hidratacion` |  | X | X | X |  | X | X |  |  |  |  |
| `escribir_resumen_alimentacion` |  | X | X | X |  | X | X |  |  |  |  |
| `manejar_fila_resumen_mental` |  | X | X | X |  | X | X |  |  |  |  |
| `manejar_fila_resumen_tendencia` |  | X | X | X |  | X | X |  |  |  |  |
| `escribir_resumen_mental` |  | X | X | X |  | X | X |  |  |  |  |
| `skip_spaces` |  | X | X | X |  | X | X | X |  |  |  |
| `read_word` |  | X | X | X |  | X | X | X |  |  |  |
| `flush_line` |  | X | X | X |  | X | X | X |  |  |  |
| `write_long_word` |  |  | X |  |  |  |  |  |  |  |  |
| `try_append_word` |  | X | X | X |  | X | X | X |  |  |  |
| `write_wrapped_text` |  | X | X | X |  | X | X | X |  |  |  |
| `write_section_header` |  |  | X |  |  | X | X | X |  |  |  |
| `add_page_footers` |  |  | X |  |  | X | X | X |  |  |  |
| `draw_cover` |  | X | X | X |  | X | X | X |  |  |  |
| `format_datetime_filename` |  | X | X | X |  | X | X | X |  |  |  |
| `procesar_archivo_txt` |  |  | X |  |  | X | X | X |  |  |  |
| `escribir_pdf` |  | X | X | X |  | X | X | X |  |  |  |
| `init_pdf_export` |  | X | X | X |  | X | X | X |  |  |  |
| `cleanup_pdf_ctx` |  | X | X | X |  | X | X | X |  |  |  |
| `generar_informe_total_pdf` |  |  | X |  |  | X | X | X |  |  |  |
| `generar_informe_personal_mensual_pdf` |  | X | X | X |  | X | X |  |  |  |  |

### export_recordatorios.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `leer_json_recordatorios` |  | X | X | X |  | X | X | X |  |  |  |
| `extraer_datos_reminder` |  | X | X | X |  |  | X |  |  |  |  |
| `cargar_recordatorios` |  | X | X | X |  | X | X | X |  |  |  |
| `exportar_recordatorios_csv` |  | X | X | X |  | X | X | X |  |  |  |
| `exportar_recordatorios_txt` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_recordatorios_json` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_recordatorios_html` |  | X | X |  |  | X | X | X |  |  |  |

### export_records_rankings.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `write_record_json` |  |  | X |  |  | X | X | X |  |  |  |
| `write_combinacion_json` |  |  | X |  |  | X | X | X |  |  |  |
| `write_temporada_json` |  |  | X |  |  | X | X | X |  |  |  |
| `write_record_section_html` |  |  | X |  |  | X | X | X |  |  |  |
| `write_combinacion_section_html` |  |  | X |  |  | X | X | X |  |  |  |
| `write_temporada_section_html` |  |  | X |  |  | X | X | X |  |  |  |
| `execute_records_query` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_record_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_combinacion_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_temporada_csv` |  |  | X | X |  | X | X | X |  |  |  |
| `get_record_data` |  |  | X | X |  | X | X | X |  |  |  |
| `get_combinacion_data` |  |  | X | X |  | X | X | X |  |  |  |
| `get_temporada_data` |  |  | X | X |  | X | X | X |  |  |  |
| `write_record_txt` |  |  | X | X |  | X | X | X |  |  |  |
| `write_combinacion_txt` |  |  | X | X |  | X | X | X |  |  |  |
| `write_temporada_txt` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_record_goles_partido_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_record_asistencias_partido_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_mejor_combinacion_cancha_camiseta_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_peor_combinacion_cancha_camiseta_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_mejor_temporada_csv` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_peor_temporada_csv` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_records_rankings_txt` |  |  | X | X |  | X | X | X |  |  |  |
| `exportar_records_rankings_json` |  |  | X |  |  | X | X | X |  |  |  |
| `exportar_records_rankings_html` |  |  | X |  |  | X | X | X |  |  |  |

### export_temporada.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `obtener_datos_temporadas` |  | X | X | X |  | X | X | X |  |  |  |
| `write_csv_header` |  |  | X | X |  | X | X | X |  |  |  |
| `write_csv_row` |  |  | X | X |  | X | X | X |  |  |  |
| `write_txt_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_txt_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_json_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_html_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_html_row` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_temporadas_csv` |  |  |  | X |  |  |  |  |  |  |  |
| `exportar_temporadas_txt` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_temporadas_json` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_temporadas_html` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_temporadas_all` |  |  | X |  |  | X | X | X |  |  |  |

### export_torneo.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `obtener_datos_torneos` |  | X | X |  |  | X | X | X |  |  |  |
| `write_csv_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_csv_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_txt_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_txt_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_json_row` |  | X | X |  |  | X | X | X |  |  |  |
| `write_html_header` |  | X | X |  |  | X | X | X |  |  |  |
| `write_html_row` |  | X | X |  |  | X | X | X |  |  |  |
| `exportar_torneos_csv` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_torneos_txt` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_torneos_json` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_torneos_html` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_torneos_all` |  |  | X |  |  | X | X | X |  |  |  |

### filtros.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X | X |  | X | X |  |  |  |  |
| `inicializar_filtros` |  | X | X |  |  | X | X |  |  |  |  |
| `editar_filtro_por_opcion` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_configurar_filtros` |  | X | X |  |  | X | X |  |  |  |  |
| `construir_sql_filtros` |  | X | X | X |  | X | X |  |  |  |  |
| `bind_y_ejecutar_filtros` |  | X | X | X |  | X | X |  |  |  |  |
| `aplicar_filtros_partidos` |  | X | X | X |  | X | X |  |  |  |  |
| `buscar_con_filtros` |  | X | X |  |  | X | X |  |  |  |  |
| `buscar_por_estadisticas` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_filtros_avanzados` |  | X | X |  |  | X | X |  |  |  |  |

### financiamiento.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `get_nombre_tipo_transaccion` |  | X | X |  |  | X | X |  |  |  |  |
| `get_nombre_categoria` |  | X | X |  |  | X | X |  |  |  |  |
| `formato_monto` | X | X | X |  |  | X | X |  |  |  |  |
| `preparar_stmt` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_mes_anio_actual` |  | X | X |  |  | X | X |  |  |  |  |
| `ejecutar_update_int` |  | X | X |  |  | X |  |  |  |  |  |
| `ejecutar_update_texto` |  | X | X |  |  | X | X |  |  |  |  |
| `solicitar_texto_no_vacio` |  | X | X |  |  | X |  |  |  |  |  |
| `solicitar_monto_no_negativo` |  | X | X |  |  | X |  |  |  |  |  |
| `mostrar_monto` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_monto_color` |  | X | X |  |  | X | X |  |  |  |  |
| `estilo_de_balance` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_barra_gasto` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_transaccion` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_fecha_actual` |  | X | X |  |  | X | X |  |  |  |  |
| **sin test** `convertir_fecha_ddmmyyyy_a_yyyymmdd` |  |  |  |  |  |  |  |  |  |  |  |
| `seleccionar_tipo_transaccion` |  | X | X |  |  | X | X |  |  |  |  |
| `seleccionar_categoria_transaccion` |  | X | X |  |  | X |  |  |  |  |  |
| `verificar_partido_precio_asignado` |  | X |  |  |  |  |  |  |  |  |  |
| `verificar_partido_transaccion_asociada` |  | X |  |  |  |  |  |  |  |  |  |
| `construir_item_partido` |  | X |  |  |  |  |  |  |  |  |  |
| `completar_item_especifico` |  | X | X |  |  | X |  |  |  |  |  |
| `guardar_transaccion_db` |  | X | X |  |  | X |  |  |  |  |  |
| `truncar_resultado_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `agregar_transaccion` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_presupuestos_mensuales` | X |  | X |  |  | X | X |  |  |  |  |
| `recopilar_datos_presupuesto` |  | X | X |  |  | X | X |  |  |  |  |
| `presupuesto_existe` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_presupuesto` |  | X |  |  |  |  |  |  |  |  |  |
| `insertar_presupuesto` |  | X | X |  |  | X | X |  |  |  |  |
| `configurar_presupuesto_mensual` |  | X | X |  |  | X | X |  |  |  |  |
| `ver_estado_presupuesto` |  | X | X |  |  | X | X |  |  |  |  |
| `verificar_alertas_presupuesto` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_gastos_mes_actual` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_presupuesto_mes_actual` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_alerta_exceso_gasto` |  | X | X |  |  |  | X |  |  |  |  |
| `obtener_estadisticas_generales` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_resumen_general` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_ingresos_por_categoria` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_gastos_por_categoria` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_estadisticas_equipamiento` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_balance_mensual` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_resumen_financiero` |  | X | X |  |  | X | X |  |  |  |  |
| `ver_balance_gastos` |  | X | X |  |  | X | X |  |  |  |  |
| `limpiar_archivos_exportacion` |  |  |  |  |  | X |  |  |  |  |  |
| `abrir_archivo` |  | X | X |  |  | X | X |  |  |  |  |
| **sin test** `cerrar_archivos_anteriores` |  |  |  |  |  |  |  |  |  |  |  |
| `preparar_archivos_exportacion` |  | X | X |  |  | X | X |  |  |  |  |
| `procesar_transaccion_exportacion` |  | X | X |  |  | X | X |  |  |  |  |
| `finalizar_archivos_exportacion` |  | X | X |  |  | X | X |  |  |  |  |
| `exportar_financiamiento` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_financiamiento` | X |  | X |  |  | X | X |  |  |  |  |
| `modificar_fecha_transaccion` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_tipo_transaccion` |  | X | X |  |  | X |  |  |  |  |  |
| `modificar_categoria_transaccion` |  | X |  |  |  | X |  |  |  |  |  |
| `modificar_descripcion_transaccion` |  | X |  |  |  | X |  |  |  |  |  |
| `modificar_monto_transaccion` |  | X | X |  |  | X |  |  |  |  |  |
| `modificar_item_especifico_transaccion` |  |  |  |  |  | X |  |  |  |  |  |
| `obtener_transaccion_por_id` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_transaccion` |  | X | X |  |  | X | X |  |  |  |  |
| `eliminar_transaccion` |  | X | X |  |  | X | X |  |  |  |  |
| `render_transaccion_fila` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_transacciones` |  | X | X |  |  | X | X |  |  |  |  |

### import.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `build_filename` |  | X | X | X |  | X | X | X |  | X | X |
| `read_file_content` |  | X | X | X |  | X | X | X |  |  | X |
| `preparar_stmt` |  | X |  | X |  |  |  | X |  | X | X |
| `cargar_json_array` |  | X | X | X |  | X | X |  |  |  | X |
| `abrir_ruta_texto_importacion` |  | X | X | X |  | X | X |  |  | X | X |
| `abrir_archivo_texto_importacion` |  | X | X | X |  | X | X |  |  | X | X |
| `obtener_mes_anio_desde_fecha` |  | X |  | X |  |  |  |  |  |  | X |
| `procesar_e_insertar_partido` |  | X |  | X |  |  |  |  |  |  | X |
| `insertar_camiseta` |  | X |  | X |  |  |  | X |  | X | X |
| `insertar_lesion` |  |  |  | X |  |  |  |  |  |  | X |
| `importar_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_con_pausa_formato` |  |  | X |  |  | X | X |  |  |  |  |
| `imprimir_barra_importados` |  | X |  | X |  |  |  | X |  |  | X |
| `importar_todo_con_config` |  | X | X |  |  | X | X |  |  |  |  |
| `importar_partidos_desde_ruta_texto` |  | X | X | X |  | X | X |  |  |  | X |
| `importar_partidos_desde_archivo` |  | X | X | X |  | X | X |  |  |  | X |
| `procesar_camiseta_importada` |  | X |  | X |  |  |  |  |  | X | X |
| `parse_camiseta_data` |  | X |  | X |  |  |  |  |  | X | X |
| `csv_sin_comillas` |  | X |  | X |  |  |  |  |  | X | X |
| `csv_restaurar_comas` |  | X |  | X |  |  |  |  |  | X | X |
| `parse_camiseta_line` |  | X |  | X |  |  |  |  |  | X | X |
| `parse_camiseta_txt_line` |  | X |  |  |  |  |  |  |  |  | X |
| `parse_camiseta_csv_line` |  | X |  | X |  |  |  |  |  | X | X |
| `importar_camisetas_desde_archivo` |  | X | X | X |  | X | X |  |  | X | X |
| `procesar_lesion_importada` |  |  |  | X |  |  |  |  |  |  | X |
| `parse_lesion_data` |  |  |  | X |  |  |  |  |  |  | X |
| `copy_trimmed_span` |  |  |  | X |  |  |  |  |  |  | X |
| `parse_id_prefix` |  |  |  | X |  |  |  |  |  |  | X |
| `parse_delimited_field` |  |  |  | X |  |  |  |  |  |  | X |
| `parse_tail_field` |  |  |  | X |  |  |  |  |  |  | X |
| `scan_lesion_txt_fields` |  |  |  |  |  |  |  |  |  |  | X |
| `scan_lesion_csv_fields` |  |  |  | X |  |  |  |  |  |  | X |
| `parse_lesion_line` |  |  |  | X |  |  |  |  |  |  | X |
| `parse_lesion_txt_line` |  |  |  |  |  |  |  |  |  |  | X |
| `parse_lesion_csv_line` |  |  |  | X |  |  |  |  |  |  | X |
| `importar_lesiones_desde_archivo` |  |  | X | X |  | X | X |  |  |  | X |
| `procesar_estadistica_importada` |  | X |  |  |  |  |  |  |  |  | X |
| `parse_estadistica_data` |  | X |  |  |  |  |  |  |  |  | X |
| `parse_estadistica_line` |  | X |  |  |  |  |  |  |  |  | X |
| `parse_estadistica_txt_line` |  | X |  |  |  |  |  |  |  |  | X |
| `parse_estadistica_csv_line` |  | X |  |  |  |  |  |  |  |  | X |
| `importar_estadisticas_desde_archivo` |  | X | X |  |  | X | X |  |  |  | X |
| `parse_camiseta_json` |  | X |  | X |  |  |  | X |  |  | X |
| `import_json_generic` |  | X | X | X |  | X | X | X |  |  | X |
| `importar_camisetas_json` |  | X | X | X |  | X | X | X |  |  | X |
| `obtener_o_crear_cancha_id` |  | X |  | X |  |  |  |  |  |  | X |
| `partido_existe` |  | X |  | X |  |  |  |  |  |  | X |
| `insertar_partido` |  | X |  | X |  |  |  |  |  |  | X |
| `procesar_partido_json_item` |  | X |  | X |  |  |  |  |  |  | X |
| `importar_partidos_json_array` |  | X |  | X |  |  |  |  |  |  | X |
| `importar_partidos_json` |  | X | X |  |  | X | X |  |  |  | X |
| `importar_partidos_desde_ruta` |  | X | X | X |  | X | X |  |  |  |  |
| `archivo_existe` |  | X | X | X |  | X | X |  |  |  |  |
| `ruta_partidos_pendientes` |  | X | X |  |  | X | X |  |  |  |  |
| `ruta_marcador_auto_sync` |  | X | X | X |  | X | X |  |  |  |  |
| `sincronizacion_automatica_activa` |  | X | X | X |  | X | X |  |  |  |  |
| `alternar_sincronizacion_automatica` |  | X | X |  |  | X | X |  |  |  |  |
| `sincronizar_partidos_pendientes` |  | X |  |  |  |  |  |  |  |  |  |
| `importar_lesiones_json` |  | X | X | X |  | X | X |  |  |  | X |
| `importar_estadisticas_json` |  | X | X |  |  | X | X |  |  |  | X |
| `importar_camisetas_json_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_partidos_json_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_lesiones_json_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_estadisticas_json_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_camisetas_txt_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_partidos_txt_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_lesiones_txt_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_estadisticas_txt_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_camisetas_csv_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_partidos_csv_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_lesiones_csv_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_estadisticas_csv_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_todo_csv_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_camisetas_html_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_partidos_html_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_lesiones_html_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_estadisticas_html_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_todo_html_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_todo_txt_con_pausa` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_camisetas_txt` |  | X | X |  |  | X | X |  |  |  | X |
| `convertir_resultado` |  | X |  | X |  |  |  |  |  |  | X |
| `convertir_clima` |  | X |  | X |  |  |  |  |  |  | X |
| `convertir_dia` |  | X |  | X |  |  |  |  |  |  | X |
| `procesar_partido_desde_raw` |  | X |  | X |  |  |  |  |  |  | X |
| `parsear_campo_meta_partido` |  | X |  |  |  |  |  |  |  |  | X |
| `procesar_partido_txt_line` |  | X |  |  |  |  |  |  |  |  | X |
| `importar_partidos_txt` |  | X | X |  |  | X | X |  |  |  | X |
| `importar_lesiones_txt` |  |  | X |  |  | X | X |  |  |  | X |
| `importar_estadisticas_txt` |  | X | X |  |  | X | X |  |  |  | X |
| `importar_camisetas_csv` |  | X | X | X |  | X | X |  |  | X | X |
| `quitar_columna_atajaste` |  | X |  | X |  |  |  |  |  |  | X |
| `procesar_partido_csv_line` |  | X |  | X |  |  |  |  |  |  | X |
| `importar_partidos_csv` |  | X | X | X |  | X | X |  |  |  | X |
| `importar_lesiones_csv` |  |  | X | X |  | X | X |  |  |  | X |
| `importar_estadisticas_csv` |  | X | X |  |  | X | X |  |  |  | X |
| `html_desescapar` |  | X |  | X |  |  |  |  |  |  | X |
| `extraer_siguiente_td_html` |  | X |  | X |  |  |  |  |  |  | X |
| `importar_camisetas_html` |  | X | X | X |  | X | X |  |  |  | X |
| `asignar_celda_partido_html` |  | X |  | X |  |  |  |  |  |  | X |
| `procesar_partido_html_row` |  | X |  | X |  |  |  |  |  |  | X |
| `importar_partidos_html` |  | X | X | X |  | X | X |  |  |  | X |
| `importar_lesiones_html` |  |  | X | X |  | X | X |  |  |  | X |
| `crear_tabla_estadisticas` |  | X | X |  |  | X | X |  |  |  | X |
| `extraer_datos_estadisticas_html` |  | X |  |  |  |  |  |  |  |  | X |
| `obtener_camiseta_id_estadistica` |  | X |  |  |  |  |  |  |  |  | X |
| `estadistica_existe` |  | X |  |  |  |  |  |  |  |  | X |
| `insertar_estadistica` |  | X |  |  |  |  |  |  |  |  | X |
| `importar_estadisticas_html` |  | X | X |  |  | X | X |  |  |  | X |
| `importar_todo_con_pausa` |  | X | X |  |  | X | X |  |  |  |  |
| `submenu_importar_json` |  |  | X |  |  | X | X |  |  |  |  |
| `submenu_importar_txt` |  |  | X |  |  | X | X |  |  |  |  |
| `submenu_importar_csv` |  |  | X |  |  | X | X |  |  |  |  |
| `submenu_importar_html` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_importar_json_con_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_importar_txt_con_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_importar_csv_con_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_importar_html_con_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_todo_json_rapido` |  | X | X |  |  | X | X |  |  |  |  |
| `importar_todo_csv_rapido` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_base_datos_con_backup` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_partidos_pendientes_menu` |  |  | X |  |  | X | X |  |  |  |  |
| `importar_partidos_archivo_menu` |  |  | X | X |  | X | X |  |  |  |  |
| `menu_sincronizar_movil` |  |  | X | X |  | X | X |  |  |  |  |
| `menu_importar` | X | X | X | X |  | X | X |  |  |  |  |
| `import_test_partidos_csv_desde_ruta` |  | X |  |  |  |  |  |  |  |  |  |
| `import_test_partidos_txt_desde_ruta` |  | X |  |  |  |  |  |  |  |  |  |
| `import_test_parse_camiseta` |  | X |  |  |  |  |  |  |  |  | X |

### lang.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `guardar_texto` | X | X | X | X | X | X | X | X | X | X | X |
| `load_file` | X | X | X | X | X | X | X | X | X | X | X |
| `try_load_in_dir` | X | X | X | X | X | X | X | X | X | X | X |
| `try_load` | X | X | X | X | X | X | X | X | X | X | X |
| **sin test** `load_fallback` |  |  |  |  |  |  |  |  |  |  |  |
| `lang_init` | X | X | X | X | X | X | X | X | X | X | X |
| `lang_set` | X | X | X | X | X | X | X | X | X | X | X |
| `lang_get_current` | X |  |  | X |  |  |  |  |  |  |  |
| `tr` | X | X | X | X |  | X | X | X |  |  | X |
| **sin test** `lang_cleanup` |  |  |  |  |  |  |  |  |  |  |  |

### lesion.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X | X |  | X | X |  |  |  |  |
| `estado_por_opcion` |  | X | X | X |  | X | X |  |  |  |  |
| `texto_estado_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `mostrar_estados_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `es_cancelar` |  | X | X | X |  | X | X |  |  |  |  |
| `copiar_columna` |  | X | X | X |  | X | X |  |  |  |  |
| `cargar_ficha_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `mostrar_ficha_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `mostrar_actual_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `preparar_o_informar` |  | X | X | X |  | X | X |  |  |  |  |
| `ejecutar_y_finalizar` |  | X | X | X |  | X | X |  |  |  |  |
| `ejecutar_update_texto` |  | X | X | X |  | X | X |  |  |  |  |
| `ejecutar_update_int` |  | X | X | X |  | X | X |  |  |  |  |
| `solicitar_texto_no_vacio` |  | X | X | X |  | X | X |  |  |  |  |
| `solicitar_estado_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `solicitar_partido_id` |  |  |  | X |  | X |  |  |  |  |  |
| `crear_lesion` |  |  | X |  |  | X | X |  |  |  |  |
| `estilo_de_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `render_lesion_fila` |  | X | X | X |  | X | X |  |  |  |  |
| `listar_lesiones_sin_pausa` |  | X | X | X |  | X | X |  |  |  |  |
| `listar_lesiones` |  |  | X |  |  | X | X |  |  |  |  |
| `solicitar_fecha_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `solicitar_camiseta_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `modificar_tipo_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `modificar_descripcion_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `modificar_fecha_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `modificar_camiseta_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `modificar_estado_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `modificar_partido_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `modificar_todo_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `modificar_lesion` |  | X | X | X |  | X | X |  |  |  |  |
| `eliminar_lesion` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_diferencias_lesiones` |  |  | X | X |  | X | X |  |  |  |  |
| `actualizar_estados_lesiones` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_lesiones` | X |  | X |  |  | X | X |  |  |  |  |

### logros.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `buscar_sql_logro` |  | X | X | X |  | X | X |  |  |  |  |
| `ejecutar_consulta_progreso` |  | X | X | X |  | X | X |  |  |  |  |
| `calcular_estado_logro` |  | X | X | X |  | X | X |  |  |  |  |
| `filtro_permite_estado` |  |  | X | X |  | X | X |  |  |  |  |
| `obtener_progreso_logro` |  | X | X | X |  | X | X |  |  |  |  |
| `obtener_estado_logro` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_nombre_camiseta` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_logro_individual` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_logros_camiseta` |  |  | X | X |  | X | X |  |  |  |  |
| `listar_camisetas_con_partidos` |  |  | X | X |  | X | X |  |  |  |  |
| `seleccionar_camiseta` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_logros_con_filtro` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_todos_logros` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_logros_completados` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_logros_en_progreso` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_logros_no_completados` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_logros` | X |  | X |  |  | X | X |  |  |  |  |
| `logros_get_total` |  | X | X |  |  | X | X |  |  |  |  |
| `logros_get_completados_primera_camiseta` |  | X | X |  |  | X | X |  |  |  |  |

### main.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| **sin test** `main` |  |  |  |  |  |  |  |  |  |  |  |

### media.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  |  | X | X |  | X | X |  |  |  |  |
| `tipo_to_text` |  |  | X |  |  | X | X |  |  |  |  |
| `media_crear` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_media_item` |  |  | X |  |  | X | X |  |  |  |  |
| `media_listar` |  |  | X |  |  | X | X |  |  |  |  |
| `leer_media_actual` |  |  | X | X |  | X | X |  |  |  |  |
| `pedir_datos_media` |  |  | X | X |  | X | X |  |  |  |  |
| `actualizar_media_en_db` |  |  | X | X |  | X | X |  |  |  |  |
| `media_editar` |  |  | X | X |  | X | X |  |  |  |  |
| `media_eliminar` |  |  | X |  |  | X | X |  |  |  |  |
| `media_filtrar_por_tipo` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_media` |  |  | X |  |  | X | X |  |  |  |  |

### menu.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `abrir_menu_equipos` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_camisetas` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_canchas` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_botines` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_partidos` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_lesiones` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_estadisticas` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_logros` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_financiamiento` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_torneos` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_temporadas` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_analisis` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_bienestar` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_settings` |  |  | X | X |  | X | X |  |  |  |  |
| `abrir_menu_carrera` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_colecciones` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_recordatorios` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_calendario` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_records_rankings` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_tiendas` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_media` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_tutorial` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_resumen_compartible` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_ranking_amigos` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_menu_sincronizacion` |  |  | X |  |  | X | X |  |  |  |  |
| `buscar_item` | X | X | X | X |  | X | X | X |  |  | X |
| `menu_get_item_count` | X |  | X |  |  | X | X |  |  |  |  |
| `menu_get_items` | X |  | X |  |  | X | X |  |  |  |  |
| `menu_buscar_item` | X |  |  |  |  |  |  |  |  |  |  |
| `menu_test_set_capture` | X | X |  |  |  |  |  |  |  |  |  |
| `ofrecer_restaurar_backup_inicio` |  | X |  |  |  |  |  |  |  |  |  |
| `initialize_application` |  | X |  |  |  |  |  |  |  |  |  |
| `handle_user_name` |  | X |  |  |  |  |  |  |  |  |  |
| `create_filtered_menu` | X |  |  | X |  |  |  |  |  |  |  |
| `menu_safe_title` |  | X | X | X |  | X | X | X |  |  | X |
| `manejar_captura_test_menu` | X | X | X | X |  | X | X | X |  |  | X |
| `log_menu_opcion_invalida` |  |  | X |  |  | X | X | X |  |  |  |
| `ejecutar_accion_menu` |  | X |  | X |  |  |  |  |  |  | X |
| `imprimir_racha` |  |  |  | X |  |  |  |  |  |  |  |
| `menu_paso` |  | X | X | X |  | X | X | X |  |  | X |
| `log_menu_ingreso` |  | X | X | X |  | X | X | X |  |  | X |
| `ejecutar_menu` | X | X | X | X |  | X | X | X |  |  | X |
| `run_menu` |  |  |  | X |  |  |  |  |  |  |  |

### notificaciones.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  |  | X |  |  | X | X |  |  |  |  |
| `agregar_notificacion` |  |  | X |  |  | X | X |  |  |  |  |
| `crear_notificacion` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_todas` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_no_leidas` |  |  | X |  |  | X | X |  |  |  |  |
| `marcar_leida` |  |  | X |  |  | X | X |  |  |  |  |
| `marcar_todas_leidas` |  |  | X |  |  | X | X |  |  |  |  |
| `eliminar_notificacion` |  |  | X |  |  | X | X |  |  |  |  |
| `alertas_lesiones` |  |  | X |  |  | X | X |  |  |  |  |
| `alertas_financieras` |  |  | X |  |  | X | X |  |  |  |  |
| `torneos_por_vencer` |  |  | X |  |  | X | X |  |  |  |  |
| `notificaciones_estado_cumpleanos` | X |  |  |  |  |  |  |  |  |  |  |
| `cumpleanos_jugadores` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_notificaciones` |  |  | X |  |  | X | X |  |  |  |  |

### openmeteo_client.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `openmeteo_set_silencioso` | X | X |  |  |  |  |  |  |  |  | X |
| `weather_code_mode` | X | X |  |  |  |  |  |  |  |  | X |
| `openmeteo_fecha_es_futura` | X | X | X |  |  | X | X |  |  |  |  |
| `es_fecha_futura` |  | X |  |  |  |  |  |  |  |  |  |
| `son_parametros_validos` | X | X | X |  |  | X | X |  |  |  |  |
| `acumular_array` | X | X |  |  |  |  |  |  |  |  | X |
| `obtener_codigo_weather` | X | X |  |  |  |  |  |  |  |  | X |
| `parsear_resultado_json` | X | X |  |  |  |  |  |  |  |  | X |
| `openmeteo_result_init` | X | X |  |  |  |  |  |  |  |  | X |
| `parse_sun_hora` | X | X |  |  |  |  |  |  |  |  | X |
| `parse_sun_data` | X | X |  |  |  |  |  |  |  |  | X |
| `openmeteo_build_url` | X | X | X |  |  | X | X |  |  |  |  |
| `openmeteo_parse` | X | X |  |  |  |  |  |  |  |  | X |
| `openmeteo_fetch` |  | X |  |  |  |  |  |  |  |  |  |
| `openmeteo_result_free` | X | X |  |  |  |  |  |  |  |  | X |

### partido.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `tipo_partido_to_text` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_hora_desde_fecha_hora` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_mes_desde_fecha` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_limites_tarde_atardecer` |  | X | X |  |  | X | X |  |  |  |  |
| `calcular_dia_desde_fecha_hora` |  | X | X |  |  | X | X |  |  |  |  |
| `solicitar_fecha_hora_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `dia_partido_para_listado` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_marcador_global_si_disponible` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_diferencia_gol` |  | X | X |  |  | X | X |  |  |  |  |
| `wmo_code_to_text` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_temperatura_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_bloque_base_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_bloque_detallado_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_partidos_desde_stmt` |  | X | X |  |  | X | X |  |  |  |  |
| `entidad_esta_activa` |  | X | X |  |  | X | X |  |  |  |  |
| `verificar_prerrequisitos_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_entidades_disponibles` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_canchas_disponibles` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_camisetas_disponibles` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_entidades_con_nueva` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_entidad_inline` |  | X |  |  |  | X |  |  |  |  |  |
| `crear_cancha_inline` |  | X |  |  |  | X |  |  |  |  |  |
| `crear_camiseta_inline` |  | X |  |  |  | X |  |  |  |  |  |
| **sin test** `crear_botin_inline` |  |  |  |  |  |  |  |  |  |  |  |
| `pedir_cancha_o_nueva` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_camiseta_o_nueva` |  | X | X |  |  | X | X |  |  |  |  |
| `contar_botines_activos` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_botin_o_nueva` |  | X | X |  |  | X | X |  |  |  |  |
| `inicializar_datos_partido` |  | X | X |  |  | X | X |  |  |  |  |
| **sin test** `pedir_id_existente` |  |  |  |  |  |  |  |  |  |  |  |
| `pedir_entero_minimo` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_entero_en_rango` |  | X | X |  |  | X | X |  |  |  |  |
| `detalle_tipo_to_text` |  | X | X |  |  | X | X |  |  |  |  |
| `detalle_tipo_cantidad` |  | X | X |  |  | X | X |  |  |  |  |
| `detalle_tipo_imprimir_lista` |  | X | X |  |  | X | X |  |  |  |  |
| `detalle_tipo_mostrar_cargados` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_detalle_evento` |  | X | X |  |  | X | X |  |  |  |  |
| `estado_cancha_to_text` |  | X | X |  |  | X | X |  |  |  |  |
| `dolor_fisico_to_text` |  | X | X |  |  | X | X |  |  |  |  |
| `arbitraje_score_to_text` |  | X | X |  |  | X | X |  |  |  |  |
| `tarjeta_to_text` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_opciones_clima_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_opciones_estado_cancha_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_opciones_tarjeta_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_opciones_dolor_fisico_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_opciones_arbitraje_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_opciones_dia_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `solicitar_texto_no_vacio` |  | X | X |  |  | X |  |  |  |  |  |
| `seleccionar_modalidad_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `solicitar_futbol_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `solicitar_tipo_rival` |  | X | X |  |  | X |  |  |  |  |  |
| `recopilar_notas_y_ratings_formales` |  | X | X |  |  | X |  |  |  |  |  |
| `recopilar_datos_formales` |  | X | X |  |  | X |  |  |  |  |  |
| `recopilar_datos_entrenamiento` |  |  | X |  |  | X |  |  |  |  |  |
| `recopilar_entorno_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `recopilar_eventos_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `recopilar_marcador_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `recopilar_equipamiento_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `recopilar_valoracion_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `recopilar_datos_partido_base` |  | X | X |  |  | X | X |  |  |  |  |
| `recopilar_datos_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `recopilar_datos_partido_formal` |  | X | X |  |  | X | X |  |  |  |  |
| `recopilar_datos_partido_entrenamiento` |  |  | X |  |  | X |  |  |  |  |  |
| `insertar_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_buscar_transaccion` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_transaccion_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_sincronizar_transaccion` |  | X | X |  |  | X | X |  |  |  |  |
| `parsear_solo_fecha` |  | X | X |  |  | X | X |  |  |  | X |
| `parsear_fecha_hora_partido` |  | X | X |  |  | X | X |  |  |  | X |
| `partido_parsear_fecha_hora` |  | X | X |  |  | X | X |  |  |  | X |
| `encolar_clima_partido_creado` |  |  | X |  |  | X | X |  |  |  |  |
| `crear_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `anotar_error_eliminar` |  | X |  |  |  |  |  |  |  |  |  |
| `monto_transaccion_partido` |  | X |  |  |  |  |  |  |  |  |  |
| `eliminar_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `buscar_partidos_generico` |  | X |  |  |  |  |  |  |  |  |  |
| **sin test** `buscar_por_camiseta` |  |  |  |  |  |  |  |  |  |  |  |
| `buscar_por_goles` |  | X |  |  |  |  |  |  |  |  |  |
| `buscar_por_asistencias` |  | X |  |  |  |  |  |  |  |  |  |
| **sin test** `buscar_por_cancha` |  |  |  |  |  |  |  |  |  |  |  |
| `buscar_por_tag` |  | X |  |  |  |  |  |  |  |  |  |
| `buscar_partidos` |  | X |  |  |  |  |  |  |  |  |  |
| `procesar_clima_partido_historico` |  | X |  |  |  |  |  |  |  |  |  |
| `mostrar_ids_partidos_sin_clima` |  | X |  |  |  |  |  |  |  |  |  |
| `obtener_clima_partidos_historicos` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_tabla_existe` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_columna_filtro_valida` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_borrar_dependencias_por` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_borrar_dependencias` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_eliminar_por_id` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_eliminar_con_transaccion` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_error_eliminar` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_contar_gastos_por` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_preguntar_borrar_gastos_por` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_eliminar_todos_por` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_siguiente_id` |  | X | X | X |  | X | X |  |  |  | X |
| `menu_partidos` | X |  | X |  |  | X | X |  |  |  |  |
| `partido_racha_reciente` | X | X |  | X |  |  |  |  |  |  |  |
| `partido_test_crear_transaccion` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_test_pedir_entero_en_rango` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_test_pedir_entero_minimo` |  | X |  |  |  |  |  |  |  |  |  |

### partido_internal.h

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` | X | X | X | X |  | X | X |  |  |  |  |
| `stmt_text_or_default` |  | X | X |  |  | X | X |  |  |  |  |

### partido_listado.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `partido_listado_es_modo_temperatura` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_texto_modo_temperatura` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_listado_get_modo_presencia_goles` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_get_modo_presencia_asistencias` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_set_modo_presencia_goles` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_listado_set_modo_presencia_asistencias` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_listado_texto_presencia_goles` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_texto_presencia_asistencias` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_paginacion_es_valida` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_texto_paginacion` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_listado_init_config_table` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_cargar_paginacion` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_guardar_paginacion` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_limpiar_filtros` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_strnlen_seguro` |  | X |  |  |  | X |  |  |  |  |  |
| `partido_listado_append_clause` |  | X |  |  |  | X |  |  |  |  |  |
| `partido_listado_append_si_activo` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_append_rango_min_max` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_append_por_presencia` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_append_filtros_identidad` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_append_filtros_rendimiento` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_append_filtros_contexto` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_append_filtros_opcionales` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_construir_where_clause` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_bind_int_si` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_bind_tag_si` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_bind_filtros` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_contar_total` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_mostrar_pagina_actual` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_texto_tipo` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_contar_filtros_activos` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_menu_paginacion` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_texto_orden` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_menu_orden` |  |  | X |  |  | X | X |  |  |  |  |
| `partido_listado_pedir_opcional_0_todos` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_pedir_opcional_menos1_todos` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_configurar_rango` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_mostrar_opciones_cancha` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_mostrar_opciones_camiseta` |  |  | X |  |  | X | X |  |  |  |  |
| `partido_listado_mostrar_opciones_tipo_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_mostrar_opciones_clima` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_listado_mostrar_opciones_franja` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_listado_mostrar_ayuda_rango` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_mostrar_ayuda_tag` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_mostrar_ayuda_favoritos` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_listado_imprimir_resumen_rango` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_imprimir_resumen_filtros` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_aplicar_opcion_filtro_identidad` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_aplicar_opcion_filtro_rango` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_aplicar_opcion_filtro_extra` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_aplicar_opcion_filtro` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_menu_filtros` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_ir_pagina_anterior` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_ir_pagina_siguiente` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_ir_a_pagina` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_cambiar_paginacion` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_cambiar_orden` |  |  | X |  |  | X | X |  |  |  |  |
| `partido_listado_abrir_filtros` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_buscar_por_id` |  | X |  |  |  | X |  |  |  |  |  |
| `partido_listado_manejar_opcion` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listado_calcular_total_paginas` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_normalizar_pagina_actual` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_imprimir_estado` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_mostrar_resultados` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_imprimir_menu` |  | X | X | X |  | X | X |  |  |  |  |
| `partido_listado_navegacion_deshabilitada` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_partidos` |  | X | X | X |  | X | X |  |  |  |  |

### partido_modificar.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `partido_diferencia_con_signo` |  | X | X |  |  | X | X |  |  |  |  |
| `ejecutar_update_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `preparar_update_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_int_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `leer_int_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_reencolar_clima` |  | X | X |  |  | X | X |  |  |  |  |
| `reencolar_clima_partido_modificado` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_entero_cancelable` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_valor_actual_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `guardar_campo_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_campo_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_campo_texto_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_cancha_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `guardar_fecha_hora_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_fecha_hora_y_dia` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_fecha_hora_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `limpiar_detalle_evento_partido` |  | X |  |  |  |  |  |  |  |  |  |
| `modificar_cantidad_evento_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_goles_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_asistencias_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `guardar_resultado_partido` |  | X |  |  |  |  |  |  |  |  |  |
| `modificar_resultado_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_diferencia_gol_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_camiseta_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_botin_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_clima_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_dia_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_comentario_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_precio_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_rendimiento_general_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_cansancio_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_estado_animo_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_minutos_jugados_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_intensidad_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_dolor_fisico_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_rating_tecnico_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_rating_fisico_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_rating_mental_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_tipo_partido_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_rival_nombre_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_tipo_rival_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_posicion_jugada_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_estado_cancha_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_condicion_cancha_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_marcador_global_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_formato_partido_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_tarjeta_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_goles_en_contra_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_temperatura_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_arbitraje_score_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_arbitraje_texto_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_eventos_clave_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_detalle_evento_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_goles_detalle_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_asistencias_detalle_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_lo_mejor_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_que_mejorar_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_tags_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_modificar_rendimiento_y_estado_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_modificar_detalle_ampliado_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_detalle_partido_actual` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_detalle_evento` |  | X | X |  |  | X | X |  |  |  |  |
| `pedir_camiseta_y_botin` |  | X |  |  |  | X |  |  |  |  |  |
| `recopilar_datos_completos_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `cambia_cancha_o_fecha_partido` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizar_partido_completo` |  | X |  |  |  |  |  |  |  |  |  |
| `modificar_atajaste_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_todo_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_ficha_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_test_actualizar_int` |  | X |  |  |  |  |  |  |  |  |  |
| `partido_test_guardar_resultado` |  | X |  |  |  |  |  |  |  |  |  |

### partido_simulador.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `secure_rand` |  |  | X |  |  | X | X |  |  |  |  |
| `manejar_gol` |  |  | X |  |  | X | X |  |  |  |  |
| `verificar_equipos_disponibles` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_equipos_disponibles` |  |  | X |  |  | X | X |  |  |  |  |
| `seleccionar_equipos` |  |  | X |  |  | X | X |  |  |  |  |
| `cargar_equipos` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_inicio_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_alineacion` |  |  | X |  |  | X | X |  |  |  |  |
| `simular_partido_logica` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_resultados` |  |  | X |  |  | X | X |  |  |  |  |
| `cargar_equipo_desde_bd` |  |  | X |  |  | X | X |  |  |  |  |
| `cargar_jugadores_equipo` |  |  | X |  |  | X | X |  |  |  |  |
| `simular_partido_guardados` |  |  | X |  |  | X | X |  |  |  |  |

### partido_tags.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `tactica_strlen_secure` |  | X | X |  |  | X | X |  |  |  |  |
| `tactica_trim_newline` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_imprimir_lista_id_cancha_fecha` |  | X | X |  |  | X | X |  |  |  |  |
| `tactica_mostrar_partidos_disponibles` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_init_meta_tables` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_obtener_favorito` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_marcar_favorito` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_agregar_tag` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_quitar_tag` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_listar_tags_print` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_prompt_tag_input` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_ui_agregar_tag` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_ui_quitar_tag` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_manage_tags_for_id` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_list_tags_ui` |  | X | X |  |  | X |  |  |  |  |  |
| `partido_mostrar_favoritos` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_submenu_leer_opcion` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_pedir_id_listado` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_marcar_favorito_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `partido_mostrar_partidos_con_tag` |  | X | X |  |  | X |  |  |  |  |  |
| `menu_gestion_tags_partido` |  | X | X |  |  | X | X |  |  |  |  |

### partido_ultimo.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `dias_del_mes_anio` |  |  | X |  |  | X | X |  |  |  |  |
| `calcular_tiempo_transcurrido` |  |  | X |  |  | X | X |  |  |  |  |
| `formatear_tiempo_transcurrido` |  |  | X |  |  | X | X |  |  |  |  |
| **sin test** `mostrar_tiempo_desde_partido` |  |  |  |  |  |  |  |  |  |  |  |
| `mostrar_detalle_partido_reciente` |  |  | X |  |  | X | X |  |  |  |  |
| `ultimo_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `ultima_victoria` |  |  | X |  |  | X | X |  |  |  |  |
| `ultima_derrota` |  |  | X |  |  | X | X |  |  |  |  |
| `ultimo_empate` |  |  | X |  |  | X | X |  |  |  |  |
| `ultimo_gol` |  |  | X |  |  | X | X |  |  |  |  |
| `ultima_asistencia` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_ultimo` | X |  | X |  |  | X | X |  |  |  |  |
| **sin test** `mostrar_ultimo_partido` |  |  |  |  |  |  |  |  |  |  |  |

### pbkdf2_sha256.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `rotr` | X | X |  | X |  |  |  | X |  |  |  |
| `sha256_comprimir` | X | X |  | X |  |  |  | X |  |  |  |
| `sha256_iniciar` | X | X |  | X |  |  |  | X |  |  |  |
| `sha256_agregar` | X | X |  | X |  |  |  | X |  |  |  |
| `sha256_terminar` | X | X |  | X |  |  |  | X |  |  |  |
| `sha256` | X | X |  |  |  |  |  |  |  |  |  |
| `hmac_preparar` | X | X |  | X |  |  |  | X |  |  |  |
| `hmac_calcular` | X | X |  | X |  |  |  | X |  |  |  |
| `pbkdf2_hmac_sha256` | X | X |  | X |  |  |  | X |  |  |  |

### posiciones.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `mostrar_tabla_posiciones_global` |  |  | X |  |  | X | X |  |  |  |  |

### progresion.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  |  | X |  |  | X | X |  |  |  |  |
| `crear_plan_entrenamiento` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_planes_entrenamiento` |  |  | X |  |  | X | X |  |  |  |  |
| `eliminar_plan_entrenamiento` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_entrenamiento_plan` |  |  | X |  |  | X | X |  |  |  |  |
| `registrar_progresion` |  |  | X |  |  | X | X |  |  |  |  |
| `ver_progresion_jugador` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_progresiones` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_progresion_jugador` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_progresion` |  |  | X |  |  | X | X |  |  |  |  |

### random_utils.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `secure_random_bytes` | X | X | X | X |  | X | X | X |  |  |  |
| `secure_rand_range` |  | X | X |  |  | X | X |  |  |  |  |

### ranking_amigos.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `cargar_stats_local` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_amigos_simple` |  |  | X |  |  | X | X |  |  |  |  |
| `agregar_amigo` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_amigos` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_amigo_string` |  |  | X |  |  | X |  |  |  |  |  |
| `amigo_reportar_modificado` |  |  | X |  |  | X | X |  |  |  |  |
| **sin test** `amigo_error_modificacion` |  |  |  |  |  |  |  |  |  |  |  |
| **sin test** `amigo_actualizar_notas` |  |  |  |  |  |  |  |  |  |  |  |
| `amigo_leer_campo_numerico` |  |  | X |  |  | X | X |  |  |  |  |
| `amigo_actualizar_numerico` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_amigo_numerico` |  |  | X |  |  | X | X |  |  |  |  |
| `amigo_seleccionar` |  |  | X |  |  | X | X |  |  |  |  |
| `amigo_consultar` |  |  | X |  |  | X | X |  |  |  |  |
| `modificar_amigo` |  |  | X |  |  | X | X |  |  |  |  |
| `eliminar_amigo` |  |  | X |  |  | X | X |  |  |  |  |
| `cargar_amigos` |  |  | X |  |  | X | X |  |  |  |  |
| `comparar_ranking_por_goles` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_ranking` |  |  | X |  |  | X | X |  |  |  |  |
| `comparar_con_amigo` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_ranking_amigos` |  |  | X |  |  | X | X |  |  |  |  |

### recordatorios.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `recordatorios_ruta` |  | X | X | X |  | X | X | X |  |  | X |
| `periodicidad_str` |  | X | X |  |  | X | X |  |  |  |  |
| `open_file_portable` |  | X | X | X |  | X | X |  |  |  | X |
| `safe_strlen_s` |  | X | X | X |  | X | X |  |  |  |  |
| `read_text_file` |  | X | X | X |  | X | X |  |  |  | X |
| `reminder_from_json` |  | X | X | X |  | X | X |  |  |  | X |
| `parse_reminders_array` |  | X | X | X |  | X | X |  |  |  | X |
| `load_reminders_from_path` |  | X | X | X |  | X | X |  |  |  | X |
| `load_reminders` |  | X | X | X |  | X | X |  |  |  | X |
| `write_reminders_to_file` |  | X | X | X |  | X | X |  |  |  |  |
| `save_reminders` |  | X | X | X |  | X | X |  |  |  |  |
| `load_reminders_from_file` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_siguiente_id_local` |  | X | X | X |  | X | X |  |  |  | X |
| `listar_recordatorios` |  | X | X |  |  | X | X |  |  |  |  |
| `elegir_tematica` |  | X | X |  |  | X | X |  |  |  | X |
| `elegir_periodicidad` |  | X | X |  |  | X | X |  |  |  |  |
| `agregar_recordatorio` |  | X | X |  |  | X | X |  |  |  | X |
| `find_index_by_id` |  | X | X |  |  | X | X |  |  |  |  |
| `editar_fecha_recordatorio` |  | X | X |  |  | X |  |  |  |  |  |
| `editar_nota_recordatorio` |  | X |  |  |  |  |  |  |  |  |  |
| `editar_tematica_recordatorio` |  | X |  |  |  |  |  |  |  |  |  |
| `editar_recordatorio` |  | X | X |  |  | X | X |  |  |  |  |
| `eliminar_recordatorio` |  | X | X |  |  | X | X |  |  |  |  |
| `filtrar_por_tematica` |  | X | X |  |  | X | X |  |  |  |  |
| `export_recordatorios` |  | X | X |  |  | X | X |  |  |  |  |
| `merge_and_save_reminders` |  | X |  |  |  |  |  |  |  |  |  |
| `import_recordatorios` |  | X | X |  |  | X | X |  |  |  |  |
| `fecha_coincide_con_hoy` |  | X | X | X |  | X | X |  |  |  |  |
| `fecha_previo_o_hoy` |  | X | X | X |  | X | X |  |  |  |  |
| `agregar_dias_a_fecha` |  | X |  | X |  |  |  |  |  |  |  |
| `agregar_meses_a_fecha` |  | X |  |  |  |  |  |  |  |  |  |
| `fecha_str_vacia_o_nula` |  | X | X | X |  | X | X |  |  |  |  |
| `fecha_pasada_o_hoy` |  | X | X | X |  | X | X |  |  |  |  |
| `periodicidad_a_dias` |  | X |  | X |  |  |  |  |  |  |  |
| `fecha_str_es_hoy` |  | X | X | X |  | X | X |  |  |  |  |
| `reminder_expirado` |  | X | X | X |  | X | X |  |  |  |  |
| `repeticion_de_hoy` |  | X |  | X |  |  |  |  |  |  |  |
| `crear_dup_reminder` |  | X |  | X |  |  |  |  |  |  |  |
| `reminder_needs_recurrence` |  | X | X | X |  | X | X |  |  |  |  |
| `expand_array_if_full` |  | X |  | X |  |  |  |  |  |  |  |
| `verificar_recordatorios_recurrentes` |  | X | X | X |  | X | X |  |  |  |  |
| `parse_storage_datetime_to_tm` |  | X | X | X |  | X | X |  |  |  |  |
| `parse_datetime_ts` |  | X | X |  |  | X | X |  |  |  |  |
| `agenda_item_cmp` |  | X | X |  |  | X | X |  |  |  |  |
| `append_agenda_item` |  | X | X |  |  | X | X |  |  |  |  |
| `add_reminders_to_items` |  | X | X |  |  | X | X |  |  |  |  |
| `add_partidos_to_items` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_agenda` |  | X | X |  |  | X | X |  |  |  |  |
| `accion_listar_recordatorios` |  | X | X |  |  | X | X |  |  |  |  |
| `accion_agregar_recordatorio` |  | X | X |  |  | X | X |  |  |  | X |
| `accion_editar_recordatorio` |  | X | X |  |  | X | X |  |  |  |  |
| `accion_eliminar_recordatorio` |  | X | X |  |  | X | X |  |  |  |  |
| `accion_filtrar_recordatorios` |  | X | X |  |  | X | X |  |  |  |  |
| `accion_exportar_recordatorios` |  | X | X |  |  | X | X |  |  |  |  |
| `accion_importar_recordatorios` |  | X | X |  |  | X | X |  |  |  |  |
| `accion_mostrar_agenda` |  | X | X |  |  | X | X |  |  |  |  |
| `accion_verificar_recurrentes` |  | X | X | X |  | X | X |  |  |  |  |
| `menu_recordatorios` |  | X | X | X |  | X | X |  |  |  | X |

### records_rankings.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_combinacion` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_temporada` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_record_goles_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_record_asistencias_partido` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_mejor_combinacion_cancha_camiseta` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_peor_combinacion_cancha_camiseta` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_mejor_temporada` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_peor_temporada` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_partido_mejor_rendimiento_general` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partido_peor_rendimiento_general` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partido_rendimiento` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partido_mejor_combinacion_goles_asistencias` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_lista_partidos` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partidos_sin_goles` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partidos_sin_asistencias` |  |  | X |  |  | X | X |  |  |  |  |
| `calcular_mejor_racha` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_racha_info` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_racha` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_mejor_racha_goleadora` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_peor_racha` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partidos_consecutivos_anotando` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_top5_mejores_partidos` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_ranking_camisetas` |  |  | X |  |  | X | X |  |  |  |  |
| `construir_menu_records` | X |  | X |  |  | X | X |  |  |  |  |
| `menu_records_rankings` | X |  | X |  |  | X | X |  |  |  |  |

### reportes.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  |  | X |  |  | X | X |  |  |  |  |
| `registrar_reporte` |  |  | X |  |  | X | X |  |  |  |  |
| `configurar_reporte_automatico` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_reportes_config` |  |  | X |  |  | X | X |  |  |  |  |
| `toggle_reporte` |  |  | X |  |  | X | X |  |  |  |  |
| `habilitar_reporte` |  |  | X |  |  | X | X |  |  |  |  |
| `deshabilitar_reporte` |  |  | X |  |  | X | X |  |  |  |  |
| `generar_reporte_general_html` |  |  | X |  |  | X | X |  |  |  |  |
| `generar_reporte_rendimiento_txt` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_reportes_generados` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_config_reportes` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_generar_reportes` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_reportes` |  |  | X |  |  | X | X |  |  |  |  |

### resumen_compartible.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X | X |  | X | X |  |  |  |  |
| `obtener_nombre_jugador` |  | X | X |  |  | X | X |  |  |  |  |
| `contar_total_partidos` |  |  | X |  |  | X | X |  |  |  |  |
| `contar_total_goles` |  |  | X |  |  | X | X |  |  |  |  |
| `contar_total_asistencias` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_detalle_racha` |  |  | X |  |  | X | X |  |  |  |  |
| `obtener_camiseta_favorita` |  |  | X |  |  | X | X |  |  |  |  |
| `obtener_cancha_favorita` |  |  | X |  |  | X | X |  |  |  |  |
| `obtener_mejor_posicion` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_clima_favorito` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_torneo_favorito` |  | X | X |  |  | X | X |  |  |  |  |
| `contar_lesiones` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_resumen_compartible` | X |  | X |  |  | X | X |  |  |  |  |
| `resumen_parsear_fecha` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_dia_semana` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_tipo_racha` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pct` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_leer_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_sumar_anio` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_ventana_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_ventana_int` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_actualizar_rachas` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_actualizar_records` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_sumar_ataque` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_sumar_resultado` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_sumar_contexto` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_recorrer_partidos` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_cargar_top` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_cargar_rankings` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_cargar_clima_real` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_general_calcular` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_general_calcular_anio` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_describir_racha` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_texto_resultado` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_letra_resultado` |  | X | X |  |  | X | X |  |  |  |  |
| `rnum` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_hay_torneo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_max_conteo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_escribir_css_comun` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_clase_chip` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_campo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_marcador_y_forma` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_hero` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_svg_segmento` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_resultados` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_cifra` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_ataque` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_spark_svg` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_tendencia` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_fila_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_racha_fila` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_records` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_actualidad` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_cant_anios` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_anios` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_ranking` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_rankings` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_barra` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_conteos` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_nombre_dia` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_nombre_franja` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_cuando` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_como_llegas` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_clima` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_html_perfil` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_general_escribir_html` |  | X | X |  |  | X | X |  |  |  |  |
| `md_celda` |  | X | X |  |  | X | X |  |  |  |  |
| `md_fila_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `md_ranking` |  | X | X |  |  | X | X |  |  |  |  |
| `md_conteos` |  | X | X |  |  | X | X |  |  |  |  |
| `md_resultados_y_ataque` |  | X | X |  |  | X | X |  |  |  |  |
| `md_forma` |  | X | X |  |  | X | X |  |  |  |  |
| `md_records` |  | X | X |  |  | X | X |  |  |  |  |
| `md_anios` |  | X | X |  |  | X | X |  |  |  |  |
| `md_contexto` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_general_escribir_markdown` |  | X | X |  |  | X | X |  |  |  |  |
| `generar_resumen_formato` |  |  | X |  |  | X | X |  |  |  |  |
| `generar_resumen_html` |  |  | X |  |  | X | X |  |  |  |  |
| `generar_resumen_markdown` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_partido_destacado` |  |  | X |  |  | X | X |  |  |  |  |
| `generar_resumen_estadisticas` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_mejor_temporada_fallback` |  |  | X | X |  | X |  |  |  |  |  |
| `mostrar_mejor_temporada_victorias` |  |  | X | X |  | X | X |  |  |  |  |
| `generar_resumen_mejor_temporada` |  |  | X | X |  | X | X |  |  |  |  |
| `resumen_anio_digitos` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_desde_fecha` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_anio_actual` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_mes_nombre` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_contar` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_nombre_por_id` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_indice_grupo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_top_grupo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_copiar_texto` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_append` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_tipo_partido_texto` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_tarjeta_texto` |  |  | X |  |  | X | X |  |  |  |  |
| `resumen_anio_estado_cancha_texto` |  |  | X |  |  | X | X |  |  |  |  |
| `resumen_anio_dolor_texto` |  |  | X |  |  | X | X |  |  |  |  |
| **sin test** `resumen_anio_arbitraje_texto` |  |  |  |  |  |  |  |  |  |  |  |
| `resumen_anio_cargar_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_texto_rendimiento` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_texto_marcador` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_texto_clima` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_texto_fisico` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_texto_contexto` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_texto_arbitraje` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_contar_resultado` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_acumular_grupo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_resolver_grupo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_procesar_fila` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_leer_partidos` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_es_activa` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_leer_lesiones` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_elegir_mejor_mes` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_elegir_mes_goleador` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_totales` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_cargar_anterior` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_calcular` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_mes_corto` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_texto_cancha` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_texto_aporte` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_recorrer_detalle` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_comparaciones` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_signo_delta` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_abs` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_txt_largo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_txt_celda` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_txt_celda_der` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_txt_repetir` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_txt_seccion` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_txt_fila` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_txt_fila_int` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_txt_barra` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_cabecera` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_resultados` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_ataque` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_comparacion` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_forma` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_records` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_meses` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_promedio` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_como_llegas` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_ranking` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_rankings` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_conteos` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_cuando` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_clima` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_txt_detalle` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_escribir_txt` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_hero` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_comparacion` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_tendencia` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_meses_lista` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_meses_columnas` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_meses` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_grupo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_mitades` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_equipamiento` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_detalle` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_html_mejor` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_escribir_html` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_texto` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_ancho_texto` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_texto_der` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_texto_centro` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_recortar` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_rect` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_linea` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_pie` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_nueva_pagina` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_reservar` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_titulo` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_fila` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_filas` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_cifras` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_medidor` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_color_chip` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_hero` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_resultados` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_ataque` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_flecha` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_comparacion` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_tendencia` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_partido_corto` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_records` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_meses` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_ranking` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_rankings` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_barra` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_como_llegas` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_conteos` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_cuando` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_contexto` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_detalle` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_pdf_mejor` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_escribir_pdf` |  | X | X |  |  | X | X |  |  |  |  |
| `resumen_anio_generar_txt` |  |  | X |  |  | X | X |  |  |  |  |
| `resumen_anio_generar_html` |  |  | X |  |  | X | X |  |  |  |  |
| `resumen_anio_generar_pdf` |  |  | X |  |  | X | X |  |  |  |  |
| `resumen_anio_mostrar_resumen` |  |  | X |  |  | X | X |  |  |  |  |
| `resumen_anio_pedir_anio` |  | X | X |  |  | X | X |  |  |  |  |
| `generar_resumen_anio_formato` |  |  | X |  |  | X | X |  |  |  |  |
| `generar_resumen_anio_txt` |  |  | X |  |  | X | X |  |  |  |  |
| `generar_resumen_anio_html` |  |  | X |  |  | X | X |  |  |  |  |
| `generar_resumen_anio_pdf` |  |  | X |  |  | X | X |  |  |  |  |
| `generar_resumen_anio_todos` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_resumen_anio` |  |  | X |  |  | X | X |  |  |  |  |

### settings.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `set_theme_int` |  | X | X |  |  | X | X |  |  |  |  |
| `set_language_int` |  | X | X |  |  | X | X |  |  |  |  |
| `set_mode_int` |  |  | X |  |  | X | X |  |  |  |  |
| `set_text_size_int` |  |  | X |  |  | X | X |  |  |  |  |
| `aplicar_config_y_pausar` |  | X | X |  |  | X | X |  |  |  |  |
| `aplicar_tema_texto_y_pausar` |  |  | X |  |  | X | X |  |  |  |  |
| `theme_set_light` |  |  | X |  |  | X | X |  |  |  |  |
| `theme_set_dark` |  | X | X |  |  | X | X |  |  |  |  |
| `theme_set_blue` |  |  | X |  |  | X | X |  |  |  |  |
| `theme_set_green` |  |  | X |  |  | X | X |  |  |  |  |
| `theme_set_red` |  |  | X |  |  | X | X |  |  |  |  |
| `theme_set_purple` |  |  | X |  |  | X | X |  |  |  |  |
| `theme_set_classic` |  |  | X |  |  | X | X |  |  |  |  |
| `theme_set_high_contrast` |  |  | X |  |  | X | X |  |  |  |  |
| `lang_set_spanish` |  |  | X |  |  | X | X |  |  |  |  |
| `lang_set_english` |  | X | X |  |  | X | X |  |  |  |  |
| `text_size_small` |  |  | X |  |  | X | X |  |  |  |  |
| `text_size_medium` |  |  | X |  |  | X | X |  |  |  |  |
| `text_size_large` |  |  | X |  |  | X | X |  |  |  |  |
| `accessibility_high_contrast` |  |  | X |  |  | X | X |  |  |  |  |
| `accessibility_normal_theme_text` |  |  | X |  |  | X | X |  |  |  |  |
| `mode_set_simple` |  |  | X |  |  | X | X |  |  |  |  |
| `mode_set_advanced` |  |  | X |  |  | X | X |  |  |  |  |
| `mode_set_custom` |  |  | X | X |  | X | X |  |  |  |  |
| `abrir_busqueda_global_desde_settings` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_backup_desde_settings` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_integridad_desde_settings` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_notificaciones_desde_settings` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_export_ods_desde_settings` |  |  | X |  |  | X | X |  |  |  |  |
| `abrir_undo_desde_settings` |  |  | X |  |  | X | X |  |  |  |  |
| `habilitar_menus_basicos_custom` |  | X | X | X |  | X | X |  |  |  |  |
| `extraer_primer_caracter` |  | X | X | X |  | X | X |  |  |  |  |
| `buscar_opcion_menu` |  | X | X | X |  | X | X |  |  |  |  |
| `settings_exec_ignore_error` | X | X | X | X | X | X | X | X | X | X | X |
| `ensure_settings_schema` | X | X | X | X | X | X | X | X | X | X | X |
| `settings_prompt_mode_selection` |  | X |  |  |  |  |  |  |  |  |  |
| `settings_init` | X | X | X | X | X | X | X | X | X | X | X |
| `settings_save` | X | X | X | X |  | X | X |  |  |  |  |
| `settings_get` | X | X | X | X |  | X | X | X |  |  | X |
| `settings_set_theme` |  | X | X |  |  | X | X |  |  |  |  |
| `settings_set_language` |  | X | X | X |  | X | X |  |  |  |  |
| `settings_set_text_size` |  | X | X |  |  | X | X |  |  |  |  |
| `settings_set_colores` | X | X | X |  |  | X | X |  |  |  |  |
| `settings_set_acento` | X | X | X |  |  | X | X |  |  |  |  |
| `settings_set_mode` |  | X | X | X |  | X | X |  |  |  |  |
| `settings_get_mode` | X | X |  | X |  |  |  |  |  |  |  |
| `get_theme_color` | X | X | X | X | X | X | X | X | X | X | X |
| `fijar_base_del_tema` | X | X | X | X | X | X | X | X | X | X | X |
| `settings_apply_theme` | X | X | X | X | X | X | X | X | X | X | X |
| `settings_apply_text_size` | X | X | X | X | X | X | X | X | X | X | X |
| `get_text` | X | X | X | X |  | X | X | X |  |  | X |
| `get_menu_text_by_mode` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_camisetas` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_canchas` | X |  |  | X |  |  |  |  |  |  |  |
| `get_menu_botines` | X |  |  | X |  |  |  |  |  |  |  |
| `get_menu_partidos` | X |  |  | X |  |  |  |  |  |  |  |
| `get_menu_equipos` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_estadisticas` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_logros` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_analisis` | X |  |  | X |  |  |  |  |  |  |  |
| `get_menu_bienestar` | X |  |  | X |  |  |  |  |  |  |  |
| `get_menu_lesiones` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_financiamiento` | X |  |  | X |  |  |  |  |  |  |  |
| `get_menu_exportar` |  | X |  |  |  |  |  |  |  |  |  |
| `get_menu_importar` |  | X |  |  |  |  |  |  |  |  |  |
| `get_menu_torneos` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_temporada` | X |  |  | X |  |  |  |  |  |  |  |
| `get_menu_entrenador_ia` |  | X |  |  |  |  |  |  |  |  |  |
| `get_menu_records_rankings` | X |  |  | X |  |  |  |  |  |  |  |
| `get_menu_calendario` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_carrera` | X |  |  | X |  |  |  |  |  |  |  |
| `get_menu_recordatorios` | X |  |  | X |  |  |  |  |  |  |  |
| `get_menu_colecciones` | X |  |  | X |  |  |  |  |  |  |  |
| `get_menu_tiendas` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_media` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_tutorial` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_resumen_compartible` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_ranking_amigos` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_settings` | X | X |  | X |  |  |  |  |  |  |  |
| `get_menu_exit` |  | X |  |  |  |  |  |  |  |  |  |
| `get_menu_title` |  | X |  |  |  |  |  |  |  |  |  |
| `get_menu_usuario` |  | X |  |  |  |  |  |  |  |  |  |
| `get_settings_theme` |  | X |  |  |  |  |  |  |  |  |  |
| `get_settings_language` |  | X |  |  |  |  |  |  |  |  |  |
| `get_show_current` |  | X |  |  |  |  |  |  |  |  |  |
| `get_reset_defaults` |  | X |  |  |  |  |  |  |  |  |  |
| `get_menu_back` |  | X |  |  |  |  |  |  |  |  |  |
| `obtener_nombre_repo` |  | X | X |  |  | X | X |  |  |  |  |
| `cargar_descargador` |  | X | X |  |  | X | X |  |  |  |  |
| `descargar_y_parsear_release_json` |  | X |  |  |  |  |  |  |  |  |  |
| `liberar_descargador` |  | X |  |  |  |  |  |  |  |  |  |
| `liberar_releases` |  | X |  |  |  |  |  |  |  |  |  |
| `descargar_archivo` |  | X |  |  |  |  |  |  |  |  |  |
| `ejecutar_instalador` |  | X |  |  |  |  |  |  |  |  |  |
| `verificar_y_ejecutar_instalador` |  | X |  |  |  |  |  |  |  |  |  |
| `parsear_version_tripleta` | X | X |  |  |  |  |  |  |  |  |  |
| `saltar_prefijo_version` | X | X |  |  |  |  |  |  |  |  |  |
| `comparar_versiones` | X | X |  |  |  |  |  |  |  |  |  |
| `leer_tag_de_json` | X | X |  |  |  |  |  |  |  |  |  |
| `obtener_latest_release_tag` |  | X | X |  |  | X | X |  |  |  |  |
| `leer_archivo_completo` | X | X |  |  |  |  |  |  |  |  |  |
| `obtener_release_label` | X | X |  |  |  |  |  |  |  |  |  |
| `extraer_asset_exe` |  | X |  |  |  |  |  |  |  |  |  |
| `buscar_nombre_asset` |  | X |  |  |  |  |  |  |  |  |  |
| `cargar_releases_ejecutables` |  | X |  |  |  |  |  |  |  |  |  |
| `descargar_y_ejecutar_latest` |  | X | X |  |  | X |  |  |  |  |  |
| `descargar_y_ejecutar_release_seleccionada` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_theme_settings` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_language_settings` |  | X | X |  |  | X | X |  |  |  |  |
| `get_current_theme_name` |  |  | X |  |  | X | X |  |  |  |  |
| `get_current_text_size_name` |  |  | X |  |  | X | X |  |  |  |  |
| `nombre_acento` | X | X | X |  |  | X | X |  |  |  |  |
| `show_current_settings` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_text_size_settings` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_color_acento` | X | X | X |  |  | X | X |  |  |  |  |
| `alternar_colores` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_accessibility_settings` |  |  | X |  |  | X | X |  |  |  |  |
| `reset_settings_to_defaults` |  | X | X | X |  | X | X |  |  |  |  |
| `is_custom_menu_enabled` |  | X | X | X |  | X | X |  |  |  |  |
| `set_custom_menu_enabled` |  | X | X | X |  | X | X |  |  |  |  |
| `menu_mode_settings` |  |  | X | X |  | X | X |  |  |  |  |
| `menu_custom_menus` |  | X | X | X |  | X | X |  |  |  |  |
| `menu_update` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_settings` | X | X | X | X |  | X | X |  |  |  |  |
| `ruta_marca_actualizacion` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizacion_corresponde_verificar` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizacion_marcar_verificada` |  | X |  |  |  |  |  |  |  |  |  |
| `avisar_si_hay_version_nueva` | X | X |  |  |  |  |  |  |  |  |  |
| `actualizacion_finalizar` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizacion_iniciar` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizacion_procesar` |  | X |  | X |  |  |  |  |  |  |  |
| `actualizacion_test_avisar` | X |  |  |  |  |  |  |  |  |  |  |

### sync.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `sync_copiar` |  | X | X |  |  | X | X |  |  |  | X |
| `sync_ahora` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_uuid_generar` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_texto_seguro` |  | X | X |  |  | X | X |  |  |  | X |
| `sync_url_esquema_permitido` |  | X | X |  |  | X | X |  |  |  | X |
| `sync_normalizar_url` |  | X | X |  |  | X | X |  |  |  | X |
| `sync_cursores_reiniciar` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_conflict_resolve` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_refrescar_token` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_servidores` |  | X | X |  |  | X | X |  |  |  |  |
| `sync_fase` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_ejecutar` |  | X | X |  |  | X | X |  |  |  |  |
| `sync_subir_todos` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_pedir_texto` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_menu_configurar` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_login_con_password` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_menu_login` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_menu_estado` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_mostrar_version` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_menu_conflictos` |  | X | X |  |  | X | X |  |  |  |  |
| `sync_menu_auto` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_menu_cerrar_sesion` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_menu_sincronizar` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_menu_subir_todos` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_sincronizacion` |  | X | X |  |  | X | X |  |  |  |  |

### sync_entidades.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `entidad_por_nombre` |  | X |  |  |  |  |  |  |  |  | X |
| `ejecutar` | X | X | X | X | X | X | X | X | X | X | X |
| `aplicando` | X | X | X | X | X | X | X | X | X | X | X |
| `sql_param` |  | X |  |  |  |  |  |  |  |  | X |
| `cumple_patron` |  | X |  |  |  |  |  |  |  |  | X |
| `marca_valida` |  | X |  |  |  |  |  |  |  |  | X |
| `id_valido` |  | X |  |  |  |  |  |  |  |  | X |
| `url_codificar` |  | X |  |  |  |  |  |  |  |  |  |
| `expandir` | X | X | X | X | X | X | X | X | X | X | X |
| `ejecutar_plantilla` | X | X | X | X | X | X | X | X | X | X | X |
| `agregar_columnas` | X | X | X | X | X | X | X | X | X | X | X |
| `migrar_favorito` | X | X | X | X | X | X | X | X | X | X | X |
| `sync_entidades_init_db` | X | X | X | X | X | X | X | X | X | X | X |
| `sync_queue_enqueue_all` | X | X | X | X | X | X | X | X | X | X | X |
| `v_null` |  | X |  |  |  |  |  |  |  |  | X |
| `v_int` |  | X |  |  |  |  |  |  |  |  | X |
| `v_real` |  | X |  |  |  |  |  |  |  |  | X |
| `v_texto` |  | X |  |  |  |  |  |  |  |  | X |
| `v_cadena` |  | X |  |  |  |  |  |  |  |  | X |
| `v_igual` |  | X |  |  |  |  |  |  |  |  |  |
| `v_bind` |  | X |  |  |  |  |  |  |  |  | X |
| `enum_texto` |  | X |  |  |  |  |  |  |  |  |  |
| `enum_codigo` |  | X |  |  |  |  |  |  |  |  | X |
| `mascara_bit` |  | X |  |  |  |  |  |  |  |  | X |
| `mascara_parsear` |  | X |  |  |  |  |  |  |  |  | X |
| `mascara_serializar` |  | X |  |  |  |  |  |  |  |  |  |
| `rel_sin_id` |  | X |  |  |  |  |  |  |  |  | X |
| `rel_parsear` |  | X |  |  |  |  |  |  |  |  | X |
| `rel_serializar` |  | X |  |  |  |  |  |  |  |  |  |
| `fecha_hora_valida` |  | X |  |  |  |  |  |  |  |  | X |
| `parsear_fecha_hora` |  | X |  |  |  |  |  |  |  |  | X |
| `parsear_formato` |  | X |  |  |  |  |  |  |  |  | X |
| `parsear_tri` |  | X |  |  |  |  |  |  |  |  | X |
| `parsear_numero` |  | X |  |  |  |  |  |  |  |  | X |
| `parsear` |  | X |  |  |  |  |  |  |  |  | X |
| `leer_local` |  | X |  |  |  |  |  |  |  |  |  |
| `serializar_valor` |  | X |  |  |  |  |  |  |  |  |  |
| `lista_columnas` |  | X |  |  |  |  |  |  |  |  | X |
| `serializar_local` |  | X |  |  |  |  |  |  |  |  |  |
| `payload_valido` |  | X |  |  |  |  |  |  |  |  | X |
| `leer_fila_local` |  | X |  |  |  |  |  |  |  |  | X |
| `buscar_local` |  | X |  |  |  |  |  |  |  |  | X |
| `hay_pendiente` |  | X |  |  |  |  |  |  |  |  | X |
| `registrar_conflicto` |  | X |  |  |  |  |  |  |  |  |  |
| `ejecutar_post` |  | X |  |  |  |  |  |  |  |  | X |
| `escribir_remoto` |  | X |  |  |  |  |  |  |  |  | X |
| `borrar_o_desactivar` |  | X |  |  |  |  |  |  |  |  |  |
| `acordar_eco` |  | X |  |  |  |  |  |  |  |  |  |
| `revisar_pendiente` |  | X |  |  |  |  |  |  |  |  | X |
| `aplicar_remoto` |  | X |  |  |  |  |  |  |  |  | X |
| `resolver_relaciones` |  | X |  |  |  |  |  |  |  |  | X |
| `aplicar_pagina` |  | X |  |  |  |  |  |  |  |  | X |
| `http` |  | X |  |  |  |  |  |  |  |  |  |
| `bajar_coleccion` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_entidades_bajar` |  | X |  |  |  |  |  |  |  |  |  |
| `es_fila_sin` |  | X |  |  |  |  |  |  |  |  |  |
| `obtener_remoto` |  | X |  |  |  |  |  |  |  |  |  |
| `confirmar_subida` |  | X |  |  |  |  |  |  |  |  |  |
| **sin test** `marcar_error` |  |  |  |  |  |  |  |  |  |  |  |
| `conciliar_con_remoto` |  | X |  |  |  |  |  |  |  |  |  |
| `enviar_registro` |  | X |  |  |  |  |  |  |  |  |  |
| **sin test** `resultado_rechazo` |  |  |  |  |  |  |  |  |  |  |  |
| `procesar_respuesta_subida` |  | X |  |  |  |  |  |  |  |  |  |
| `armar_cuerpo_subida` |  | X |  |  |  |  |  |  |  |  |  |
| `subir_uno` |  | X |  |  |  |  |  |  |  |  |  |
| `ampliar_uuids` |  | X |  |  |  |  |  |  |  |  |  |
| `subir_coleccion` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_entidades_subir` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_entidades_resolver` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_test_aplicar_remoto` |  | X |  |  |  |  |  |  |  |  | X |
| `sync_test_aplicar_pagina` |  | X |  |  |  |  |  |  |  |  | X |
| `sync_test_serializar` |  | X |  |  |  |  |  |  |  |  |  |

### sync_http.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `caracteres_seguros_url` |  | X | X |  |  | X | X |  |  |  |  |
| `token_seguro` |  | X |  |  |  |  |  |  |  |  |  |
| `escribir_temporal` |  | X | X |  |  | X | X |  |  |  |  |
| `liberar_temporal` |  | X | X |  |  | X | X |  |  |  |  |
| `parsear_respuesta_http` |  | X |  |  |  |  |  |  |  |  |  |
| `validar_peticion` |  | X | X |  |  | X | X |  |  |  |  |
| `argumento_archivo` |  | X | X |  |  | X | X |  |  |  |  |
| `armar_argv_curl` |  | X | X |  |  | X | X |  |  |  |  |
| `sync_test_argumento_datos` |  | X |  |  |  |  |  |  |  |  |  |
| `escribir_encabezado_auth` |  | X |  |  |  |  |  |  |  |  |  |
| `ejecutar_curl` |  | X | X |  |  | X | X |  |  |  |  |
| `sync_http_request` |  | X | X |  |  | X | X |  |  |  |  |
| `sync_http_free` |  | X | X |  |  | X | X |  |  |  |  |
| `auth_error` |  |  | X |  |  | X | X |  |  |  |  |
| **sin test** `auth_error_status` |  |  |  |  |  |  |  |  |  |  |  |
| `auth_cuerpo_json` |  |  | X |  |  | X | X |  |  |  |  |
| **sin test** `auth_extraer_campos` |  |  |  |  |  |  |  |  |  |  |  |
| `sync_http_auth` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_json_texto` |  | X |  |  |  |  |  |  |  |  | X |
| **sin test** `sync_json_copiar_texto` |  |  |  |  |  |  |  |  |  |  |  |
| `sync_json_imprimir` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_entero_desde_json` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_double_desde_json` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_recortar` |  | X | X |  |  | X | X |  |  |  | X |
| `sync_columna_existe` | X | X | X | X | X | X | X | X | X | X | X |

### sync_queue.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `sync_texto_copiar` |  | X | X |  |  | X | X |  |  |  | X |
| `sync_sql_ejecutar` | X | X | X | X | X | X | X | X | X | X | X |
| `ejecutar` | X | X | X | X | X | X | X | X | X | X | X |
| `sync_agregar_columna` | X | X | X | X | X | X | X | X | X | X | X |
| `asegurar_tablas` | X | X | X | X | X | X | X | X | X | X | X |
| `compactar_cola` | X | X | X | X | X | X | X | X | X | X | X |
| `sync_init_db` | X | X | X | X | X | X | X | X | X | X | X |
| `sync_config_get` | X | X | X | X | X | X | X | X | X | X | X |
| `sync_config_set` | X | X | X | X | X | X | X | X | X | X | X |
| `sync_config_load` |  | X | X |  |  | X | X |  |  |  |  |
| `sync_config_save` |  |  | X |  |  | X | X |  |  |  |  |
| `sync_queue_next` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_queue_mark_done` |  | X |  |  |  |  |  |  |  |  |  |
| **sin test** `sync_queue_mark_error` |  |  |  |  |  |  |  |  |  |  |  |
| `sync_queue_mark_conflict` |  | X |  |  |  |  |  |  |  |  |  |
| `sync_queue_count_pending` |  | X | X |  |  | X | X |  |  |  |  |
| `sync_queue_count_conflicts` |  | X | X |  |  | X | X |  |  |  |  |
| `sync_conflict_first` |  | X | X |  |  | X | X |  |  |  |  |
| `sync_conflict_free` |  | X |  |  |  |  |  |  |  |  |  |

### temporada.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X | X |  | X | X |  |  |  |  |
| `solicitar_texto_no_vacio` |  | X | X |  |  | X | X |  |  |  |  |
| `solicitar_fecha_yyyy_mm_dd` |  | X | X |  |  | X | X |  |  |  |  |
| `get_nombre_tipo_fase` | X | X |  |  |  |  |  |  |  |  |  |
| `get_temporada_actual_id` |  | X |  |  |  |  |  |  |  |  |  |
| `fecha_en_temporada` |  | X |  |  |  |  |  |  |  |  |  |
| `obtener_nombre_temporada` |  | X | X |  |  | X | X |  |  |  |  |
| `determinar_estado_temporada` |  | X | X |  |  | X | X |  |  |  |  |
| `calcular_nuevo_id_temporada` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_temporada` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_fases_temporada_defecto` |  | X | X | X |  | X | X |  |  |  |  |
| `listar_temporadas` |  | X | X | X |  | X | X |  |  |  |  |
| `actualizar_nombre_temporada` |  |  | X |  |  | X |  |  |  |  |  |
| `actualizar_fechas_temporada` |  |  |  |  |  | X |  |  |  |  |  |
| `actualizar_descripcion_temporada` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_estado_temporada` |  | X |  |  |  | X |  |  |  |  |  |
| `modificar_temporada` |  | X | X |  |  | X | X |  |  |  |  |
| `eliminar_temporada` |  | X | X | X |  | X | X |  |  |  |  |
| `calcular_fatiga_equipo` |  | X |  |  |  |  |  |  |  |  |  |
| `calcular_fatiga_jugador` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizar_fatiga_equipo` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizar_fatiga_jugador` |  | X |  |  |  |  |  |  |  |  |  |
| `actualizar_evolucion_equipo` |  | X |  |  |  |  |  |  |  |  |  |
| `generar_resumen_temporada` |  |  | X | X |  | X | X |  |  |  |  |
| `comparar_temporadas` |  |  | X | X |  | X | X |  |  |  |  |
| `mostrar_dashboard_temporada` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_estadisticas_fatiga` |  |  | X |  |  | X | X |  |  |  |  |
| `exportar_resumen_temporada` |  | X | X |  |  | X | X |  |  |  |  |
| `administrar_temporada` |  |  | X |  |  | X | X |  |  |  |  |
| `asociar_torneo_temporada` |  | X | X |  |  |  |  |  |  |  |  |
| `generar_resumen_mensual` |  | X | X | X |  | X | X |  |  |  |  |
| `leer_mensual_resumen` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_resumen_mensual` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_resumenes_mensuales` |  | X |  |  |  | X |  |  |  |  |  |
| `exportar_resumen_mensual` |  | X |  |  |  |  |  |  |  |  |  |
| `seleccionar_comparar_temporadas` |  |  | X | X |  | X | X |  |  |  |  |
| `menu_temporadas` | X |  | X |  |  | X | X |  |  |  |  |

### tienda.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X |  |  | X | X |  |  |  |  |
| `asegurar_tabla_tienda` |  | X | X |  |  | X | X |  |  |  |  |
| `tipo_tienda_str` |  | X | X |  |  | X | X |  |  |  |  |
| `rango_precio_str` |  | X | X |  |  | X | X |  |  |  |  |
| `tienda_leer_datos` |  | X | X |  |  | X | X |  |  |  |  |
| `tienda_bind_datos` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_tienda` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_contacto_tienda` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_productos_tienda` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_fila_tienda` |  | X | X |  |  | X | X |  |  |  |  |
| `listar_tiendas` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_tienda` |  | X | X |  |  | X | X |  |  |  |  |
| `eliminar_tienda` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_tiendas` |  | X | X |  |  | X | X |  |  |  |  |

### torneo.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `preparar_stmt` |  | X | X | X |  | X | X |  |  |  |  |
| `actualizar_cantidad_equipos` |  | X | X |  |  | X | X |  |  |  |  |
| `aplicar_actualizacion_formato` |  | X |  |  |  |  |  |  |  |  |  |
| `get_nombre_tipo_torneo` | X | X | X |  |  | X | X | X |  |  |  |
| `get_nombre_formato_torneo` | X | X | X |  |  | X | X | X |  |  |  |
| `listar_torneos_generico` |  | X | X |  |  | X | X |  |  |  |  |
| `asignar_formato_4_a_6` |  | X | X |  |  | X |  |  |  |  |  |
| `asignar_formato_7_a_12` |  | X | X |  |  |  |  |  |  |  |  |
| `asignar_formato_13_a_20` |  | X |  |  |  | X |  |  |  |  |  |
| `asignar_formato_21_o_mas` |  | X |  |  |  |  |  |  |  |  |  |
| `obtener_formato_por_cantidad` |  | X | X |  |  | X |  |  |  |  |  |
| `mostrar_torneo` |  | X | X |  |  | X | X |  |  |  |  |
| `agregar_equipo_nombre_torneo` |  | X |  |  |  |  |  |  |  |  |  |
| `agregar_equipos_nombres_torneo` |  | X | X |  |  | X |  |  |  |  |  |
| `asociar_equipos_torneo` |  | X |  |  |  | X |  |  |  |  |  |
| `input_torneo_data` |  | X | X | X |  | X | X |  |  |  |  |
| `prompt_formato_por_cantidad` |  | X | X |  |  | X | X |  |  |  |  |
| `determine_formato_torneo` |  | X | X |  |  | X | X |  |  |  |  |
| `save_torneo_to_db` |  | X | X |  |  | X | X |  |  |  |  |
| `crear_torneo` |  | X | X | X |  | X | X |  |  |  |  |
| `listar_torneos` |  | X | X |  |  | X | X |  |  |  |  |
| `modificar_torneo` |  | X | X |  |  | X | X |  |  |  |  |
| `eliminar_torneo` |  | X | X |  |  | X | X |  |  |  |  |
| `actualizar_nombre_torneo` |  | X |  |  |  | X |  |  |  |  |  |
| `seleccionar_equipo_disponible` |  | X | X |  |  | X |  |  |  |  |  |
| `actualizar_equipo_fijo` |  | X | X |  |  | X |  |  |  |  |  |
| `actualizar_tipo_formato_torneo` |  | X |  |  |  | X |  |  |  |  |  |
| `listar_equipos_asociados` |  | X | X |  |  | X | X |  |  |  |  |
| `get_equipo_nombre` |  | X | X | X |  | X | X |  |  |  |  |
| `obtener_nombre_torneo_db` |  | X | X |  |  | X | X |  |  |  |  |
| `print_fixture_match` |  |  | X |  |  | X | X |  |  |  |  |
| `print_proximo_partido` |  | X | X |  |  | X | X |  |  |  |  |
| `process_match_fixture` |  | X |  |  |  |  |  |  |  |  |  |
| `rotate_circle` |  | X |  |  |  |  |  |  |  |  |  |
| `obtener_mejor_goleador_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `generate_round_robin_fixture` |  | X |  |  |  |  |  |  |  |  |  |
| `generar_fixture` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_fixture` |  |  | X |  |  | X | X |  |  |  |  |
| `listar_pendientes_mostrar` |  | X | X | X |  | X | X |  |  |  |  |
| `obtener_equipos_partido_db` |  | X | X | X |  | X | X |  |  |  |  |
| `ingresar_resultado` |  | X | X | X |  | X | X |  |  |  |  |
| `update_single_team_standings` |  | X | X | X |  | X | X |  |  |  |  |
| `actualizar_tabla_posiciones` |  | X | X | X |  | X | X |  |  |  |  |
| `ver_tabla_posiciones` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_estado_por_fase` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_estado_por_estadisticas` |  | X | X |  |  | X |  |  |  |  |  |
| `estado_equipos` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_posicion_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_estadisticas_equipo_dashboard` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_dashboard_torneo` |  | X | X |  |  | X | X |  |  |  |  |
| `imprimir_proximos_partidos` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_proximos_partidos_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_proximos_partidos_general` |  | X | X |  |  |  |  |  |  |  |  |
| `mostrar_proximos_partidos` |  | X | X |  |  | X | X |  |  |  |  |
| `mostrar_estadisticas_por_equipo` |  | X |  |  |  |  |  |  |  |  |  |
| `mostrar_goleadores_torneo` |  | X |  |  |  |  |  |  |  |  |  |
| `mostrar_estadisticas_jugador` |  | X |  |  |  |  |  |  |  |  |  |
| `mostrar_historial_equipo` |  |  |  |  |  | X |  |  |  |  |  |
| `actualizar_estadisticas_jugadores` |  | X | X | X |  | X | X |  |  |  |  |
| `actualizar_fase_torneo` |  | X | X | X |  | X | X |  |  |  |  |
| `guardar_historial_equipo` |  | X | X |  |  | X | X |  |  |  |  |
| `finalizar_torneo` |  | X | X |  |  | X | X |  |  |  |  |
| `escribir_tabla_posiciones_reporte` |  | X |  |  |  | X |  |  |  |  |  |
| `exportar_tabla_posiciones` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_estadisticas_por_equipo` |  | X | X |  |  |  |  |  |  |  |  |
| `exportar_estadisticas_todas` |  | X |  |  |  |  |  |  |  |  |  |
| `exportar_estadisticas_jugadores` |  | X | X |  |  |  |  |  |  |  |  |
| `escribir_goleadores_reporte` |  | X |  |  |  | X |  |  |  |  |  |
| `escribir_resultados_reporte` |  | X |  |  |  | X |  |  |  |  |  |
| `generar_reporte_torneo` |  | X |  |  |  | X |  |  |  |  |  |
| `pedir_id_equipo_opcional` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_menu_administrar_torneo` |  | X | X |  |  | X | X |  |  |  |  |
| `ejecutar_opcion_torneo` |  | X | X |  |  | X | X |  |  |  |  |
| `administrar_torneo` |  | X | X |  |  | X | X |  |  |  |  |
| `menu_torneos` | X | X | X |  |  | X | X |  |  |  |  |

### tutorial.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `tutorial_ensure_schema` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_contenido_paso` |  |  | X |  |  | X | X |  |  |  |  |
| `iniciar_tutorial` |  |  | X |  |  | X | X |  |  |  |  |
| `mostrar_paso_tutorial` |  |  | X |  |  | X | X |  |  |  |  |
| **sin test** `tutorial_completado` |  |  |  |  |  |  |  |  |  |  |  |
| `reiniciar_tutorial` |  |  | X |  |  | X | X |  |  |  |  |
| `accion_ver_paso_especifico` |  |  | X |  |  | X | X |  |  |  |  |
| `accion_iniciar_tutorial` |  |  | X |  |  | X | X |  |  |  |  |
| `accion_reiniciar_tutorial` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_tutorial` |  |  | X |  |  | X | X |  |  |  |  |

### undo.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `undo_obtener_ruta` |  | X |  | X |  |  |  | X |  |  | X |
| `undo_asegurar_directorio` |  | X |  | X |  |  |  |  |  |  | X |
| `undo_get_timestamp` |  | X |  | X |  |  |  |  |  |  |  |
| `undo_eliminar_entrada` |  | X |  |  |  |  |  |  |  |  | X |
| `undo_tipo_str` |  | X |  | X |  |  |  |  |  |  | X |
| `undo_tipo_pasado_str` |  | X |  | X |  |  |  | X |  |  | X |
| `descubrir_columnas_pragma` |  | X |  |  |  |  |  |  |  |  | X |
| `vincular_valores_snapshot` |  | X |  |  |  |  |  |  |  |  | X |
| `undo_tabla_existe` |  | X |  | X |  |  |  |  |  |  | X |
| `restaurar_handle_create` |  | X |  |  |  |  |  |  |  |  | X |
| `restaurar_determinar_columnas_con_datos` |  | X |  |  |  |  |  |  |  |  | X |
| `restaurar_build_insert_sql` |  | X |  |  |  |  |  |  |  |  | X |
| `restaurar_build_update_sql` |  | X |  |  |  |  |  |  |  |  | X |
| `restaurar_desde_snapshot` |  | X |  | X |  |  |  |  |  |  | X |
| `descubrir_columnas_tabla` |  | X |  |  |  |  |  |  |  |  |  |
| `construir_select_todas_columnas` |  | X |  |  |  |  |  |  |  |  |  |
| `resultset_a_json` |  | X |  |  |  |  |  |  |  |  |  |
| `undo_tomar_snapshot` |  | X |  |  |  |  |  |  |  |  |  |
| `undo_init` |  | X |  |  |  |  |  |  |  |  |  |
| `undo_registrar` |  | X |  | X |  |  |  |  |  |  |  |
| `undo_ejecutar` |  | X |  | X |  |  |  | X |  |  | X |
| `undo_mostrar_una_entrada` |  | X |  |  |  |  |  |  |  |  | X |
| `undo_mostrar_historial` |  | X | X |  |  | X | X |  |  |  | X |
| `undo_limpiar` |  | X |  |  |  |  |  |  |  |  |  |
| `undo_crear_objeto_entrada` |  | X |  | X |  |  |  |  |  |  |  |
| `undo_escribir_archivo_json` |  | X |  | X |  |  |  |  |  |  | X |
| `undo_guardar` |  | X |  | X |  |  |  |  |  |  | X |
| `cargar_campo_string` |  | X |  |  |  |  |  | X |  |  | X |
| `cargar_campo_int` |  | X |  |  |  |  |  | X |  |  | X |
| `cargar_entrada_desde_json` |  | X |  |  |  |  |  | X |  |  | X |
| `undo_cargar` |  | X |  |  |  |  |  | X |  |  | X |

### utils.c

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| **sin test** `ensure_console_maximized_windows` |  |  |  |  |  |  |  |  |  |  |  |
| `db_prepare_stmt` | X | X | X | X | X | X | X | X | X | X | X |
| `db_transaccion_iniciar` |  | X | X | X |  | X | X |  |  | X | X |
| `db_transaccion_confirmar` |  | X | X | X |  | X | X |  |  | X | X |
| `db_stmt_release` | X | X | X | X | X | X | X | X | X | X | X |
| `db_prepare_stmt_with_error` | X | X | X | X | X | X | X | X | X | X | X |
| `db_actualizar_texto_por_id` |  | X | X |  |  | X | X |  |  |  |  |
| `utils_clamp_float` | X | X |  |  |  |  |  |  |  |  |  |
| `utils_clamp_int` | X | X |  |  |  |  |  |  |  |  |  |
| `auth_fnv1a64_update` | X | X |  |  |  |  |  |  |  |  |  |
| `auth_fnv1a64_string` | X | X |  |  |  |  |  |  |  |  |  |
| `auth_generate_salt_hex` | X | X |  | X |  |  |  | X |  |  |  |
| `auth_legacy_fnv_hash` | X | X |  |  |  |  |  |  |  |  |  |
| `auth_pbkdf2_hash` | X | X |  | X |  |  |  | X |  |  |  |
| `auth_iguales_tiempo_constante` | X | X |  |  |  |  |  | X |  |  |  |
| `auth_build_password_hash` | X | X |  | X |  |  |  | X |  |  |  |
| `auth_password_matches` | X | X |  |  |  |  |  | X |  |  |  |
| `utils_get_env_var_copy` | X | X | X | X | X | X | X | X | X | X | X |
| `app_build_local_appdata_path` |  | X | X | X |  | X | X |  |  |  |  |
| `auth_get_db_path` |  | X | X | X |  | X | X |  |  |  |  |
| `build_user_file_path` |  |  | X |  |  | X | X |  |  |  |  |
| `auth_get_user_data_paths` |  |  | X |  |  | X | X |  |  |  |  |
| `auth_ensure_parent_dirs` |  | X | X | X |  | X | X |  |  |  |  |
| `auth_username_valido` |  | X | X |  |  | X | X |  |  |  |  |
| `auth_open` |  | X | X | X |  | X | X |  |  |  |  |
| `auth_user_count` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_file_exists` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_normalizar_username_legado` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_legacy_open_if_exists` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_legacy_load_user_with_password` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_legacy_load_fallback_user` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_insert_legacy_user` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_import_legacy_from_db` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_importar_usuario_legado_si_existe` |  | X |  |  |  |  |  |  |  |  |  |
| `uppercase_ascii` | X | X | X | X |  | X | X | X | X |  | X |
| `ui_printf` | X | X | X | X |  | X | X | X | X |  | X |
| `ui_puts` |  | X | X | X |  | X | X |  |  |  |  |
| `ui_putchar` | X |  | X | X |  | X | X |  |  |  |  |
| `ui_printf_centered_line` | X | X | X | X |  | X | X |  |  |  |  |
| `ui_print_stats_row_from_stmt` | X |  |  |  |  |  |  |  |  |  |  |
| `listado_render_pagina` | X | X | X | X |  | X | X |  |  |  |  |
| `listado_procesar_opcion` | X | X | X | X |  | X | X |  |  |  |  |
| `listado_paginado` | X | X | X | X |  | X | X |  |  |  |  |
| `listado_contar_filas` | X | X | X | X |  | X | X |  |  |  |  |
| `listado_mostrar_opciones` | X | X | X | X |  | X | X |  |  |  |  |
| `listado_ejecutar_detalle` | X |  | X |  |  | X | X |  |  |  |  |
| `listado_config_valida` | X | X | X | X |  | X | X |  |  |  |  |
| `listado_ejecutar_reconfigurar` | X |  | X |  |  | X | X |  |  |  |  |
| `listado_paginado_config` | X | X | X | X |  | X | X |  |  |  |  |
| `registrar_lectura` | X | X | X | X |  | X | X | X | X |  | X |
| `app_test_reiniciar_eof` | X | X | X | X |  | X | X | X | X | X | X |
| `app_leer_linea` | X | X | X | X |  | X | X | X | X |  | X |
| `app_leer_caracter` | X | X | X | X |  | X | X | X |  |  | X |
| `input_int` | X | X | X | X |  | X | X | X | X |  | X |
| `safe_strnlen` | X | X | X | X | X | X | X | X | X | X | X |
| `is_thousands_separator` | X | X |  |  |  |  |  |  |  |  |  |
| `process_character` | X | X | X | X |  | X | X |  |  |  |  |
| `process_numeric_input` | X | X | X | X |  | X | X |  |  |  |  |
| `input_double` | X | X | X | X |  | X | X |  |  |  |  |
| `input_centavos` |  | X | X | X |  | X |  |  |  |  |  |
| `es_letra_acentuada_utf8` | X | X | X | X |  | X | X |  |  |  |  |
| `texto_permitido` | X | X | X | X |  | X | X |  |  |  | X |
| `input_string` | X | X | X | X |  | X | X |  |  |  | X |
| `input_string_extended` | X | X | X | X |  | X | X |  |  |  | X |
| `input_texto_libre` | X | X | X | X |  | X | X |  |  |  |  |
| `get_current_date` | X | X | X |  |  | X |  |  |  |  |  |
| `get_current_time` | X |  |  |  |  |  |  |  |  |  |  |
| `get_current_datetime` |  | X | X | X |  | X | X |  |  |  | X |
| `es_hora_sola` | X | X | X | X |  | X | X |  |  |  | X |
| `msg_pide_datetime` | X | X | X | X |  | X | X |  |  |  | X |
| `msg_pide_hora` | X | X | X |  |  | X |  |  |  |  |  |
| `completar_fecha_por_defecto` | X | X | X | X |  | X | X |  |  |  | X |
| `validar_fecha_chars` | X | X | X | X |  | X | X |  |  |  | X |
| `procesar_input_date` | X | X | X | X |  | X | X |  |  |  | X |
| `input_date` | X | X | X | X |  | X | X |  |  |  | X |
| `get_datetime` | X | X | X | X |  | X | X | X | X |  | X |
| `get_timestamp` | X | X | X |  |  | X | X | X |  |  |  |
| `existe_id` |  | X | X | X |  | X | X |  |  |  | X |
| `clear_screen_with_ansi` | X | X | X | X |  | X | X | X | X |  | X |
| `clear_windows_console_buffer` | X | X | X | X |  | X | X | X | X |  | X |
| `clear_screen` | X | X | X | X |  | X | X | X | X |  | X |
| `titulo_coincide_regla_ascii` | X | X | X | X |  | X | X | X | X |  | X |
| `obtener_ascii_por_titulo` | X | X | X | X |  | X | X | X | X |  | X |
| `free_nombre_usuario_if_needed` | X | X | X | X |  | X | X | X | X |  | X |
| `imprimir_repetido` | X | X | X | X |  | X | X | X | X |  | X |
| **sin test** `imprimir_titulo_enmarcado` |  |  |  |  |  |  |  |  |  |  |  |
| `print_header_stdout` | X | X | X | X |  | X | X | X | X |  | X |
| `print_header` | X | X | X | X |  | X | X | X | X |  | X |
| `pause_console` | X | X | X | X |  | X | X | X |  |  | X |
| `confirmar` | X | X | X | X |  | X | X | X |  |  | X |
| `leer_nombre_no_vacio` |  | X | X |  |  | X | X |  |  |  |  |
| `secure_zero` | X | X | X | X |  | X | X | X |  |  |  |
| `texto_a_int` | X | X | X | X |  | X | X | X |  |  | X |
| `texto_a_double` | X | X | X |  |  | X | X |  |  |  |  |
| `leer_contrasena_no_vacia` |  | X | X | X |  | X | X |  |  |  |  |
| `password_symbols_enabled` |  | X | X |  |  |  | X |  |  |  |  |
| `es_simbolo_password_permitido` |  |  | X |  |  |  | X |  |  |  |  |
| `password_es_alfanumerica_con_reglas` |  | X | X | X |  | X | X |  |  |  |  |
| `fortaleza_password` |  | X |  | X |  |  |  |  |  |  |  |
| `configurar_password_con_buffers` |  | X |  |  |  |  |  |  |  |  |  |
| `flujo_configurar_password` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_username_exists` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_upsert_user` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_get_password_fields` |  | X | X | X |  | X | X |  |  |  |  |
| `auth_guardar_password` |  | X |  | X |  |  |  |  |  |  |  |
| `auth_verify_user_password` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_user_requires_password` |  | X | X | X |  | X | X |  |  |  |  |
| `auth_prompt_password_login` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_open_for_active_user` |  | X | X | X |  | X | X |  |  |  |  |
| `auth_confirm_current_password` |  | X | X | X |  | X | X |  |  |  |  |
| `registrar_usuario_con_buffers` |  | X | X |  |  | X | X |  |  |  |  |
| `auth_registrar_usuario_interactivo` |  | X | X |  |  | X | X |  |  |  |  |
| `auth_seleccionar_usuario` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_get_single_username` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_activar_usuario_y_cerrar` | X | X |  |  |  |  |  |  |  |  |  |
| `auth_flujo_sin_usuarios` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_flujo_un_usuario` |  | X |  |  |  |  |  |  |  |  |  |
| `auth_menu_multiusuario` |  | X |  |  |  |  |  |  |  |  |  |
| `iniciar_sesion_multiusuario_local` |  | X |  |  |  |  |  |  |  |  |  |
| `configurar_password_inicial_opcional` |  | X |  |  |  |  |  |  |  |  |  |
| `autenticar_usuario_si_tiene_password` |  | X |  |  |  |  |  |  |  |  |  |
| `cambiar_password_con_buffers` |  | X | X | X |  | X | X |  |  |  |  |
| `configurar_o_cambiar_password_usuario` |  | X | X | X |  | X | X |  |  |  |  |
| `quitar_password_usuario` |  | X | X | X |  | X | X |  |  |  |  |
| `pedir_nombre_usuario` |  | X |  |  |  |  |  |  |  |  |  |
| `mostrar_nombre_usuario` |  | X | X |  |  | X | X |  |  |  |  |
| `editar_nombre_usuario` |  | X | X |  |  | X | X |  |  |  |  |
| `agregar_usuario_local` |  |  | X |  |  | X | X |  |  |  |  |
| `eliminar_mi_cuenta_local` |  |  | X |  |  | X | X |  |  |  |  |
| `menu_usuario` | X | X | X | X |  | X | X |  |  |  |  |
| `format_date_for_display` | X | X | X | X |  | X | X | X |  |  | X |
| `format_date_with_weekday_for_display` | X | X | X | X |  | X | X |  |  |  | X |
| `convert_display_date_to_storage` | X | X | X | X |  | X | X |  |  |  | X |
| `remover_tildes` | X |  | X | X |  | X | X |  |  |  | X |
| `sanitizar_ascii_basico` | X | X | X | X |  | X | X | X |  |  | X |
| `html_escape_a` | X | X | X | X |  | X | X | X |  |  | X |
| `html_texto` | X | X | X | X |  | X | X | X |  |  | X |
| `json_texto` |  |  | X |  |  | X | X | X |  |  |  |
| `csv_texto` | X | X | X | X |  | X | X | X |  |  |  |
| `resultado_to_text` | X | X | X | X |  | X | X | X |  |  |  |
| `resultado_con_color` | X | X | X | X |  | X | X |  |  |  |  |
| `clima_to_text` | X | X | X | X |  | X | X | X |  |  |  |
| `dia_to_text` | X | X | X | X |  | X | X | X |  |  |  |
| `get_clima_case_sql` | X |  | X |  |  | X | X |  |  |  |  |
| `get_nivel_case_sql` | X |  | X |  |  | X | X |  |  |  |  |
| `get_dolor_fisico_case_sql` | X |  |  |  |  |  |  |  |  |  |  |
| `get_arbitraje_case_sql` | X |  |  |  |  |  |  |  |  |  |  |
| `obtener_nombre_entidad` |  |  | X | X |  | X | X |  |  |  |  |
| `obtener_siguiente_id` |  | X | X | X |  | X | X |  |  |  |  |
| `hay_registros` | X | X | X | X |  | X | X | X |  |  |  |
| `contar_registros_activos` |  | X | X |  |  | X | X |  |  |  |  |
| `sorteo_contar` |  | X | X |  |  | X | X |  |  |  |  |
| `sorteo_reiniciar` |  |  | X |  |  | X | X |  |  |  |  |
| `sorteo_tomar_pendiente` |  | X | X |  |  | X | X |  |  |  |  |
| `obtener_id_por_nombre` |  | X |  | X |  |  |  |  |  |  | X |
| `listar_entidades` |  |  | X | X |  | X | X |  |  |  |  |
| `seleccionar_id_existente` |  |  | X |  |  | X | X |  |  |  |  |
| `input_int_rango` | X | X | X | X |  | X | X |  |  |  | X |
| `input_string_default` | X | X | X | X |  | X | X |  |  |  |  |
| `input_double_default` | X |  | X |  |  | X | X |  |  |  |  |
| `input_date_default` | X |  |  |  |  |  |  |  |  |  |  |
| `mostrar_no_hay_registros` | X | X | X | X |  | X | X |  |  |  | X |
| `mostrar_no_existe` | X | X | X |  |  | X | X |  |  |  |  |
| `mostrar_error_operacion` | X | X | X |  |  | X | X |  |  |  |  |
| `mostrar_pantalla` |  | X | X | X |  | X | X | X |  |  | X |
| `trim_trailing_spaces` | X | X | X | X |  | X | X | X |  | X | X |
| `execute_query` | X |  | X |  |  | X | X | X |  |  |  |
| `list_available_teams` |  | X | X |  |  | X | X |  |  |  |  |
| `select_team_id` |  | X | X |  |  | X | X |  |  |  |  |
| `write_csv_header` |  |  | X |  |  | X | X | X |  |  |  |
| `get_trimmed_cancha_from_stmt` | X | X | X | X |  | X | X | X |  |  |  |
| `write_partido_csv_row` | X |  | X | X |  | X | X | X |  |  |  |
| `write_partido_txt_row` |  |  | X |  |  | X | X | X |  |  |  |
| `write_partido_json_object` |  |  | X |  |  | X | X | X |  |  |  |
| `resultado_badge_html` |  | X | X | X |  | X | X | X |  |  |  |
| `write_partido_html_row` |  | X | X | X |  | X | X | X |  |  |  |
| `mostrar_record_simple` |  |  | X |  |  | X | X |  |  |  |  |
| **sin test** `mostrar_combinacion_simple` |  |  |  |  |  |  |  |  |  |  |  |
| **sin test** `mostrar_temporada_simple` |  |  |  |  |  |  |  |  |  |  |  |
| `app_exportaciones_fallidas` | X |  | X |  |  | X | X | X |  |  |  |
| `app_informar_fin_exportacion` | X |  | X |  |  | X | X | X |  |  |  |
| `app_cerrar_exportacion` | X | X | X | X |  | X | X | X |  |  |  |
| `exportar_record_simple_csv` | X |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_especifico_csv` | X |  | X |  |  | X | X | X |  |  |  |
| `exportar_partido_especifico_txt` | X |  | X |  |  | X | X | X |  |  |  |
| **sin test** `exportar_partido_especifico_json` |  |  |  |  |  |  |  |  |  |  |  |
| **sin test** `exportar_partido_especifico_html` |  |  |  |  |  |  |  |  |  |  |  |
| `reset_estadisticas` |  | X | X |  |  | X | X | X |  |  |  |
| `calcular_estadisticas` |  | X | X |  |  | X | X | X |  |  |  |
| `actualizar_rachas` |  | X | X |  |  | X | X | X |  |  |  |
| `preparar_stmt_export` | X | X | X | X |  | X | X | X |  |  |  |
| `preparar_consulta_con_verificacion` |  | X | X | X |  | X | X | X |  |  |  |
| `abrir_archivo_exportacion` | X | X | X | X |  | X | X | X |  |  |  |
| `has_records` | X | X | X | X |  | X | X | X |  |  |  |
| `trim_whitespace` | X | X | X | X |  | X | X |  |  |  | X |
| `extraer_estadistica_anio` |  | X | X |  |  | X | X | X |  |  |  |
| `app_command_has_safe_chars` | X | X |  |  |  |  |  |  |  |  |  |
| `app_command_has_path_separator` | X | X |  |  |  |  |  |  |  |  |  |
| **sin test** `app_path_is_executable_file` |  |  |  |  |  |  |  |  |  |  |  |
| `app_search_in_windows_path` | X | X |  |  |  |  |  |  |  |  |  |
| `app_command_exists_windows` | X | X |  |  |  |  |  |  |  |  |  |
| `app_command_exists` | X |  |  |  |  |  |  |  |  |  |  |
| `app_command_exists_public` | X |  |  |  |  |  |  |  |  |  |  |
| `app_open_with_command` | X | X |  |  |  |  |  |  |  |  |  |
| `app_captura_ampliar` | X |  |  |  |  |  |  |  |  |  |  |
| `app_captura_leer_archivo` | X | X |  |  |  |  |  |  |  | X | X |
| `app_captura_ejecutar` | X | X | X |  |  | X | X |  |  |  |  |
| `app_ruta_curl` | X | X | X |  |  | X | X |  |  |  |  |
| `app_executar_captura` | X | X | X |  |  | X | X |  |  |  |  |
| `app_leer_archivo_completo` | X | X |  |  |  |  |  |  |  | X | X |
| `app_archivo_coincide_sha256` | X | X |  |  |  |  |  |  |  |  |  |
| `app_ruta_temporal` | X | X | X |  |  | X | X |  |  |  |  |
| `app_proceso_agregar_arg` | X | X | X |  |  | X | X |  |  |  |  |
| `app_proceso_iniciar` | X | X | X |  |  | X | X |  |  |  |  |
| `app_proceso_estado` | X | X |  |  |  |  |  |  |  |  |  |
| `app_proceso_terminar` | X |  |  |  |  |  |  |  |  |  |  |
| `app_open_with_default_app` | X | X |  |  |  |  |  |  |  |  |  |
| `app_build_path` | X | X | X | X | X | X | X | X | X | X | X |
| `app_fclose_escritura` | X | X | X | X |  | X | X | X |  |  | X |
| `app_reemplazar_archivo` | X | X | X | X |  | X | X |  |  |  | X |
| `ruta_temporal` | X | X | X | X |  | X | X |  |  |  | X |
| `app_escribir_archivo_atomico` | X | X | X | X |  | X | X |  |  |  | X |
| `app_copy_binary_file` | X | X |  |  |  |  |  |  |  |  |  |
| `app_get_file_name_from_path` | X | X |  | X | X | X | X |  | X | X | X |
| `mostrar_alerta_operacion` |  | X | X | X |  | X | X |  |  |  |  |
| `utils_file_read_to_buffer` | X | X | X | X |  | X | X | X |  |  |  |
| `app_is_path_safe_for_shell` | X | X |  |  |  |  |  | X |  |  | X |
| `app_validate_file_exists` | X | X | X | X |  | X | X | X |  | X | X |
| `app_get_file_extension_simple` | X |  |  |  |  |  |  |  |  |  |  |
| `app_get_file_extension` | X | X |  |  |  |  |  |  |  |  | X |
| `app_optimize_image_file` | X |  |  |  |  |  |  |  |  |  |  |
| `app_copy_file_binary` | X |  |  |  |  |  |  |  |  |  |  |
| `app_select_existing_file` | X | X | X |  |  | X | X |  |  |  |  |
| `appSeleccionarArchivoImagen` |  | X | X |  |  | X | X |  |  |  |  |
| `app_seleccionar_y_copiar_imagen` |  |  | X |  |  | X | X |  |  |  |  |
| `app_cargar_imagen_entidad` |  | X | X |  |  | X | X |  |  |  |  |
| `format_double_en_us` | X | X | X | X |  | X | X |  |  | X |  |
| `format_double_es` | X | X | X | X |  | X | X |  |  |  |  |
| `auth_test_activar_usuario` | X |  |  |  |  |  |  |  |  |  |  |

### utils.h

| Función | unit | integration | system | regression | database | error_handling | memory | security | concurrency | portability | fuzz |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `input_indice` |  | X | X |  |  | X | X |  |  |  |  |
