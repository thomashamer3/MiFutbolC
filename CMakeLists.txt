cmake_minimum_required(VERSION 3.21)

project(MiFutbolC LANGUAGES C)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Con -std=c23 la libc oculta POSIX (strnlen, mkstemp, kill, readlink...).
# Se define para todo el proyecto porque debe llegar antes del primer #include.
if(NOT WIN32)
    add_compile_definitions(_GNU_SOURCE)
endif()

option(MIFUTBOLC_BUILD_TESTS "Build tests" OFF)
option(MIFUTBOLC_BUILD_BENCH "Build performance benchmark (bench/)" OFF)

# ---- Prevent in-source builds ----
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR
        "In-source builds are not allowed.\n"
        "Use:\n"
        "cmake --preset mingw-debug"
    )
endif()

# ---- Sources ----
file(GLOB_RECURSE ALL_C_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/*.c"
    "${CMAKE_SOURCE_DIR}/sqlite/*.c"
)

set(CORE_SOURCES "")
set(VENDOR_SOURCES "")
set(BENCH_SOURCES "")
set(MAIN_SOURCE "")
set(TEST_SOURCES "")

# Bibliotecas de terceros: van a su propia libreria (ver mifutbolc_vendor).
set(VENDOR_NAMES sqlite3.c sqlite3_exports.c cJSON.c pdfgen.c)

foreach(_f ${ALL_C_SOURCES})
    get_filename_component(_name "${_f}" NAME)
    file(RELATIVE_PATH _rel "${CMAKE_SOURCE_DIR}" "${_f}")

    if(_rel MATCHES "^(build|bin|obj|out|dist|cmake-build-[^/]*|\\.[^/]+)/")
        # Artefactos de compilacion y carpetas ocultas: el GLOB recursivo los
        # encuentra, pero no son fuentes del proyecto.
        continue()
    elseif(_rel MATCHES "^bench/")
        list(APPEND BENCH_SOURCES "${_f}")
    elseif(_rel MATCHES "^tests/")
        # unity.c se agrega a cada ejecutable de prueba, no al core.
        if(NOT _name STREQUAL "unity.c")
            list(APPEND TEST_SOURCES "${_f}")
        endif()
    elseif(_name MATCHES "^test_.*")
        list(APPEND TEST_SOURCES "${_f}")
    elseif(_name STREQUAL "main.c")
        set(MAIN_SOURCE "${_f}")
    elseif(_name IN_LIST VENDOR_NAMES)
        list(APPEND VENDOR_SOURCES "${_f}")
    else()
        list(APPEND CORE_SOURCES "${_f}")
    endif()
endforeach()

if(NOT MAIN_SOURCE)
    message(FATAL_ERROR "/main.c not found")
endif()

# ---- Endurecimiento de Release ----
# Detecta desbordes de buffer en ejecucion y corta el programa en lugar de
# seguir con la memoria pisada. -U evita el aviso de redefinicion en las
# distribuciones cuyo gcc ya define _FORTIFY_SOURCE.
# No agregar -fdata-sections: en Windows pasa .bss a .data (exe de 2,4 a 4,4 MB).
set(ENDURECIMIENTO "")
if(NOT MSVC)
    set(ENDURECIMIENTO
        $<$<CONFIG:Release>:-fstack-protector-strong>
        $<$<CONFIG:Release>:-U_FORTIFY_SOURCE>
        $<$<CONFIG:Release>:-D_FORTIFY_SOURCE=3>
    )
endif()

# ---- Vendor library (SQLite, cJSON, pdfgen) ----
# Se compila siempre optimizada, sin sanitizers, sin informacion de depuracion
# y sin warnings: es codigo de terceros que no cambia. Con los flags de Debug
# del core (ASan + UBSan + -g3) solo sqlite3.c genera un objeto de ~29 MB y
# vuelve lentos el enlace y cada consulta. Para depurar dentro de SQLite,
# quitar -g0 de aqui abajo.
add_library(mifutbolc_vendor STATIC ${VENDOR_SOURCES})

target_include_directories(mifutbolc_vendor
    PUBLIC
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/sqlite
)

target_compile_definitions(mifutbolc_vendor PUBLIC
    SQLITE_THREADSAFE=0
    SQLITE_OMIT_LOAD_EXTENSION
    SQLITE_OMIT_JSON1
    SQLITE_OMIT_PROGRESS_CALLBACK
    SQLITE_OMIT_DEPRECATED
    SQLITE_DEFAULT_MEMSTATUS=0
)

# En glibc las funciones de <math.h> (fabs, round, sqrt) estan en libm.
if(NOT WIN32)
    target_link_libraries(mifutbolc_vendor PUBLIC m)
endif()

if(MSVC)
    target_compile_options(mifutbolc_vendor PRIVATE /W0 /O2)
else()
    target_compile_options(mifutbolc_vendor PRIVATE -w -O2 -g0 ${ENDURECIMIENTO})
endif()

# ---- Core library ----
add_library(mifutbolc_core STATIC ${CORE_SOURCES})

target_include_directories(mifutbolc_core
    PUBLIC
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/sqlite
)

# Las definiciones SQLITE_* llegan al core a traves de mifutbolc_vendor.
target_link_libraries(mifutbolc_core PUBLIC mifutbolc_vendor)

# ---- Warnings ----
if(MSVC)
    target_compile_options(mifutbolc_core PRIVATE /W4)
else()
    target_compile_options(mifutbolc_core PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

# ---- Debug / Release ----
if(NOT MSVC)

    target_compile_options(mifutbolc_core PRIVATE

        # DEBUG
        $<$<CONFIG:Debug>:
            -O0
            -g3
            -fstack-protector
            -fsanitize=address
            -fsanitize=undefined
        >

        # RELEASE
        $<$<CONFIG:Release>:
            -O2
            -DNDEBUG
            -fomit-frame-pointer
        >
        ${ENDURECIMIENTO}
    )
endif()

# ---- Threads ----
if(NOT WIN32)
    find_package(Threads REQUIRED)
endif()

# ---- Main executable ----
add_executable(MiFutbolC ${MAIN_SOURCE})
target_compile_options(MiFutbolC PRIVATE ${ENDURECIMIENTO})

target_link_libraries(MiFutbolC PRIVATE
    mifutbolc_core
)

if(WIN32)
    target_link_libraries(MiFutbolC PRIVATE
        comdlg32
        shell32
        bcrypt
    )
else()
    target_link_libraries(MiFutbolC PRIVATE
        Threads::Threads
    )
endif()

# ---- Link optimization ----
if(NOT MSVC)
    target_link_options(MiFutbolC PRIVATE

        # Debug sanitizers
        $<$<CONFIG:Debug>:
            -fsanitize=address
            -fsanitize=undefined
        >

        # Release size/speed
        $<$<CONFIG:Release>:
            -Wl,--gc-sections
            -s
        >
    )
endif()

# ---- Tests ----
if(MIFUTBOLC_BUILD_TESTS AND TEST_SOURCES)

    enable_testing()

    # Core aparte con UNIT_TEST: si lo compartiera con MiFutbolC, la app saldria
    # con pantallas desactivadas (paso en el instalador de la 4.8.0).
    add_library(mifutbolc_core_test STATIC ${CORE_SOURCES})
    target_link_libraries(mifutbolc_core_test PUBLIC mifutbolc_vendor)
    target_compile_options(mifutbolc_core_test PRIVATE
        $<TARGET_PROPERTY:mifutbolc_core,COMPILE_OPTIONS>)
    target_compile_definitions(mifutbolc_core_test PRIVATE UNIT_TEST)

    # Build each test file as a separate executable
    foreach(_test_file ${TEST_SOURCES})
        get_filename_component(_test_name ${_test_file} NAME_WE)
        add_executable(${_test_name}
            ${_test_file}
            ${CMAKE_SOURCE_DIR}/tests/unity/unity.c
        )
        target_compile_definitions(${_test_name} PRIVATE UNIT_TEST)
        target_link_libraries(${_test_name} PRIVATE
            mifutbolc_core_test
        )
        if(WIN32)
            target_link_libraries(${_test_name} PRIVATE bcrypt)
        endif()
        add_test(NAME ${_test_name}
            COMMAND ${_test_name}
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        )
    endforeach()
endif()

# ---- Benchmark (opcional): cmake --preset <preset> -DMIFUTBOLC_BUILD_BENCH=ON ----
if(MIFUTBOLC_BUILD_BENCH AND BENCH_SOURCES)
    add_executable(bench_rendimiento ${BENCH_SOURCES})
    target_link_libraries(bench_rendimiento PRIVATE mifutbolc_core)
    if(WIN32)
        target_link_libraries(bench_rendimiento PRIVATE comdlg32 shell32 bcrypt)
    else()
        target_link_libraries(bench_rendimiento PRIVATE Threads::Threads)
    endif()
    if(NOT MSVC)
        target_link_options(bench_rendimiento PRIVATE
            $<$<CONFIG:Debug>:
                -fsanitize=address
                -fsanitize=undefined
            >
        )
    endif()
endif()

# ---- Copy langs to output directory at configure time ----
file(COPY "${CMAKE_SOURCE_DIR}/langs" DESTINATION "${CMAKE_BINARY_DIR}")

# ---- Install ----
include(GNUInstallDirs)

install(TARGETS MiFutbolC
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY "${CMAKE_SOURCE_DIR}/langs/"
    DESTINATION "${CMAKE_INSTALL_BINDIR}/langs"
)
