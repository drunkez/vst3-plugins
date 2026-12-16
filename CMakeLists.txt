cmake_minimum_required(VERSION 3.22)
project(DynamicAQ VERSION 2.1.0 LANGUAGES C CXX)

include(CTest)
if(BUILD_TESTING)
    add_executable(EngineTests engine_tests.cpp)
    target_compile_features(EngineTests PRIVATE cxx_std_20)
    add_test(NAME EngineTests COMMAND EngineTests)
    add_executable(EffectsTests effects/Tests.cpp)
    target_compile_features(EffectsTests PRIVATE cxx_std_20)
    add_test(NAME EffectsTests COMMAND EffectsTests)
endif()

option(AQ_BUILD_PLUGIN "Build the JUCE VST3" ON)
if(NOT AQ_BUILD_PLUGIN)
    return()
endif()

set(JUCE_SOURCE_DIR "" CACHE PATH "Optional local JUCE source checkout")
if(JUCE_SOURCE_DIR)
    add_subdirectory("${JUCE_SOURCE_DIR}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(DynamicAQ
    COMPANY_NAME "Dynamic AQ"
    BUNDLE_ID "audio.dynamicaq.equalizer"
    PLUGIN_MANUFACTURER_CODE DyAq
    PLUGIN_CODE DaQx
    PRODUCT_NAME "Dynamic AQ"
    FORMATS VST3
    VST3_CATEGORIES Fx EQ Dynamics
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(DynamicAQ PRIVATE processor.cpp engine.hpp panel.hpp juce_canvas.hpp)
target_compile_features(DynamicAQ PRIVATE cxx_std_20)
target_compile_definitions(DynamicAQ PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(DynamicAQ PRIVATE juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags)

function(aq_effect target title code model category)
    juce_add_plugin(${target}
        COMPANY_NAME "Dynamic AQ"
        BUNDLE_ID "audio.dynamicaq.${target}"
        PLUGIN_MANUFACTURER_CODE DyAq
        PLUGIN_CODE ${code}
        PRODUCT_NAME "${title}"
        FORMATS VST3
        VST3_CATEGORIES Fx ${category}
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(${target} PRIVATE effects/Plugin.cpp effects/DSP.hpp)
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_compile_definitions(${target} PRIVATE AQ_EFFECT=${model}
        PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(${target} PRIVATE juce::juce_audio_processors
        PUBLIC juce::juce_recommended_config_flags)
endfunction()

aq_effect(AQEcho "AQ Echo" AqEc 0 Delay)
aq_effect(AQFET "AQ FET" AqFt 1 Dynamics)
aq_effect(AQBus "AQ Bus" AqBs 2 Dynamics)
aq_effect(AQSpace "AQ Space" AqSp 3 Reverb)
