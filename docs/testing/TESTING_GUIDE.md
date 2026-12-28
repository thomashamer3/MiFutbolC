# Guía de pruebas

## Lo de todos los días

```bash
go run -C tests/qa . quick       # compila y corre unit + regression
go run -C tests/qa . standard    # todas las funcionales y análisis estático (antes de un PR)
```

El resultado queda en `build/qa/reporte.md`, con un registro por paso al lado. El comando devuelve 1 si algo
falla. Un paso sin su herramienta figura como **OMITIDO**, no como aprobado.

## Perfiles

| Perfil | Qué corre | Cuándo |
|---|---|---|
| `quick` | unit, regression | mientras se programa |
| `standard` | unit, integration, regression, database, security, concurrency, portability, fuzz (corpus) y análisis estático | antes de un PR |
| `full` | todas las suites, análisis estático, ASan + UBSan y cobertura | antes de una versión |
| `nightly` | `full` más libFuzzer, mutación y rendimiento con 50.000 partidos | de noche o en GitHub |

Con `-cortar` se detiene en la primera falla; sin eso corre todo y da el diagnóstico completo.

Un paso suelto: `go run -C tests/qa . -pasos estatico,cobertura`. Los pasos son `compilar`, `rapidas`,
`funcionales`, `todas`, `estatico`, `sanitizers`, `cobertura`, `fuzz`, `mutacion` y `rendimiento`.

## Una sola suite

```bash
go run -C tests/qa . security    # cualquier carpeta de tests/ con pruebas, menos fuzz
```

O con el build de siempre (`cmake --preset mingw-release -DMIFUTBOLC_BUILD_TESTS=ON`):

```bash
cmake --build build/release --target test-unit      # compila y corre
ctest --test-dir build/release -L "^unit$"          # solo corre
build/release/test_undo                             # un ejecutable
```

Objetivos: `test-unit`, `test-integration`, `test-system`, `test-regression`, `test-database`,
`test-error_handling`, `test-memory`, `test-security`, `test-stress`, `test-concurrency`, `test-portability`,
`test-fuzz`, `test-performance` y `test-all`.

## Agregar una prueba

1. Crear `tests/<suite>/test_<nombre>.c`. CMake lo encuentra solo y usa la carpeta como suite.
2. Partir de este esqueleto:

```c
#include "helpers/entorno.h"
#include "helpers/mono.h"
#include "camiseta.h"

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_crear_camiseta(void)
{
    mono_guion(crear_camiseta, "Roja\n\n\n\n\n\n\n\n");
    TEST_ASSERT_EQUAL_INT(1, entorno_entero("SELECT COUNT(*) FROM camiseta WHERE nombre = 'Roja'"));
}

int main(void)
{
    if (!entorno_abrir("mi_test"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_crear_camiseta);
    entorno_cerrar();
    return UNITY_END();
}
```

Reglas:

- El nombre que se pasa a `entorno_abrir` no puede repetirse: es la carpeta y el usuario del test, y corren en
  paralelo.
- `mono_guion` contesta el teclado línea por línea; después, la entrada queda cerrada. Con `MONO_TRAZA=1` el test
  muestra cada pregunta y su respuesta, que es la forma rápida de corregir un guion.
- Comprobar lo que quedó guardado, no solo lo que se mostró.
- **Todo defecto corregido lleva su prueba en `tests/regression/`**, y hay que verla fallar sin el arreglo.

### Probar un módulo por dentro

`tests/unit/test_interno_<modulo>.c` incluye el `.c` completo. Así llega a sus funciones `static` y puede cambiar, con
macros, lo que el módulo le pide al sistema. Sirve para los errores que casi nunca ocurren: un archivo que no se cierra,
una carpeta que no se crea. El patrón está en `tests/helpers/interno.h`. Solo se compilan en Windows.

Si alcanza con una prueba que use la pantalla, preferirla: estas dependen de cómo está escrito el módulo.

## Cuando algo falla

| Falla | Qué hacer |
|---|---|
| `consulta que no compila: ...` | La app pidió una tabla o columna que no existe. El mensaje trae el SQL. |
| `test_esquema_igual_al_guardado` | Cambió el esquema. Si es a propósito, correr `test_esquema` con `ACTUALIZAR_ESQUEMA=1` y revisar el diff de `tests/database/esquema.txt`. |
| `estatico`: avisos nuevos | Corregirlos. Si es un falso positivo, anotarlo con el porqué en `tests/estatico_aceptados.txt`. |
| Rendimiento: `N veces lo guardado` | Repetir con la máquina libre. Ver [BENCHMARKING_GUIDE.md](BENCHMARKING_GUIDE.md). |
| `Cambiaron archivos del usuario` | Si la app estaba abierta durante la corrida, repetir con ella cerrada. Si no, una prueba se salió de su carpeta: no volver a correrla hasta corregirla. |
| `N pruebas ignoradas` | Un `TEST_IGNORE` se salteó algo en este sistema. CTest lo da por aprobado; el reporte lo informa. |
| libFuzzer | La entrada mínima queda en `build/qa/fuzz-caidas/`. Copiarla a `tests/fuzz/corpus/<objetivo>/`: desde ahí se repite en cada corrida. |
| Mutante que sobrevive | Falta una comprobación. Si el cambio no altera nada, anotarlo en `tests/mutantes_equivalentes.txt`. |

## Simular fallas

| Para | Usar |
|---|---|
| Que una consulta falle | `mock_base_fallar_sql("INSERT INTO partido")` o `mock_base_fallar(n, todas)` |
| Que falte memoria | `mock_memoria_fallar(n, todas)` |
| Que el usuario elija un archivo | `mock_sistema.dialogo = "ruta"` |
| La respuesta de un programa externo (Windows) | `mock_sistema.bloquear = 0` y `mock_sistema.en_lugar = "cmd.exe /c type respuesta.json"` |
| Una descarga del actualizador (Windows) | `mock_sistema.descargar = funcion` |

Volver a lo normal en `tearDown`.

## Ajustes

| Variable u opción | Para qué | Por defecto |
|---|---|---|
| `MIFUTBOLC_PERF_TAMANO` | mayor tamaño a medir: `small`, `medium`, `large`, `extreme` | `medium` |
| `MIFUTBOLC_PERF_UMBRAL` | cuántas veces puede empeorar una operación (0: no compara) | 3 |
| `MIFUTBOLC_FUZZ_MUTACIONES` (CMake) | mutaciones por objetivo en CTest | 300 |
| `-segundos` | libFuzzer, por objetivo | 300 |
| `-mutantes`, `-modulos`, `-semilla` | mutantes por módulo (0: todos), qué módulos y cuáles se eligen | 25, los 12 principales, 1 |
| `-minimo-lineas` | cobertura de líneas exigida | 0 |
| `-modulos todos` | mutar todos los módulos: unos 14.600 mutantes, muchas horas | — |
| `-seguir` | mutación: continuar una corrida cortada (se guarda cada 100 mutantes) | no |
| `-repetir` | mutación: probar solo los que sobrevivieron la vez anterior | no |
| `-informar` | cobertura: informar lo ya contado, sin correr las pruebas | no |
| `-cortar` | detenerse en la primera falla | no |
