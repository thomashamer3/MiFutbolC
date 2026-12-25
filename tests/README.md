# Pruebas de MiFutbolC

```bash
go run -C tests/qa . quick
```

Compila y corre las pruebas rápidas; el resultado queda en `build/qa/reporte.md`. Para lo demás:

- [Guía](../docs/testing/TESTING_GUIDE.md): perfiles, una sola suite, agregar una prueba y qué hacer si falla.
- [Arquitectura](../docs/testing/TESTING_ARCHITECTURE.md): qué hay en cada carpeta y por qué.
- [Dependencias](../docs/testing/TESTING_DEPENDENCIES.md): herramientas, versiones e instalación.
- [Auditoría](../docs/testing/TESTING_AUDIT.md): defectos encontrados y riesgos abiertos.
- [Cuellos de botella](../docs/testing/TESTING_BOTTLENECKS.md): dónde se va el tiempo de las pruebas.
- [Lenguajes](../docs/testing/TESTING_LANGUAGE_COMPARISON.md): por qué C para las pruebas y Go para el ejecutor.
- [Rendimiento](../docs/testing/BENCHMARKING_GUIDE.md): medir la app y leer los resultados.
- [Informe](../docs/testing/TESTING_REPORT.md): últimos resultados medidos.
- [Matriz](../docs/testing/TEST_COVERAGE_MATRIX.md): qué suites ejecutan cada función.

Los tests usan carpetas y bases propias: no tocan los datos del usuario ni la red.

## Tests de `tests/test_*.c`

Son anteriores a las carpetas por suite y siguen valiendo como `unit`. Usan `test_db_fixture.h` (perfil propio que
se borra al terminar); los nuevos usan `helpers/entorno.h`.

Para comprobar cómo se arma un menú sin abrirlo:

```c
MenuTestCapture capture = {0};
menu_test_set_capture(&capture);
mi_menu();
menu_test_set_capture(NULL);
TEST_ASSERT_NOT_NULL(capture.titulo);
TEST_ASSERT_TRUE(capture.last_item.accion == NULL);   /* el último ítem siempre es "Volver" */
```

`tests/unity` es Unity 2.7.0 tal como se publica: no se modifica. Los promedios se comparan con
`TEST_ASSERT_DOUBLE_WITHIN`.
