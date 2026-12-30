# Suites de prueba. Cada .c es un ejecutable y un test de CTest, con la etiqueta
# de su suite: "ctest -L unit", o el objetivo "test-unit" del build.
# Guia: docs/testing/TESTING_GUIDE.md

# Core aparte con UNIT_TEST: si lo compartiera con MiFutbolC, la app saldria
# con pantallas desactivadas (paso en el instalador de la 4.8.0).
add_library(mifutbolc_core_test STATIC ${CORE_SOURCES})
target_link_libraries(mifutbolc_core_test PUBLIC mifutbolc_vendor)
target_compile_options(mifutbolc_core_test PRIVATE
    $<TARGET_PROPERTY:mifutbolc_core,COMPILE_OPTIONS>)
target_compile_definitions(mifutbolc_core_test PRIVATE UNIT_TEST)

# Unity 2.7.0 sin cambios: para actualizarlo se copian los tres archivos de src/.
# Unity, mocks y ayudas. OBJECT y no STATIC: los reemplazos del sistema tienen
# que enlazarse siempre, antes que las bibliotecas de Windows.
add_library(mifutbolc_test_soporte OBJECT
    unity/unity.c
    mocks/mock_sistema.c
    mocks/mock_memoria.c
    mocks/mock_base.c
    mocks/mock_archivos.c
    mocks/mock_consola.c
    helpers/entorno.c
    helpers/mono.c
    helpers/barrido.c
)
target_compile_definitions(mifutbolc_test_soporte PRIVATE UNIT_TEST PUBLIC UNITY_INCLUDE_DOUBLE)
target_include_directories(mifutbolc_test_soporte PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mifutbolc_test_soporte PUBLIC mifutbolc_vendor)

# Funciones que los mocks interceptan en todo el ejecutable.
set(WRAP malloc calloc realloc strdup free fgets getchar exit ejecutar_menu
    sqlite3_prepare_v2 sqlite3_step sqlite3_exec fopen ftell fread fwrite remove rename)
if(WIN32)
    list(APPEND WRAP _mkdir _localtime64_s)
else()
    list(APPEND WRAP mkdir getc __fgets_chk __fread_chk tcgetattr posix_spawnp sleep usleep nanosleep fsync fdatasync)
endif()
list(TRANSFORM WRAP PREPEND "-Wl,--wrap=")

# Tests que ya estaban en tests/: su suite va por nombre. Los de las carpetas
# toman la suite de la carpeta.
set(SUITE_integration backup borrados calendario clima_diferido estadisticas_anio
    estadisticas_clima import modificar_guardado modificar_ux partido_modificar
    resumen_anio resumen_general sync)
set(SUITE_database db_integridad)
set(SUITE_regression fechas modificar_eof modo_personalizado)

set(SUITES unit integration system regression database error_handling memory
    security stress concurrency portability fuzz performance)

# Las suites largas tienen su propio limite; el resto, 5 minutos.
set(LIMITE_system 1500)
set(LIMITE_memory 1500)
set(LIMITE_error_handling 1500)
set(LIMITE_stress 1500)
set(LIMITE_performance 900)

# Se reparte en varios procesos: la prueba recibe "parte total".
set(PARTES_test_barrido_fallas 20)
set(PARTES_test_barrido_flujos 6)

