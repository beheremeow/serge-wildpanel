#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "wp/Engine.h"

class WildpanelProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster {
public:
    WildpanelProcessor();
    ~WildpanelProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Wildpanel"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ---- patching (message thread)
    const std::vector<wp::Connection>& cables() const { return patch; }
    void addCable(const std::string& src, const std::string& dst, float amount = 1.f);
    void removeCable(int index);
    void setCableAmount(int index, float amount);
    void clearPatch();
    void resetToDefaultPatch();

    // ---- tuning
    bool loadScala(const juce::File& file, juce::String& error);
    bool loadScalaText(const juce::String& text, const juce::String& fileName, juce::String& error);
    juce::String scaleName() const { return scaleLabel; }

    // ---- oversampling (1, 2 or 4)
    int getOversampling() const { return oversampling; }
    void setOversampling(int factor);

    wp::Engine& getEngine() { return engine; }
    juce::AudioProcessorValueTreeState& getState() { return apvts; }
    static juce::String paramId(const wp::Engine& e, int i) { return juce::String(e.paramId(i)); }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void pushPatch();

    wp::Engine engine;
    juce::AudioProcessorValueTreeState apvts;
    std::vector<std::atomic<float>*> raw;
    std::vector<wp::Connection> patch;
    std::vector<wp::MidiEvent> events;
    juce::String scaleText, scaleLabel { "12-TET" };
    int oversampling = 2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WildpanelProcessor)
};
