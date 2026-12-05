// The patcher: module panels, jacks, knobs and the cable layer.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace ui {

namespace colours {
const juce::Colour bg      { 0xffe9e6df };
const juce::Colour panel   { 0xfff8f7f3 };
const juce::Colour strip   { 0xffeeebe4 };
const juce::Colour border  { 0xffbcb6aa };
const juce::Colour ink     { 0xff34322d };
const juce::Colour faint   { 0xff8a857a };
const juce::Colour track   { 0xffdcd8ce };
juce::Colour forModule(int index);
}

class LookAndFeel : public juce::LookAndFeel_V4 {
public:
    LookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::FontOptions(11.f); }
    juce::Font getPopupMenuFont() override { return juce::FontOptions(13.f); }
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return juce::FontOptions(12.f); }
};

class PatchPanel;

class Port : public juce::Component, public juce::SettableTooltipClient {
public:
    Port(PatchPanel& owner, bool isInput, std::string fullId, std::string label, int global, juce::Colour c);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    juce::Point<float> jackCentre() const { return { getWidth() * 0.5f, 11.f }; }
    bool hitTest(int x, int y) override { return juce::Point<float>(float(x), float(y)).getDistanceFrom(jackCentre()) < 11.f; }

    const bool input;
    const std::string id;
    const std::string label;
    const int global;
    const juce::Colour colour;
    float level = 0.f;     // LED brightness for outputs
    bool highlight = false;
private:
    PatchPanel& panel;
};

class ModulePanel : public juce::Component {
public:
    ModulePanel(PatchPanel& owner, WildpanelProcessor& proc, int moduleIndex, int width);
    static int heightFor(const wp::ModuleDesc& d, int width);
    void paint(juce::Graphics&) override;
    void resized() override;

    std::vector<std::unique_ptr<Port>> ports;
    const int index;
private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    struct Control {
        std::unique_ptr<juce::Component> comp;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<SliderAtt> sa; std::unique_ptr<ButtonAtt> ba; std::unique_ptr<ComboAtt> ca;
    };
    std::vector<Control> controls;
    wp::ModuleDesc desc;
    juce::Colour colour;
    int inputsY = 0, outputsY = 0;
};

class CableLayer : public juce::Component {
public:
    explicit CableLayer(PatchPanel& p) : panel(p) {}
    void paint(juce::Graphics&) override;
    bool hitTest(int x, int y) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
private:
    int handleAt(juce::Point<float> p) const;
    PatchPanel& panel;
    int dragging = -1, hover = -1;
    float dragStartAmount = 0.f;
};

class PatchPanel : public juce::Component, private juce::ChangeListener, private juce::Timer {
public:
    explicit PatchPanel(WildpanelProcessor& p);
    ~PatchPanel() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    // drag-to-patch
    void beginDrag(Port* from);
    void dragTo(juce::Point<float> panelPos);
    void endDrag(juce::Point<float> panelPos);
    void showPortMenu(Port* port);

    struct CableGeom { juce::Path path; juce::Point<float> handle; juce::Colour colour; float amount; bool valid = false; };
    const std::vector<CableGeom>& geometry() const { return geom; }
    juce::Point<float> jackPos(const Port* port) const;
    Port* portAt(juce::Point<float> panelPos) const;
    static juce::Path cablePath(juce::Point<float> a, juce::Point<float> b, float maxY);
    static float sagFor(juce::Point<float> a, juce::Point<float> b, float maxY);

    // temporary cable while dragging
    Port* dragFrom = nullptr; juce::Point<float> dragPos; Port* dragOver = nullptr;

    WildpanelProcessor& proc;
    int contentWidth = 0, contentHeight = 0;
    void rebuildGeometry();
private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { rebuildGeometry(); }
    void timerCallback() override;

    std::vector<std::unique_ptr<ModulePanel>> modules;
    std::unique_ptr<CableLayer> cables;
    std::vector<CableGeom> geom;
    std::map<std::string, Port*> outPorts, inPorts;
};

} // namespace ui
