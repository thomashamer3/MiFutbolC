# Changelog

Todos los cambios importantes de MiFutbolC se anotan en este archivo.
El formato sigue [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/).
La última versión publicada es la 4.9.0.

## [Sin publicar]

## [4.9.0] - 2026-12-30

### Agregado
- **La lista de usuarios tiene copia de seguridad.** Al entrar se copia junto a las demás, en `Documentos\MiFutbolC\Backups\users.db`. Si la lista se pierde, la app ofrece recuperarla. Una cuenta eliminada a pedido no vuelve.
- **Deshacer funciona.** En Ajustes → Deshacer puedes recuperar lo último que borraste: lesiones, transacciones, tiendas, amigos, media, equipamiento, hábitos, sesiones mentales y estadísticas de química. Antes esa pantalla siempre estaba vacía. Cada cuenta tiene su propio historial.
- **Buscar partidos** por camiseta, goles, asistencias, cancha o etiqueta, en Partidos → Buscar.
- **Evolución temporal,** en Análisis → opción 5: goles, asistencias y rendimiento mes a mes, mejor y peor mes, y tu progreso total. Las dos pantallas ya existían, pero ningún menú las abría.
- **Fecha de nacimiento de cada jugador,** en Equipos → Modificar → jugadores, opción 6. Con ella funciona el aviso "Cumpleaños de jugadores" de Notificaciones, que siempre salía vacío.

### Cambiado
- **El listado de camisetas y los demás listados por páginas ya no se dibujan dos veces al abrirse,** y los encabezados y gráficos se imprimen más rápido.
- **Importar partidos nuevos tarda cerca de la mitad:** unos 200 ms cada 1.000 partidos, contra 385 de antes, en un disco SSD.
- **Borrar algo ya no deja restos.** Al eliminar una temporada, un equipo, un jugador, un plan de entrenamiento o un control médico se va también lo que dependía de él; lo que se puede conservar, como la progresión de un plan, se conserva. Un equipo que participa en un torneo no se elimina: hay que eliminar antes el torneo o desactivar el equipo.
- **La base se actualiza una vez al abrir esta versión.** Antes guarda una copia en `Documentos\MiFutbolC\Backups`, con un nombre que empieza en `antes_v18_`. No borra ningún registro.
- **La app abre más rápido:** ya no vuelve a revisar toda la base cada vez.
- **SQLite pasa de la 3.53.2 a la 3.55.0**, con correcciones de errores y mejoras de velocidad. Tus datos no cambian. En Windows necesita Vista o posterior.

