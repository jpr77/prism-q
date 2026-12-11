cmake_minimum_required(VERSION 3.22)

# macOS: versión mínima del sistema (se puede sobrescribir). Universal: -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64".
if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "macOS mínimo")
endif()

project(PRISMQ VERSION 0.5.0 LANGUAGES C CXX)

# Distribución: el runtime de C++ de MSVC se enlaza de forma estática, así el VST3 no exige que el usuario tenga
# instalado el Visual C++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Privacidad de los binarios: las rutas del equipo de compilación no se incrustan (macros __FILE__, información
# de depuración). En MSVC, la ruta del PDB (si lo hubiera) queda solo como nombre de archivo.
if(MSVC)
    add_link_options(/PDBALTPATH:%_PDB%)
else()
    add_compile_options(-ffile-prefix-map=${CMAKE_SOURCE_DIR}=prism-q -ffile-prefix-map=${CMAKE_BINARY_DIR}=build)
    # Sin contracción a FMA: Apple Silicon (y cualquier compilación con FMA) fusionaba a*b+c y cambiaba el
    # redondeo. Con eso, el valor por defecto de 0 dB de los parámetros (NormalisableRange con intervalo 0,01)
    # quedaba en -5e-7 dB y se rompía la identidad bit a bit. Con esta opción, arm64 y x86_64 calculan igual.
    add_compile_options(-ffp-contract=off)
endif()

# Commit exacto de la compilación (lo fija la CI); queda incrustado en el plugin para verificar los artefactos.
set(PRISM_BUILD_COMMIT "local" CACHE STRING "Commit de la compilación")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    # Los literales de la interfaz están en UTF-8 (acentos, ñ): MSVC necesita /utf-8.
    add_compile_options(/utf-8)
endif()

option(PRISM_BUILD_PLUGIN "Compilar el plugin JUCE (VST3/Standalone)" ON)
option(PRISM_BUILD_TESTS "Compilar las pruebas" ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---------------- Núcleo DSP (sin JUCE) ----------------
add_library(prism_core STATIC
    src/core/Svf.cpp
    src/core/EqBand.cpp
    src/core/FilterEngine.cpp
    src/core/CurveModel.cpp
    src/core/Fft.cpp
    src/core/FirDesigner.cpp
    src/core/AutoGain.cpp)
target_include_directories(prism_core PUBLIC src)
if(MSVC)
    target_compile_options(prism_core PRIVATE /W4 /fp:precise)
else()
    # Sin -ffast-math: la exactitud numérica del motor es un requisito.
    target_compile_options(prism_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------- Análisis (sin JUCE) ----------------
add_library(prism_analysis STATIC
    src/analysis/Pqnn.cpp
    src/analysis/VggTagger.cpp
    src/analysis/Resampler.cpp
    src/analysis/Loudness.cpp
    src/analysis/PitchTracker.cpp
    src/analysis/SpectralAnalysis.cpp
    src/analysis/ResonanceDetector.cpp
    src/analysis/InstrumentClassifier.cpp
    src/analysis/AnalysisEngine.cpp
    src/analysis/EqOptimizer.cpp
    src/analysis/CandidateGenerator.cpp
    src/analysis/DynamicsAdvisor.cpp
    src/analysis/WavReader.cpp)
target_include_directories(prism_analysis PUBLIC src)
target_link_libraries(prism_analysis PUBLIC prism_core)
if(NOT MSVC)
    target_compile_options(prism_analysis PRIVATE -Wall -Wextra -O3)
endif()

if(PRISM_BUILD_TESTS)
    enable_testing()
    add_executable(prism_analysis_tests
        tests/core/TestMain.cpp
        tests/analysis/TestTagger.cpp
        tests/analysis/TestAnalysis.cpp
        tests/analysis/TestRealAudio.cpp
        tests/analysis/TestCandidates.cpp
        tests/analysis/TestDynamicsAdvisor.cpp)
    target_link_libraries(prism_analysis_tests PRIVATE prism_analysis)
    target_compile_definitions(prism_analysis_tests PRIVATE
        PRISM_MODEL_PATH="${CMAKE_CURRENT_SOURCE_DIR}/resources/models/mtt_vgg.pqnn"
        PRISM_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
    add_test(NAME analysis_tests COMMAND prism_analysis_tests)
    add_executable(prism_core_tests
        tests/core/TestMain.cpp
        tests/core/TestFilters.cpp
        tests/core/TestDynamics.cpp
        tests/core/TestLinearPhase.cpp)
    target_link_libraries(prism_core_tests PRIVATE prism_core)
    add_test(NAME core_tests COMMAND prism_core_tests)
endif()

if(PRISM_BUILD_PLUGIN)
    # Parches mínimos sobre JUCE 9.0.7 (patches/juce, D63). Se aplican igual al clon local y a FetchContent.
    set(PRISM_JUCE_PATCH_ARGS -DPATCH_DIR=${CMAKE_CURRENT_SOURCE_DIR}/patches/juce
                              -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyJucePatches.cmake)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE/CMakeLists.txt)
        execute_process(COMMAND ${CMAKE_COMMAND} -DJUCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE
                                ${PRISM_JUCE_PATCH_ARGS} COMMAND_ERROR_IS_FATAL ANY)
        add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)
    else()
        include(FetchContent)
        # Fijado por commit (no solo por tag) para que la dependencia no pueda cambiar sin que se note.
        # ae9ad0d7… = tag 9.0.7. El CI clona el tag y verifica este mismo SHA (.github/workflows).
        FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                                  GIT_TAG ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a
                                  PATCH_COMMAND ${CMAKE_COMMAND} -DJUCE_DIR=<SOURCE_DIR> ${PRISM_JUCE_PATCH_ARGS})
        FetchContent_MakeAvailable(JUCE)
    endif()
    add_subdirectory(src/plugin)
    if(PRISM_BUILD_TESTS)
        add_subdirectory(tests/plugin)
    endif()
endif()

# Herramienta de validación con SciPy (tools/validation/validate_filters.py)
add_executable(prism_dump_response tools/validation/DumpResponse.cpp)
target_link_libraries(prism_dump_response PRIVATE prism_core)

if(PRISM_BUILD_TESTS)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_FOUND)
        add_test(NAME scipy_validation
                 COMMAND ${CMAKE_COMMAND} -DDUMP=$<TARGET_FILE:prism_dump_response> -DPY=${Python3_EXECUTABLE}
                         -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/tools/validation/validate_filters.py
                         -DOUT=${CMAKE_CURRENT_BINARY_DIR}/resp.csv
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/validation/run_validation.cmake)
    endif()
endif()

add_executable(prism_analyze tools/analyze/AnalyzeFile.cpp)
target_link_libraries(prism_analyze PRIVATE prism_analysis)

# Banco de pruebas de las propuestas (Fase 5): compara con la copia congelada del algoritmo de la Fase 3
add_executable(prism_bench
    tools/bench/BenchProposals.cpp
    tools/bench/phase3/Phase3EqOptimizer.cpp
    tools/bench/phase3/Phase3CandidateGenerator.cpp)
target_include_directories(prism_bench PRIVATE tools/bench)
target_link_libraries(prism_bench PRIVATE prism_analysis)
