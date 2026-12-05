# Headless host test: loads the built VST3, plays notes, checks output and
# state round-trip, and renders the editor to a PNG.
juce_add_console_app(wp_hosttest PRODUCT_NAME "wp_hosttest")
target_sources(wp_hosttest PRIVATE main.cpp)
target_compile_definitions(wp_hosttest PRIVATE
  JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_PLUGINHOST_AU=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(wp_hosttest PRIVATE juce::juce_audio_processors juce::juce_gui_basics
  PUBLIC juce::juce_recommended_config_flags)