### Corregido
- **Logros muestra el estado y el progreso.** Salía `logros_progreso` y `logros_estado_completado` en lugar de "Progreso: 3/10" y "[Completado]".
- **En inglés, el menú dice "Boots" y "Stores".** Botines y Tiendas aparecían en español.
- **Exportar con poca memoria ya no da por bueno un archivo roto.** Podía quedar un JSON que solo decía `(null)`, o una planilla ODS o XLSX sin el comienzo, y decía "exportado"; en Linux la app se cerraba. Ahora avisa del error.
- **Un archivo de recordatorios dañado ya no se pisa.** Agregar o importar uno nuevo guardaba solo ese y se perdían los anteriores; ahora avisa y no guarda.
- **Un recordatorio que se repite puede quedar sin fecha de fin.** Apretar Enter ponía la fecha de hoy y dejaba de repetirse.
- **"Torneos por vencer" ahora muestra torneos.** Nunca encontraba ninguno. Usa la fecha de fin de la temporada a la que está asociado cada torneo.
- **Los partidos atípicos salen bajo su título.** Los de rendimiento muy bajo aparecían entre los de rendimiento muy alto.
- **El reporte de rendimiento en TXT agrupa por mes.** Agrupaba por día y mostraba la fecha cortada.
- **La tabla de posiciones por año reconoce los dos formatos de fecha.**
- **El ranking de amigos te muestra aunque no tengas goles.** Decía que no había partidos.
- **Al editar un equipamiento, Enter conserva el precio.** Antes daba error y tomaba la respuesta siguiente como precio.
- **Si la entrada se corta, los pedidos de un número dentro de un rango ya no se repiten sin fin.**
- **Recuperar los usuarios desde la copia ya no puede cerrar la aplicación.** Si la copia no se podía empezar, el programa se cerraba de golpe; ahora avisa.
- **No se borra nada que después no se pueda deshacer.** Si falla al guardar los datos para el historial, el registro queda donde estaba.
- **Deshacer un cambio de un registro que ya no existe lo dice.** Antes aseguraba que se había deshecho.
- **Dos copias de seguridad hechas en el mismo segundo ya no se pisan.**
- **Configurar la copia automática avisa si no se pudo guardar.**
- **Importar lesiones o camisetas desde HTML ya no mezcla filas.** A una fila incompleta le faltaban celdas y se completaba con las de la siguiente.
- **Importar un archivo de texto rechaza los ID demasiado grandes** en lugar de cambiarlos por otro número.
- **Importar colecciones conserva los artículos repetidos.** Dos botines iguales quedaban en uno solo.
- **Un conflicto de sincronización que no se pudo resolver ya no figura como resuelto.**
- **En un equipo momentáneo, una posición inválida o un nombre vacío no se dan por buenos.**
- **Un equipo no se agrega al torneo si no se pudo comprobar que no esté repetido**, y asociar un torneo a una temporada se detiene si no se pueden leer los torneos.
- **Si la entrada se corta, modificar la temperatura o el marcador no borra lo que había.**
- **El gráfico de líneas ya no invierte el eje** cuando todos los valores son iguales y negativos.
- **Al modificar una lesión, apretar Enter ya no borra el partido asociado.** Solo S y N cambian algo; cualquier otra respuesta deja todo como estaba.
- **Bienestar avisa si el ID no existe.** Marcar un entrenamiento como omitido, cambiar el estado de un objetivo, editar un control médico o eliminar un archivo decía que salió bien aunque ese registro no existiera.
- **Un código de cancha con demasiadas cifras se rechaza.** Algunos números enormes se leían como otro código válido.
- **Escribir tildes u otros signos raros en un importe o en una fecha ya no puede cerrar el programa.** Se rechazan como cualquier otro dato inválido.
- **El límite de largo de las rutas de archivos se aplica.** La comprobación existía, pero nunca llegaba a rechazar una ruta demasiado larga.
- **Borrar una camiseta, una cancha, un botín o un partido ya no puede quedar a medio guardar.** Si la base estaba ocupada justo al final, la app decía "Eliminado" sin haberlo guardado, y lo que cargaras después podía perderse al cerrar. Ahora avisa y no borra nada.
- **Guardar no falla porque otro programa esté mirando el archivo.** En Windows, si el antivirus tenía abiertos por un instante los recordatorios, el historial de deshacer o una copia de seguridad, el cambio no se guardaba. Ahora la app espera un momento y vuelve a intentarlo.
- **La fecha de nacimiento se puede guardar en los equipos que ya tenías.** Con una base creada en una versión anterior la opción daba error y los avisos de cumpleaños seguían vacíos.
- **Las copias de tu base ya no incluyen tu sesión de sincronización.** La base exportada y las copias de seguridad llevaban la clave de la sesión: quien recibiera ese archivo podía entrar a tu cuenta. Al restaurar o importar una base tampoco se toma la sesión de otra persona; si la copia es de tu misma cuenta y servidor, tu sesión sigue abierta. Si compartiste un archivo hecho con una versión anterior, cambia la contraseña de la sincronización.
- **En Linux ya puedes elegir imágenes y adjuntar estudios.** El campo donde se escribe la ruta rechazaba «/» y «_», así que no aceptaba casi ningún archivo.
- **En Linux, tus datos son solo tuyos.** Las carpetas de datos, exportaciones y copias se creaban legibles para cualquier usuario del equipo. Las que ya existen se corrigen al abrir la app.
- **El actualizador de Windows usa solo el componente de descarga del sistema.** Antes también lo buscaba junto al programa, donde alguien podía dejar uno falso.
- **La app ya no dice que guardó si no pudo.** Con la base ocupada o el disco lleno, crear una lesión, modificar una transacción o una temporada, marcar un favorito, cambiar el tema, el modo o el idioma y las notificaciones mostraban que había salido bien. Ahora avisan con el motivo.
- **El resumen mensual de temporada cuenta los partidos de torneo.** Siempre daba 0, porque el resultado se guardaba sin fecha. Ahora, al cargarlo, se pide la fecha (Enter es hoy). Los partidos de torneo ya jugados siguen sin fecha y no entran en ningún mes.
- **Las estadísticas de fatiga de una temporada muestran datos.** La pantalla siempre estaba vacía. Ahora calcula la fatiga de cada equipo con sus partidos de la última semana. Se quitó la parte de jugadores: la app no guarda cuántos minutos juega cada uno.
- **Exportar a PDF con poca memoria ya no cierra el programa:** avisa que no pudo.
- **Las fechas de bienestar no aceptan un día o un mes imposible,** como 40/13/2026.
- **Importar partidos conserva los datos.** "Atajaste todo el partido" quedaba en SI aunque el archivo no lo dijera; "Noche" volvía como "Mediodia" y "Tarde" como "Manana"; desde JSON se perdían además el resultado y el clima, desde HTML el resultado, y desde TXT el comentario empezaba con "Atajaste:". Los partidos que ya se importaron así hay que corregirlos a mano, porque no se distinguen de los demás.
- **Torneos y equipos no quedan a medias.** Cargar un resultado, finalizar o eliminar un torneo y eliminar un equipo guardan todos sus pasos o ninguno.
- **Marcar o eliminar una notificación que no existe lo avisa.**
- **Cambiar o quitar la contraseña de una cuenta que ya se borró avisa que no se pudo.** Decía que había salido bien sin guardar nada.
- **El backup automático se hace.** Aunque estuviera activado y ya tocara, no se creaba nunca.
- **Se puede importar una base externa y el `partidos.json` del móvil.** Las dos opciones pedían la ruta completa del archivo, pero rechazaban `:`, `/` y `\`, así que era imposible escribirla. Lo mismo pasaba con la dirección de un video o una foto en Multimedia.
- **Si la base está ocupada, importar, crear una temporada y exportar todo avisan y no dejan nada a medias.** Antes el guardado podía quedar abierto y perderse lo que se cargara después, hasta cerrar el programa.
- **Las coordenadas de una cancha conservan el signo.** Al cargar la latitud y la longitud por separado, "-34,6" se guardaba como "34,6", y con tres o más decimales se rechazaba. Conviene revisar las canchas cargadas de esa manera.
- **Un precio negativo se vuelve a preguntar.** "-5" se guardaba como 5. Tampoco se acepta un precio de más de 21.474.836, que quedaba guardado como un número sin sentido.
- **El resumen mensual de temporada ya no intercambia ingresos y gastos.** Para corregir un resumen guardado, hay que generarlo de nuevo.
- **Los resúmenes de temporada cuentan solo los partidos jugados.** Los pendientes sumaban como empates 0 a 0, y un empate daba un punto también a los equipos que no habían jugado.
- **Logros no falla con camisetas de nombre muy largo.** Podía cerrarse el programa si el nombre venía de una importación.
- **Importar un texto demasiado largo lo recorta.** Antes quedaba vacío.
- **Importar camisetas desde HTML ya no crea camisetas de más.** Las estadísticas de cada fila se tomaban como si fueran otras camisetas.
- **Importar desde HTML respeta los nombres con `&`, comillas o `<`.** Antes "Norte & Sur" volvía como "Norte &amp;amp; Sur" y se creaba una cancha nueva. Los nombres que ya quedaron mal guardados hay que corregirlos a mano.
- **Crear un equipo desde un torneo y elegir "Volver" ya no dice "creado exitosamente".** Tampoco muestra un número de equipo equivocado al crearlo.
- **Las bases de la versión 2.x vuelven a abrirse.** Faltaba agregar dos datos a la tabla de lesiones y el programa se cerraba con error al iniciar. Tus partidos, camisetas y lesiones se conservan.
- **Las planillas ODS y XLSX se pueden abrir.** Los archivos salían incompletos y ni Excel ni LibreOffice los reconocían. Ahora llevan todas sus partes, y los números quedan como números.
- **"Generado" muestra la fecha de hoy** en los resúmenes de temporada y en la exportación completa a Markdown; antes mostraba la fecha en que se compiló el programa.
- **CSV con comas y comillas.** Un nombre o una nota con comas corría las columnas del archivo. Ahora esos textos van entre comillas, y al importar vuelven iguales. Los archivos del partido con más o menos goles y asistencias incluyen el título de la columna "Atajaste".
- **Importar camisetas conserva el nombre completo.** Desde CSV y TXT se cortaba en el primer espacio: "Roja manga larga" quedaba como "Roja".
- **Récords en HTML y JSON** muestran bien los nombres con comillas, `<` o `&`.
- **Muchos recordatorios repetidos a la vez** (más de 16) ya no pueden copiar datos equivocados al generar el siguiente.
- **Borrar la cuenta borra sus archivos** aunque hubiera una consulta en curso al cerrar.
- **Eliminar una temporada o crear un partido avisa si no se pudo guardar.** Con la base ocupada o el disco lleno decía que había salido bien.
- **Se quitó el filtro por formación** de los filtros avanzados: los partidos no guardan la formación y la búsqueda siempre daba error.
- **El programa ya no queda trabado si se cierra la entrada.** En 43 pantallas (crear partido, registrar comida, comparar camisetas, cambiar la contraseña y otras), si la entrada se cerraba mientras pedían un dato, la pregunta se repetía sin fin. Ahora el programa se cierra solo y no guarda registros a medio cargar.
- **Al cambiar el idioma, el menú Ajustes muestra bien sus opciones.** Después de pasar a inglés, "Usuario" aparecía como "Tournaments" y otras opciones también cambiaban de nombre hasta volver a entrar.
- **Exportar las estadísticas por mes a JSON y HTML libera la consulta.** Quedaba abierta hasta cerrar el programa.
- **Pantallas y exportaciones que siempre fallaban.** Unas 30 consultas pedían datos con un nombre equivocado y mostraban un error o una lista vacía. Funcionan ahora: buscar partidos por camiseta y por cancha, la búsqueda global de equipos, camisetas y bienestar, las estadísticas de lesiones, las correlaciones y partidos fuera de lo común, la comparación de torneos, las alertas de alimentación y de lesiones, la comparación de entrenamiento y alimentación con el rendimiento, y exportar temporadas, equipos, canchas, camisetas, lesiones y torneos a ODS, XLSX y Markdown.
- **Los recordatorios se guardan siempre.** Se escribían en una carpeta `Importaciones` relativa a donde se abría el programa, y si no existía no se guardaba nada. Ahora van a la carpeta de datos; si ya tenías el archivo anterior, se sigue usando.
- **Los recordatorios que se repiten ya no saltean días ni se duplican.** Uno diario que llevaba varios días sin abrirse podía no aparecer hoy. Uno mensual del día 31 pasa al último día en los meses más cortos.
- **Exportar recordatorios incluye la nota y la temática.** Salían vacías si el recordatorio tenía fecha. "Reemplazar" al importar reemplaza de verdad, sin mezclar con los que había.
- **"Hasta" incluye el último día.** Los filtros de partidos y la comparación entre dos períodos dejaban afuera los partidos jugados en la fecha final.
- **Se pueden adjuntar estudios a un control médico.** Siempre respondía "Formato no soportado".
- **Importar lesiones funciona.** Se descartaban todas y decía que ya existían. Al importar estadísticas desde TXT tampoco se reconocía la camiseta si había un espacio después del nombre.
- **Equipos con más de 11 jugadores no cierran el programa** al modificarlos. Además, elegir un capitán se lo quita al anterior, un jugador puede conservar su propio número y no se acepta un nombre vacío.
- **Torneos:** el resultado de un partido se carga una sola vez (la segunda volvía a sumar puntos y goles), no acepta goles negativos, cada equipo aparece con su nombre (a veces se mostraba dos veces el mismo) y el torneo necesita un nombre.
- **El resumen de temporada cuenta bien.** Los goles se multiplicaban por la cantidad de lesiones, y se contaban lesiones de otras temporadas.
- **El ranking de canchas exportado promedia bien.** Un partido con dos lesiones contaba dos veces en el rendimiento de la cancha.
- **Los promedios de las estadísticas generales se exportan con decimales.** 7,5 salía como 7.
- **"Más antiguo primero" y "Más reciente primero"** estaban invertidos en el listado de partidos.
- **Análisis:** la evolución mensual, el mejor y peor mes y las comparaciones por época del año cuentan los partidos con fecha `dd/mm/aaaa`; "Fin de año" dice Jul-Dic, y sin partidos avisa en lugar de mostrar ceros.
- **Direcciones web, correos y notas de una tienda** aceptan todos los caracteres, como `:` y `/`.
- **Deshacer es más seguro.** Un archivo de historial modificado a mano no puede ejecutar órdenes en la base, y un registro muy grande ya no se guarda cortado.
- **Restablecer los ajustes también vuelve al español**, y una cancha creada con el alta simple guarda 1 cancha en lugar de 0.
- **Exportar sin datos ya no deja memoria ocupada.** Pasaba con camisetas, equipos, torneos, temporadas y bienestar si no había nada que exportar o no se podía crear el archivo. Eran unos bytes por vez.

### Desarrollo
- **Code::Blocks copia los idiomas junto al `.exe` en cada compilación.** `bin/Debug/langs` podía quedar viejo y el menú mostraba claves como `menu_racha`. `test_lang_flujos` comprueba que no falte ninguna clave en español ni en inglés.
- **Presentación del proyecto en diapositivas.** La carpeta `presentacion/` explica con Slidev qué hace la app, cómo está construida y cómo se prueba. Se abre con `npm install` y `npm run dev`.
- **Videos y documentación actualizados a la 4.9.** El README y el manual en HTML vuelven a coincidir con sus `.md`.
- **Code::Blocks compila con UCRT64, igual que el instalador.** Con MinGW64 (`msvcrt`) cada letra era una escritura en la consola: listar camisetas tardaba unos 450 ms y ahora 9. Hay que copiar los archivos de `codeblocks/` como explica el README.
- **El CI de Linux vuelve a pasar.** `test_arranque` abría la app varias veces en el mismo proceso y encontraba tomado el candado de la vez anterior; con ASan, `test_lang_flujos` no llegaba a simular la falla de lectura porque glibc cambia `fread` por `__fread_chk`.
- **Los dos últimos avisos de fiabilidad de SonarCloud, resueltos.** Si faltaba memoria al listar las versiones para descargar, quedaban punteros ya liberados; nada los usaba.
- **Las suites largas ya no se cuelgan en Linux.** Esperaban de verdad los segundos de cada partido simulado, una y otra vez. También se corrigió una comprobación de rutas y una falsa fuga de memoria de la revisión semanal.
- **La mutación semanal vuelve a correr en Linux.** Buscaba las pruebas internas, que solo se compilan en Windows.
- **Avisos de SonarCloud y CodeFactor de las pruebas internas resueltos.** Se quitó código sin uso y se separaron asignaciones, declaraciones y condiciones con efectos. Los que no son errores llevan el motivo al lado.
- **Pruebas internas por módulo.** Los `test_interno_<módulo>` incluyen el `.c` entero para llegar a sus funciones `static` y simular errores de Windows (`tests/helpers/interno.h`). Solo se compilan en Windows.
- **Barrido completo de fallas.** `test_barrido_fallas` repite cada acción de cada menú haciendo fallar, de a una, cada consulta, cada reserva de memoria y cada uso de un archivo. `test_barrido_flujos` hace lo mismo al abrir y actualizar una base desde cada versión, copiarla, restaurarla, entrar y sincronizar, y comprueba que los datos sigan estando.
- **El arranque completo y la consola de Windows se prueban.** `test_arranque` ejecuta `main()`; `test_consola` usa una consola simulada para los colores, la letra y la limpieza de pantalla.
- **La prueba de mutación corre solo las pruebas que pasan por la línea cambiada.** `-modulos todos` recorre toda la app, `-repetir` vuelve sobre los errores que nadie detectó, y `-informar` rehace el informe de cobertura sin correr las pruebas.
- **`db_savepoint_cerrar`** (`utils.h`) cierra un SAVEPOINT revisando que se haya guardado.
- **Finanzas y equipos, mejor comprobados.** Las pruebas ahora miran los totales, los límites del presupuesto, los archivos exportados, los capitanes y el partido simulado: detectan 89 de 150 errores puestos a propósito, contra 63 de antes.
- **Piloto de Mull.** La revisión semanal se puede correr a mano con otra herramienta de mutación, solo en Linux y solo sobre finanzas, para ver si encuentra algo que la propia no ve.
- **Prueba de ida y vuelta de partidos.** Exporta partidos con textos al azar a CSV, JSON y HTML, los vuelve a importar y comprueba que queden iguales, incluidos el resultado, el clima y la franja del día.
- **Unity 2.7.0 oficial.** `tests/unity` tenía una versión intermedia modificada a mano; ahora son los archivos publicados, sin cambios, y las pruebas pueden comparar números `double`.
- **AFL++ puede compilar en la revisión semanal.** El plugin de GCC del paquete exige la misma compilación exacta de GCC y Ubuntu ya la había actualizado. Ahora usa el clang 21 del que depende el paquete, en Ubuntu 26.04.
- **El ejecutor de pruebas entiende CMake 4.5,** que cambió el resumen de `ctest`. La cobertura semanal fallaba por eso.
- **La prueba del calendario ya no depende de la hora.** Fallaba los días 29 y cuando el reloj marcaba 29.
- **LeakSanitizer, en su primera corrida, encontró la fuga de las exportaciones.** Las tres suites que cortan pantallas a la mitad corren sin buscar fugas; las de los menús las busca `test_fugas`.
- **Valgrind sin falsas alarmas.** La terminal simulada de las pruebas dejaba datos sin inicializar, y una prueba comprueba algo que Valgrind no puede ver.
- **Avisos de SonarCloud y CodeFactor resueltos.** Se dividieron las funciones con más de 15 caminos (`crear_partido`, `crear_lesion`, la restauración de bases, la sincronización y el ejecutor de pruebas) sin cambiar lo que hacen. Los avisos que no son errores llevan el motivo al lado (`NOSONAR` o `Flawfinder: ignore`).
- **ASan y UBSan en cada PR,** con las suites rápidas en Linux. Antes corrían solo una vez por semana.
- **La prueba de rendimiento mide importar partidos nuevos.** Solo importaba partidos que ya existían, diez veces más rápido que el caso real.
- **Se quitaron unas 2.500 líneas que ningún menú podía ejecutar,** entre ellas un segundo sistema de contraseñas, anterior al actual, y las exportaciones de un solo formato. Las encontró el enlazador (`-ffunction-sections` con `--print-gc-sections`). Las tablas y columnas viejas siguen en la base.
- **Los usuarios y las contraseñas están en `usuarios.c`.** Salieron de `utils.c`, que pasó de unas 6.100 líneas a 4.400. El código no cambió.
- **`undo_borrar_fila`** (`undo.h`) borra una fila sin dependientes y la anota para Deshacer.
- **`foreign_keys` está activado** en todas las conexiones de la app. Un cambio de esquema tiene que subir `DB_VERSION_CURRENT`, porque una base al día no se revisa al abrir; `test_esquema` falla si se olvida.
- **`db_stmt_ejecutar`, `db_ejecutar_por_id` y `db_ejecutar_todas_por_id`** (`utils.h`) ejecutan, liberan y avisan si no se guardó. `test_base_falla` recorre todos los menús con la base en solo lectura y falla si alguna pantalla dice que guardó.
- **Una prueba escribía en los datos reales, corregido.** Desde el 23/12, `test_inicio_sesion` vaciaba `users.db` (la lista de usuarios) de quien la corriera en Windows; las bases de partidos no se tocaban. Ahora todas las pruebas quedan encerradas en su carpeta y el ejecutor falla si cambia un archivo personal.
- **Documentación de pruebas** en `docs/testing/`: arquitectura, guía, auditoría, cuellos de botella, comparación de lenguajes, rendimiento, informe y matriz de cobertura. La revisión semanal suma mutación.
- **Pruebas donde no había.** El actualizador (`test_actualizador`), los límites de cada rango (`test_casos_limite`), la recuperación de datos y el clima ya jugado (`test_caminos_criticos`), y todos los menús con consultas que fallan (`test_consulta_falla`).
- **El ejecutor de pruebas** corre una suite sola (`go run -C tests/qa . unit`), se detiene en la primera falla con `-cortar`, informa las pruebas ignoradas y ya no muta código de otra plataforma.
- **Las herramientas de prueba pasaron de Python a Go.** `go run -C tests/qa . quick|standard|full|nightly` reemplaza a los scripts anteriores. La cobertura se lee directamente de `gcov`: ya no hacen falta Python ni gcovr.
- **Los números muy grandes o muy chicos en un menú ya no desbordan** al elegir un capitán, un jugador, un tipo de gasto o un dato de la cancha. El resultado no cambia. Los mensajes de error de dos exportaciones a TXT nombran el archivo correcto.
- **Los números al azar ya no dependen de un desplazamiento sin definir en C.** Lo encontró UBSan en `random_utils.c`; estaba también en el simulador de partidos. El resultado no cambia. También encontró un tipo equivocado en la llamada que descarga las actualizaciones.
- **Suites de prueba separadas.** `tests/` se organiza por tipo de prueba y cada suite se corre sola con `ctest -L <suite>` o con el objetivo `test-<suite>`. Los tests ya no escriben en AppData ni en Documentos: trabajan en `sandbox/` dentro de la carpeta de compilación.
- **Recorrido automático de todos los menús.** `test_recorrido_menus` ejecuta más de 500 opciones con entradas válidas, inválidas y cerradas, y comprueba que ninguna deje la base dañada, consultas o archivos abiertos, ni se quede esperando para siempre.
- **Pruebas por módulo, regresiones y fuzzing.** Cada defecto de esta versión tiene su prueba en `tests/regression/`. Los importadores, la sincronización, el clima y los archivos guardados se prueban además con archivos dañados al azar (`tests/fuzz/`).
- **Un solo comando para las pruebas.** `go run -C tests/qa . quick|standard|full|nightly` compila, prueba, analiza y deja el reporte en `build/qa/reporte.md`. Suma análisis estático, sanitizers, cobertura, libFuzzer, rendimiento con línea de base y pruebas de mutación. `tests/instalar_herramientas` trae lo que falta. La guía está en `docs/testing/`.
- **Revisión semanal en GitHub** (`calidad.yml`): suites largas, sanitizers, Valgrind, cobertura y AFL++ en Linux. Cada PR sigue corriendo solo las suites rápidas.
- **Pruebas de fallas.** Suites nuevas de base dañada o bloqueada, disco lleno, falta de memoria, fugas, varios procesos a la vez, textos maliciosos, mucha carga y diferencias entre sistemas.

## [4.8.1] - 2026-12-23

### Corregido
- **El modo Personalizado funciona.** Al cambiar de modo, elegir qué menús mostrar o cambiar el idioma, el menú principal se actualiza al volver: antes había que cerrar y abrir el programa. Torneos ya se puede mostrar (se marcaba pero nunca aparecía). Volver a elegir el modo Personalizado conserva los menús que se habían ocultado, en lugar de habilitarlos otra vez. Ajustes ya no figura en la lista, porque siempre está visible.
- **El instalador de Windows trae todas las pantallas.** El primer instalador de la 4.8.0 se había compilado en modo de prueba: no abrían la lista de menús del modo Personalizado ni "Ajustes > Actualizar", y no se ofrecía restaurar la copia de seguridad al iniciar. Si tienes esa versión, el aviso de versión nueva aparece pero no se puede actualizar desde el programa: descarga `MiFutbolC_Setup.exe` desde la página de releases e instálalo encima. Los datos se conservan.

### Desarrollo
- **CMake compila los tests con su propia copia del código.** Con `MIFUTBOLC_BUILD_TESTS=ON`, `MiFutbolC` ya no se compila con `UNIT_TEST`.
- **Videos de presentación y tutorial actualizados a la 4.8.** Muestran la versión, los datos del proyecto y las opciones nuevas, como comparar dos años. `VIDEOS.md` enlaza solo los archivos de la carpeta `videos/`: se quitaron las copias incrustadas, que eran viejas.

## [4.8.0] - 2026-12-23

### Agregado
- **Comparar años.** En Estadísticas > Generales > Por Anio, "Comparar dos años" pone lado a lado partidos, goles, asistencias, victorias, empates, derrotas, efectividad, rendimiento y partidos con cada camiseta, con la diferencia. Con Enter compara el año en curso con el anterior, y avisa que el año en curso todavía no terminó.

### Cambiado
- **"Por Anio" muestra todos los años en una tabla.** Cada año tiene sus partidos, goles, asistencias, goles por partido, efectividad y rendimiento. "Ver un año" muestra cuántos partidos se jugaron ese año, sobre el total, y cuántos con cada camiseta. La tabla de años que estaba en Carrera Futbolística > Resumen de Carrera pasó a esta pantalla, para no tener lo mismo en dos lugares. También se corrigió el año, que se leía mal y aparecía como "0-01".
- **La contraseña y la sesión de sincronización quedan menos expuestas.** Al sincronizar, la sesión ya no va en la línea de comandos de `curl`, que otros programas del equipo podían leer: se pasa en un archivo temporal que se borra al terminar. En Linux, ese archivo y el que lleva la contraseña al iniciar sesión solo los puede leer el propio usuario; antes el de la contraseña lo podía leer cualquier usuario del equipo.
- **Contraseñas guardadas de forma mucho más segura.** Se guardan con PBKDF2-HMAC-SHA256 (600.000 iteraciones) en lugar del cálculo rápido anterior, que se podía adivinar por fuerza bruta si alguien copiaba la base. No hace falta hacer nada: la contraseña de cada perfil se actualiza sola la próxima vez que se inicia sesión. Iniciar sesión tarda alrededor de medio segundo más. Después de ese primer inicio de sesión, una versión anterior de MiFutbolC ya no reconoce la contraseña de ese perfil.
- **Las contraseñas no quedan en memoria.** Después de iniciar sesión, crear un usuario, cambiar o quitar la contraseña, o entrar a la sincronización, la contraseña escrita se borra de la memoria del programa.
- **Calendario y botines más rápidos con muchos partidos.** Buscar los partidos de un mes o de un día en el Calendario, y contar los partidos de un botín, ya no recorre todos los partidos: usa un índice. Con 5.000 partidos, el mes pasa de 0,55 ms a 0,05 ms y el botín de 0,58 ms a 0,02 ms.
- **Subir datos nuevos al sincronizar es unas 5 veces más rápido.** Un partido, camiseta, cancha o botín que todavía no se subió nunca se envía en una sola petición al servidor en lugar de dos: ya no se pregunta antes si existe, y esa pregunta era la petición lenta. Con 100 partidos nuevos y un servidor local, la sincronización pasa de 27 segundos a 6. Si ya estaba en el servidor (por ejemplo, porque se cortó la conexión justo después de subirlo), el servidor lo rechaza sin pisar nada y se concilia como antes, con la misma detección de conflictos.

### Corregido
- **El resumen general muestra la versión correcta.** El pie del HTML y del Markdown decía siempre "v4.3".
- **Las estadísticas por fecha agrupan bien los partidos.** "Por Mes", mejor y peor temporada, y las estadísticas por día de la semana leían mal la fecha: mostraban meses y años sin sentido o dejaban todos los días en 0. También se corrigieron las exportaciones por mes, por año y de récords. La exportación por mes ahora muestra el mes como `2026-10`, ordenado del más nuevo al más viejo. "Peor día de la semana" ya no elige un día en el que nunca se jugó.
- **El Entrenador IA vuelve a usar las fechas.** "Evaluar decision pasada" compara los partidos y las lesiones de los 14 días anteriores y posteriores, y se muestran las alertas por día de la semana y por tendencia negativa, que nunca aparecían.
- **El Entrenador IA cuenta las derrotas.** Buscaba un código de resultado equivocado y siempre mostraba 0. Ahora "Evaluar decision pasada" las muestra, y la racha de derrotas influye en los consejos, el riesgo de lesión y la probabilidad de victoria.
- **Importar partidos convierte las fechas `dd/mm/aaaa`.** Se guardaban tal como venían en el archivo y esos partidos quedaban desordenados en los listados. Tampoco se duplica un partido que ya estaba guardado con el otro formato.
- **Las lesiones se ubican bien en el tiempo.** Lesiones por mes, tiempo entre lesiones, diferencias entre lesiones, resumen mensual de la temporada y rendimiento antes y después de una lesión (también en la exportación) daban resultados equivocados o 0 según cómo estuviera guardada la fecha.
- **El informe personal mensual en PDF incluye el resumen de partidos del mes.** Antes esa parte fallaba.
- **En Windows no se puede ejecutar un `curl.exe` ajeno.** La sincronización, el clima y la búsqueda de actualizaciones usan siempre el `curl.exe` de Windows (`System32`). Antes, si había otro `curl.exe` en la carpeta actual o junto al programa, se podía ejecutar ese. Hace falta Windows 10 (versión 1803) o posterior, que ya lo trae: en un Windows más viejo, estas funciones dejan de estar disponibles aunque se haya instalado `curl` aparte.
- **Importar una base externa ya no puede corromper la base actual.** Antes, "Importar DB externa (PC/Movil)" escribía el archivo encima de la base que el programa tenía abierta y borraba sus archivos de diario; los cambios recientes de esa base podían volver a aplicarse sobre la importada. Ahora se importa igual que al restaurar un backup: se valida el archivo y se copia con SQLite, y si no es una base válida la actual no se toca.
- **Una copia que falla deja el archivo anterior intacto.** Restaurar un backup sin la base abierta, importar o exportar la base sin conexión y copiar imágenes escriben primero un archivo temporal y reemplazan el destino solo si la copia terminó bien. Antes, con el disco lleno o un error de escritura, el destino quedaba cortado y se informaba éxito.
- **Recordatorios, historial de backups y deshacer no se pierden si falla el guardado.** Se escriben primero en un archivo temporal y reemplazan al anterior solo si se guardaron enteros. Antes, un error de escritura dejaba el archivo cortado: los recordatorios o la lista de backups aparecían vacíos. Si falta memoria al guardar recordatorios, el guardado se cancela y se avisa, en lugar de guardar la lista sin algunos de ellos.
- **Las exportaciones avisan si el archivo no se pudo escribir.** Con el disco lleno o un error de escritura, exportar a CSV, TXT, JSON, HTML, ODS o PDF mostraba "Archivo exportado" aunque el archivo quedara cortado. Ahora se muestra un error, y un reporte que no se pudo escribir no aparece en el historial de reportes generados. El informe PDF también avisa si no pudo agregar una página por falta de memoria, en lugar de generarse sin ella.
- **Las actualizaciones comprueban el instalador antes de ejecutarlo.** Al buscar actualizaciones o elegir una versión, el instalador descargado se compara con el SHA-256 que GitHub publica para esa release. Si no coincide (descarga cortada o dañada) o la release no lo publica, se borra y no se ejecuta. Antes se ejecutaba cualquier archivo descargado.
- **"Exportar todo" ya no dice "completada" si un archivo falló.** Las opciones que exportan varios archivos de una vez (todo, todo en JSON o CSV, camisetas, partidos, récords y el resto) terminaban con "Exportacion completada" aunque algún archivo no se hubiera podido crear o escribir. Ahora dicen cuántos archivos quedaron sin escribir. También avisan los archivos que antes fallaban sin mostrar nada (partido con más goles, más asistencias y similares).
- **Los récords de goles y de asistencias se exportan a CSV.** "Record de goles" y "Record de asistencias" en CSV siempre fallaban con "Error al crear el archivo" porque la ruta se armaba dos veces y quedaba vacía. Ahora se escriben en la carpeta de exportación como el resto.
- **La sincronización funciona con espacios en la carpeta del usuario.** En Windows, si la carpeta temporal tenía espacios (por ejemplo `C:\Users\Juan Perez`), subir datos fallaba porque la ruta del archivo a enviar se cortaba. Tampoco se envía un cuerpo incompleto si no se pudo escribir ese archivo.
- **Números escritos a mano sin valores absurdos.** Un número enorme como `1e999` ya no se guarda como infinito: en montos y precios se vuelve a pedir. En el día nutricional, un peso no válido o negativo no se guarda (con aviso); en la ficha de salud, una altura o un peso no válidos o negativos quedan en 0. Un entero que no entra (por ejemplo, `99999999999` en la identidad de carrera) deja el valor anterior.
- **No se guarda una contraseña con una sal predecible.** Si el generador aleatorio del sistema falla, crear un usuario, poner o cambiar la contraseña ya no usa una sal hecha con el reloj y la hora (predecible, y repetida entre usuarios creados en el mismo segundo): la contraseña no se guarda y la operación falla.
- **El inicio de sesión no entra a otro perfil si falla.** Si el nombre del usuario no se pudo usar como perfil, antes se entraba igual con el perfil anterior (al arrancar, la base compartida `mifutbol.db`). Ahora se muestra un error y no se entra.
- **Iniciar sesión en la sincronización con otra cuenta no saltea registros.** Si no se pueden reiniciar los cursores de la cuenta anterior, la sesión nueva no se guarda y se muestra un error; antes la primera bajada de la cuenta nueva podía saltearse registros.
- **Números fuera de rango al importar o sincronizar.** Un archivo importado o una respuesta del servidor con un número enorme (por ejemplo `99999999999` goles) ya no produce un valor impredecible: se toma como 0 al importar, o como dato faltante al sincronizar.
- **Se puede escribir con ñ y tildes.** El comentario personal del partido y el resto de los textos y nombres que se cargan por teclado (canchas, equipos, notas, etc.) aceptan `ñ`, `Ñ` y vocales con tilde o diéresis. Antes, "Mejor Partido del Año" se rechazaba con "Caracteres no permitidos".
- **"Obtener Clima Historico" dice qué partidos quedaron sin clima.** Por cada partido que no se pudo actualizar muestra su ID y el motivo (la cancha no tiene coordenadas, la fecha no es válida, falló la conexión o no se pudo guardar), y al final la lista de IDs que faltan. Antes solo decía "0/1 partidos actualizados" y, si no se actualizaba ninguno, culpaba siempre a la conexión.

### Desarrollo
- **`Makefile` e `Instalador-Linux.sh` vuelven a compilar.** Seguían en C11 y pedían libharu, zlib y libpng, que el proyecto ya no usa. Ahora usan C23, solo necesitan GCC 14 o más y el CI los prueba en Linux. `Instalador-Linux.sh` busca `gcc-14` o posterior si el `gcc` del sistema es más viejo. En Code::Blocks, el perfil Release también pasa a C23.
- **Compilación manual documentada de nuevo.** Los comandos de `gcc` del README y del manual no incluían 50 archivos y no compilaban. Ahora toman todos los `.c` de la raíz, con C23.
- **Validación de texto en un solo lugar.** `input_string` e `input_string_extended` usan `texto_permitido` en vez de repetir el mismo bucle (S886), y hay pruebas de los signos que acepta cada una. La prueba de "Evaluar decision pasada" ya no depende de la zona horaria del equipo.
- **Release con protección contra desbordes de buffer.** El core, las bibliotecas incluidas y el ejecutable se compilan con `-fstack-protector-strong` y `_FORTIFY_SOURCE=3`: si algo escribe fuera de un buffer, el programa se corta en lugar de seguir con la memoria dañada. El target Release de Code::Blocks lleva las mismas opciones.
- **Cumpleaños de jugadores:** el texto "En N dias" se arma con el número (antes habría salido `En %d dias`) y una fecha sin día ya no usa un valor sin inicializar. La opción sigue sin mostrar jugadores, porque la app todavía no guarda la fecha de nacimiento.
- **Sin issues abiertos en SonarCloud ni CodeFactor.** Los bucles de intentos de contraseña y de bloques de PBKDF2 prueban solo su contador (S886), la ampliación de la lista de uuids de sync sale a `ampliar_uuids` (S924) y el armado del cuerpo de subida a `armar_cuerpo_subida` (complejidad de `subir_uno` 16 → 15). No cambia el comportamiento.
- **Proyecto de Code::Blocks al día.** `MiFutbolC.cbp` incluye `pbkdf2_sha256.c` (sin él, el build del IDE no enlazaba el nuevo hash de contraseñas) y `export_partidos_helpers.h`.
- **Sin `atoi` ni `atof`.** Todo número leído de texto pasa por `texto_a_int` o por el nuevo `texto_a_double`, y los dos buffers que se duplican (lista de uuids de sync y salida de `curl`) calculan su tamaño con `ckd_mul`.
- **El proyecto compila con C23.** Se necesita GCC 14 o más; el CI de Linux instala `gcc-14`. `db_prepare_stmt`, `preparar_stmt`, `sync_http_request` y `sync_http_auth` llevan `[[nodiscard]]`, así que el compilador avisa si se ignora su resultado. Los parámetros sin usar se marcan con `[[maybe_unused]]` en lugar de `(void)x;` o `__attribute__((unused))`.
- **Más funciones con `[[nodiscard]]` (C23).** `db_init`, `db_set_active_user`, `db_backup_a_archivo`, `set_user_password`, `sync_init_db`, `sync_queue_enqueue_all`, `sync_sql_ejecutar`, `sync_agregar_columna`, `texto_a_int` y `app_executar_captura`: el compilador avisa si se ignora su resultado. Los seis lugares que lo ignoraban ahora lo revisan, y `sync_config_set` deja el error en el log.
- **Tamaños de buffer comprobados al compilar.** `static_assert` (C23) verifica que el hash PBKDF2 más largo posible entra en `AUTH_HASH_SIZE` y que `SYNC_UUID_SIZE` alcanza para un uuid; si alguien los achica, el programa no compila en lugar de fallar al iniciar sesión o al sincronizar.
- **`strdup` estándar (C23).** Se usa el `strdup` de `<string.h>` en todas las plataformas: se quitan `_strdup`, la macro `STRDUP` de `db.c` y la copia propia de `compat_port.h`.
- **Arreglos que crecen sin desbordarse.** Los recordatorios, los consejos del entrenador y el clima diferido calculan la nueva capacidad con `ckd_mul` (`<stdckdint.h>`, C23). La agenda de recordatorios ya no anota una capacidad mayor si `realloc` falla.
- **Documentación web más legible.** El texto de los botones azules desaparecía al pasar el mouse, y los números verdes, amarillos y celestes se leían mal en modo claro.

## [4.7.0] - 2026-12-09

### Agregado
- **Colores en toda la app.** El título va en un marco, los números de opción resaltados, los mensajes en verde (éxito), rojo (error) o amarillo (aviso) y con un símbolo. Los resultados de los partidos, los gráficos, las finanzas (ingresos y gastos), el estado de las lesiones y los tres primeros puestos de los rankings también llevan color. En los listados de Camisetas y Canchas, victorias, empates y derrotas van en verde, amarillo y rojo, y la camiseta más efectiva en magenta. El color nunca reemplaza al texto.
- **Barras de avance** en Logros, presupuesto, progreso del jugador y ranking de camisetas, y barras de progreso al exportar todo, importar y sincronizar.
- **Racha en el inicio:** los resultados de los últimos 5 partidos (por ejemplo `V V E D V`, el último a la derecha), sin contar entrenamientos.
- **Ajustes > Accesibilidad > Colores** los apaga o enciende. También se apagan con la variable `NO_COLOR` o si la salida va a un archivo.
- **Ajustes > Accesibilidad > Color de acento:** el celeste de los títulos, los marcos, los números de opción y las barras se puede cambiar por azul, violeta, verde, amarillo o blanco. Cada color se ve de muestra en el menú, queda guardado y "Restablecer" vuelve al celeste. "Ver configuración actual" muestra el elegido.
- **Modificar Partido muestra los datos actuales.** Al elegir el partido aparece una ficha con cancha, fecha, goles, asistencias, resultado, diferencia de gol, camiseta, clima, franja, precio y comentario. Cada campo muestra su valor actual ("Actual: X") antes de pedir el nuevo.
- **Eliminar Partido ofrece borrar el gasto asociado.** Si el partido tiene un gasto de cancha en Finanzas, se pregunta si también se borra (por defecto se conserva). Las dos cosas se borran juntas o no se borra ninguna.
- **Tests de Modificar Partido** (`tests/test_partido_modificar.c`, 14 casos). Cubren la diferencia de gol, el guardado con chequeo, la sincronización con Finanzas, el reencolado del clima y la eliminación con gasto. También recorren el menú de Modificar Partido de punta a punta, con entradas simuladas.
- **Sincronización de canchas, camisetas y botines.** Además de los partidos, ahora se sincronizan con PocketBase las canchas, las camisetas y los botines, y se comparten con MiFutbolC#, MiFutbolMobile y MiFutbolR. El partido apunta a su cancha, camiseta y botín por un identificador estable: si alguno todavía no llegó, queda pendiente y se asigna solo en una sincronización posterior.
- **Los borrados también se sincronizan.** Borrar una cancha, camiseta, botín o partido lo borra en los demás dispositivos. Si el registro todavía está en uso (por ejemplo, una cancha con partidos), se desactiva en lugar de borrarse.
- **Botín en Modificar Partido.** Nueva opción "16) Botin" para cambiar el botín del partido (muestra el actual; 0 cancela). La ficha del partido muestra el botín, y "Modificar Todo" también lo pide (0 deja el partido sin botín).
- **El instalador incluye todos los PDF de la documentación:** además del Manual de Usuario y el README, ahora instala `VIDEOS.pdf` y `CHANGELOG.pdf` en la carpeta del programa.

### Cambiado
- **Arranque más rápido:** la copia de seguridad del inicio tarda cerca de la mitad, y la búsqueda de actualizaciones ya no hace esperar (el aviso sale en el menú principal).
- **Marcos y símbolos según la consola (Windows):** se usan caracteres Unicode solo si la consola está en UTF-8 y su fuente los tiene; los emojis, solo en Windows Terminal y VS Code. Si no, se usa texto simple. Al salir, la consola queda como estaba.
- **Calendario:** el día de hoy y los días con partido o finanzas van con color, y los partidos se marcan con una `P`.
- **Fecha y hora al modificar:** se valida el formato (`dd/mm/aaaa hh:mm`), Enter usa la fecha y hora actual, y la franja horaria se recalcula sola.
- **"Modificar Todo" pasa a llamarse "Modificar Todo (datos principales)".** Ahora pide la diferencia de gol, valida los rangos y calcula la franja desde la hora en vez de preguntarla.
- **Cambiar el resultado** ajusta el signo de la diferencia de gol: positiva en una victoria, negativa en una derrota y 0 en un empate.
- **Cambiar el precio** actualiza el gasto del partido en Finanzas: lo crea si el precio pasa de 0 a más, lo actualiza si cambia y lo borra si pasa a 0.
- **Cambiar la fecha o la cancha** vuelve a pedir el clima real a Open-Meteo, si la cancha tiene coordenadas y el modo no es simple.
- **Cambiar la cantidad de goles o asistencias:** si pasa a 0, el detalle se limpia; si cambia, se ofrece volver a cargarlo.
- **Camiseta al modificar:** si el ID no es válido vuelve a preguntar, igual que la cancha; 0 cancela.
- **Eliminar Partido:** 0 cancela y, si el partido no existe, el mensaje queda en pantalla.
- **Borrar una camiseta o una cancha con todos sus partidos** pregunta una vez si se borran también los gastos de cancha en Finanzas (por defecto se conservan). Si algo falla, no se borra nada y se muestra el motivo. Al reasignar los partidos de una camiseta, sus lesiones también pasan a la camiseta destino.
- **La sincronización usa el formato v2 del servidor MiFutbolServidor**, que no es compatible con el anterior. Hace falta el servidor actualizado. La primera vez, "Subir todo" envía el historial completo sin duplicar.
- **Sincronización (menú 25):** cada sincronización primero baja los cambios de los demás y después sube los propios. Si un mismo registro cambió acá y en otro dispositivo, queda como conflicto, y "Resolver conflictos" funciona para las cuatro entidades. La opción 4 pasa a llamarse "Subir todo (canchas, camisetas, botines y partidos)".
- **Modificar en Camisetas, Botines y Lesiones muestra los datos actuales.** Al elegir el registro aparece su ficha, y cada campo muestra su valor actual ("Actual: X") antes de pedir el nuevo. Eliminar Lesión también muestra la ficha antes de confirmar.
- **0 cancela** en todos los pedidos de Modificar de Camisetas, Botines y Lesiones (incluido "Modificar Todo" de una lesión), sin guardar nada.
- **Botín con nombre vacío:** al modificarlo, se vuelve a pedir el nombre en lugar de salir.
- **Lesiones:** los estados se muestran siempre con el mismo texto ("En tratamiento", "Recaída"…), y Modificar y Eliminar ya no piden un Enter de más después del listado.

### Desarrollo
- **El proyecto vuelve a compilar en Linux.** Las funciones POSIX (`strnlen`, `mkstemp`, `kill`…) quedan visibles con `-std=c11`, se enlaza `libm`, los tests ya no piden `bcrypt` fuera de Windows y se quitaron dos declaraciones que chocaban con la libc. El CI suma un job en Ubuntu que compila y corre los tests.
- `partido_simulador.c` incluye `<Windows.h>` con la mayúscula del SDK de Windows (aviso S3806 de SonarCloud).
- **`partido.c` dividido en partes** (de 6.916 a 2.600 líneas): el listado con filtros, Modificar Partido, el simulador, favoritos y etiquetas, y el menú "Último" pasan a sus propios archivos (`partido_listado.c`, `partido_modificar.c`, `partido_simulador.c`, `partido_tags.c`, `partido_ultimo.c`). Las ayudas compartidas van en `partido_internal.h`. No cambia el comportamiento; se quitó el guardado de simulaciones, que era código que nadie llamaba.
- El workflow de Claude ya no responde a comentarios generales de issues y PRs (`issue_comment`, trigger inseguro según CodeFactor). En un PR se lo llama desde una revisión o un comentario sobre el código, y en un issue desde el título o la descripción.
- Se resolvieron 6 avisos de CodeFactor: cuatro funciones demasiado complejas (partidos, carrera, exportación y sincronización) divididas en partes, y la importación de camisetas y estadísticas lee con formatos fijos, así se puede comprobar que no desborda. Nuevo test del parseo de camisetas.
- Se quitó la caché de consultas que nadie usaba (`db_prepare_cached`).
- Se resolvieron los avisos de SonarCloud y CodeFactor: funciones de la sincronización y de partidos divididas en partes más chicas, una sola lectura de fechas de partido, copias de texto con límite y acciones de GitHub con versión fija.
- **CI en GitHub Actions** (`.github/workflows/ci.yml`): compila y corre los tests en Windows (MinGW UCRT, como en desarrollo) en cada PR y en cada push a `master`, y avisa si un PR cambia código sin tocar este CHANGELOG.
- **Revisión de PRs con IA** (`.github/workflows/ai-pr.yml`): DeepSeek (OpenCode, agente `reviewer`) comenta cada PR. Claude Code revisa además los PRs de riesgo (más de 400 líneas o archivos que tocan datos del usuario) y responde a `@claude` cuando lo escribe el dueño del repo. La revisión de DeepSeek incluye también los issues de SonarCloud y CodeFactor del PR, cada uno marcado como real o falso positivo y con su solución. Si DeepSeek no puede revisar (por ejemplo, por falta de saldo) o está apagado (variable del repo `DEEPSEEK_ACTIVO` distinta de `true`), Claude hace la revisión completa y el PR no queda en rojo. Los agentes nunca hacen merge ni tocan `master`.
- **Agentes de OpenCode** (`.opencode/agents/`): `architect`, `developer` y `reviewer` ahora usan `deepseek-v4-pro` y tienen permisos reales. El revisor y el arquitecto no pueden editar; el desarrollador pide permiso para hacer push y crear PRs, y tiene bloqueados el merge, el push forzado y el push a `master`. Se versionan en el repo.
- **Memoria para agentes**: `AGENTS.md` (comandos y reglas del proyecto), `CLAUDE.md` y `docs/ai-memory/` (estándares, lecciones de revisión y bugs que se repiten).
- Se borró `process.h` de la raíz: tapaba al header del sistema y, con mingw-w64 más nuevo, `utils.c` no compilaba (`_spawnvp` y `_P_WAIT` sin declarar).
- Los tests de Modificar y Eliminar comparten `tests/test_guion.h` (correr un menú con un guion) en lugar de copiar el mismo código en cada archivo. Además se resolvieron los hallazgos de SonarCloud que dejaban la Quality Gate del PR en rojo (un falso positivo de puntero nulo en la sincronización, una URL `http://` en un test y un `while` con efecto lateral).
- Revisión de PRs: un comentario nuevo en el PR ya no cancela a mitad de camino el trabajo pedido con `@claude`.

