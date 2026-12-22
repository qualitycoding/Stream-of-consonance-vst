cmake_minimum_required(VERSION 3.22)
project(StreamOfConsonance VERSION 0.1.0)

# JUCE 8.0.15 pinned (D-001, A-008: Windows x64 target; JUCE_PATH defaults to ENVIRONMENT.md D:/JUCE).
set(JUCE_PATH "D:/JUCE" CACHE PATH "Path to JUCE 8.0.15 checkout")

# Must be at directory scope BEFORE add_subdirectory (ENVIRONMENT.md build gotcha).
add_compile_definitions(JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
add_subdirectory(${JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE)

juce_add_plugin(StreamOfConsonance
    COMPANY_NAME "qualitycoding"
    BUNDLE_ID com.qualitycoding.streamofconsonance
    PLUGIN_MANUFACTURER_CODE SocQ
    PLUGIN_CODE ScV1
    FORMATS VST3 Standalone
    VERSION ${PROJECT_VERSION}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth)

juce_generate_juce_header(StreamOfConsonance)

target_sources(StreamOfConsonance PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/GeneratorThread.cpp
    src/MpeOutput.cpp
    src/SynthVoice.cpp
    src/soc_core.cpp)

target_include_directories(StreamOfConsonance PRIVATE src ${CMAKE_CURRENT_SOURCE_DIR}/third_party)

target_link_libraries(StreamOfConsonance PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_devices)

target_compile_features(StreamOfConsonance PRIVATE cxx_std_17)

option(SOC_BUILD_PLUGIN_TESTS "Build non-frozen plugin verification tests" ON)
if (SOC_BUILD_PLUGIN_TESTS)
    add_executable(soc_plugin_tests tests/plugin/test_plugin.cpp)
    target_link_libraries(soc_plugin_tests PRIVATE StreamOfConsonance juce::juce_audio_utils)
    target_include_directories(soc_plugin_tests PRIVATE src)
    target_compile_features(soc_plugin_tests PRIVATE cxx_std_17)
endif()

# JUCE-free offline reference renderer used by S-011 correlation checks.
add_executable(soc_offline_render tools/offline_render.cpp src/SynthVoice.cpp src/soc_core.cpp)
target_include_directories(soc_offline_render PRIVATE src)
target_compile_features(soc_offline_render PRIVATE cxx_std_17)
