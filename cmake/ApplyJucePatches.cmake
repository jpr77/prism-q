# Aplica los parches de patches/juce/*.patch al árbol de JUCE, una sola vez.
# Uso en modo script: cmake -DJUCE_DIR=<ruta> -DPATCH_DIR=<ruta> -P ApplyJucePatches.cmake
# Si un parche ya está aplicado (git apply --reverse --check pasa) se omite; si no aplica limpio,
# la configuración falla: nunca se compila con un JUCE a medio parchear. Ver docs/DECISIONS.md (D63).
if(NOT JUCE_DIR OR NOT PATCH_DIR)
    message(FATAL_ERROR "ApplyJucePatches: faltan JUCE_DIR o PATCH_DIR")
endif()
find_package(Git REQUIRED)
file(GLOB _patches "${PATCH_DIR}/*.patch")
list(SORT _patches)
foreach(_p IN LISTS _patches)
    get_filename_component(_name "${_p}" NAME)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${JUCE_DIR}" apply --reverse --check "${_p}"
                    RESULT_VARIABLE _already OUTPUT_QUIET ERROR_QUIET)
    if(_already EQUAL 0)
        message(STATUS "Parche de JUCE ya aplicado: ${_name}")
        continue()
    endif()
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${JUCE_DIR}" apply "${_p}"
                    RESULT_VARIABLE _rc ERROR_VARIABLE _err)
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "No se pudo aplicar el parche de JUCE ${_name}:\n${_err}")
    endif()
    message(STATUS "Parche de JUCE aplicado: ${_name}")
endforeach()
