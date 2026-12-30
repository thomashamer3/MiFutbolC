# Informe de pruebas

Rama `test/ecosistema-calidad`, Windows 11, GCC 16.2, 2026-12-24. Todos los números salen de corridas de
`go run -C tests/qa .`; lo que no se corrió está en [Qué no se probó](#qué-no-se-probó).

La cobertura, el fuzzing y la mutación se midieron antes de los PR #37 a #39, que quitaron unas 2.500 líneas sin uso. No
se repitieron: esas cifras y la matriz corresponden a los commits que se indican.

## Actualización del 2026-12-30 (versión 4.9.0)

| Paso | Resultado | Dónde |
|---|---|---|
| Pruebas registradas | 199 en 13 suites; 197 sin carga ni rendimiento | Windows |
| Cobertura en Windows | líneas 100 %, funciones 100 %, ramas 99,7 % | `master` después del PR #41 |
| Cobertura en Linux | líneas 94,1 %, funciones 99,5 %, ramas 81,5 % | revisión semanal, `7958876` |
| ASan, UBSan, LeakSanitizer, Valgrind, mutación, Mull y AFL++ | bien | revisión semanal, `7958876` |

En Linux la cobertura es menor porque las pruebas internas (`test_interno_*`) solo se compilan en Windows. Lo que sigue
es el informe original del 2026-12-24.

## Resultados

| Paso | Resultado | Tiempo | Commit |
|---|---|---|---|
| Compilar desde cero | bien | 284 s | `3594b8f` |
| Todas las suites | **91 de 91** | 553 s | `3594b8f` |
| Análisis estático | 0 avisos sin revisar (GCC 4, clang 0, cppcheck 10) | 95 s | `d73a091` |
| ASan y UBSan | 86 de 86 | 421 s | `d73a091` |
| Cobertura | líneas 90,7 %, funciones 98,7 %, ramas 74,2 % | 1.007 s | `d73a091` |
| Fuzzing, 5 minutos por objetivo | sin caídas | 1.854 s | `d73a091` |
| Rendimiento contra la línea de base | sin regresiones | 60 s | `d73a091` |
| Mutación, 300 mutantes | 61,0 % detectados | 1.244 s | `3594b8f` |

`3594b8f` solo cambia pruebas respecto de `d73a091`. No se ignoró ninguna prueba.

En la corrida anterior a `3594b8f` falló `test_base_falla`: encontraba copias de seguridad de otra corrida y a veces
restauraba una vieja. Era un error de la prueba. Desde ese commit, cada una empieza con sus carpetas vacías.

ASan y UBSan no corren las suites de carga, rendimiento y fallas simuladas: serían demasiado lentas.

## Cobertura

| | Medido | Objetivo inicial | |
|---|---|---|---|
| Líneas | 90,7 % (35.838 de 39.532) | 90 % | cumplido |
| Funciones | 98,7 % (3.216 de 3.260) | — | |
| Ramas | 74,2 % (13.913 de 18.745) | 85 % | **no cumplido** |

Las ramas que faltan son sobre todo errores que casi nunca ocurren: una consulta que falla en un punto exacto o un
archivo que no se puede cerrar. Las suites de fallas simuladas pasan por muchas, pero no por todas. No se escribieron
pruebas solo para subir el número.

Lo menos cubierto, sin contar `main.c`:

| Módulo | Líneas | Ramas | Por qué |
|---|---|---|---|
| `partido_ultimo.c` | 62,2 % | 44,3 % | parte del módulo no la abre ningún menú |
| `sync_http.c` | 68,2 % | 49,6 % | habla con un servidor real |
| `lang.c` | 77,4 % | 67,7 % | qué pasa si faltan los archivos de idioma |
| `notificaciones.c` | 77,6 % | 67,2 % | los avisos de cumpleaños y de torneos por vencer, que nunca funcionaron |
| `export_pdf.c` | 85,3 % | 59,3 % | errores al armar un PDF y textos con caracteres raros |

El detalle por función está en [TEST_COVERAGE_MATRIX.md](TEST_COVERAGE_MATRIX.md).

## Fuzzing

| Objetivo | Ejecuciones |
|---|---|
| Respuesta del clima | 2.714 |
| Archivos guardados (ajustes, recordatorios, deshacer) | 2.277 |
| Importar JSON | 21.378 |
| Importar CSV, TXT y HTML | 8.436 |
| Sincronización | 22.097 |
| Funciones de texto | 7.584.309 |

Los dos primeros hacen pocas ejecuciones porque cada una escribe en disco: exploran menos que los demás.

## Mutación

Un mutante es un error puesto a propósito. Se eligieron 25 en cada uno de los 12 módulos más importantes: las pruebas
detectaron 183 y **117 pasaron sin que nadie los notara**. Ninguno se descartó como equivalente.

| Módulo | Detectados de 25 | | Módulo | Detectados de 25 |
|---|---|---|---|---|
| `undo.c` | 23 | | `import.c` | 14 |
| `partido.c` | 21 | | `db.c` | 14 |
| `recordatorios.c` | 17 | | `utils.c` | 13 |
| `clima_diferido.c` | 17 | | `temporada.c` | 12 |
| `torneo.c` | 17 | | `equipo.c` | 10 |
| `export_ods.c` | 16 | | `financiamiento.c` | 9 |

Se leyeron los 117:

- **Cinco cambiaban un cálculo que el usuario ve:** el balance del resumen mensual, el de las finanzas exportadas, el
  cumplimiento del presupuesto, la diferencia de gol y la comparación de temporadas. Los cuatro primeros ya se
  comprueban desde el PR #37.
- **El resto** son sobre todo valores de retorno al fallar, mensajes de «no hay registros», topes al copiar textos
  largos y límites de `if` y `for`.

`financiamiento.c` y `equipo.c` eran los más flojos y el 2026-12-25 recibieron más comprobaciones. La muestra de la tabla
subió a 23 y 20 de 25, pero las pruebas se escribieron mirando esos mutantes. El número justo es el de una muestra nueva
de 75 por módulo (`-semilla 23 -mutantes 75`):

| Módulo | Antes | Ahora |
|---|---|---|
| `financiamiento.c` | 36 (48 %) | 51 (68 %) |
| `equipo.c` | 27 (36 %) | 38 (51 %) |

## Defectos

Los confirmados y corregidos, los conocidos sin corregir y la seguridad están en
[TESTING_AUDIT.md](TESTING_AUDIT.md).

## Datos del usuario

Del 23 al 24/12, `test_inicio_sesion` vació la lista de usuarios real. Las bases de partidos no se tocaron. Desde la
corrección, `tests/qa` compara las carpetas personales antes y después, y falla si algo cambió.

## Qué no se probó

| | Estado |
|---|---|
| Linux | las suites rápidas corren en cada PR; las largas, solo en el workflow semanal |
| Valgrind, LeakSanitizer y AFL++ | están en el workflow semanal, que todavía no se ejecutó |
| macOS y MSVC | sin probar |
| Descarga real desde GitHub, instalador, impresión y diálogos de Windows | se simulan |

El rendimiento depende mucho del disco: en esta máquina, abrir la base varió diez veces entre corridas. Conviene medir
sin otros programas abiertos y repetir antes de dar por cierta una regresión.
