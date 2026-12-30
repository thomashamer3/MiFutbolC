---
theme: none
title: MiFutbolC
titleTemplate: '%s · Presentación del proyecto'
info: Presentación técnica y funcional de MiFutbolC 4.9.0
author: Thomas Hamer
favicon: /logo.png
colorSchema: light
transition: slide-left
fonts:
  sans: Barlow
  mono: JetBrains Mono
  local: Arial Narrow
  weights: '400,500,600,700'
  webfonts:
    - Barlow
    - Barlow Condensed
    - JetBrains Mono
drawings:
  persist: false
htmlAttrs:
  lang: es
layout: cancha
vista: 20 37 45 25.3
---

<div class="portada">

```txt
.___  ___.  __   _______  __    __  .___________..______     ______    __        ______ 
|   \/   | |  | |   ____||  |  |  | |           ||   _  \   /  __  \  |  |      /      |
|  \  /  | |  | |  |__   |  |  |  | `---|  |----`|  |_)  | |  |  |  | |  |     |  ,----'
|  |\/|  | |  | |   __|  |  |  |  |     |  |     |   _  <  |  |  |  | |  |     |  |     
|  |  |  | |  | |  |     |  `--'  |     |  |     |  |_)  | |  `--'  | |  `----.|  `----.
|__|  |__| |__| |__|      \______/      |__|     |______/   \______/  |_______| \______|
```

</div>

Registra, analiza y simula tu fútbol desde la consola. Escrito en C, con SQLite.

Versión 4.9.0, Thomas Hamer

<!--
El título es el arte ASCII real de la pantalla de bienvenida (ascii_art.h).
Tres partes: qué hace la app, cómo está construida y cómo se prueba.
-->

---

# Una libreta de fútbol que además saca conclusiones

<div class="dos">
<div>

Quien juega todas las semanas recuerda el último partido, no los últimos cien. MiFutbolC guarda cada uno con su contexto y responde preguntas que la memoria no puede:

- ¿Rindo mejor con lluvia o con calor?
- ¿Con qué camiseta gano más?
- ¿Cuánto gasté en canchas este mes?
- ¿Estoy jugando demasiado cansado?

</div>
<div>

## Para quién

Para quien juega fútbol amateur y quiere llevar su propia historia, con equipos, torneos, gastos y lesiones.

<br>

## Cómo se usa

Es un programa de consola para Windows y Linux. Los datos quedan en tu equipo, en un archivo SQLite por perfil. No necesita servidor ni cuenta.

</div>
</div>

<!--
El proyecto nació como ejemplo educativo y de uso personal de C con SQLite.
La sincronización con un servidor existe, pero es opcional.
-->

---

# El proyecto en cifras

<div class="cifras">

| | |
|---|---|
| 92.146 | líneas de C propias, entre `.c` y `.h`, sin contar SQLite, cJSON ni pdfgen |
| 25 | opciones en el menú principal |
| 69 | tablas en la base de datos, con el esquema en su versión 19 |
| 6 | formatos de exportación: CSV, JSON, HTML, TXT, PDF y ODS |
| 199 | pruebas automáticas repartidas en 13 suites |
| 622 | commits en un año, del 25/12/2025 al 30/12/2026 |

</div>

<!--
Cifras medidas sobre el repositorio el 30/12/2026.
Líneas: archivos de la raíz, sin tests. Tablas: contadas en una base creada por las pruebas.
Pruebas: ctest -N con las pruebas activadas, en Windows.
-->

---

# Un año de versiones

| Fecha | Versión | Qué trajo |
|---|---|---|
| 25/12/2025 | Primer commit | La 2.0 salió al día siguiente |
| 17/03/2026 | 4.0 | Comienza la serie actual |
| 13/10/2026 | 4.5 | Estadísticas de canchas, exportación ODS y Entrenador IA configurable |
| 17/11/2026 | 4.6 | IDs de partido estables, clima en segundo plano y resumen del año |
| 09/12/2026 | 4.7 | Colores en toda la app, sincronización v2 y CI en Windows y Linux |
| 23/12/2026 | 4.8 | Comparar años, contraseñas con PBKDF2 y paso a C23 |
| 23/12/2026 | 4.8.1 | Modo Personalizado corregido e instalador completo |
| 30/12/2026 | 4.9 | Deshacer, buscar partidos, guardado más seguro y SQLite 3.55 |

<!--
Fechas tomadas de las etiquetas de git. El detalle de cada versión está en CHANGELOG.md y en el README.
-->

---
layout: cancha
vista: 0 14 71 40
---

# Qué hace

Del partido de hoy a la carrera completa.

---

# Todo sale de un menú de 25 opciones

<div class="tres">
<div>

## Jugar

Partidos, Calendario, Equipos, Torneos, Temporada

</div>
<div>

## Equiparse

Camisetas, Canchas, Botines, Tiendas, Colecciones

</div>
<div>

## Entender

Estadísticas, Análisis, Records & Rankings

</div>
<div>

## Cuidarse

Lesiones, Bienestar, Recordatorios

</div>
<div>

## Recordar

Carrera Futbolística, Logros, Referencias Multimedia

</div>
<div>

## Compartir

Resumen Compartible, Ranking Amigos, Sincronización

</div>
</div>

<div class="nota">

Completan el menú Financiamiento, Tutorial y Ajustes. El modo Personalizado permite elegir qué opciones se muestran.

</div>

<!--
La agrupación es de esta presentación; en la app las opciones van numeradas del 1 al 25, y 0 para salir.
-->

---

# Cada partido se guarda con todo su contexto

<div class="dos">
<div>

## El resultado

Goles, asistencias, marcador, tarjeta, formato (F5, F7, F8 o F11) y si fue amistoso, torneo o entrenamiento.

<br>

## Cómo estabas

Rendimiento, cansancio, estado de ánimo, dolor físico e intensidad.

</div>
<div>

## Dónde y con qué

Cancha y su estado, camiseta, botines, precio y clima.

<br>

## Lo que quieras contar

Comentario personal, etiquetas, lo mejor y qué mejorar.

</div>
</div>

<div class="nota">

El ID de un partido no cambia aunque se creen, editen o borren otros. Si un partido se elimina, la app ofrece borrar también el gasto de cancha asociado: se borran los dos o ninguno.

</div>

---

# El clima se completa solo

<div class="dos">
<div class="pasos">

1. Se cargan una vez las coordenadas de la cancha.
2. El partido se guarda al instante, sin esperar a la red.
3. Un proceso `curl` consulta Open-Meteo en segundo plano.
4. La respuesta se guarda en el partido: temperatura, lluvia, viento y cielo.
5. Si no hubo conexión, queda pendiente y se reintenta.

</div>
<div>

## Para qué sirve

La opción **Rendimiento por Condiciones Reales** cruza tu nivel de juego con el clima que hubo ese día, no con el que recuerdas.

Muestra partidos, rendimiento, goles, asistencias y porcentaje de victorias de cada grupo.

</div>
</div>

<!--
Antes de la 4.6, crear un partido sin red podía bloquear la carga hasta 20 segundos.
API usada: archive-api.open-meteo.com. Los pendientes viven en la tabla partido_clima_pendiente.
-->

---

# Camisetas, canchas y botines tienen su propia historia

<div class="tres">
<div>

## Camisetas

Victorias, empates y derrotas con porcentaje, goles más asistencias por partido y gráfico de uso. Se retiran sin perder el historial.

</div>
<div>

## Canchas

Coordenadas, superficie, tipo y localidad. Diez reportes: más usadas, rendimiento por superficie, por franja horaria y más.

</div>
<div>

## Botines

Un par predeterminado para cargar partidos más rápido, y una imagen de cada uno.

</div>
</div>

<div class="tarjeta">

**Sorteo sin repetición.** Camisetas y botines se pueden sortear: lo que ya salió no vuelve a salir hasta agotar la lista.

</div>

---

# Equipos, torneos y temporadas

<div class="dos">
<div>

## Equipos

Fijos o momentáneos, para fútbol 5, 7, 8 y 11, con posiciones, números y capitán.

<br>

## Simulador

Enfrenta dos equipos guardados en una cancha ASCII animada, con goles y eventos al azar.

</div>
<div>

## Torneos

Fases, tabla de posiciones, goleadores e historial por equipo. Los podios alimentan la Vitrina de Trofeos.

<br>

## Temporadas

Agrupan torneos y partidos por período, con fatiga, evolución de cada equipo y resúmenes mensuales.

</div>
</div>

---

# El calendario reúne partidos y gastos

<div class="dos ancha-izq">
<div class="consola">

```txt
+--------------------------------------------------------------+
|              Diciembre 2026                                  |
+--------------------------------------------------------------+
|  L    M    M    J    V    S    D                             |
|--------------------------------------------------------------|
|       1    2    3    4    5    6                             |
|  7    8    9   10   11   12   13                             |
| 14   15   16   17   18   19   20                             |
| 21   22   23   24  [25 ] 26   27                             |
| 28   29   30   31                                            |
+--------------------------------------------------------------+

