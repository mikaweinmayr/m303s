cmake_minimum_required(VERSION 3.22)

project(m303s VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE is downloaded when you configure the project; it is not part of this repository.
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.9
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(PLUGIN_FORMATS VST3 AU Standalone)
else()
    set(PLUGIN_FORMATS VST3 Standalone)
endif()

juce_add_plugin(M303S
    COMPANY_NAME "MW Audio"
    PLUGIN_MANUFACTURER_CODE Mwau
    PLUGIN_CODE M3s1
    FORMATS ${PLUGIN_FORMATS}
    BUNDLE_ID com.mwaudio.m303s
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    PRODUCT_NAME "m303s"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(M303S PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Shared/AcidVoice.cpp
    Shared/Arpeggiator.cpp
    Shared/Effects.cpp
    Shared/Generator.cpp
    Shared/PanelEditor.cpp
    Shared/StandaloneApp.cpp)

if(APPLE)
    target_sources(M303S PRIVATE Shared/WindowFloat.mm)
else()
    target_sources(M303S PRIVATE Shared/WindowFloat.cpp)
endif()

target_include_directories(M303S PRIVATE Source Shared)

target_compile_definitions(M303S PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
    STANDALONE_NATIVE_WINDOW=1)

target_link_libraries(M303S
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
