# PRISM Q — plugin JUCE
#
# Las fuentes del plugin se agrupan en una librería INTERFACE para compilarlas tanto en el
# plugin como en las pruebas de integración (tests/plugin).

juce_add_binary_data(PrismQData
    HEADER_NAME PrismQData.h
    NAMESPACE PrismQData
    SOURCES ${PROJECT_SOURCE_DIR}/resources/models/mtt_vgg.pqnn)

add_library(prism_plugin_sources INTERFACE)
target_sources(prism_plugin_sources INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Parameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/DesignWorker.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/AudioEngine.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/SpectrumAnalyzer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/AnalysisRecorder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/AnalysisController.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ProposalController.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/AnalysisPanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/ProposalPanel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/PluginProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/PluginEditor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/PrismLookAndFeel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/EqGraph.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/BandPanel.cpp)
target_include_directories(prism_plugin_sources INTERFACE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(prism_plugin_sources INTERFACE
    prism_core
    prism_analysis
    PrismQData
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(prism_plugin_sources INTERFACE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    PRISM_BUILD_COMMIT="${PRISM_BUILD_COMMIT}"
    PRISM_VERSION_STRING="${PROJECT_VERSION}")

# En Linux (solo CI/pruebas) se pueden desactivar extensiones X11 cuyos headers no estén instalados.
option(PRISM_LINUX_MINIMAL_X11 "Linux: desactivar Xrandr/Xinerama/Xcursor/Xrender y dispositivos de audio" OFF)
if(UNIX AND NOT APPLE AND PRISM_LINUX_MINIMAL_X11)
    target_compile_definitions(prism_plugin_sources INTERFACE
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XINPUT=0
        JUCE_ALSA=0 JUCE_JACK=0)
endif()

# Audio Unit solo existe en macOS
set(PRISM_PLUGIN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PRISM_PLUGIN_FORMATS AU)
endif()

juce_add_plugin(PrismQ
    COMPANY_NAME "PRISM Audio"
    PRODUCT_NAME "PRISM Q"
    BUNDLE_ID "com.prismaudio.prismq"
    PLUGIN_MANUFACTURER_CODE Prsm
    PLUGIN_CODE Prq1
    FORMATS ${PRISM_PLUGIN_FORMATS}
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx EQ
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION})

target_link_libraries(PrismQ PRIVATE prism_plugin_sources)
