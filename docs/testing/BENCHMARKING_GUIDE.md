# Guía de rendimiento

## Medir

```bash
ctest --test-dir build/release -L "^performance$"          # 100 y 1.000 partidos, unos 10 s
go run -C tests/qa . -pasos compilar,rendimiento           # hasta 50.000 partidos, alrededor de un minuto
```

Siempre con el build Release y sin nada más corriendo. Nunca con ASan ni con cobertura: esos builds son varias veces
más lentos y sus tiempos no dicen nada de la app.

El informe queda en `<build>/sandbox/rendimiento/rendimiento.csv`: una fila por tamaño y operación.

| Columna | Qué es |
|---|---|
| `media_ms`, `mediana_ms` | Tiempo de una operación. La mediana es la que se compara. |
| `p95_ms`, `p99_ms` | Vacías si hay pocas muestras (menos de 20 y de 100). |
| `por_segundo` | Operaciones por segundo |
| `reservas` | Cuántas veces se pidió memoria |
| `pico_proceso_kb` | Memoria máxima del proceso hasta ese momento; solo puede subir |
| `crecimiento` | Cuántas veces tarda más que con el tamaño anterior. Los datos crecen entre 5 y 10 veces: cerca de 1 no depende de los datos; mucho más que eso, crece peor que los datos. |
| `relacion_calibracion` | La mediana dividida por una consulta fija medida en la misma corrida |

## La línea de base

`tests/performance/linea_base.csv` guarda la relación con la calibración, no los milisegundos: así sirve en otra
máquina. La prueba falla si una operación tarda más de 3 veces lo guardado (9 veces si espera al disco).

- Repetir con la máquina libre antes de creerle a una falla.
- Si el cambio es real y se acepta: `MIFUTBOLC_PERF_GUARDAR=1 build/release/test_rendimiento` y revisar el diff.
- Para buscar una mejora chica, `MIFUTBOLC_PERF_UMBRAL=1.3` y varias corridas.

## Valores de referencia

Medianas en la máquina de desarrollo (Windows 11, GCC 16.2, Release, 2026-12-24).

| Operación | 1.000 partidos | 50.000 partidos |
|---|---|---|
| Buscar un partido por ID | 0,045 ms | 0,046 ms |
| Consulta sin índice | 0,11 ms | 6,0 ms |
| Guardar un partido | 0,47 ms | 0,47 ms |
| Abrir la base | 44 ms | 173 ms |
| Copia de seguridad | 27 ms | 132 ms |
| Exportar a CSV | 2,6 ms | 108 ms |
| Exportar a JSON | 7,0 ms | 335 ms |
| Importar desde CSV | 40 ms | 1.620 ms |
| Listar partidos | 2,5 ms | 46 ms |
| Análisis | 1,7 ms | 1,7 ms |

Pico de memoria del proceso: 18 MB con 1.000 partidos y 48 MB con 50.000. De 10.000 a 50.000 partidos, lo que más
crece es la consulta sin índice: 6,5 veces con 5 veces más datos.

No incluyen la espera de la escritura física: en las pruebas, `fsync` no hace nada. En un disco mecánico, guardar
tarda más.

## Agregar una operación

1. En `tests/performance/test_rendimiento.c`, escribir `static void op_<nombre>(int i)` con una sola operación. `i`
   cambia en cada vuelta: usarlo para no pedir siempre el mismo registro.
2. Sumarla a la tabla de operaciones con su nombre, cuántas muestras tomar y si espera al disco.
3. Correr con `MIFUTBOLC_PERF_GUARDAR=1` y `MIFUTBOLC_PERF_TAMANO=extreme`, y confirmar solo las líneas nuevas de
   `linea_base.csv`.

Los datos salen siempre de la misma semilla, y la primera vuelta de cada operación no se cuenta.

## Buscar la causa de una operación lenta

- Si crece con los datos, mirar el plan: `EXPLAIN QUERY PLAN` con `SCAN` en una tabla grande suele ser un índice que
  falta. La misma suite comprueba que las consultas principales usen el suyo.
- Si `reservas` crece con los datos, hay una reserva por fila.
- Para el resto, un perfilador: `perf record` en Linux o Windows Performance Recorder. No están integrados.
