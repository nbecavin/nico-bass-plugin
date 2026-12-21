cmake_minimum_required(VERSION 3.22)
project(UndertowBass VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use a local JUCE checkout with -DJUCE_DIR=path/to/JUCE, otherwise download it.
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# --- Dev loop -----------------------------------------------------------------
# After each build, copy the .vst3 where the DAW scans it. The default on Windows
# is the per-user VST3 folder (no admin rights needed); add it to Reaper's VST paths.
option(UNDERTOW_COPY_AFTER_BUILD "Copy the plugin to UNDERTOW_VST3_DIR after each build" ON)
if(WIN32)
    file(TO_CMAKE_PATH "$ENV{LOCALAPPDATA}/Programs/Common/VST3" _undertow_default_vst3_dir)
    set(UNDERTOW_VST3_DIR "${_undertow_default_vst3_dir}" CACHE PATH "Where the VST3 is copied after build")
    set(REAPER_EXE "C:/Program Files/REAPER (x64)/reaper.exe" CACHE FILEPATH "reaper.exe launched by the Visual Studio debugger")
    set(REAPER_TEST_PROJECT "" CACHE FILEPATH "Optional .rpp opened by the debugger (e.g. a bass loop with the plugin on it)")
endif()

set(_undertow_copy_args COPY_PLUGIN_AFTER_BUILD FALSE)
if(UNDERTOW_COPY_AFTER_BUILD)
    set(_undertow_copy_args COPY_PLUGIN_AFTER_BUILD TRUE)
    if(UNDERTOW_VST3_DIR)
        file(MAKE_DIRECTORY "${UNDERTOW_VST3_DIR}")
        list(APPEND _undertow_copy_args VST3_COPY_DIR "${UNDERTOW_VST3_DIR}")
    endif()
endif()

juce_add_plugin(UndertowBass
    COMPANY_NAME "Undertow Audio"
    PRODUCT_NAME "Undertow Bass"
    BUNDLE_ID com.undertowaudio.undertowbass
    PLUGIN_MANUFACTURER_CODE Udtw
    PLUGIN_CODE Ubd1
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    ${_undertow_copy_args}
    VST3_CATEGORIES Fx Distortion)

target_sources(UndertowBass PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(UndertowBass PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(UndertowBass
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Visual Studio: F5 on the VST3 target starts Reaper with the debugger attached.
if(MSVC)
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT UndertowBass_VST3)
    set_target_properties(UndertowBass_VST3 PROPERTIES VS_DEBUGGER_COMMAND "${REAPER_EXE}")
    if(REAPER_TEST_PROJECT)
        set_target_properties(UndertowBass_VST3 PROPERTIES VS_DEBUGGER_COMMAND_ARGUMENTS "\"${REAPER_TEST_PROJECT}\"")
    endif()
endif()
