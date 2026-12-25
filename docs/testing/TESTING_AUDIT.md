# Auditoría de pruebas

Estado al 2026-12-24, rama `test/ecosistema-calidad`, a partir de la versión 4.8.1.

## Qué hay

| | Cantidad |
|---|---|
| Módulos propios (`.c`) y cabeceras (`.h`) | 84 y 85, unas 94.000 líneas |
| Código de terceros, sin medir ni modificar | SQLite 3.53.2, cJSON 1.7.19, pdfgen |
| Tablas | 69, según `tests/database/esquema.txt` |
| Líneas que preparan consultas / que llaman a `sqlite3_exec` | 750 / 87 |
| Líneas que piden memoria | 40 |
| Líneas que abren archivos | 149 |
| Archivos con código propio de Windows | 41 |
| Módulos que lanzan otros programas | `settings.c` y `utils.c` |

Las funciones de cada módulo y las suites que las ejecutan están en
[TEST_COVERAGE_MATRIX.md](TEST_COVERAGE_MATRIX.md).

## Cómo estaban las pruebas

- 31 archivos en `tests/`, casi todos de consultas puntuales. Cubrían el **27,3 % de las líneas**, 33,9 % de las
  funciones y 25,1 % de las ramas.
- Ninguna recorría los menús, y por eso unas 30 consultas rotas pasaban inadvertidas.
- Algunas escribían en las carpetas reales de AppData y Documentos.
- Una prueba nueva repitió ese error: del 23 al 24/12, `test_inicio_sesion` vació la lista de usuarios real
  (`users.db`). La app la ubica con la variable `LOCALAPPDATA`, que el mock no redirigía. Ahora se redirige antes de
  `main`, esa prueba se niega a correr fuera de su carpeta y `tests/qa` falla si cambia un archivo personal.
- `test_import.c` daba por bueno un defecto: esperaba el nombre de la camiseta cortado en el primer espacio. Se
  corrigió junto con el importador.
- Dónde se iba el tiempo está medido en [TESTING_BOTTLENECKS.md](TESTING_BOTTLENECKS.md).

## Defectos confirmados y corregidos

Se reprodujeron antes de corregirlos. El detalle para el usuario está en `CHANGELOG.md`; acá, los más graves.