Leyenda: [Hoy]  P=Partido  $=Finanza
```

</div>
<div>

## Una vista por mes

Los días con partido se marcan con `P` y los que tienen movimientos de dinero, con `$`.

<br>

## Rápido con muchos datos

Buscar un mes usa un índice: con 5.000 partidos pasó de 0,55 a 0,05&nbsp;ms.

</div>
</div>

<!--
Es salida real de la app, tomada de una prueba que corre con una base vacía.
-->

---

# Estadísticas para cada pregunta

| Vista | Qué responde |
|---|---|
| Por mes y por año | Cómo cambia tu nivel, con comparación de dos años lado a lado |
| Por día y por clima | Cuándo rindes mejor y cuándo peor |
| Por cancha y camiseta | Qué combinación te da más victorias |
| Cansancio y ánimo | Cuánto pesa el estado físico y mental en los goles |
| Partidos atípicos | Qué días te saliste de lo normal, para bien o para mal |
| Química entre jugadores | Qué dupla gana más partidos |
| Récords y rachas | Tus máximos, tus mejores series y tus top 5 |

<div class="nota">

Los filtros avanzados combinan criterios y se pueden guardar. Los reportes automáticos se configuran una vez.

</div>

---

# El Entrenador IA avisa antes de que te lesiones

<div class="dos ancha-der">
<div>

Calcula el riesgo de lesión con el cansancio, los partidos de la última semana y las derrotas seguidas, y descuenta los días de descanso.

Avisa como máximo una vez cada 24 horas, salvo que el riesgo sea crítico.

</div>
<div>

| Nivel | Cuándo interrumpe |
|---|---|
| 0 Silencioso | Nunca |
| 1 Conservador | Solo ante riesgo crítico |
| 2 Moderado | Ante riesgo alto (por defecto) |
| 3 Agresivo | Ante el menor indicio |

</div>
</div>

<div class="tarjeta">

**No usa un modelo de lenguaje.** Son reglas sobre tu propio historial: funciona sin conexión y tus datos no salen del equipo.

</div>

<!--
También guarda qué consejos aceptaste o ignoraste, y permite evaluar una decisión pasada comparando los 14 días anteriores y posteriores.
-->

---

# Una carrera para mirar hacia atrás

<div class="tres">
<div>

## Hall of Fame

Mejores momentos, récords, trofeos y camiseta legendaria.

</div>
<div>

## Timeline

Los partidos que marcaste como importantes, en orden.

</div>
<div>

## Perfil dinámico

Tu estilo de juego, clasificado según los datos.

</div>
<div>

## Modo Retro

Qué hiciste un día como hoy en años anteriores.

</div>
<div>

## Resumen narrativo

Un texto automático armado con tus métricas.

</div>
<div>

## Logros

De Novato a Leyenda, por goles, asistencias, partidos y más.

</div>
</div>

---

# Fuera de la cancha también cuenta

<div class="dos">
<div>

## Bienestar

Objetivos, hábitos, comidas, entrenamientos, salud mental y controles médicos. Genera un informe mensual en PDF.

<br>

## Lesiones

Tipo, estado y fecha, con comparación del rendimiento antes y después.

</div>
<div>

## Finanzas

Ingresos y gastos por categoría, presupuesto mensual y balance.

<br>

## Organización

Recordatorios que se repiten, inventario y colecciones, tiendas y enlaces a videos, fotos y artículos.

</div>
</div>

---

# Los datos entran y salen sin quedar atrapados

<div class="dos">
<div>

## Exportar

CSV, JSON, HTML, TXT, PDF y ODS, por módulo o todo junto. El PDF completo lleva portada y secciones; los HTML no dependen de archivos externos.

<br>

## Importar

JSON, CSV, TXT y HTML, o una base SQLite completa, que se valida antes de reemplazar la actual.

</div>
<div>

## Compartir

Resumen general en HTML y Markdown. Resumen del año en TXT, HTML y PDF. Ranking con amigos.

<br>

## Sincronizar

Canchas, camisetas, botines y partidos, contra un servidor PocketBase propio. Es opcional.

</div>
</div>

---

# Cada persona la ajusta a su gusto

| Ajuste | Opciones |
|---|---|
| Perfiles | Varios usuarios en el mismo equipo, cada uno con su base y contraseña opcional |
| Modo | Simple, Avanzado o Personalizado |
| Idioma | Español e inglés |
| Tema | Claro, Oscuro, Azul, Verde, Rojo, Púrpura, Clásico y Alto Contraste |
| Color de acento | Celeste, azul, violeta, verde, amarillo o blanco |
| Accesibilidad | Tamaño de texto, alto contraste y colores desactivables, también con `NO_COLOR` |

---
layout: cancha
vista: 60 14 45 25.3
---

# Cómo está hecho

C23, SQLite y ninguna dependencia que instalar.

---

# Todo lo necesario viaja en el repositorio

<div class="dos">
<div>

| Pieza | Para qué |
|---|---|
| C23, GCC 14 o más | Toda la aplicación |
| SQLite 3.55.0 | Base de datos embebida |
| cJSON | Leer y escribir JSON |
| pdfgen | Crear los PDF |
| CMake y Ninja | Compilar y probar |

</div>
<div>

## Qué se gana

El programa no necesita DLL externas ni un gestor de paquetes. Se clona, se compila y funciona.

<br>

## Lo único externo

`curl` hace las consultas de red: clima, actualizaciones y sincronización. En Windows se usa siempre el del sistema, nunca otro que aparezca en la carpeta.

</div>
</div>

---

# Seis capas, de la pantalla al disco

<div class="capa"><h2>Presentación</h2><p>menu.c, ascii_art.h, ascii_charts.c, estilo.c, utils.c</p></div>
<div class="capa"><h2>Lógica</h2><p>partido, camiseta, cancha, botin, equipo, torneo, temporada, lesion, carrera…</p></div>
<div class="capa"><h2>Análisis</h2><p>estadisticas*.c, analisis.c, records_rankings.c, entrenador_ia.c</p></div>
<div class="capa"><h2>Entrada y salida</h2><p>import.c, 22 archivos export*.c, sync*.c, openmeteo_client.c</p></div>
<div class="capa"><h2>Acceso a datos</h2><p>db.c abre la única conexión, crea el esquema y aplica las migraciones</p></div>
<div class="capa base"><h2>Persistencia</h2><p>SQLite, en un archivo mifutbol_&lt;usuario&gt;.db por perfil</p></div>

<div class="nota">

Los menús llaman a los módulos, y los módulos llegan a los datos a través de `db.h`.

</div>

---

# Un menú es una tabla de opciones y funciones

```c {all|1-5|7-13|15}
typedef struct {
    int opcion;            /* número que se escribe */
    const char *texto;     /* lo que se muestra */
    void (*accion)(void);  /* qué se ejecuta */
} MenuItem;

