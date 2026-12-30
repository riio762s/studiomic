cmake_minimum_required(VERSION 3.22)
project(StudioMic VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Build the Microsoft runtime into the plugin so nothing extra has to be installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(StudioMic
    COMPANY_NAME "Home Studio"
    BUNDLE_ID com.homestudio.studiomic
    PLUGIN_MANUFACTURER_CODE Hstd
    PLUGIN_CODE Smic
    FORMATS VST3
    PRODUCT_NAME "Studio Mic"
    VST3_CATEGORIES Fx Dynamics)

target_sources(StudioMic PRIVATE Source/Plugin.cpp Source/Editor.cpp)
target_compile_definitions(StudioMic PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(StudioMic
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

enable_testing()
add_executable(engine_test Tests/engine_test.c)
if(NOT MSVC)
    target_link_libraries(engine_test PRIVATE m)
endif()
add_test(NAME engine COMMAND engine_test)
