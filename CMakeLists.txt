cmake_minimum_required(VERSION 3.22)
project(AOBassDrive VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
endif()

# JUCE: use a local checkout if JUCE_DIR is given, otherwise download the pinned release.
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(AO_FORMATS AU VST3)
else()
    set(AO_FORMATS VST3)
endif()

juce_add_plugin(AOBassDrive
    COMPANY_NAME "Nert's Plugins"
    BUNDLE_ID com.personal.aobassdrive
    PLUGIN_MANUFACTURER_CODE Prsn
    PLUGIN_CODE Aomc
    FORMATS ${AO_FORMATS}
    PRODUCT_NAME "AO Bass Suite"
    DESCRIPTION "Dual-voice bass distortion, circuit model"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Stock cab IRs and factory presets are compiled into the plug-in.
file(GLOB AO_IRS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/irs/*.wav")
file(GLOB AO_PRESETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/presets/*.aopreset")
juce_add_binary_data(AOBassDriveData SOURCES ${AO_IRS} ${AO_PRESETS})

target_sources(AOBassDrive PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(AOBassDrive PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(AOBassDrive
    PRIVATE AOBassDriveData juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Offline DSP test (no JUCE needed)
add_executable(dsp_test tests/dsp_test.cpp)

