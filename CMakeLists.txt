cmake_minimum_required(VERSION 3.24)

# One build for Apple Silicon and Intel Macs. Ignored on Windows.
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "")

project(ToneShelf VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.2
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(ToneShelfFonts
    HEADER_NAME ToneShelfFonts.h
    NAMESPACE ToneShelfFonts
    SOURCES
        assets/fonts/BarlowSemiCondensed-Medium.ttf
        assets/fonts/BarlowSemiCondensed-SemiBold.ttf
)

set(TONESHELF_SOURCES
    src/BrowserView.cpp
    src/BrowserView.h
    src/Dsp.h
    src/Effects.cpp
    src/Effects.h
    src/EffectsAmp.cpp
    src/EffectsDrive.cpp
    src/EffectsDynamics.cpp
    src/EffectsModulation.cpp
    src/EffectsSpace.cpp
    src/EffectsTone.cpp
    src/LookAndFeel.cpp
    src/LookAndFeel.h
    src/PluginEditor.cpp
    src/PluginEditor.h
    src/PluginProcessor.cpp
    src/PluginProcessor.h
    src/Presets.cpp
    src/Presets.h
    src/Rack.cpp
    src/Rack.h
    src/RackView.cpp
    src/RackView.h
)

set(TONESHELF_LIBRARIES
    ToneShelfFonts
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_basics
)

juce_add_plugin(ToneShelf
    COMPANY_NAME "Plugins by Dom"
    BUNDLE_ID "com.pluginsbydom.toneshelf"
    PLUGIN_MANUFACTURER_CODE TnSh
    PLUGIN_CODE TnS1
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Distortion
    PRODUCT_NAME "ToneShelf"
    DESCRIPTION "Guitar amp and effects rack"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

target_sources(ToneShelf PRIVATE ${TONESHELF_SOURCES})
target_compile_definitions(ToneShelf PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)
target_link_libraries(ToneShelf PRIVATE
    ${TONESHELF_LIBRARIES}
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
juce_generate_juce_header(ToneShelf)

option(TONESHELF_BUILD_TESTS "Build native tests" ON)
if(TONESHELF_BUILD_TESTS)
    enable_testing()
    juce_add_console_app(ToneShelfTests PRODUCT_NAME "ToneShelfTests")
    target_sources(ToneShelfTests PRIVATE tests/ToneShelfTests.cpp ${TONESHELF_SOURCES})
    target_compile_definitions(ToneShelfTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ToneShelfTests PRIVATE
        ${TONESHELF_LIBRARIES}
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )
    juce_generate_juce_header(ToneShelfTests)
    add_test(NAME ToneShelfTests COMMAND ToneShelfTests)
endif()
