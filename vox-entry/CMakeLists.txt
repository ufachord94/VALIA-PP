cmake_minimum_required(VERSION 3.22)

project(VOX_ENTRY VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime so the .vst3 runs on any Windows PC without VC++ redistributables
if (MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if (APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

# JUCE: use a local checkout if given (-DJUCE_DIR=...), otherwise download it.
if (DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(VOX_FORMATS VST3 Standalone)
if (APPLE)
    list(APPEND VOX_FORMATS AU)
endif()

juce_add_plugin(VoxEntry
    COMPANY_NAME "Unai Audio"
    BUNDLE_ID "com.unaiaudio.voxentry"
    PLUGIN_MANUFACTURER_CODE Unai
    PLUGIN_CODE Vxen
    FORMATS ${VOX_FORMATS}
    PRODUCT_NAME "Vox Entry"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb Delay
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(VoxEntry PRIVATE
    Source/EntryDSP.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/WaveformView.cpp)

target_compile_definitions(VoxEntry PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(VoxEntry
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline renderer used for testing the DSP (renders every mode from a WAV file)
option(VOX_BUILD_CLI "Build the offline render CLI" ON)
if (VOX_BUILD_CLI)
    juce_add_console_app(VoxEntryCli PRODUCT_NAME "voxentry-cli")
    target_sources(VoxEntryCli PRIVATE tools/render_cli.cpp Source/EntryDSP.cpp)
    target_include_directories(VoxEntryCli PRIVATE Source)
    target_compile_definitions(VoxEntryCli PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(VoxEntryCli PRIVATE
        juce::juce_audio_formats juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()

# Dev-only: renders the GUI of every mode to PNG files
option(VOX_BUILD_SNAPSHOT "Build the GUI snapshot tool" OFF)
if (VOX_BUILD_SNAPSHOT)
    juce_add_console_app(VoxEntrySnapshot PRODUCT_NAME "voxentry-snapshot")
    target_sources(VoxEntrySnapshot PRIVATE tools/ui_snapshot.cpp Source/EntryDSP.cpp
        Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/WaveformView.cpp)
    target_include_directories(VoxEntrySnapshot PRIVATE Source)
    target_compile_definitions(VoxEntrySnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(VoxEntrySnapshot PRIVATE juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
