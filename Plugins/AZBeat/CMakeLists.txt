# =============================================================================
#  AZ BEAT — VST3 / AU / Standalone instrument (Azimxodjayev Music)
#  AZ MUS ichidagi AZ BEAT kodidan (../../Source/Beat.h) yig'iladi
#  JUCE: -DJUCE_DIR=<yo'l> yoki ./JUCE papkasi (CI avtomatik yuklaydi)
# =============================================================================
cmake_minimum_required(VERSION 3.22)
project(AZBEAT VERSION 1.11.1)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options(/bigobj /MP /utf-8)
    add_compile_definitions(_USE_MATH_DEFINES NOMINMAX)
endif()
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
endif()

set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE" CACHE PATH "JUCE papkasi")
if(NOT EXISTS ${JUCE_DIR}/CMakeLists.txt)
    message(FATAL_ERROR "JUCE topilmadi: ${JUCE_DIR}")
endif()
add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/juce)

set(AZMUS_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

juce_add_plugin(AZBEAT
    PRODUCT_NAME "AZ BEAT"
    COMPANY_NAME "Azimxodjayev Music"
    COMPANY_WEBSITE "https://t.me/alifrecords"
    BUNDLE_ID "com.azimxodjayevmusic.azbeat"
    PLUGIN_MANUFACTURER_CODE Azmu
    PLUGIN_CODE AzBt
    DESCRIPTION "AZ BEAT - drum machine / beat sequencer"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Drum
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    ICON_BIG ${AZMUS_ROOT}/Resources/icon.png
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS VST3 AU Standalone)

juce_generate_juce_header(AZBEAT)

juce_add_binary_data(AZBEATData SOURCES
    ${AZMUS_ROOT}/Resources/InterRegular.otf ${AZMUS_ROOT}/Resources/InterMedium.otf
    ${AZMUS_ROOT}/Resources/InterSemiBold.otf ${AZMUS_ROOT}/Resources/InterBold.otf)

# litsenziya ochiq kaliti (AZ-Beats repodagi config/license_public_key.txt; CI har yig'ishda yangilaydi)
juce_add_binary_data(AZBEATKeyData HEADER_NAME AzKeyData.h NAMESPACE AZBEATKey SOURCES Resources/license_public_key.txt)

target_sources(AZBEAT PRIVATE Source/PluginProcessor.cpp)
target_include_directories(AZBEAT PRIVATE Source ${AZMUS_ROOT}/Source)
target_include_directories(AZBEAT SYSTEM PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/signalsmith-stretch/include
    ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/signalsmith-linear/include)

target_compile_definitions(AZBEAT PUBLIC
    AZ_BEAT_PLUGIN=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_AU=1
    JUCE_PLUGINHOST_LADSPA=0
    JUCE_PLUGINHOST_LV2=0
    JUCE_MODAL_LOOPS_PERMITTED=1)

target_link_libraries(AZBEAT
    PRIVATE AZBEATData AZBEATKeyData juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
