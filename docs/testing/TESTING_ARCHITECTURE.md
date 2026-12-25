# Arquitectura de pruebas

MiFutbolC es un programa de consola: casi todo pasa por un menú, una pregunta y la base. Las pruebas usan el
código real con SQLite real, y reemplazan solo los bordes: teclado, red, otros programas y memoria.

```text
test_x.c ── Unity
   │
   ├─ helpers/entorno   base propia, datos sembrados, invariantes
   ├─ helpers/mono      contesta el teclado y recorre los menús
   ├─ mocks/            sistema (procesos, descargas, esperas), memoria y consultas
   │
   └─ mifutbolc_core_test   la app compilada con UNIT_TEST
          └─ sqlite3, cJSON, pdfgen (sin cambios)
```

`mifutbolc_core_test` es una biblioteca aparte de la que usa el programa: si la compartieran, el ejecutable
final saldría con los ganchos de prueba (pasó en el instalador de la 4.8.0).

## Carpetas

| Carpeta | Qué prueba |
|---|---|
| `tests/test_*.c`, `unit/` | funciones sueltas |
| `integration/` | un módulo con la base, archivos y menús |
| `system/` | `test_recorrido_menus`: más de 500 acciones de menú, con entradas válidas, mezcladas, hostiles y cerradas |
| `regression/` | una prueba por defecto corregido |
| `database/` | esquema, restricciones, transacciones y migración desde una base 2.x |
| `error_handling/` | base de solo lectura, disco lleno, y todos los menús con reservas de memoria o consultas que fallan |
| `memory/` | bloques sin liberar al repetir acciones |
| `security/` | inyección SQL, HTML, JSON y CSV, rutas y registro |
| `stress/` | 20.000 partidos, textos de 1 MB, 200 aperturas seguidas |
| `concurrency/` | cuatro procesos sobre la misma base, bloqueos, copia durante una escritura |
| `portability/` | rutas, tamaños de enteros, fechas y codificación |
| `fuzz/` | siete objetivos con corpus, uno de ellos una propiedad (exportar e importar un partido lo deja igual); el mismo código sirve para CTest, libFuzzer y AFL++ |
| `performance/` | tiempos, memoria y uso de índices, con línea de base |

No hay `benchmarks/` ni `reports/` aparte: los benchmarks son `performance/` y los reportes se generan en
`build/qa/`, que git ignora.

## Decisiones

**Aislamiento.** Cada test trabaja en `<build>/sandbox/<nombre>` y al empezar borra las carpetas de la corrida
anterior: con copias de seguridad viejas, `test_base_falla` a veces restauraba otros datos y fallaba. El mock de `SHGetFolderPathA` y la variable
`LOCALAPPDATA`, fijada antes de `main`, llevan ahí AppData y Documentos. Como segunda barrera, `tests/qa` compara las
carpetas personales antes y después, y falla si algo cambió.

**Mocks por el enlazador.** `-Wl,--wrap` y, en Windows, los símbolos `__imp_*`. No hizo falta cambiar la app ni
sumar CMock: los límites son pocas funciones del sistema, no interfaces propias.

**Sin esperar al disco.** En los tests, `FlushFileBuffers` y `fsync` no hacen nada: solo protegen de un corte de luz,
que ningún test simula. En un disco mecánico, las suites rápidas tardan entre 4 y 6 veces menos. La app los sigue usando.

**Fallas en cualquier consulta.** `mock_base` envuelve las tres funciones con las que la app habla con SQLite. Una
vuelta cuenta las consultas de cada menú y las siguientes hacen fallar una, o todas desde esa, en puntos repartidos.
Así aparecieron las transacciones que quedaban abiertas. `ROLLBACK` nunca falla: SQLite tampoco lo hace fallar.

**Invariantes después de cada acción.** `entorno_invariantes` exige que no queden consultas, transacciones ni
archivos abiertos y que ninguna consulta haya fallado al compilar. Esto último viene del registro de errores de
SQLite y encontró unas 30 consultas rotas que la app convertía en «no hay datos».

**El mono es determinista.** Contesta según el texto de la pregunta y una semilla fija: una falla se repite igual.
Como los menús pasan por `ejecutar_menu`, una opción nueva queda recorrida sin tocar las pruebas.

**Concurrencia sin hilos.** La app tiene un solo hilo y SQLite se compila con `SQLITE_THREADSAFE=0`. Agregar hilos
probaría un programa que no existe; lo que sí puede pasar es abrirla dos veces, y eso se prueba con procesos.

**Rendimiento relativo.** `linea_base.csv` guarda cuántas veces tarda cada operación lo que tarda una calibración
hecha en la misma corrida. Así la comparación sirve en otra máquina. Lo que depende del disco tiene triple margen,
y los tiempos no incluyen la espera de la escritura física: con la app en un disco mecánico, guardar tarda más.

**Mutación propia.** Mull no ofrece paquetes para MinGW. `tests/qa/mutacion.go` cambia un operador, compila solo ese
módulo aparte y lo enlaza antes que la biblioteca; el código fuente no se toca. Solo se cambia lo que se compila en
ese sistema: un cambio en la rama de Linux no se podría notar en Windows.

**El ejecutor es de Go.** Los tests son C y los corre CTest; `tests/qa` solo coordina: lanza procesos en paralelo y
lee JSON y registros, que Go trae en su biblioteca estándar. No descarga módulos. Los tiempos que respaldan la
elección están en [TESTING_LANGUAGE_COMPARISON.md](TESTING_LANGUAGE_COMPARISON.md).

## Qué corre dónde

| Prueba | Windows local | PR en GitHub | Semanal en GitHub |
|---|---|---|---|
| Suites funcionales | sí | Windows y Linux | |
| Suites largas | sí | | Linux |
| Análisis estático | sí | SonarCloud; clang 18 de la imagen no acepta todo el C23 de la app | |
| Mutación | sí | | Linux, con menos mutantes |
| ASan y UBSan | con llvm-mingw | | Linux |
| LeakSanitizer, Valgrind | no existen en Windows; las fugas las cuenta `memory/` | | Linux |
| libFuzzer | con llvm-mingw | | |
| AFL++ | no existe en Windows | | Linux |
| ThreadSanitizer | no aplica: un solo hilo | | |
