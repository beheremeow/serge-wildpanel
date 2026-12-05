#include "PluginEditor.h"

WildpanelEditor::Root::Root(WildpanelProcessor& p) : panel(p), proc(p) {
    addAndMakeVisible(panel);
    for (auto* b : { &loadScale, &resetScale, &defaultPatch, &clearPatch }) addAndMakeVisible(*b);
    addAndMakeVisible(scaleName);
    addAndMakeVisible(oversampling);
    addAndMakeVisible(osLabel);
    osLabel.setFont(juce::FontOptions(11.f));
    osLabel.setJustificationType(juce::Justification::centredRight);
    osLabel.setColour(juce::Label::textColourId, ui::colours::faint);
    scaleName.setFont(juce::FontOptions(12.f));
    scaleName.setColour(juce::Label::textColourId, ui::colours::ink);
    oversampling.addItem("1x", 1); oversampling.addItem("2x", 2); oversampling.addItem("4x", 4);
    oversampling.setTooltip("Internal oversampling: higher reduces aliasing from FM and wavefolding, uses more CPU");
    oversampling.onChange = [this] { proc.setOversampling(oversampling.getSelectedId()); };
    loadScale.setTooltip("Load a Scala .scl tuning for the quantizer and (optionally) MIDI keys");
    resetScale.setTooltip("Back to 12-tone equal temperament");
    defaultPatch.onClick = [this] { proc.resetToDefaultPatch(); };
    clearPatch.onClick = [this] { proc.clearPatch(); };
    resetScale.onClick = [this] { juce::String e; proc.loadScalaText("12-TET\n12\n100.\n200.\n300.\n400.\n500.\n600.\n700.\n800.\n900.\n1000.\n1100.\n2/1\n", "12-TET", e); };
    loadScale.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Load Scala scale", juce::File(), "*.scl");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (f == juce::File()) return;
                juce::String err;
                if (!proc.loadScala(f, err))
                    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Could not load scale", err);
            });
    };
    setSize(panel.contentWidth, panel.contentHeight + kHeader);
    refresh();
}

void WildpanelEditor::Root::refresh() {
    scaleName.setText("Scale: " + proc.scaleName(), juce::dontSendNotification);
    oversampling.setSelectedId(proc.getOversampling(), juce::dontSendNotification);
}

void WildpanelEditor::Root::paint(juce::Graphics& g) {
    g.fillAll(ui::colours::bg);
    g.setColour(ui::colours::ink);
    g.setFont(juce::FontOptions(20.f, juce::Font::bold));
    g.drawText("WILDPANEL", 14, 0, 160, kHeader, juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(11.f));
    g.setColour(ui::colours::faint);
    g.drawText("Drag output > input to patch.  Drag a cable's dot to set its amount; double-click it to remove.",
               170, 0, 560, kHeader, juce::Justification::centredLeft);
    g.setColour(ui::colours::border);
    g.drawHorizontalLine(kHeader - 1, 0.f, float(getWidth()));
}

void WildpanelEditor::Root::resized() {
    panel.setBounds(0, kHeader, panel.contentWidth, panel.contentHeight);
    int x = getWidth() - 12;
    auto place = [&](juce::Component& c, int w) { x -= w; c.setBounds(x, 8, w, kHeader - 16); x -= 8; };
    place(clearPatch, 90);
    place(defaultPatch, 100);
    place(oversampling, 56);
    place(osLabel, 80);
    x -= 16;
    place(resetScale, 58);
    place(loadScale, 76);
    place(scaleName, 180);
}

WildpanelEditor::WildpanelEditor(WildpanelProcessor& p) : AudioProcessorEditor(p), proc(p), root(p) {
    setLookAndFeel(&lnf);
    addAndMakeVisible(root);
    proc.addChangeListener(this);
    const int w = root.getWidth(), h = root.getHeight();
    setResizable(true, true);
    setResizeLimits(w / 2, h / 2, w * 2, h * 2);
    getConstrainer()->setFixedAspectRatio(double(w) / double(h));
    setSize(int(w * 0.8), int(h * 0.8));
}

WildpanelEditor::~WildpanelEditor() {
    proc.removeChangeListener(this);
    setLookAndFeel(nullptr);
}

void WildpanelEditor::paint(juce::Graphics& g) { g.fillAll(ui::colours::bg); }

void WildpanelEditor::resized() {
    const float s = float(getWidth()) / float(root.getWidth());
    root.setTransform(juce::AffineTransform::scale(s));
}

juce::AudioProcessorEditor* WildpanelProcessor::createEditor() { return new WildpanelEditor(*this); }
