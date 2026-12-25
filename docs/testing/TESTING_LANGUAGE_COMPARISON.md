# Comparación de lenguajes para las pruebas

**Decisión:** las pruebas son C (Unity) y el ejecutor es Go. C++, Rust, Zig y Python no se usan.

## Qué se midió

La misma prueba en seis lenguajes, sobre `random_utils.c` de la app compilado con GCC 16.2 y `-O2`:

1. 100.000 llamadas a `secure_rand_range(6)`: el resultado siempre está entre 0 y 5.
2. 20 millones de llamadas con un argumento inválido. La función vuelve enseguida, así que casi todo el tiempo es
   el costo de cruzar de un lenguaje al otro.

Windows 11, 2026-12-24. C, C++, Go y Rust se midieron con la máquina libre; Zig y Python, con otras compilaciones a
la vez, así que sus tiempos pueden ser algo altos. Compilar es la mediana de 3 desde cero y de 5 después de cambiar
una línea; arrancar, de 21, y ejecutar, de 5. «Desde cero» incluye los paquetes propios de cada lenguaje, sin nada
guardado de antes.

| Lenguaje | Compilar desde cero | Tras cambiar la prueba | Arrancar | Prueba completa | 20 M de llamadas | Pico de memoria | Ejecutable |
|---|---|---|---|---|---|---|---|
| C (Unity) | 1,2 s | 0,35 s | 12 ms | 173 ms | 56 ms | 5,3 MB | 0,1 MB |
| C++ (g++ 16.2) | 0,9 s | 0,9 s | 15 ms | 142 ms | 63 ms | 6,1 MB | 0,1 MB |
| Go 1.27.5 (cgo) | 9,8 s | 3,4 s | 16 ms | 1.166 ms | 1.088 ms | 7,0 MB | 3,4 MB |
| Rust 1.100.1 | 0,7 s | 0,7 s | 13 ms | 161 ms | 53 ms | 5,8 MB | 5,1 MB |
| Zig 0.17.1 | 88 s | 13 s | 12 ms | 154 ms | 49 ms | 5,6 MB | 0,8 MB |
| Python 3.15.3 (ctypes) | — | — | 65 ms | 12.607 ms | 12.489 ms | 14,6 MB | — |

Cómo leerlo:

- **C, C++, Rust y Zig ejecutan igual de rápido.** Las diferencias entre ellos son ruido.
- **C es el que menos tarda después de cambiar una prueba**, porque Unity queda compilado.
- **Go paga unas 19 veces más por cada llamada a C, y Python unas 220.** Ninguno sirve para probar funciones
  internas; fuera de eso, no molesta.
- Zig compila sus propias bibliotecas de C la primera vez.

La prueba en C++ usa aserciones propias: Google Test y Catch2 no están instalados y sumarían su propio tiempo de
compilación. Los programas no quedan en el repositorio, porque agregarían cuatro lenguajes para no usarlos.

## Lo que no se puede medir con un número

| | C | C++ | Go | Rust | Zig | Python |
|---|---|---|---|---|---|---|
| Usar las cabeceras de la app | directo | `extern "C"` | cgo | declarar cada función a mano o bindgen | traduce cabeceras | declarar cada función a mano |
| Ver funciones y estructuras internas | sí (`UNIT_TEST`) | sí | copiando | copiando | sí | copiando |
| ASan y UBSan sobre la app | sí | sí | parcial | parcial | parcial | no |
| Fuzzing con cobertura de la app | libFuzzer, AFL++ | libFuzzer, AFL++ | solo del código Go | cargo-fuzz | propio | no |
| Dependencias nuevas | ninguna | la biblioteca de pruebas | ninguna | Cargo y sus paquetes | una versión fija de Zig: todavía cambia entre versiones | intérprete |

## Qué se usa para cada cosa

| Categoría | Lenguaje | Motivo |
|---|---|---|
| unit, integration, system, regression, database, error_handling, memory, security, concurrency, portability | C | Acceso directo a la app, sin costo de cruce y con los mismos sanitizers |
| fuzz | C | El mismo objetivo sirve para CTest, libFuzzer y AFL++ |
| performance | C | Mide la operación y nada más; Google Benchmark y Criterion no aportan otra medida |
| Compilar, correr en paralelo, juntar resultados, cobertura y mutación | Go | Lanza procesos en paralelo y lee JSON con su biblioteca estándar |
| Instalar herramientas | PowerShell y sh | Ya están en cada sistema |

**Por qué Go y no Python en el ejecutor.** El ejecutor empezó en Python. Leer la cobertura llevaba unos 45 s por
suite con gcovr; leyendo directamente el JSON de `gcov` lleva menos de uno. La mejora viene sobre todo de no pasar
por gcovr, no del lenguaje. Go se eligió porque es un solo binario sin entorno que preparar, reparte trabajo entre
núcleos sin bibliotecas y avisa de los errores de tipos al compilar.

**Go no usa cgo.** `tests/qa` solo lanza procesos y lee archivos: no hay punteros ni memoria compartida con C. No
hicieron falta Testify, los benchmarks ni el fuzzing de Go: `go test` cubre las partes que leen y transforman datos.

**Cuándo reconsiderarlo.** C++ si hiciera falta simular muchas interfaces; hoy se simulan unas 20 funciones del
sistema. Rust si una parte de la app se escribiera en Rust. Zig para compilar para Linux desde Windows: ya sirvió
para comprobar que las suites compilan ahí.