| Gravedad | Defecto | Módulo | Prueba |
|---|---|---|---|
| Alta | Una base de la versión 2.x no se podía abrir | `db.c` | `test_esquema` |
| Alta | Un historial de deshacer modificado a mano podía ejecutar SQL | `undo.c` | `test_undo_no_ejecuta_sql_del_archivo` |
| Alta | Escritura fuera del arreglo con más de 11 jugadores | `equipo.c` | `test_equipo_con_mas_de_once_jugadores` |
| Alta | Lectura de memoria ya liberada con más de 16 repeticiones | `recordatorios.c` | `test_muchos_recordatorios_que_se_repiten` |
| Alta | Escritura fuera de memoria al ver los logros de una camiseta con nombre de más de 99 letras | `logros.c` | `test_importar_nombres_largos_los_recorta`, `test_textos_largos` |
| Alta | Crear un partido o eliminar una temporada decía que salió bien sin guardar | `partido.c`, `temporada.c` | `test_eliminar_temporada_avisa_si_no_pudo` |
| Alta | 43 pantallas repetían la pregunta sin fin al cerrarse la entrada | varios | `test_recorrido_menus` |
| Alta | El backup automático no se hacía nunca: leía la fecha con la consulta ya liberada | `backup.c` | `test_backup_programado_se_hace_cuando_toca` |
| Alta | Si `BEGIN` o `COMMIT` fallaban quedaba una transacción abierta, y lo cargado después se perdía al cerrar | `import.c`, `colecciones.c`, `temporada.c`, `export_all.c`, `sync_queue.c` | `test_consulta_falla`, `test_si_no_se_puede_confirmar_se_deshace_y_avisa` |
| Media | No se podía escribir la ruta de una base externa ni la del `partidos.json`: se rechazaban `:` y las barras | `backup.c`, `import.c`, `media.c` | `test_importar_una_base_desde_su_ruta_completa` y las dos que siguen |
| Media | Cambiar o quitar la contraseña de una cuenta ya borrada decía que salió bien | `utils.c` | `test_contrasena_de_una_cuenta_borrada_no_dice_que_se_guardo` |
| Media | Planillas ODS y XLSX que ningún programa podía abrir | `export_ods.c` | `test_planillas_con_todas_sus_partes` |
| Media | Importar camisetas desde HTML creaba camisetas con las estadísticas de cada fila | `import.c` | `test_camisetas_y_lesiones_de_ida_y_vuelta` |
| Media | Importar desde HTML guardaba `&amp;` y `&quot;` en los nombres y duplicaba canchas | `import.c` | `test_html_de_partidos_de_ida_y_vuelta` |
| Media | El resumen mensual de temporada intercambiaba ingresos y gastos | `temporada.c` | `test_resumen_mensual_ingresos_gastos_y_equipos` |
| Media | Los resúmenes de temporada contaban los partidos pendientes como empates | `temporada.c` | `test_resumen_mensual_ingresos_gastos_y_equipos` |
| Media | Latitud y longitud cargadas por separado perdían el signo o se rechazaban | `cancha.c`, `utils.c` | `test_coordenadas_por_separado_conservan_el_signo` |
| Media | Un precio de más de 21 millones no entraba en un `int` y se guardaba mal; uno negativo se guardaba positivo | `cancha.c`, `camiseta.c` | `test_numeros_extremos_no_desbordan` |
| Media | Importar un texto más largo que su campo lo dejaba vacío | `import.c` | `test_importar_nombres_largos_los_recorta` |
| Media | Unas 30 consultas con tablas o columnas que no existen | varios | `test_recorrido_menus` |
| Media | CSV, HTML y JSON sin escapar textos | `export_*.c` | `test_entradas_maliciosas`, `test_csv_de_partidos_de_ida_y_vuelta` |
| Media | Goles multiplicados por la cantidad de lesiones | `temporada.c` | `test_resumen_de_temporada_no_multiplica_goles` |
| Media | El ranking de canchas exportado contaba dos veces los partidos con dos lesiones | `export.c` | `test_ranking_de_canchas_no_repite_partidos` |
| Media | El resultado de un torneo se podía cargar dos veces | `torneo.c` | `test_resultado_de_torneo_se_carga_una_vez` |
| Media | Un salto de línea en un dato falsificaba renglones del registro | `db.c` | `test_entradas_maliciosas` |
| Baja | Crear un equipo desde un torneo decía que salió bien al elegir «Volver» | `torneo.c` | `test_equipo_nuevo_desde_un_torneo` |
| Baja | Desborde de enteros al restar a un número de menú extremo | `equipo.c`, `financiamiento.c`, `cancha.c` | `test_numeros_extremos_no_desbordan`, `test_recorrido_menus` y `test_fugas` con UBSan |
| Baja | Desplazamiento de bits sin definir en C al sortear números | `random_utils.c`, `partido_simulador.c` | `test_equipo_gestion` con UBSan |
| Baja | La función que descarga actualizaciones se llamaba con un tipo de puntero equivocado, sin definir en C | `settings.c` | `test_actualizador` con UBSan |
| Baja | «Generado» mostraba la fecha de compilación | `temporada.c`, `export_all.c` | `test_informe_con_la_fecha_de_hoy` |

## Defectos y límites conocidos, sin corregir

Se ven en el código, pero corregirlos cambia algo que nadie pidió o no afecta a ninguna pantalla. Los marcados con ✔ se
corrigen en la rama `fix/mejoras-datos`.