MenuItem items[] = {
    {1, "Analisis Basico", &mostrar_analisis_basico},
    {2, "Comparador Avanzado", &mostrar_comparador_avanzado},
    {3, get_text("menu_entrenador_ia"), &menu_entrenador_ia},
    {4, "Quimica Entre Jugadores", &analizar_quimica_jugadores},
    {0, "Volver", NULL}
};

ejecutar_menu(titulo, items, 5);
```

<div class="nota">

Agregar una pantalla es sumar una fila, y las pruebas la recorren sin tocarlas.

</div>

<!--
Es el menú real de analisis.c. ejecutar_menu tiene 94 llamadores en el proyecto.
-->

---

# El partido es el centro de la base

```mermaid {scale: 0.76}
%%{init: {'theme':'base','themeVariables':{'primaryColor':'#ffffff','primaryBorderColor':'#2d6418','primaryTextColor':'#16210f','lineColor':'#4d5a45','fontFamily':'Barlow, sans-serif','fontSize':'17px'}}}%%
flowchart LR
  partido["partido<br/>56 columnas"] --> cancha
  partido --> camiseta
  partido -.-> botin
  lesion --> camiseta
  lesion -.-> partido
  clima["partido_clima_pendiente"] -.-> partido
  jugador --> equipo
  partido_torneo --> equipo
  partido_torneo --> torneo
  torneo_temporada --> torneo
  torneo_temporada --> temporada
  style partido fill:#2d6418,color:#ffffff
