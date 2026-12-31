cmake_minimum_required(VERSION 3.22)
project(DiscordBridge VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    add_compile_options(/utf-8)
    # Ship a self-contained plugin without a separate Visual C++ runtime installer.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
option(BRIDGE_CORE_TESTS_ONLY "Build the portable transport core tests without JUCE" OFF)
enable_testing()
add_executable(bridge_core_tests tests/CoreTests.cpp)
target_include_directories(bridge_core_tests PRIVATE src)
add_test(NAME bridge_core_tests COMMAND bridge_core_tests)
if(BRIDGE_CORE_TESTS_ONLY)
    return()
endif()
# Vendored JUCE or an explicit developer checkout; official source revision pinned below.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE/CMakeLists.txt")
    add_subdirectory(third_party/JUCE)
elseif(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/JUCE")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 4f43011b96eb0636104cb3e433894cda98243626 GIT_SHALLOW FALSE)
    FetchContent_MakeAvailable(JUCE)
endif()
if(CMAKE_CROSSCOMPILING)
    set(BRIDGE_AUTO_MANIFEST FALSE)
else()
    set(BRIDGE_AUTO_MANIFEST TRUE)
endif()
juce_add_plugin(DiscordBridge
    COMPANY_NAME "Discord Bridge Open Source"
    PLUGIN_MANUFACTURER_CODE DBrg
    PLUGIN_CODE DcB1
    PRODUCT_NAME "Discord Bridge"
    BUNDLE_ID org.discordbridge.plugin
    FORMATS VST3
    VST3_CATEGORIES Fx Tools
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_AUTO_MANIFEST ${BRIDGE_AUTO_MANIFEST}
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(DiscordBridge PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp src/Transport.cpp)
target_include_directories(DiscordBridge PRIVATE src)
target_include_directories(DiscordBridge SYSTEM PRIVATE third_party/miniaudio)
target_compile_definitions(DiscordBridge PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=0 JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0)
target_link_libraries(DiscordBridge PRIVATE juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Direct test of the same processor code that is linked into the VST3.
add_executable(bridge_processor_tests tests/ProcessorTests.cpp)
target_include_directories(bridge_processor_tests PRIVATE $<TARGET_PROPERTY:DiscordBridge,INCLUDE_DIRECTORIES>)
target_compile_definitions(bridge_processor_tests PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
target_link_libraries(bridge_processor_tests PRIVATE DiscordBridge)
add_test(NAME bridge_processor_tests COMMAND bridge_processor_tests)

if(WIN32)
    get_target_property(JUCE_MODULES juce::juce_audio_processors INTERFACE_JUCE_MODULE_PATH)
    set(VST3_SDK "${JUCE_MODULES}/juce_audio_processors/format_types/VST3_SDK")
    add_executable(bridge_vst3_probe tests/Vst3Probe.cpp
        "${VST3_SDK}/pluginterfaces/base/coreiids.cpp"
        "${VST3_SDK}/pluginterfaces/base/funknown.cpp"
        "${VST3_SDK}/public.sdk/source/vst/vstinitiids.cpp")
    target_include_directories(bridge_vst3_probe PRIVATE "${VST3_SDK}")
    target_link_libraries(bridge_vst3_probe PRIVATE ole32)
    add_dependencies(bridge_vst3_probe DiscordBridge_VST3)
    add_test(NAME bridge_vst3_probe COMMAND bridge_vst3_probe "$<TARGET_FILE:DiscordBridge_VST3>")
endif()