| Dónde | Qué pasa |
|---|---|
| `db.c`, `import.c` ✔ | «Atajaste todo el partido» vale 1 por defecto en la base y los importadores no lo cargan: un partido importado figura como «SI». |
| `estadisticas_lesiones.c` | El rendimiento antes y después de lesionarse cruza cada partido con todas las lesiones de la misma camiseta: con varias lesiones, un partido puede contar en los dos promedios. |
| `temporada.c` ✔ | Las funciones de fatiga y evolución no las llama ningún menú, y sus cálculos son dudosos. |
| `torneo.c`, `temporada.c` ✔ | El fixture no guarda la fecha de los partidos y ninguna pantalla la carga: el resumen mensual de temporada siempre muestra 0 partidos. |
| `notificaciones.c` ✔ | El aviso de cumpleaños consulta una fecha de nacimiento que la app no guarda. |
| `notificaciones.c` | «Torneos por vencer» consulta una fecha de fin que la app no guarda: nunca muestra nada. |
| `torneo.c` | Un torneo acepta dos equipos con el mismo nombre. |
| `equipo.c` | Agregar un jugador no respeta el máximo del tipo de fútbol. |
| `utils.c` ✔ | `input_date_default` nunca usa el valor por defecto (no tiene usos). |
| `db.c` ✔ | Abrir la base tarda cerca de medio segundo en un disco mecánico aunque esté vacía: vuelve a aplicar todo el esquema. |

### Funciones públicas que ninguna pantalla llama

Son cerca de 39. Las pruebas ejecutan la mayoría, pero el usuario no puede llegar a ellas. No se borraron porque
quitar código que funciona es una decisión del dueño del proyecto. En `fix/mejoras-datos`, con su aprobación, se
borraron o se conectaron a un menú.

- `exportar_calendario_*`, `exportar_carrera_*` y `exportar_colecciones_*` en CSV, TXT, JSON y HTML.
- `exportar_*_ods` y `exportar_*_xlsx`, `exportar_partidos_html`, `exportar_partido_especifico_json` y `_html`.
- `exportar_estadisticas_html`, `_md` y `exportar_estadisticas_por_anio_html`.
- `mostrar_calendario`, `mostrar_ultimo_partido`, `mostrar_combinacion_simple` y `mostrar_temporada_simple`.
- `sync_json_copiar_texto`, `tutorial_completado`, `lang_cleanup`, `convertir_fecha_ddmmyyyy_a_yyyymmdd` y
  `ensure_console_maximized_windows`.

## Riesgos teóricos

No se logró que fallen; conviene tenerlos presentes.

- **`foreign_keys` está apagado.** Nada en la base impide que quede un registro huérfano. Los borrados que hace la
  app se comprueban en `test_borrados`. En `fix/mejoras-datos` queda encendido.
- **SQLite sin hilos** (`SQLITE_THREADSAFE=0`). Es correcto hoy; agregar un hilo obligaría a cambiarlo.
- **Pedidos a la red.** Se prueban las respuestas con archivos y qué recibiría `curl`, pero nunca contra un servidor
  real.

## Seguridad

Se tomó como guía lo que aplica a un programa local de la OWASP Testing Guide.

| Punto | Resultado |
|---|---|
| Inyección SQL | Los datos se enlazan. El único caso confirmado fue el historial de deshacer: se reproducía editando el archivo; ahora solo se aceptan tablas y columnas conocidas. |
| Inyección en HTML, JSON y CSV | Confirmada en récords y en CSV, corregida escapando el texto. |
| Rutas | Un nombre de perfil con `..` no sale de la carpeta de datos, no se toca una copia de seguridad que esté fuera de su carpeta y una ruta con órdenes de consola no se ejecuta. |
| Contraseñas | PBKDF2-SHA256 con sal. No aparecen en el registro ni en la línea de comandos de `curl`. |
| Memoria | ASan, UBSan y libFuzzer: ver [TESTING_REPORT.md](TESTING_REPORT.md). |

## Qué no se prueba

- Diálogos de Windows para elegir archivos, impresión y apertura de otros programas: se simulan.
- La descarga real desde GitHub y el instalador. `test_actualizador` recorre todo lo demás en Windows: la lista de
  versiones, el SHA-256, las fallas y el aviso al iniciar.
- `main.c`: el arranque completo. Lo que hace por dentro se prueba en cada módulo.
- Que un PDF se vea bien: se comprueba que exista y su contenido básico.
- macOS.
