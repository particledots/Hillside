# The Hillside plugin wrapper: what Logic sees (an AU MIDI effect, type aumi), the controls and the panel.
# The envelope, the gate and the CC stream live in ../engine.
#
# The identifiers below were chosen once, for the first build (0.1.0), and must never change (Logic finds saved
# projects' plugins by them). Declared as a MIDI effect the same way as Ogdoad, Strange Drift and Continuo.

juce_add_plugin(Hillside
    COMPANY_NAME                "particledots"
    BUNDLE_ID                   com.particledots.hillside
    PLUGIN_MANUFACTURER_CODE    Pdot
    PLUGIN_CODE                 Hlsd
    FORMATS                     AU VST3
    PRODUCT_NAME                "Hillside"      # the file name stays, so the installer replaces the old copy
    PLUGIN_NAME                 "Envra ASDR"    # the name Logic shows (0.3.0; "Hillside" before)
    DESCRIPTION                 "ADSR envelope as MIDI CC (inspired by the Instruo ceis; not affiliated)"
    IS_SYNTH                    FALSE
    IS_MIDI_EFFECT              TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx
    AU_MAIN_TYPE                kAudioUnitType_MIDIProcessor
)

target_sources(Hillside PRIVATE
    Source/Parameters.h
    Source/Parameters.cpp
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/Style.h
)

target_compile_definitions(Hillside PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Hillside
    PRIVATE
        hillside_engine
        HillsideFonts
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
