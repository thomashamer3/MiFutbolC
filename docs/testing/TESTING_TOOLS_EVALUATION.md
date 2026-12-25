# Evaluación de herramientas de prueba

**Estado: aprobada y aplicada el 2026-12-25** en `test/ecosistema-calidad`, sin cambiar la app. Los trabajos de AFL++
y Mull todavía no se ejecutaron en GitHub: ver [Resultado de cada paso](#resultado-de-cada-paso).

**Conclusión:** el stack actual ya cubre casi todo lo que ofrecen los 15 repositorios. No se suma ninguna
dependencia a la app ni a las pruebas locales. Lo que se decidió hacer es:

1. Corregir el paso de AFL++ en `calidad.yml`: tal como estaba, no podía compilar.
2. Reemplazar el Unity modificado del repositorio por el oficial 2.7.0.
3. Agregar pruebas de propiedades sobre los objetivos de fuzzing que ya existen, sin theft.
4. Subir la mutación de `financiamiento.c` y `equipo.c`. Eso se logra con mejores pruebas, no con otra herramienta.
5. Opcional: probar Mull en CI con un solo módulo.

## Decisión por repositorio

| Repositorio | Decisión | Motivo principal |
|---|---|---|
| Unity | **Mantener**, pasar al oficial 2.7.0 | Ya lo usan todas las pruebas |
| cppcheck | **Mantener** | Ya está en `tests/qa`; encuentra cosas que GCC y clang no |
| AFL++ | **Mantener en CI**, corregir el workflow | Complementa a libFuzzer; no existe en Windows |
| Mull | **Piloto opcional** en CI | Muta mejor que la herramienta propia, pero no corre en Windows |
| fff | **En reserva** | Sirve si hay que comprobar argumentos y llamadas; hoy no hace falta |
| CMock | No | Pide Ruby para simular unas 20 funciones del sistema que ya están simuladas |
| Ceedling | No | Reemplazaría CMake, CTest y `tests/qa` |
| cMocka | No | Buena herramienta, pero no agrega nada sobre Unity y `--wrap` |
| Criterion | No | Cinco bibliotecas más para aislar procesos, que CTest ya hace |
| greatest | No | Sin commits desde 2021 y compila 8 veces más lento |
| theft | No | Sin commits desde 2019 y no compila en Windows |
| ubench.h | No | No compila con nuestro GCC y mide menos que `test_rendimiento.c` |
| gcovr | No | Pide Python; `tests/qa` ya lee el JSON de `gcov` |
| cbenchsuite | No | Mide el sistema Linux, no una aplicación; sin commits desde 2016 |
| LTP | No | Prueba el kernel de Linux |

## Cómo se evaluó

- **Datos de GitHub** consultados el 2026-12-25.
- **Código leído** de los diez repositorios chicos; de AFL++, Ceedling, gcovr, cppcheck y LTP se leyó la documentación.
- **Medido** en la máquina de desarrollo (Windows 11, GCC 16.2 de MinGW, `-std=c23 -O2`), siempre fuera del repositorio.
- **Sin ejecutar:** CMock y Ceedling (no hay Ruby), Criterion (no hay Meson), y AFL++, Mull, LTP y cbenchsuite (no hay
  Linux). Lo que se dice de su rendimiento sale de su diseño.

## Matriz de compatibilidad

✅ comprobado acá · 📄 según su documentación o su código · ⚠️ con cambios · ❌ no

| | MinGW, GCC 16, C23 | Linux | MSVC | Necesita | Licencia | Último commit | Versión |
|---|---|---|---|---|---|---|---|
| Unity | ✅ | 📄 | 📄 | nada | MIT | 2026-12-24 | 2.7.0 |
| CMock | 📄 | 📄 | 📄 | Ruby 3.0, Unity | MIT | 2026-12-23 | 2.7.0 |
| Ceedling | 📄 | 📄 | 📄 | Ruby 3.0 y siete gemas | MIT | 2026-12-24 | 1.2.3 |
| Criterion | 📄 | 📄 | 📄 | Meson, boxfort, libffi, nanomsg, nanopb, klib | MIT | 2026-12-13 | 2.5.0 |
| cMocka | ✅ | 📄 | 📄 | CMake | Apache-2.0 | 2026-12-09 | 2.0.5 |
| greatest | ✅ | 📄 | 📄 | nada | ISC | 2021-02-15 | 1.5.0 |
| theft | ❌ falta `sys/wait.h` | 📄 | ❌ | POSIX (`fork`, `poll`) | ISC | 2019-02-11 | 0.4.5 |
| AFL++ | ❌ solo con WSL | 📄 | ❌ | GCC o LLVM con sus plugins | AGPL-3.0; lo que se enlaza, Apache-2.0 | 2026-11-15 | 5.03c |
| ubench.h | ⚠️ una línea | 📄 | 📄 | nada | Unlicense | 2026-12-07 | sin versiones |
| cbenchsuite | ❌ usa `/proc` y `dlopen` | 📄 | ❌ | SQLite, libuuid | GPL-2.0 | 2016-02-24 | 1.1 |
| Mull | ❌ | 📄 LLVM 16 a 23 | ❌ | clang de la misma versión | Apache-2.0 | 2026-12-25 | 0.40.0 |
| fff | ✅ | 📄 | 📄 | nada | MIT | 2023-05-22 | 1.1 |
| LTP | ❌ | 📄 | ❌ | autotools, cabeceras del kernel | GPL-2.0 o posterior | 2026-12-23 | 20260930 |
| gcovr | ✅ | 📄 | ❌ necesita gcov | Python 3.10, lxml, jinja2 | BSD-3 | 2026-12-23 | 8.9 |
| cppcheck | ✅ 2.21.0 | 📄 | 📄 | nada para usarlo | GPL-3.0 | 2026-12-22 | 2.23.1 |

La app es GPL-3.0. Ninguna licencia impide usar estas herramientas, porque no se distribuyen con ella.

`coreboot/cmocka` es una copia: el proyecto original está en [gitlab.com/cmocka/cmocka](https://gitlab.com/cmocka/cmocka).

## Comparación medida

Mismo archivo en los cuatro frameworks: 200 pruebas con 10 comparaciones cada una. Compilar es la mediana de 3;
ejecutar, de 11.

| | Compilar la prueba | Compilar el framework | Correr 200 pruebas | 20 M de comparaciones | Pico de memoria | Ejecutable |
|---|---|---|---|---|---|---|
| Unity del repositorio | 1,3 s | 0,8 s | 29 ms | 48 ms | 4,5 MB | 128 KB |
| Unity 2.7.0 oficial | 1,4 s | 0,8 s | 30 ms | 48 ms | 4,5 MB | 130 KB |
| cMocka 2.0.5 | 1,2 s | no medido | 46 ms | 49 ms | 5,3 MB | 184 KB |
| greatest 1.5.0 | **9,8 s** | va en la cabecera | 12 ms | 29 ms | 4,8 MB | 311 KB |

Un programa vacío tarda 10 ms y usa 4,4 MB. **El framework no influye en el tiempo de las suites:** nuestras pruebas
tardan segundos por SQLite y los menús. Cambiar de framework no aceleraría nada y obligaría a migrar unas 1.200
pruebas.

Otras mediciones:

| Qué | Resultado |
|---|---|
| Unity 2.7.0 en lugar del nuestro | 84 de 84 pruebas pasan sin cambiar nada (sin las 7 largas) |
| fff | suma 0,1 s de compilación; cada función simulada ocupa 464 bytes con 1 argumento y 1.688 con 4 |
| ubench.h con la línea corregida | estable: menos de 2,5 % de intervalo en 12 mediciones |
| gcovr sobre una suite, 12 procesos | 13,1 s con 8.3 y 8,3 s con 8.9; `tests/qa` tarda menos de 1 s según [TESTING_BOTTLENECKS.md](TESTING_BOTTLENECKS.md) |

## Ficha de cada repositorio

### Frameworks de aserciones

| | Cómo funciona | A favor | En contra | Integrarlo |
|---|---|---|---|---|
| **Unity** | Un `.c` y dos cabeceras; estado global y `longjmp` para cortar la prueba | Mínimo, muy activo, mensajes claros | Hay que listar cada `RUN_TEST`; no aísla procesos | Hecho |
| **cMocka** | Una biblioteca; `longjmp`, captura señales y vigila `malloc` | Trae simulación pensada para `--wrap`; salida TAP y JUnit | Repite lo que ya hacen Unity y `mock_memoria` | Medio: migrar todo |
| **Criterion** | Registra las pruebas en una sección del ejecutable y corre cada una en su proceso, con mensajes por nanomsg | Una caída no frena a las demás; pruebas con parámetros | Muchas dependencias; crear procesos en Windows es lento; choca con nuestros `--wrap` globales de `malloc` y `exit` (previsto, sin probar) | Alto |
| **greatest** | Una cabecera con macros, sin memoria dinámica | Muy simple | Abandonado; cada aserción se expande y por eso compila lento | Medio: migrar todo |

### Simulación y automatización

| | Cómo funciona | A favor | En contra | Integrarlo |
|---|---|---|---|---|
| **CMock** | Un programa en Ruby lee cabeceras con expresiones regulares y genera un `.c` por cada una. Usa 32 KB fijos para lo esperado | Comprueba argumentos, orden y cantidad de llamadas | Reemplaza un módulo entero, y acá se prueba el código real; su documentación avisa que se confunde con cabeceras con muchos `#ifdef` | Alto |
| **fff** | Una cabecera de 6.588 líneas con macros que crean la función falsa y guardan sus últimas 50 llamadas | Sin herramientas; se combina con `--wrap` | Sin commits desde 2023; no falla solo, hay que comprobar a mano | Bajo |
| **Ceedling** | Sistema de compilación en Ruby (rake) que une Unity, CMock y fff | Excelente para empezar un proyecto; trae plugins de gcov, cppcheck y sanitizers | Sería un segundo sistema de compilación en paralelo con CMake | Muy alto |

**Por qué alcanza con `--wrap`.** Lo que se simula son funciones del sistema (procesos, descargas, reloj, memoria) y
tres de SQLite. Los mocks actuales además hacen fallar la llamada número N, algo que ni CMock ni fff traen hecho.

### Propiedades, fuzzing y mutación

| | Cómo funciona | A favor | En contra | Integrarlo |
|---|---|---|---|---|
| **theft** | Genera datos al azar y, si algo falla, los achica hasta el caso mínimo. `fork` lo protege de caídas | Buen diseño, 4.500 líneas de C | Abandonado; `theft_call.c` habría que reescribirlo para Windows y mantenerlo | Alto |
| **AFL++** | Marca las ramas al compilar y un proceso las explora guiado por cobertura | El fuzzer más completo; muy activo | Solo Linux; los objetivos que escriben en disco van lentos | Hecho, con un error |
| **Mull** | Plugin de clang: mete todos los mutantes en un ejecutable y activa uno por corrida | Compila una sola vez; descarta mutantes sin sentido; puede mutar solo lo que cambió en git | Solo Linux y macOS; exige clang | Medio, solo CI |

### Rendimiento, cobertura y análisis

| | Cómo funciona | A favor | En contra | Integrarlo |
|---|---|---|---|---|
| **ubench.h** | Una cabecera; repite cada caso y da la media con su intervalo de confianza | Simple y activo | En MinGW usa un tipo que solo declara para MSVC. No da P95, memoria, tamaños de datos ni línea de base | Bajo, pero sería un retroceso |
| **cbenchsuite** | Carga módulos de Linux y guarda resultados en SQLite | Muy preciso para comparar kernels | No mide aplicaciones; abandonado | No aplica |
| **LTP** | Miles de pruebas de llamadas al sistema | Referencia para el kernel | Su documentación pide no correrlo en equipos en uso | No aplica |
| **gcovr** | Python sobre `gcov`; informes HTML, JSON y Cobertura | Informes muy buenos | Agrega Python, que se quitó del ejecutor a propósito | Bajo |
| **cppcheck** | Analizador propio en C++ que sigue los valores posibles sin compilar | Pocos falsos avisos; entiende C23 | No reemplaza a `-fanalyzer` ni a clang: se complementan | Hecho |

## Stack definitivo

| Capa | Herramienta | Windows | Linux |
|---|---|---|---|
| Aserciones | Unity 2.7.0 oficial, con `UNITY_INCLUDE_DOUBLE` | ✅ | ✅ |
| Compilar y correr | CMake, CTest y `tests/qa` (Go) | ✅ | ✅ |
| Simulación | `--wrap` y `tests/mocks` | ✅ | ✅ |
| Propiedades | Objetivos de `tests/fuzz` que comparan resultados | ✅ | ✅ |
| Fuzzing | Mutaciones fijas en CTest; libFuzzer en Windows; AFL++ en CI | ✅ | ✅ |
| Mutación | `tests/qa/mutacion.go`; Mull si el piloto lo justifica | ✅ | ✅ |
| Rendimiento | `test_rendimiento.c` con línea de base | ✅ | ✅ |
| Análisis estático | cppcheck, `-fanalyzer`, analizador de clang | ✅ | sin probar |
| Memoria | ASan, UBSan y `mock_memoria`; Valgrind y LeakSanitizer en CI | parcial | ✅ |
| Cobertura | `gcov` leído por `tests/qa` | ✅ | ✅ |

✅ en Linux quiere decir que está previsto: las suites nuevas y `calidad.yml` todavía no se ejecutaron ahí.

### Por qué cada decisión

**Unity oficial.** La copia del repositorio dice ser la 2.6.2, versión que nunca se publicó: es un estado intermedio
con cambios propios, hechos para bajar avisos de SonarQube. Así no se puede actualizar ni saber qué se está usando.
Conviene copiar los tres archivos oficiales sin tocarlos y excluir la carpeta del análisis. Además,
`tests/README.md` dice que no compara `double`: sí lo hace, solo hay que definir `UNITY_INCLUDE_DOUBLE`
(comprobado en las dos versiones).

**Propiedades sin theft.** Los objetivos de fuzzing hoy detectan caídas, no resultados equivocados. Un prototipo de
unas 100 líneas inventa nombres y comentarios, exporta el partido a CSV, lo importa y compara:

- 2.500 casos al azar en 66 s, sin diferencias. El CSV de partidos conserva los textos ASCII.
- Al cambiar a propósito `;` por `,` en el archivo, lo detectó y mostró el caso.
- Reutiliza el arnés, la semilla fija y el corpus. libFuzzer puede achicar el caso que falle, como haría theft.

**Mutación propia primero.** El puntaje es 61 % y los 117 mutantes que sobreviven ya están leídos. Mull encontraría
más, pero el límite hoy es escribir las comprobaciones que faltan.

**Rendimiento propio.** `test_rendimiento.c` ya da mediana, P95, P99, memoria, cuatro tamaños y comparación con la línea
de base. ubench.h solo agregaría el intervalo de confianza.

## Problema encontrado en `calidad.yml`

El trabajo de AFL++ corría en Ubuntu 24.04 con `AFL_CC: gcc-14`. Ese paquete (4.09c) se compila para **GCC 13**, y su
plugin se niega a funcionar con otra versión («GCC and plugin have incompatible versions»). Se comprobó leyendo el
paquete y el código; no se ejecutó.

Ahora usa `ubuntu-26.04`, que trae AFL++ 4.33c hecho para GCC 15, y compila con `gcc-15`.

Además, `calidad.yml` no está en `master`, y GitHub solo ejecuta los trabajos programados y manuales que están en la
rama principal. **Valgrind, LeakSanitizer y AFL++ no van a correr hasta que se mezcle la rama.**

## Plan

Cada paso es independiente y va en su propio commit. Ninguno cambia la app.

| | Paso | Archivos | Se acepta si |
|---|---|---|---|
| 1 | Corregir AFL++ | `calidad.yml` | el trabajo compila y explora en GitHub |
| 2 | Unity 2.7.0 | `tests/unity/`, `tests/CMakeLists.txt`, `sonar-project.properties`, `tests/README.md` | pasan las 91 pruebas en Windows |
| 3 | Propiedades de ida y vuelta: CSV, JSON y HTML | `tests/fuzz/` | cada una detecta un error puesto a propósito |
| 4 | Comprobaciones en `financiamiento.c` y `equipo.c` | `tests/integration/` | detectan al menos 18 de 25 mutantes (eran 9 y 10) |
| 5 | Opcional: Mull con `financiamiento.c` | `calidad.yml` | encuentra errores reales que `mutacion.go` no ve; si no, se descarta |

## Resultado de cada paso

| | Resultado | Falta |
|---|---|---|
| 1 | `calidad.yml` usa el GCC con el que se hizo el paquete | ejecutarlo en GitHub |
| 2 | 91 de 91 pruebas en Windows, sin cambiarlas | nada |
| 3 | `fuzz_ida_y_vuelta` detecta el error puesto a propósito en CSV, JSON y HTML | comparar resultado, clima y franja del día |
| 4 | En la muestra original, 23 de 25 en `financiamiento.c` y 20 de 25 en `equipo.c`. En una muestra nueva, 51 y 38 de 75 (antes 36 y 27) | seguir con `equipo.c` |
| 5 | Trabajo manual `mull`; las cuatro pruebas que usa compilan para Linux con clang 22 | ejecutarlo en GitHub y decidir si se queda |

**El paso 3 encontró dos errores de la app.** Al importar un partido desde CSV, TXT o HTML cambia la franja del día
(«Tarde» vuelve como «Mañana»). Desde JSON se pierden el resultado, el clima y la franja, porque se exportan como texto
y se leen como números. Ya están corregidos en `fix/mejoras-datos`; al integrarla hay que sumar esos tres campos a
`describir_partidos`.

**Cuándo revisar esta decisión:** fff, si una prueba necesita comprobar los argumentos de una función propia. gcovr, si
se quiere un informe HTML. cMocka o Criterion, solo si Unity dejara de mantenerse.
