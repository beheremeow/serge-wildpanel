juce_add_plugin(Wildpanel
  COMPANY_NAME "Wildpanel"
  BUNDLE_ID "com.wildpanel.wildpanel"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  PLUGIN_MANUFACTURER_CODE Wdpn
  PLUGIN_CODE Wpn1
  FORMATS VST3 AU Standalone
  VST3_CATEGORIES Instrument Synth
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  PRODUCT_NAME "Wildpanel"
  COPY_PLUGIN_AFTER_BUILD ${WP_COPY_PLUGIN})

target_sources(Wildpanel PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
  Source/PatchPanel.cpp)

target_compile_definitions(Wildpanel PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Wildpanel
  PRIVATE
    wp_core
    juce::juce_audio_utils
    juce::juce_dsp
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
