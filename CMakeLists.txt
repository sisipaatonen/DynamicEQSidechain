cmake_minimum_required(VERSION 3.22)

project(Sofa VERSION 1.0.0)

include(FetchContent)
FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.12
)
FetchContent_MakeAvailable(juce)

juce_add_plugin(Sofa
    COMPANY_NAME           "Sofa"
    IS_SYNTH               FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_MIDI_INPUT FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Sofa
    PLUGIN_CODE             Sofa
    FORMATS                 AU VST3 Standalone
    PRODUCT_NAME            "Sofa"
    DESCRIPTION             "Sidechain dynamic EQ - make vocals sit in the mix"
)

target_sources(Sofa
    PRIVATE
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
        Source/DSP/DynamicEQBand.h
        Source/DSP/DynamicEQBand.cpp
        Source/DSP/SidechainAnalyzer.h
        Source/DSP/SidechainAnalyzer.cpp
        Source/DSP/EnvelopeFollower.h
        Source/DSP/EnvelopeFollower.cpp
        Source/GUI/SpectrumAnalyzerComponent.h
        Source/GUI/SpectrumAnalyzerComponent.cpp
)

juce_generate_juce_header(Sofa)

target_compile_definitions(Sofa
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(Sofa
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
