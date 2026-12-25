# Dónde se va el tiempo de las pruebas

**Resumen:** lo que más frenaba era esperar al disco, no el lenguaje. Las 26 pruebas rápidas pasaron de 49 a 9 s sin
esa espera. Lo que más tarda hoy es trabajo real: recorrer todos los menús y repetirlos con fallas.

Medido el 2026-12-24 en la máquina de desarrollo: Ryzen 5 2600X (6 núcleos, 12 hilos), 16 GB, proyecto en un disco
mecánico, Windows 11, GCC 16.2, Release.

## Lo que se encontró y se resolvió

| Causa | Antes | Ahora | Qué se hizo |
|---|---|---|---|
| Esperar la escritura física en cada `COMMIT` | 92 s en serie, 49 s con 12 procesos | 24 s y 9 s | En los tests, `FlushFileBuffers` y `fsync` no hacen nada. Solo protegen de un corte de luz. |
| Crear el esquema en cada prueba | 549 ms por base | 45 ms | Lo mismo, y además cada ejecutable lo crea una vez y copia el archivo para las demás pruebas |
| Leer la cobertura con gcovr | unos 45 s por suite | menos de 1 s | `tests/qa` lee el JSON de `gcov` |
| Pausas y animaciones | la espera real de cada `Sleep` (sin medir) | nada | `mock_sistema` no espera |
| Una prueba detrás de otra | 24 s | 9 s | CTest las reparte entre procesos, cada uno con su carpeta |

Con 4 procesos se tarda lo mismo que con 12: el límite es la prueba más larga, `test_password`.

## Lo que más tarda hoy

Segundos de proceso de la corrida completa; en paralelo se superponen.

| Prueba | Tiempo | Por qué |
|---|---|---|
| `test_consulta_falla` | unos 240 s | Repite cada menú haciendo fallar consultas distintas |
| `test_recorrido_menus` | 193 s | Recorre todas las opciones de todos los menús |
| `test_sin_memoria` | 178 s | Repite cada menú haciendo fallar reservas distintas |
| `test_carga` | 102 s | Miles de registros y operaciones |
| `test_fugas` | 68 s | Repite cada operación y compara la memoria |
| `test_base_falla` | 56 s | Base de solo lectura y disco lleno en cada menú |
| `test_rendimiento` | 10 s | Repeticiones para que la mediana sea estable |
| `test_password` | 7 s | 600.000 vueltas de PBKDF2 por contraseña. Bajarlas probaría otra cosa. |

No están en `quick`. Son lentas por la cantidad de casos, y achicarlas quitaría justo lo que encuentran.

## Compilar

Build Release completo con las pruebas (`-DMIFUTBOLC_BUILD_TESTS=ON`), 12 procesos.

| Qué cambió | Tiempo | Pasos |
|---|---|---|
| Todo, desde cero | 79 s | 376 |
| `utils.h`, que incluye casi todo | 40 s | 290 |
| Un módulo de la app | 14 s | 97 |
| Una ayuda de las pruebas | 13 s | 93 |
| Una prueba | 2,3 s | 3 |
| Nada | 1,6 s | 1 |

Cambiar un módulo obliga a enlazar de nuevo todas las pruebas. Una biblioteca dinámica lo evitaría, pero los mocks
necesitan enlace estático.

Para trabajar en una sola prueba conviene compilar solo su objetivo: `cmake --build build/release --target test_filtros`.

## Lo que no era un problema

- **Python.** Arrancar cuesta 65 ms y el ejecutor arranca una vez. El tiempo se iba en gcovr y en las propias
  pruebas. Ver [TESTING_LANGUAGE_COMPARISON.md](TESTING_LANGUAGE_COMPARISON.md).
- **Crear procesos.** Un programa vacío arranca en 12 ms: con unas 87 pruebas, cerca de un segundo en total.

## Lo que queda

- **La app abre la base en medio segundo** en un disco mecánico, porque vuelve a aplicar el esquema cada vez. Las
  pruebas no lo pagan, el usuario sí. En la rama `fix/mejoras-datos` se saltea si la base está al día: alternando siete
  corridas de cada una, la mediana pasó de 164 a 97 ms.
- **ASan y cobertura** se corren con pocos procesos (`-j 3`) por la memoria: con más, la máquina de 16 GB empieza a
  usar el disco.
- **La mutación** compila y corre una vez por cada mutante. Con `-modulos` se mide solo lo que se tocó.