```

<div class="nota">

Línea continua: clave foránea. Punteada: referencia por ID. Se muestran 11 de las 70 tablas.

</div>

---

# La base se actualiza sola al abrir

<div class="dos">
<div class="pasos">

1. La app lee la versión guardada en `PRAGMA user_version`.
2. Aplica en orden las migraciones que falten.
3. Deja la base en la versión actual, la 19.

</div>
<div>

## Bases antiguas

Una prueba abre una base de la versión 2.x y comprueba que partidos, camisetas y lesiones se conservan.

<br>

## Copias de seguridad

Usan la API `sqlite3_backup`, así incluyen los cambios que todavía están en el diario de escritura.

</div>
</div>

---

# C23 atrapa errores antes de que lleguen al usuario

```c {all|1-2|4-7|9-12}
/* El compilador avisa si alguien ignora el resultado */
[[nodiscard]] int db_backup_a_archivo(const char *dest_path);

/* Si alguien achica el buffer, el programa no compila */
static constexpr unsigned long AUTH_PBKDF2_ITERACIONES = 600000;
static_assert(sizeof(AUTH_PREFIJO_PBKDF2) - 1 + 8 + 1
              + 2 * SHA256_DIGEST_LEN + 1 <= AUTH_HASH_SIZE);

/* Una multiplicación que desborda se detecta, no se usa */
if (ckd_mul(&nueva, *capacidad, 2) ||
    ckd_mul(&bytes, (size_t)nueva, sizeof(Reminder)))
    /* se abandona sin tocar la memoria */