function(agregar_test archivo suite)
    get_filename_component(nombre ${archivo} NAME_WE)
    add_executable(${nombre} ${archivo})
    target_compile_definitions(${nombre} PRIVATE UNIT_TEST
        TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(${nombre} PRIVATE mifutbolc_test_soporte mifutbolc_core_test)
    target_link_options(${nombre} PRIVATE ${WRAP})
    if(WIN32)
        target_link_libraries(${nombre} PRIVATE comdlg32 shell32 bcrypt)
    else()
        target_link_libraries(${nombre} PRIVATE Threads::Threads)
    endif()
    if(NOT MSVC)
        target_link_options(${nombre} PRIVATE
            $<$<CONFIG:Debug>:-fsanitize=address -fsanitize=undefined>)
    endif()
    # Los ejecutables quedan donde estaban, en la raiz del build.
    set_target_properties(${nombre} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
    if(DEFINED PARTES_${nombre})
        math(EXPR _ultima "${PARTES_${nombre}} - 1")
        foreach(_p RANGE ${_ultima})
            add_test(NAME ${nombre}_${_p} COMMAND ${nombre} ${_p} ${PARTES_${nombre}}
                WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
            list(APPEND _tests ${nombre}_${_p})
        endforeach()
    else()
        add_test(NAME ${nombre} COMMAND ${nombre} ${ARGN} WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
        set(_tests ${nombre})
    endif()
    if(DEFINED LIMITE_${suite})
        set(limite ${LIMITE_${suite}})
    else()
        set(limite 300)
    endif()
    set_tests_properties(${_tests} PROPERTIES LABELS ${suite} TIMEOUT ${limite})
    set_property(GLOBAL APPEND PROPERTY TESTS_${suite} ${nombre})
endfunction()

file(GLOB _raiz CONFIGURE_DEPENDS test_*.c)
foreach(_f ${_raiz})
    get_filename_component(_n ${_f} NAME_WE)
    string(REPLACE "test_" "" _n ${_n})
    set(_suite unit)
    foreach(_s integration database regression)
        if(_n IN_LIST SUITE_${_s})
            set(_suite ${_s})
        endif()
    endforeach()
    agregar_test(${_f} ${_suite})
endforeach()

foreach(_suite ${SUITES})
    file(GLOB _archivos CONFIGURE_DEPENDS ${_suite}/test_*.c)
    if(NOT WIN32)
        # Reemplazan llamadas de Windows dentro del modulo (ver helpers/interno.h).
        list(FILTER _archivos EXCLUDE REGEX "/test_interno_")
    endif()
    foreach(_f ${_archivos})
        agregar_test(${_f} ${_suite})
    endforeach()
endforeach()

# Fuzzing: el corpus del repositorio mas mutaciones con semilla fija, en
# cualquier compilador. La exploracion con libFuzzer o AFL++ usa los mismos .c.
option(MIFUTBOLC_LIBFUZZER "Enlazar los objetivos de fuzzing con libFuzzer (clang)" OFF)
if(MIFUTBOLC_LIBFUZZER)
    if(WIN32)
        # El clang de MinGW trae el motor pero no acepta -fsanitize=fuzzer.
        execute_process(COMMAND ${CMAKE_C_COMPILER} --print-resource-dir
            OUTPUT_VARIABLE _recursos OUTPUT_STRIP_TRAILING_WHITESPACE)
        set(_motor "${_recursos}/lib/windows/libclang_rt.fuzzer-x86_64.a" c++)
    else()
        set(_motor -fsanitize=fuzzer)
    endif()
endif()
set(MIFUTBOLC_FUZZ_MUTACIONES 300 CACHE STRING "Mutaciones por objetivo de fuzzing en CTest")
file(GLOB _objetivos CONFIGURE_DEPENDS fuzz/fuzz_*.c)
list(FILTER _objetivos EXCLUDE REGEX "/fuzz_(comun|main)\\.c$")
foreach(_f ${_objetivos})
    get_filename_component(_n ${_f} NAME_WE)
    agregar_test(${_f} fuzz -azar=${MIFUTBOLC_FUZZ_MUTACIONES}
        ${CMAKE_CURRENT_SOURCE_DIR}/fuzz/corpus/${_n})
    if(MIFUTBOLC_LIBFUZZER)
        target_sources(${_n} PRIVATE fuzz/fuzz_comun.c)
        target_link_libraries(${_n} PRIVATE ${_motor})
    else()
        target_sources(${_n} PRIVATE fuzz/fuzz_comun.c fuzz/fuzz_main.c)
    endif()
endforeach()

# Medir tiempos con otros tests al lado da numeros sin sentido.
get_property(_perf GLOBAL PROPERTY TESTS_performance)
if(_perf)
    set_tests_properties(${_perf} PROPERTIES RUN_SERIAL TRUE)
endif()

# Objetivos test-<suite> y test-all.
foreach(_suite ${SUITES})
    get_property(_t GLOBAL PROPERTY TESTS_${_suite})
    if(_t)
        add_custom_target(test-${_suite}
            COMMAND ${CMAKE_CTEST_COMMAND} -L "^${_suite}$" --output-on-failure
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            DEPENDS ${_t} USES_TERMINAL VERBATIM)
        list(APPEND _todos ${_t})
    endif()
endforeach()
add_custom_target(test-all
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    DEPENDS ${_todos} USES_TERMINAL VERBATIM)
