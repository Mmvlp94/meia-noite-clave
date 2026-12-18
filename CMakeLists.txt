cmake_minimum_required(VERSION 3.22)
project(MeiaNoiteClave VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: embute o runtime do Visual C++ no plugin (nao exige instalar nada no PC)
if(MSVC)
    add_compile_options(/utf-8)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE: baixado automaticamente (ou pasta local, se JUCE_LOCAL_DIR for informado)
if(DEFINED JUCE_LOCAL_DIR)
    add_subdirectory(${JUCE_LOCAL_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Kit visual Meia Noite (fontes embutidas)
juce_add_binary_data(MNKitData
    NAMESPACE MNKitBinary
    HEADER_NAME MNKitBinary.h
    SOURCES
        MNKit/Fonts/BebasNeue-Regular.ttf
        MNKit/Fonts/Inter-Regular.ttf
        MNKit/Fonts/Inter-SemiBold.ttf)

juce_add_plugin(MeiaNoiteClave
    COMPANY_NAME "Meia Noite Producoes"
    COMPANY_WEBSITE "https://www.meianoiteproducoes.com"
    PLUGIN_MANUFACTURER_CODE Mnpd
    PLUGIN_CODE Mcl1
    FORMATS VST3
    PRODUCT_NAME "Meia Noite Clave"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Analyzer)

juce_generate_juce_header(MeiaNoiteClave)

target_sources(MeiaNoiteClave PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(MeiaNoiteClave PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(MeiaNoiteClave
    PRIVATE
        MNKitData
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