```

<div class="nota">

En Release se suman `-fstack-protector-strong` y `_FORTIFY_SOURCE=3`: si algo escribe fuera de un buffer, el programa se corta.

</div>

---

# Seguridad y cuidado de los datos

| Riesgo | Qué hace la app |
|---|---|
| Robo de contraseñas | PBKDF2-HMAC-SHA256 con 600.000 iteraciones; la contraseña se borra de la memoria después de usarla |
| Instalador alterado | Compara el SHA-256 con el que publica GitHub y no lo ejecuta si difiere |
| Corte al guardar | Escribe en un archivo temporal y reemplaza el original solo si terminó bien |
| Base importada dañada | La valida con `PRAGMA quick_check` antes de copiarla |
| Texto malicioso | Consultas con parámetros y texto escapado en HTML, JSON y CSV |
| Sesión expuesta | El token de sincronización no pasa por la línea de comandos |

---
layout: cancha
vista: 34 14 71 40
---

# Cómo se prueba

El código real, con SQLite real, y solo los bordes simulados.

---

# 199 pruebas en 13 suites

<div class="dos compacta">
<div>

| Suite | Pruebas |
|---|---|
| Integración: módulo, base y menús | 52 |
| Unitarias: funciones sueltas y módulos internos | 97 |
| Fuzzing: archivos dañados al azar | 7 |
| Regresión: defectos ya corregidos | 4 |
| Fallas: disco lleno, sin memoria | 30 |
| Base: esquema y migraciones | 2 |

</div>
<div>

| Suite | Pruebas |
|---|---|
| Sistema: recorrido de los menús | 1 |
| Carga: 20.000 partidos | 1 |
| Concurrencia: cuatro procesos | 1 |
| Seguridad: inyección y rutas | 1 |
| Memoria: bloques sin liberar | 1 |
| Rendimiento: línea de base | 1 |
| Portabilidad: rutas y fechas | 1 |

</div>
</div>

<div class="nota">

Cada prueba es un ejecutable con muchos casos adentro. Todas trabajan en una carpeta aislada y nunca tocan los datos del usuario.

</div>

---

# Un «mono» recorre más de 500 opciones

<div class="dos">
<div class="pasos">

1. Lee la pregunta en pantalla y contesta según el texto.
2. Prueba respuestas válidas, mezcladas, hostiles y entrada cerrada.
3. Después de cada acción comprueba que no queden consultas, transacciones ni archivos abiertos.
4. Usa una semilla fija: si algo falla, se repite igual.

</div>
<div>

<div class="tarjeta" style="margin-top: 0">

**Encontró unas 30 consultas rotas** que la app mostraba como «no hay datos».

</div>

<br>

Otra suite repite el recorrido y hace fallar consultas o reservas de memoria a propósito. Así aparecieron transacciones que quedaban abiertas.

</div>
</div>

---

# Qué dicen las mediciones

| Medida | Resultado | |
|---|---|---|
| Líneas cubiertas | 100 % | Objetivo de 90 %, cumplido |
| Funciones cubiertas | 100 % | Todas |
| Ramas cubiertas | 99,7 % | Objetivo de 85 %, cumplido |
| Mutantes detectados | 61,0 % | 183 de 300 errores puestos a propósito |
| ASan y UBSan | Sin fallos | Sin errores de memoria ni comportamiento indefinido |
| Fuzzing | Sin caídas | 5 minutos por objetivo |

<div class="nota">

Cobertura medida en Windows el 30/12/2026; en Linux, donde no corren las pruebas propias de Windows, es de 94,1 % de líneas y 81,5 % de ramas. Los mutantes son del 24/12/2026. Después se reforzaron finanzas, que pasó de 48 % a 68 % de mutantes detectados, y equipos, de 36 % a 51 %.

</div>

<!--
Fuente: docs/testing/TESTING_REPORT.md. Cubrir una línea no garantiza que se detecte un error en ella: por eso se miden también los mutantes.
-->

---

# Cada cambio pasa por revisión automática

| Cuándo | Qué corre |
|---|---|
| En cada pull request | Compilación y suites rápidas en Windows y Linux |
| En cada pull request | Revisión con IA y análisis de SonarCloud y CodeFactor |
| Cada semana, en Linux | Suites largas, sanitizers, Valgrind, cobertura, mutación y AFL++ |
| En el equipo local | Un solo comando compila, prueba, analiza y deja un reporte |

```bash
go run -C tests/qa . quick      # o standard, full, nightly
```

<div class="nota">

El ejecutor está escrito en Go, sin módulos externos. No hace falta Python.

</div>

---
layout: cancha
vista: 0 4.5 105 59
---

# Para empezar

Instalar, compilar y saber qué falta.

---

# Instalar o compilar

<div class="dos">
<div>

## Usarla en Windows

Ejecuta `installer/MiFutbolC_Setup.exe` y busca MiFutbolC en el menú Inicio.

<br>

## Primer recorrido

Crea un perfil, una camiseta y una cancha. Después carga un partido y abre Estadísticas. La opción Tutorial guía el resto.

</div>
<div>

## Compilarla en Windows

```bash
cmake --preset mingw-release
cmake --build --preset build-release
```

## Compilarla en Linux

```bash
cmake --preset linux-release
cmake --build --preset build-linux-release
```

</div>
</div>

<div class="nota">

Para compilar también las pruebas, agrega `-DMIFUTBOLC_BUILD_TESTS=ON` al primer comando.

</div>

---

# Qué trae la 4.9

<div class="dos">
<div>

## Vuelve a funcionar

- El backup automático, que nunca se creaba
- Las planillas ODS, que Excel y LibreOffice no abrían
- La importación de lesiones y de bases externas
- El resultado, el clima y la franja del día al importar partidos
- Los avisos de cumpleaños de jugadores
- Abrir bases de la versión 2.x

</div>
<div>

## Cuenta bien

- Los resúmenes de temporada, solo con partidos jugados
- Las coordenadas negativas de las canchas
- Los recordatorios que se repiten
- Los resultados de torneo, que se cargan una sola vez

</div>
</div>

<div class="nota">

Además suma Deshacer, buscar partidos, evolución temporal y cumpleaños de jugadores. La lista completa está en `CHANGELOG.md`.

</div>

---

# Límites conocidos

- Es una app de consola: no tiene interfaz gráfica.
- Los perfiles son para un mismo equipo. No hay uso simultáneo en red.
- La sincronización necesita un servidor MiFutbolServidor propio.
- macOS y MSVC no se prueban.

<!--
Fuentes: README (Limitaciones conocidas), docs/testing/TESTING_REPORT.md y CHANGELOG (4.9.0).
-->

---
layout: cancha
vista: 60 14 45 25.3
---

# El próximo partido ya se puede cargar

Código, manual y videos en [github.com/thomashamer3/MiFutbolC](https://github.com/thomashamer3/MiFutbolC)

Software libre, con licencia GNU GPL v3

<!--
Manual: Manual_Usuario_MiFutbolC.md. Videos: videos/presentacion.mp4 y videos/tutorial.mp4.
-->
