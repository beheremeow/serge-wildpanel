#include "PatchPanel.h"

namespace ui {

namespace {
int knobColsFor(const wp::ModuleDesc& d, int inner) {
    if (d.id == "dusg") return 5; // one row per channel
    return juce::jmax(1, inner / 62);
}
constexpr int kPad = 8, kTitle = 24, kKnobW = 62, kKnobH = 70, kJackW = 50, kJackH = 38, kSection = 14;
constexpr int kColW = 268, kGap = 12;
}

juce::Colour colours::forModule(int index) {
    static const juce::uint32 c[] = { 0xff6d7f8c, 0xff3f6fb5, 0xff8a8f2e, 0xffc0782a, 0xffb3473d, 0xff7a5aa8,
                                      0xff2e8c7a, 0xff9a6b3c, 0xffd06a8f, 0xff4b8f3a, 0xffcf5b2e, 0xff2f7fa8,
                                      0xff8c3f7a, 0xff5c6f2a, 0xff3a3833 };
    return juce::Colour(c[size_t(index) % (sizeof(c) / sizeof(c[0]))]);
}

// =================================================================== LookAndFeel
LookAndFeel::LookAndFeel() {
    setColour(juce::Slider::rotarySliderFillColourId, colours::ink);
    setColour(juce::ComboBox::backgroundColourId, colours::panel);
    setColour(juce::ComboBox::textColourId, colours::ink);
    setColour(juce::ComboBox::outlineColourId, colours::border);
    setColour(juce::ComboBox::arrowColourId, colours::faint);
    setColour(juce::PopupMenu::backgroundColourId, colours::panel);
    setColour(juce::PopupMenu::textColourId, colours::ink);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colours::ink);
    setColour(juce::PopupMenu::highlightedTextColourId, colours::panel);
    setColour(juce::Label::textColourId, colours::ink);
    setColour(juce::TextButton::textColourOffId, colours::ink);
    setColour(juce::TextButton::textColourOnId, colours::ink);
    setColour(juce::TooltipWindow::backgroundColourId, colours::ink);
    setColour(juce::TooltipWindow::textColourId, colours::panel);
    setColour(juce::BubbleComponent::backgroundColourId, colours::ink);
    setColour(juce::BubbleComponent::outlineColourId, colours::ink);
    setColour(juce::TooltipWindow::outlineColourId, colours::ink);
}

void LookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s) {
    auto b = juce::Rectangle<float>(float(x), float(y), float(w), float(h)).reduced(2.f);
    const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = start + pos * (end - start);
    const auto fill = s.findColour(juce::Slider::rotarySliderFillColourId);

    juce::Path track; track.addCentredArc(c.x, c.y, r - 2.f, r - 2.f, 0.f, start, end, true);
    g.setColour(colours::track);
    g.strokePath(track, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    float from = start;
    if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
        from = start + float((0.0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) * (end - start);
    juce::Path val; val.addCentredArc(c.x, c.y, r - 2.f, r - 2.f, 0.f, juce::jmin(from, ang), juce::jmax(from, ang), true);
    g.setColour(fill);
    g.strokePath(val, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float kr = r * 0.6f;
    g.setColour(colours::panel);
    g.fillEllipse(c.x - kr, c.y - kr, kr * 2.f, kr * 2.f);
    g.setColour(colours::ink.withAlpha(0.45f));
    g.drawEllipse(c.x - kr, c.y - kr, kr * 2.f, kr * 2.f, 1.f);
    juce::Point<float> p1 = c.getPointOnCircumference(kr * 0.25f, ang), p2 = c.getPointOnCircumference(kr, ang);
    g.setColour(colours::ink);
    g.drawLine({ p1, p2 }, 1.8f);
}

void LookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) {
    auto r = b.getLocalBounds().toFloat().withSizeKeepingCentre(26.f, 14.f);
    auto fill = b.findColour(juce::Slider::rotarySliderFillColourId);
    g.setColour(b.getToggleState() ? fill : colours::track);
    g.fillRoundedRectangle(r, 7.f);
    g.setColour(colours::ink.withAlpha(highlighted ? 0.7f : 0.4f));
    g.drawRoundedRectangle(r, 7.f, 1.f);
    float knobX = b.getToggleState() ? r.getRight() - 12.f : r.getX() + 2.f;
    g.setColour(colours::panel);
    g.fillEllipse(knobX, r.getY() + 2.f, 10.f, 10.f);
}

void LookAndFeel::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) {
    auto r = juce::Rectangle<float>(0.f, 0.f, float(w), float(h)).reduced(0.5f);
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(r, 3.f);
    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(r, 3.f, 1.f);
    juce::Path tri;
    float ax = float(w) - 9.f, ay = float(h) * 0.5f;
    tri.addTriangle(ax - 3.f, ay - 2.f, ax + 3.f, ay - 2.f, ax, ay + 2.f);
    g.setColour(colours::faint);
    g.fillPath(tri);
}

void LookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& l) {
    l.setBounds(2, 0, box.getWidth() - 14, box.getHeight());
    l.setFont(getComboBoxFont(box));
}

void LookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) {
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(down ? colours::track : (highlighted ? colours::strip : colours::panel));
    g.fillRoundedRectangle(r, 3.f);
    g.setColour(colours::border);
    g.drawRoundedRectangle(r, 3.f, 1.f);
}

// =================================================================== Port
Port::Port(PatchPanel& owner, bool isInput, std::string fullId, std::string lbl, int g, juce::Colour c)
    : input(isInput), id(std::move(fullId)), label(std::move(lbl)), global(g), colour(c), panel(owner) {
    setTooltip(juce::String(label) + (input ? "  (input: drag to an output)" : "  (output: drag to an input)"));
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void Port::paint(juce::Graphics& g) {
    auto c = jackCentre();
    const float ro = 8.f;
    if (!input && level > 0.02f) {
        g.setColour(colour.withAlpha(juce::jmin(0.85f, level)));
        g.fillEllipse(c.x - ro - 3.f, c.y - ro - 3.f, (ro + 3.f) * 2.f, (ro + 3.f) * 2.f);
    }
    g.setColour(input ? colours::panel : colours::ink);
    g.fillEllipse(c.x - ro, c.y - ro, ro * 2.f, ro * 2.f);
    g.setColour(highlight ? colour : colours::ink);
    g.drawEllipse(c.x - ro, c.y - ro, ro * 2.f, ro * 2.f, highlight ? 2.5f : 1.2f);
    g.setColour(input ? colours::ink : colours::panel.withAlpha(0.85f));
    g.fillEllipse(c.x - 3.5f, c.y - 3.5f, 7.f, 7.f);
    g.setColour(colours::ink.withAlpha(0.8f));
    g.setFont(juce::FontOptions(9.5f));
    g.drawFittedText(label, 0, 21, getWidth(), getHeight() - 21, juce::Justification::centredTop, 2, 0.8f);
}

void Port::mouseDown(const juce::MouseEvent& e) {
    if (e.mods.isPopupMenu()) { panel.showPortMenu(this); return; }
    panel.beginDrag(this);
}
void Port::mouseDrag(const juce::MouseEvent& e) {
    if (panel.dragFrom == this) panel.dragTo(e.getEventRelativeTo(&panel).position);
}
void Port::mouseUp(const juce::MouseEvent& e) {
    if (panel.dragFrom == this) panel.endDrag(e.getEventRelativeTo(&panel).position);
}

// =================================================================== ModulePanel
int ModulePanel::heightFor(const wp::ModuleDesc& d, int width) {
    const int inner = width - 2 * kPad;
    const int kc = knobColsFor(d, inner), jc = juce::jmax(1, inner / kJackW);
    auto rows = [](size_t n, int cols) { return int((n + size_t(cols) - 1) / size_t(cols)); };
    int h = kTitle + rows(d.params.size(), kc) * kKnobH;
    if (!d.inputs.empty()) h += kSection + rows(d.inputs.size(), jc) * kJackH;
    if (!d.outputs.empty()) h += kSection + rows(d.outputs.size(), jc) * kJackH + 4;
    return h + kPad;
}

ModulePanel::ModulePanel(PatchPanel& owner, WildpanelProcessor& proc, int moduleIndex, int width)
    : index(moduleIndex), desc(proc.getEngine().moduleDesc(moduleIndex)), colour(colours::forModule(moduleIndex)) {
    auto& eng = proc.getEngine();
    for (auto& pd : desc.params) {
        Control c;
        const juce::String pid = juce::String(desc.id + "." + pd.id);
        if (pd.type == wp::ParamType::Bool) {
            auto* t = new juce::ToggleButton();
            t->setColour(juce::Slider::rotarySliderFillColourId, colour);
            c.comp.reset(t);
            c.ba = std::make_unique<ButtonAtt>(proc.getState(), pid, *t);
        } else if (pd.type == wp::ParamType::Choice) {
            auto* cb = new juce::ComboBox();
            for (size_t i = 0; i < pd.choices.size(); ++i) cb->addItem(pd.choices[i], int(i) + 1);
            c.comp.reset(cb);
            c.ca = std::make_unique<ComboAtt>(proc.getState(), pid, *cb);
        } else {
            auto* s = new juce::Slider(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
            s->setColour(juce::Slider::rotarySliderFillColourId, colour);
            s->setPopupDisplayEnabled(true, true, nullptr);
            s->setTooltip(pd.name);
            c.comp.reset(s);
            c.sa = std::make_unique<SliderAtt>(proc.getState(), pid, *s);
            s->setDoubleClickReturnValue(true, pd.def);
            s->setMouseDragSensitivity(220);
        }
        c.label = std::make_unique<juce::Label>(juce::String(), juce::String(pd.name));
        c.label->setFont(juce::FontOptions(10.f));
        c.label->setJustificationType(juce::Justification::centredTop);
        c.label->setColour(juce::Label::textColourId, colours::ink.withAlpha(0.85f));
        c.label->setMinimumHorizontalScale(0.75f);
        c.label->setInterceptsMouseClicks(false, false);
        addAndMakeVisible(*c.comp);
        addAndMakeVisible(*c.label);
        controls.push_back(std::move(c));
    }
    for (size_t i = 0; i < desc.inputs.size(); ++i) {
        auto ref = eng.findInput(desc.id + "." + desc.inputs[i].id);
        ports.push_back(std::make_unique<Port>(owner, true, desc.id + "." + desc.inputs[i].id, desc.inputs[i].name, ref.global, colour));
    }
    for (size_t i = 0; i < desc.outputs.size(); ++i) {
        auto ref = eng.findOutput(desc.id + "." + desc.outputs[i].id);
        ports.push_back(std::make_unique<Port>(owner, false, desc.id + "." + desc.outputs[i].id, desc.outputs[i].name, ref.global, colour));
    }
    for (auto& p : ports) addAndMakeVisible(*p);
    setSize(width, heightFor(desc, width));
}

void ModulePanel::resized() {
    const int inner = getWidth() - 2 * kPad;
    const int kc = knobColsFor(desc, inner), jc = juce::jmax(1, inner / kJackW);
    const int kw = juce::jmin(kKnobW, inner / kc);
    const int kx0 = kPad + (inner - kc * kw) / 2, jx0 = kPad + (inner - jc * kJackW) / 2;
    int y = kTitle;
    for (size_t i = 0; i < controls.size(); ++i) {
        int col = int(i) % kc, row = int(i) / kc;
        juce::Rectangle<int> cell(kx0 + col * kw, y + row * kKnobH, kw, kKnobH);
        auto* comp = controls[i].comp.get();
        if (dynamic_cast<juce::ComboBox*>(comp)) comp->setBounds(cell.withSizeKeepingCentre(kw - 4, 20).withY(cell.getY() + 12));
        else if (dynamic_cast<juce::ToggleButton*>(comp)) comp->setBounds(cell.withSizeKeepingCentre(40, 24).withY(cell.getY() + 10));
        else comp->setBounds(cell.withSizeKeepingCentre(42, 42).withY(cell.getY() + 2));
        controls[i].label->setBounds(cell.getX(), cell.getY() + 44, cell.getWidth(), 26);
    }
    y += int((controls.size() + size_t(kc) - 1) / size_t(kc)) * kKnobH;
    int ni = 0, no = 0;
    for (auto& p : ports) (p->input ? ni : no)++;
    inputsY = y;
    if (ni) y += kSection;
    int k = 0;
    for (auto& p : ports) if (p->input) { p->setBounds(jx0 + (k % jc) * kJackW, y + (k / jc) * kJackH, kJackW, kJackH); ++k; }
    if (ni) y += ((ni + jc - 1) / jc) * kJackH;
    outputsY = y;
    if (no) y += kSection;
    k = 0;
    for (auto& p : ports) if (!p->input) { p->setBounds(jx0 + (k % jc) * kJackW, y + (k / jc) * kJackH, kJackW, kJackH); ++k; }
}

void ModulePanel::paint(juce::Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(colours::panel);
    g.fillRoundedRectangle(r, 4.f);
    bool hasOut = std::any_of(ports.begin(), ports.end(), [](auto& p) { return !p->input; });
    if (hasOut) {
        juce::Path strip;
        strip.addRoundedRectangle(r.getX(), float(outputsY), r.getWidth(), r.getBottom() - float(outputsY), 4.f, 4.f, false, false, true, true);
        g.setColour(colours::strip);
        g.fillPath(strip);
    }
    g.setColour(colours::border);
    g.drawRoundedRectangle(r, 4.f, 1.f);
    g.setColour(colour);
    g.fillRect(juce::Rectangle<float>(float(kPad), 9.f, 8.f, 8.f));
    g.setColour(colours::ink);
    g.setFont(juce::FontOptions(12.f, juce::Font::bold));
    g.drawText(juce::String(desc.name).toUpperCase(), kPad + 14, 4, getWidth() - kPad * 2 - 14, 18, juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(8.5f));
    g.setColour(colours::faint);
    bool hasIn = std::any_of(ports.begin(), ports.end(), [](auto& p) { return p->input; });
    if (hasIn) {
        g.drawText("IN", kPad, inputsY + 1, 40, 12, juce::Justification::centredLeft);
        g.setColour(colours::border.withAlpha(0.6f));
        g.drawHorizontalLine(inputsY + 1, float(kPad + 18), float(getWidth() - kPad));
        g.setColour(colours::faint);
    }
    if (hasOut) g.drawText("OUT", kPad, outputsY + 1, 40, 12, juce::Justification::centredLeft);
}

// =================================================================== CableLayer
int CableLayer::handleAt(juce::Point<float> p) const {
    const auto& gm = panel.geometry();
    for (int i = int(gm.size()) - 1; i >= 0; --i)
        if (gm[size_t(i)].valid && gm[size_t(i)].handle.getDistanceFrom(p) < 8.f) return i;
    return -1;
}

bool CableLayer::hitTest(int x, int y) {
    return dragging >= 0 || handleAt({ float(x), float(y) }) >= 0;
}

void CableLayer::mouseMove(const juce::MouseEvent& e) {
    int h = handleAt(e.position);
    if (h != hover) { hover = h; repaint(); }
}

void CableLayer::mouseDown(const juce::MouseEvent& e) {
    int h = handleAt(e.position);
    if (h < 0) return;
    if (e.mods.isPopupMenu()) {
        juce::PopupMenu m;
        const auto& c = panel.proc.cables()[size_t(h)];
        m.addSectionHeader(juce::String(c.src) + "  >  " + juce::String(c.dst));
        m.addItem(1, "Amount 1.0"); m.addItem(2, "Amount 0.5"); m.addItem(3, "Amount 0.25");
        m.addItem(4, "Amount -1.0 (inverted)"); m.addSeparator(); m.addItem(5, "Remove cable");
        juce::Component::SafePointer<CableLayer> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(), [safe, h](int r) {
            if (!safe || r == 0) return;
            auto& p = safe->panel.proc;
            if (r == 5) p.removeCable(h);
            else p.setCableAmount(h, r == 1 ? 1.f : r == 2 ? 0.5f : r == 3 ? 0.25f : -1.f);
        });
        return;
    }
    dragging = h;
    dragStartAmount = panel.proc.cables()[size_t(h)].amount;
}

void CableLayer::mouseDrag(const juce::MouseEvent& e) {
    if (dragging < 0) return;
    float sens = e.mods.isShiftDown() ? 600.f : 120.f;
    float a = juce::jlimit(-2.f, 2.f, dragStartAmount - float(e.getDistanceFromDragStartY()) / sens);
    for (float snap : { -1.f, 0.f, 1.f }) if (std::abs(a - snap) < 0.025f) a = snap;
    panel.proc.setCableAmount(dragging, a);
}

void CableLayer::mouseUp(const juce::MouseEvent&) { dragging = -1; repaint(); }

void CableLayer::mouseDoubleClick(const juce::MouseEvent& e) {
    int h = handleAt(e.position);
    if (h >= 0) { dragging = -1; hover = -1; panel.proc.removeCable(h); }
}

void CableLayer::paint(juce::Graphics& g) {
    const auto& gm = panel.geometry();
    for (size_t i = 0; i < gm.size(); ++i) {
        const auto& c = gm[i];
        if (!c.valid) continue;
        const float w = 1.6f + 1.4f * juce::jmin(2.f, std::abs(c.amount));
        g.setColour(juce::Colours::black.withAlpha(0.10f));
        g.strokePath(c.path, juce::PathStrokeType(w + 2.f), juce::AffineTransform::translation(0.f, 1.5f));
        g.setColour(c.colour.withAlpha(std::abs(c.amount) < 1e-4f ? 0.25f : 0.82f));
        if (c.amount < 0.f) {
            juce::Path dashed; const float d[] = { 6.f, 4.f };
            juce::PathStrokeType(w).createDashedStroke(dashed, c.path, d, 2);
            g.fillPath(dashed);
        } else {
            g.strokePath(c.path, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        // plugs
        auto a = c.path.getPointAlongPath(0.f), b = c.path.getPointAlongPath(c.path.getLength());
        for (auto p : { a, b }) { g.fillEllipse(p.x - 4.5f, p.y - 4.5f, 9.f, 9.f); }
        // amount handle
        const bool hot = int(i) == hover || int(i) == dragging;
        const float hr = hot ? 7.f : 4.5f;
        g.setColour(colours::panel);
        g.fillEllipse(c.handle.x - hr - 1.f, c.handle.y - hr - 1.f, (hr + 1.f) * 2.f, (hr + 1.f) * 2.f);
        g.setColour(c.colour);
        g.fillEllipse(c.handle.x - hr, c.handle.y - hr, hr * 2.f, hr * 2.f);
        if (hot) {
            auto txt = juce::String(c.amount, 2);
            auto box = juce::Rectangle<float>(c.handle.x + 10.f, c.handle.y - 9.f, 40.f, 18.f);
            g.setColour(colours::ink);
            g.fillRoundedRectangle(box, 3.f);
            g.setColour(colours::panel);
            g.setFont(juce::FontOptions(11.f));
            g.drawText(txt, box, juce::Justification::centred);
        }
    }
    if (panel.dragFrom) {
        auto a = panel.jackPos(panel.dragFrom);
        auto b = panel.dragOver ? panel.jackPos(panel.dragOver) : panel.dragPos;
        auto path = PatchPanel::cablePath(a, b, float(getHeight() - 10));
        g.setColour(panel.dragFrom->colour.withAlpha(0.6f));
        g.strokePath(path, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillEllipse(b.x - 4.5f, b.y - 4.5f, 9.f, 9.f);
    }
}

// =================================================================== PatchPanel
PatchPanel::PatchPanel(WildpanelProcessor& p) : proc(p) {
    auto& eng = proc.getEngine();
    const std::vector<std::vector<std::string>> columns {
        { "midi", "quant", "noise", "hostin" },
        { "dusg", "ssg", "ncom" },
        { "nto", "mix3", "wm" },
        { "vcfs", "vcfq", "ap" },
        { "matrix", "smix" },
    };
    int maxH = 0;
    for (size_t col = 0; col < columns.size(); ++col) {
        int y = kGap;
        for (auto& id : columns[col]) {
            for (int m = 0; m < eng.numModules(); ++m) {
                if (eng.moduleDesc(m).id != id) continue;
                auto panel = std::make_unique<ModulePanel>(*this, proc, m, kColW);
                panel->setTopLeftPosition(kGap + int(col) * (kColW + kGap), y);
                y += panel->getHeight() + kGap;
                for (auto& port : panel->ports) (port->input ? inPorts : outPorts)[port->id] = port.get();
                addAndMakeVisible(*panel);
                modules.push_back(std::move(panel));
            }
        }
        maxH = juce::jmax(maxH, y);
    }
    contentWidth = kGap + int(columns.size()) * (kColW + kGap);
    contentHeight = maxH;
    cables = std::make_unique<CableLayer>(*this);
    addAndMakeVisible(*cables);
    cables->setAlwaysOnTop(true);
    setSize(contentWidth, contentHeight);
    proc.addChangeListener(this);
    startTimerHz(30);
}

PatchPanel::~PatchPanel() { proc.removeChangeListener(this); }

void PatchPanel::paint(juce::Graphics& g) { g.fillAll(colours::bg); }

void PatchPanel::resized() {
    for (auto& m : modules) m->setSize(m->getWidth(), m->getHeight());
    cables->setBounds(getLocalBounds());
    rebuildGeometry();
}

juce::Point<float> PatchPanel::jackPos(const Port* port) const {
    return getLocalPoint(port, port->jackCentre());
}

float PatchPanel::sagFor(juce::Point<float> a, juce::Point<float> b, float maxY) {
    float sag = juce::jmin(140.f, 25.f + a.getDistanceFrom(b) * 0.22f);
    // keep the lowest point of the curve (about 0.75 * sag below the lower end) on screen
    return juce::jmax(0.f, juce::jmin(sag, (maxY - juce::jmax(a.y, b.y)) / 0.75f));
}

juce::Path PatchPanel::cablePath(juce::Point<float> a, juce::Point<float> b, float maxY) {
    const float sag = sagFor(a, b, maxY);
    juce::Path p;
    p.startNewSubPath(a);
    p.cubicTo(a.translated(0.f, sag), b.translated(0.f, sag), b);
    return p;
}

void PatchPanel::rebuildGeometry() {
    geom.clear();
    for (auto& c : proc.cables()) {
        CableGeom cg;
        auto s = outPorts.find(c.src); auto d = inPorts.find(c.dst);
        if (s != outPorts.end() && d != inPorts.end()) {
            auto a = jackPos(s->second), b = jackPos(d->second);
            cg.path = cablePath(a, b, float(getHeight() - 10));
            const float sag = sagFor(a, b, float(getHeight() - 10));
            cg.handle = (a + b) * 0.5f + juce::Point<float>(0.f, sag * 0.75f);
            cg.colour = s->second->colour;
            cg.amount = c.amount;
            cg.valid = true;
        }
        geom.push_back(std::move(cg));
    }
    if (cables) cables->repaint();
}

Port* PatchPanel::portAt(juce::Point<float> pos) const {
    for (auto* map : { &inPorts, &outPorts })
        for (auto& kv : *map)
            if (jackPos(kv.second).getDistanceFrom(pos) < 12.f) return kv.second;
    return nullptr;
}

void PatchPanel::beginDrag(Port* from) { dragFrom = from; dragPos = jackPos(from); dragOver = nullptr; cables->repaint(); }

void PatchPanel::dragTo(juce::Point<float> pos) {
    dragPos = pos;
    Port* over = portAt(pos);
    if (over && (over->input == dragFrom->input)) over = nullptr;
    if (over != dragOver) {
        if (dragOver) { dragOver->highlight = false; dragOver->repaint(); }
        dragOver = over;
        if (dragOver) { dragOver->highlight = true; dragOver->repaint(); }
    }
    cables->repaint();
}

void PatchPanel::endDrag(juce::Point<float> pos) {
    Port* target = portAt(pos);
    if (target && dragFrom && target->input != dragFrom->input) {
        const Port* src = dragFrom->input ? target : dragFrom;
        const Port* dst = dragFrom->input ? dragFrom : target;
        proc.addCable(src->id, dst->id, 1.f);
    }
    if (dragOver) { dragOver->highlight = false; dragOver->repaint(); }
    dragFrom = nullptr; dragOver = nullptr;
    cables->repaint();
}

void PatchPanel::showPortMenu(Port* port) {
    juce::PopupMenu m;
    m.addSectionHeader(juce::String(port->id));
    std::vector<int> idx;
    const auto& cs = proc.cables();
    for (size_t i = 0; i < cs.size(); ++i)
        if ((port->input ? cs[i].dst : cs[i].src) == port->id) {
            idx.push_back(int(i));
            m.addItem(int(idx.size()), "Remove  " + juce::String(port->input ? cs[i].src : cs[i].dst));
        }
    if (idx.empty()) m.addItem(-1, "No cables", false);
    else { m.addSeparator(); m.addItem(1000, "Remove all"); }
    juce::Component::SafePointer<PatchPanel> safe(this);
    std::string pid = port->id; bool isIn = port->input;
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(port), [safe, idx, pid, isIn](int r) {
        if (!safe || r <= 0) return;
        auto& p = safe->proc;
        if (r == 1000) {
            for (int i = int(p.cables().size()) - 1; i >= 0; --i)
                if ((isIn ? p.cables()[size_t(i)].dst : p.cables()[size_t(i)].src) == pid) p.removeCable(i);
        } else if (r - 1 < int(idx.size())) p.removeCable(idx[size_t(r - 1)]);
    });
}

void PatchPanel::timerCallback() {
    auto& eng = proc.getEngine();
    for (auto& kv : outPorts) {
        auto* port = kv.second;
        float lvl = juce::jmin(1.f, std::abs(eng.outputSnapshot(port->global)) / 5.f);
        if (std::abs(lvl - port->level) > 0.04f) { port->level = lvl; port->repaint(); }
    }
}

} // namespace ui
