cmake_minimum_required(VERSION 3.22)
project(AIOVocal VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: lokalny katalog (-DJUCE_DIR=...) albo automatyczne pobranie z GitHuba
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

juce_add_plugin(AIOVocal
    COMPANY_NAME "AIO Audio"
    BUNDLE_ID com.aioaudio.aiovocal
    PLUGIN_MANUFACTURER_CODE Aioa
    PLUGIN_CODE Aiov
    PRODUCT_NAME "AIO Vocal"
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Dynamics EQ)

juce_add_binary_data(AIOVocalData SOURCES Resources/background.png)
set_target_properties(AIOVocalData PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(AIOVocal PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/VocalAnalyzer.cpp)

target_compile_definitions(AIOVocal PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(AIOVocal
    PRIVATE AIOVocalData juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(AIOVocal PRIVATE /utf-8)
endif()

# ---- AIO Tune: osobny plugin auto-tune (ten sam silnik PSOLA) ----
juce_add_plugin(AIOTune
    COMPANY_NAME "AIO Audio"
    BUNDLE_ID com.aioaudio.aiotune
    PLUGIN_MANUFACTURER_CODE Aioa
    PLUGIN_CODE Aiot
    PRODUCT_NAME "AIO Tune"
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx "Pitch Shift")

target_sources(AIOTune PRIVATE
    Source/Tune/TuneProcessor.cpp
    Source/Tune/TuneEditor.cpp)

target_compile_definitions(AIOTune PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(AIOTune
    PRIVATE AIOVocalData juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(AIOTune PRIVATE /utf-8)
endif()

# ---- AIO Harmony: harmonizer wokalu (ten sam silnik PSOLA) ----
juce_add_plugin(AIOHarmony
    COMPANY_NAME "AIO Audio"
    BUNDLE_ID com.aioaudio.aioharmony
    PLUGIN_MANUFACTURER_CODE Aioa
    PLUGIN_CODE Aioh
    PRODUCT_NAME "AIO Harmony"
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx "Pitch Shift")

target_sources(AIOHarmony PRIVATE
    Source/Harmony/HarmonyProcessor.cpp
    Source/Harmony/HarmonyEditor.cpp)

target_compile_definitions(AIOHarmony PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(AIOHarmony
    PRIVATE AIOVocalData juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(AIOHarmony PRIVATE /utf-8)
endif()

# ---- AIO Chop: glitch wokalu zsynchronizowany z tempem ----
juce_add_plugin(AIOChop
    COMPANY_NAME "AIO Audio"
    BUNDLE_ID com.aioaudio.aiochop
    PLUGIN_MANUFACTURER_CODE Aioa
    PLUGIN_CODE Aioc
    PRODUCT_NAME "AIO Chop"
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Delay)

target_sources(AIOChop PRIVATE
    Source/Chop/ChopProcessor.cpp
    Source/Chop/ChopEditor.cpp)

target_compile_definitions(AIOChop PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(AIOChop
    PRIVATE AIOVocalData juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(AIOChop PRIVATE /utf-8)
endif()

# ---- AIO Shape: rysowane krzywe czasu / głośności / filtra / panoramy ----
juce_add_plugin(AIOShape
    COMPANY_NAME "AIO Audio"
    BUNDLE_ID com.aioaudio.aioshape
    PLUGIN_MANUFACTURER_CODE Aioa
    PLUGIN_CODE Aios
    PRODUCT_NAME "AIO Shape"
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Delay)

target_sources(AIOShape PRIVATE
    Source/Shape/ShapeProcessor.cpp
    Source/Shape/ShapeEditor.cpp)

target_compile_definitions(AIOShape PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(AIOShape
    PRIVATE AIOVocalData juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(AIOShape PRIVATE /utf-8)
endif()

# ---- AIO Reference: aplikacja porównująca miks z referencją ----
juce_add_gui_app(AIOReference
    PRODUCT_NAME "AIO Reference"
    COMPANY_NAME "AIO Audio"
    BUNDLE_ID com.aioaudio.aioreference)

target_sources(AIOReference PRIVATE
    Source/Reference/RefApp.cpp
    Source/Reference/RefComponent.cpp
    Source/Reference/RefAnalysis.cpp)

target_compile_definitions(AIOReference PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_APPLICATION_NAME_STRING="AIO Reference"
    JUCE_APPLICATION_VERSION_STRING="1.0.0")

target_link_libraries(AIOReference
    PRIVATE AIOVocalData juce::juce_gui_basics juce::juce_audio_formats juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(AIOReference PRIVATE /utf-8)
endif()

option(AIO_BUILD_TESTS "Buduj test offline" OFF)
if(AIO_BUILD_TESTS)
    juce_add_console_app(AIOVocalTest PRODUCT_NAME "AIOVocalTest")
    target_sources(AIOVocalTest PRIVATE tests/TestMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/VocalAnalyzer.cpp)
    target_compile_definitions(AIOVocalTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="AIO Vocal")
    target_link_libraries(AIOVocalTest PRIVATE AIOVocalData juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(AIOTuneTest PRODUCT_NAME "AIOTuneTest")
    target_sources(AIOTuneTest PRIVATE tests/TuneTest.cpp Source/Tune/TuneProcessor.cpp Source/Tune/TuneEditor.cpp)
    target_compile_definitions(AIOTuneTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(AIOTuneTest PRIVATE AIOVocalData juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    juce_add_console_app(AIOHarmonyTest PRODUCT_NAME "AIOHarmonyTest")
    target_sources(AIOHarmonyTest PRIVATE tests/HarmonyTest.cpp Source/Harmony/HarmonyProcessor.cpp Source/Harmony/HarmonyEditor.cpp)
    target_compile_definitions(AIOHarmonyTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(AIOHarmonyTest PRIVATE AIOVocalData juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    juce_add_console_app(AIOChopTest PRODUCT_NAME "AIOChopTest")
    target_sources(AIOChopTest PRIVATE tests/ChopTest.cpp Source/Chop/ChopProcessor.cpp Source/Chop/ChopEditor.cpp)
    target_compile_definitions(AIOChopTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(AIOChopTest PRIVATE AIOVocalData juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    juce_add_console_app(AIOShapeTest PRODUCT_NAME "AIOShapeTest")
    target_sources(AIOShapeTest PRIVATE tests/ShapeTest.cpp Source/Shape/ShapeProcessor.cpp Source/Shape/ShapeEditor.cpp)
    target_compile_definitions(AIOShapeTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(AIOShapeTest PRIVATE AIOVocalData juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    juce_add_console_app(AIORefTest PRODUCT_NAME "AIORefTest")
    target_sources(AIORefTest PRIVATE tests/RefTest.cpp Source/Reference/RefComponent.cpp Source/Reference/RefAnalysis.cpp)
    target_compile_definitions(AIORefTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1)
    target_link_libraries(AIORefTest PRIVATE AIOVocalData juce::juce_gui_basics juce::juce_audio_formats juce::juce_dsp juce::juce_recommended_config_flags)
endif()
