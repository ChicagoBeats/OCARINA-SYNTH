cmake_minimum_required(VERSION 3.22)
project(OcarinaGalaxies VERSION 1.0.0 LANGUAGES C CXX)
# Windows 7/8: Win7 API level and static runtime (no VC++ Redistributable needed).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(WIN32)
  add_compile_definitions(_WIN32_WINNT=0x0601 WINVER=0x0601 NTDDI_VERSION=0x06010000)
endif()
if(MSVC)
  add_compile_options(/utf-8 /bigobj)
endif()
include(FetchContent)
# Stay on JUCE 7: JUCE 8 dropped Windows 7/8.
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 7.0.12 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(OcarinaGalaxies
  COMPANY_NAME "Hazel Bandz" PRODUCT_NAME "OCARINA GALAXIES"
  PLUGIN_MANUFACTURER_CODE HzBd PLUGIN_CODE OcGl
  FORMATS VST3 Standalone IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE
  VST3_CATEGORIES Instrument Synth)
target_sources(OcarinaGalaxies PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(OcarinaGalaxies PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=1)
target_link_libraries(OcarinaGalaxies
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
# Creates JuceHeader.h (fixes C1083). Must come after target_link_libraries.
juce_generate_juce_header(OcarinaGalaxies)
