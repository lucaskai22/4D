cmake_minimum_required(VERSION 3.22)

# --- must be set BEFORE project() ---------------------------------------------------------------
# macOS: universal binary (Apple Silicon + Intel)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
# Windows: static runtime, so users don't need the Visual C++ redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(ThreeDSpace VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(COPY_AFTER_BUILD "Copy the plugin to the system VST3 folder after building" ON)
option(BUILD_AU         "Also build an Audio Unit (macOS only)" OFF)
option(BUILD_STANDALONE "Also build a standalone app (handy for testing without a DAW)" OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.8
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

set(PLUGIN_FORMATS VST3)
if(BUILD_AU AND APPLE)
    list(APPEND PLUGIN_FORMATS AU)
endif()
if(BUILD_STANDALONE)
    list(APPEND PLUGIN_FORMATS Standalone)
endif()

juce_add_plugin(ThreeDSpace
    COMPANY_NAME                "3D SPACE Audio"
    PRODUCT_NAME                "3D SPACE"
    PLUGIN_MANUFACTURER_CODE    Tdsp
    PLUGIN_CODE                 Tds1
    FORMATS                     ${PLUGIN_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    VST3_CATEGORIES             Fx Analyzer Spatial
    AU_MAIN_TYPE                kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD     ${COPY_AFTER_BUILD})

target_sources(ThreeDSpace PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/SpaceView.cpp)

target_compile_definitions(ThreeDSpace PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

target_link_libraries(ThreeDSpace
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Optional: unit tests for the pure math / analysis code (no JUCE needed)
add_executable(test_math EXCLUDE_FROM_ALL tests/test_math.cpp)
target_include_directories(test_math PRIVATE Source)
add_executable(test_analyzer EXCLUDE_FROM_ALL tests/test_analyzer.cpp)
target_include_directories(test_analyzer PRIVATE Source)
