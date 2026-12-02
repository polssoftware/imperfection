cmake_minimum_required(VERSION 3.22)
project(Imperfection VERSION 1.0.0 LANGUAGES C CXX)
set(JUCE_DIR "" CACHE PATH "Path to a JUCE 8 checkout")
if(JUCE_DIR)
    add_subdirectory("${JUCE_DIR}" juce)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()
juce_add_plugin(Imperfection
    COMPANY_NAME "polS Software"
    BUNDLE_ID software.pols.imperfection
    PLUGIN_MANUFACTURER_CODE PolS
    PLUGIN_CODE Impf
    FORMATS VST3
    VST3_CATEGORIES Fx
    PRODUCT_NAME "Imperfection")
target_sources(Imperfection PRIVATE Source/Plugin.cpp)
target_compile_features(Imperfection PRIVATE cxx_std_17)
target_compile_definitions(Imperfection PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Imperfection PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)

option(IMPERFECTION_BUILD_TESTS "Build the processor smoke test" OFF)
if(IMPERFECTION_BUILD_TESTS)
    enable_testing()
    add_executable(ImperfectionSmoke Tests/Smoke.cpp)
    target_compile_features(ImperfectionSmoke PRIVATE cxx_std_17)
    target_include_directories(ImperfectionSmoke PRIVATE $<TARGET_PROPERTY:Imperfection,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ImperfectionSmoke PRIVATE $<TARGET_PROPERTY:Imperfection,COMPILE_DEFINITIONS>)
    target_link_libraries(ImperfectionSmoke PRIVATE Imperfection)
    add_test(NAME ImperfectionSmoke COMMAND ImperfectionSmoke)
endif()



