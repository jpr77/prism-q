juce_add_console_app(prism_plugin_tests PRODUCT_NAME "PRISM Q plugin tests")
target_sources(prism_plugin_tests PRIVATE PluginTests.cpp)
target_link_libraries(prism_plugin_tests PRIVATE prism_plugin_sources)
target_compile_definitions(prism_plugin_tests PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_STANDALONE_APPLICATION=1
    PRISM_TEST_DATA_DIR="${CMAKE_SOURCE_DIR}/tests/data")
add_test(NAME plugin_tests COMMAND prism_plugin_tests)
set_tests_properties(plugin_tests PROPERTIES TIMEOUT 1800)
