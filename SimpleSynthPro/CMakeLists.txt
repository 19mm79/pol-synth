cmake_minimum_required(VERSION 3.22)
project(SimpleSynthPro VERSION 1.0.0)

# Off by default so CI and non-admin builds never fail on the copy step.
option(COPY_AFTER_BUILD "Copy the VST3 into the system plugin folder after building" OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(SimpleSynthPro
    COMPANY_NAME "MyCompany"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD ${COPY_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE Mycp
    PLUGIN_CODE Sspr
    FORMATS VST3 Standalone
    PRODUCT_NAME "Simple Synth Pro")

target_sources(SimpleSynthPro PRIVATE
    Source/Params.h
    Source/SynthEngine.h
    Source/SynthEngine.cpp
    Source/Fx.h
    Source/Arp.h
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp)

target_compile_definitions(SimpleSynthPro PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(SimpleSynthPro
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
