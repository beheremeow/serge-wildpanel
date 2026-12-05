#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PatchPanel.h"
#include "PluginProcessor.h"

class WildpanelEditor : public juce::AudioProcessorEditor, private juce::ChangeListener {
public:
    explicit WildpanelEditor(WildpanelProcessor&);
    ~WildpanelEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class Root : public juce::Component {
    public:
        explicit Root(WildpanelProcessor& p);
        void paint(juce::Graphics&) override;
        void resized() override;
        void refresh();
        ui::PatchPanel panel;
        juce::TextButton loadScale { "Load .scl" }, resetScale { "12-TET" }, defaultPatch { "Default patch" }, clearPatch { "Clear cables" };
        juce::Label scaleName, osLabel { {}, "Oversampling" };
        juce::ComboBox oversampling;
        static constexpr int kHeader = 40;
    private:
        WildpanelProcessor& proc;
        std::unique_ptr<juce::FileChooser> chooser;
    };

    void changeListenerCallback(juce::ChangeBroadcaster*) override { root.refresh(); }

    WildpanelProcessor& proc;
    ui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    Root root;
};