### Corregido
- El aviso de versión nueva nunca aparecía, y Ajustes > Actualizar decía que ya estaba la última: no se entendían las etiquetas como `Version-4.6`.
- Si la copia de seguridad se cortaba a la mitad, se perdía la copia anterior. Ahora la anterior se reemplaza solo cuando la nueva está completa.
- Los montos negativos con grupos completos de tres cifras se veían mal: `-500` salía como `-.500`.
- El calendario nunca marcaba los días con partido ni los mostraba al ver un día, y el recuadro salía desparejo.
- Cambiar el tema, el idioma o cualquier otro ajuste borraba el botín predeterminado y el visor de imágenes elegido.
- Los temas Oscuro y Alto Contraste se veían casi ilegibles (gris sobre gris y amarillo sobre gris).
- En Windows, los caracteres especiales (marcos, acentos) podían verse como símbolos raros.
- Los minigráficos cortaban la línea en el valor más alto, y Logros mostraba códigos de color en consolas sin colores.
- Con la sesión de sincronización vencida, la sincronización terminaba sin bajar nada y sin avisar. Ahora se detiene antes de tocar nada y pide volver a iniciar sesión.
- Sincronización: "Iniciar sesión" rechazaba cualquier correo (no aceptaba la `@`) y "Configurar servidor" no dejaba escribir una URL (no aceptaba `:` ni `/`). Ahora se aceptan, y la contraseña se escribe oculta (con `*`) y admite símbolos.
- En Windows, algunos pedidos al servidor de sincronización fallaban por cómo se pasaban los encabezados a `curl`.
- "Modificar Todo" ponía en 0 la diferencia de gol del partido.
- "Fecha y Hora" guardaba cualquier texto como fecha.
- Goles, asistencias y precio aceptaban valores negativos y guardaban -1 cuando se agotaban los intentos. Ahora los rangos son 0–99 para goles y asistencias y 0–1.000.000 para el precio, y -1 cancela sin guardar.
- Al modificar se informaba "modificado correctamente" aunque el guardado hubiera fallado.
- El control de duplicados de Finanzas no encontraba nunca el gasto del partido: buscaba con la categoría equivocada (6 en vez de 5, Canchas) y con un texto que no coincidía con el que se guarda. Esto pasaba al crear un partido y al cargar un gasto de cancha a mano.
- Varios pedidos de números (cancha, estado de cancha, arbitraje, goles en contra y los de crear partido) quedaban en un bucle infinito si se cerraba la entrada.
- La lista de partidos (que se usa al listar, modificar y eliminar, y en Finanzas) quedaba en un bucle infinito si se cerraba la entrada.
- Si fallaba el borrado de un partido, el mensaje de error no decía la causa real (mostraba "not an error"). Ahora muestra el motivo, por ejemplo "el partido no existe".
- Crear partido quedaba en un bucle infinito al pedir el botín si se cerraba la entrada.
- Modificar en Canchas, Lesiones y Camisetas quedaba en un bucle infinito si se cerraba la entrada; ahora cancela sin guardar. Lo mismo pasaba con cualquier pedido de texto, número con decimales o fecha de la app.
- "Modificar Fecha" de una lesión aceptaba cualquier texto y, si se cerraba la entrada, guardaba basura. Ahora valida la fecha (`dd/mm/aaaa hh:mm`, Enter usa la fecha y hora actual).
- Modificar y eliminar en Camisetas, Botines, Lesiones y Canchas decían "modificado" o "eliminado" aunque el cambio no se hubiera guardado. Ahora muestran el motivo del error.
- Canchas: "Completar Información" (24) y "Grabación Partido" (21) no hacían nada. Ahora funcionan, y "Completar Información" también guarda las coordenadas. Al crear una cancha no se guardaba si tenía grabación.
- Canchas: las coordenadas fuera de rango o mal escritas ya no se guardan. El marcador y la cantidad de canchas vuelven a preguntar si el valor no sirve, y en Eliminar 0 cancela.
- Botines: "Fijar predeterminado" no se guardaba en una base nueva y siempre decía que lo había fijado.
- Al borrar una camiseta quedaban sus lesiones sueltas. Ahora, si tiene lesiones, no se borra directo; si se borra con sus partidos, se borran también sus lesiones (avisando cuántas son), y el ítem del inventario queda sin camiseta.
- Un botín se borraba aunque no se pudiera comprobar si tenía partidos. Además, el botín predeterminado ahora se limpia solo si el borrado se completa.
