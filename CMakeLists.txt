cmake_minimum_required(VERSION 3.22)

project(PRISMQ VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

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

if(PRISM_BUILD_TESTS)
    enable_testing()
    add_executable(prism_core_tests
        tests/core/TestMain.cpp
        tests/core/TestFilters.cpp
        tests/core/TestLinearPhase.cpp)
    target_link_libraries(prism_core_tests PRIVATE prism_core)
    add_test(NAME core_tests COMMAND prism_core_tests)
endif()

if(PRISM_BUILD_PLUGIN)
    add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)
    add_subdirectory(src/plugin)
    if(PRISM_BUILD_TESTS)
        add_subdirectory(tests/plugin)
    endif()
endif()
