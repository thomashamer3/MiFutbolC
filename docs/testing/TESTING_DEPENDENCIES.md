# Herramientas de prueba

Para la app alcanza con GCC, CMake y Ninja. El resto habilita pasos de `tests/qa`; si falta una, el paso sale
como OMITIDO. Para ver qué hay instalado:

```bash
go run -C tests/qa . herramientas
```

## Instalar

| Sistema | Comando | Qué hace |
|---|---|---|
| Windows | `pwsh tests/instalar_herramientas.ps1` | Baja llvm-mingw (verifica su SHA-256) a `build/herramientas`. No toca el PATH. |
| Debian y Ubuntu | `sh tests/instalar_herramientas.sh` | Instala todo con `apt`. |

El de Windows se ejecutó en la máquina de desarrollo con las herramientas ya descargadas. El de Linux solo pasó la
comprobación de sintaxis.

En Windows, GCC, CMake, Ninja, Go y cppcheck se instalan aparte:
`pacman -S mingw-w64-x86_64-{gcc,cmake,ninja,cppcheck,go}` en MSYS2.

## Herramientas

Versión: la que se usó para los resultados de [TESTING_REPORT.md](TESTING_REPORT.md).

| Herramienta | Versión | Para qué | Sitio | Alternativa |
|---|---|---|---|---|
| Unity | 2.7.0, sin cambios, en `tests/unity` | aserciones | https://github.com/ThrowTheSwitch/Unity | — |
| GCC (MinGW-Builds) | 16.2.0 | compilar, `-fanalyzer` | https://gcc.gnu.org | GCC 14 o más |
| CMake y CTest | 3.31.5 | compilar y correr suites | https://cmake.org | — |
| Ninja | 1.12.1 | compilar | https://ninja-build.org | Make |
| Go | 1.27.5 (sirve 1.23 o más) | `tests/qa`: compilar, correr y medir | https://go.dev | correr `ctest` a mano |
| llvm-mingw | 20261215 (clang 23.1.8) | ASan, UBSan, libFuzzer y analizador de clang | https://github.com/mstorsjo/llvm-mingw | el workflow semanal |
| cppcheck | 2.21.0 | análisis estático | https://cppcheck.sourceforge.io | `-fanalyzer` |
| gcov | 16.2.0, viene con GCC | cobertura | https://gcc.gnu.org | lcov (Linux) |
| Valgrind | la de Ubuntu | memoria | https://valgrind.org | ASan y la suite `memory` |
| AFL++ | la de Ubuntu | fuzzing | https://aflplus.plus | libFuzzer |

La configuración está en `tests/CMakeLists.txt`, en los pasos de `tests/qa` y en
`tests/estatico_aceptados.txt`.

## Compatibilidad

| | Windows | Linux |
|---|---|---|
| Suites | probado con GCC 16.2 y clang 23.1 | las anteriores, en cada PR con GCC 14; las nuevas solo se compilaron (zig 0.17.1) |
| Análisis estático | probado | sin probar |
| ASan y UBSan | probado, solo con llvm-mingw | en `calidad.yml`, sin ejecutar todavía |
| LeakSanitizer, Valgrind, AFL++ | no existen | en `calidad.yml`, sin ejecutar todavía |
| libFuzzer | probado, con llvm-mingw | debería andar con clang; sin probar |
| Cobertura | probado | en `calidad.yml`, sin ejecutar todavía |

MSVC no se probó: no está instalado en la máquina de desarrollo. `CMakeLists.txt` tiene opciones para compilar la
app con él, pero los mocks de las pruebas usan `--wrap`, que su enlazador no tiene.

Las suites corren con `-O2` (Release), con `-O1` (ASan) y con `-O0` (cobertura).

El GCC de MinGW no trae `libasan` ni `libubsan`: por eso el preset `mingw-debug` no enlaza en esa instalación y los
sanitizers van con llvm-mingw.

## Lo que no se usa

| Herramienta | Motivo |
|---|---|
| CMock | Necesita Ruby. Lo que hay que simular son funciones del sistema, y alcanza con el enlazador. |
| Mull | Sin paquetes para MinGW: en Windows la reemplaza `tests/qa/mutacion.go`. Hay un piloto manual en `calidad.yml` con `financiamiento.c`; se queda solo si encuentra errores que el ejecutor propio no ve. |
| Google Benchmark | Es C++ y no mide operaciones con base nueva en cada vuelta mejor que `test_rendimiento.c`. |
| gcovr, lcov, llvm-cov | `tests/qa` lee el JSON de `gcov` directamente: da los mismos números que gcovr 8.3 en menos de un segundo por suite, contra unos 45. |
| clang-tidy | Opcional: hay `.clang-tidy` para usarlo desde el editor, pero `tests/qa` no lo corre. |
| Massif, Windows Performance Monitor, Visual Studio Profiler | Opcionales. El pico de memoria lo mide `test_rendimiento`. |
| ThreadSanitizer | La app tiene un solo hilo. |
| SonarCloud | Ya está configurado en `sonar-project.properties`; estas pruebas no lo cambian. |
