cmake_minimum_required(VERSION 3.22)
project(TonexVolCalibrator VERSION 2.0.3)

set(APP_VERSION_LABEL "2.0.3")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(TonexVolCalibrator
    COMPANY_NAME "CustomAudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Cust
    PLUGIN_CODE BCal
    FORMATS VST3 Standalone
    PRODUCT_NAME "Tonex Volume Calibrator"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/app_icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/app_icon.png"
)

juce_generate_juce_header(TonexVolCalibrator)

target_sources(TonexVolCalibrator
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.h
        Source/Loudness.h
        Source/TonexMidiMap.h
        Source/Theme.h
)

target_compile_definitions(TonexVolCalibrator
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(TonexVolCalibrator
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
