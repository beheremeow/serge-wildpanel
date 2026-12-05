#include "PluginProcessor.h"
#include "PluginEditor.h"

WildpanelProcessor::WildpanelProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), false)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Params", createLayout())
{
    for (int i = 0; i < engine.numParams(); ++i)
        raw.push_back(apvts.getRawParameterValue(paramId(engine, i)));
    patch = wp::Engine::defaultPatch();
    pushPatch();
}

juce::AudioProcessorValueTreeState::ParameterLayout WildpanelProcessor::createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    int m = 0, base = 0;
    for (int i = 0; i < engine.numParams(); ++i) {
        // find owning module for a readable name
        while (m < engine.numModules() && i >= base + int(engine.moduleDesc(m).params.size())) {
            base += int(engine.moduleDesc(m).params.size()); ++m;
        }
        const auto& pd = engine.paramDesc(i);
        const juce::String id = paramId(engine, i);
        const juce::String name = juce::String(engine.moduleDesc(m).name) + " " + pd.name;
        const juce::ParameterID pid { id, 1 };
        switch (pd.type) {
        case wp::ParamType::Float:
            layout.add(std::make_unique<juce::AudioParameterFloat>(pid, name, juce::NormalisableRange<float>(pd.min, pd.max), pd.def,
                juce::AudioParameterFloatAttributes().withLabel(pd.unit)));
            break;
        case wp::ParamType::Bool:
            layout.add(std::make_unique<juce::AudioParameterBool>(pid, name, pd.def > 0.5f));
            break;
        case wp::ParamType::Int:
            layout.add(std::make_unique<juce::AudioParameterInt>(pid, name, int(pd.min), int(pd.max), int(pd.def)));
            break;
        case wp::ParamType::Choice: {
            juce::StringArray ch; for (auto& c : pd.choices) ch.add(c);
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, name, ch, int(pd.def)));
            break;
        }
        }
    }
    return layout;
}

bool WildpanelProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void WildpanelProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    events.reserve(size_t(std::max(512, samplesPerBlock)));
    for (int i = 0; i < engine.numParams(); ++i) engine.setParamImmediate(i, raw[size_t(i)]->load());
    engine.prepare(sampleRate, oversampling);
}

void WildpanelProcessor::setOversampling(int factor) {
    factor = factor >= 4 ? 4 : (factor >= 2 ? 2 : 1);
    if (factor == oversampling) return;
    suspendProcessing(true);
    oversampling = factor;
    if (getSampleRate() > 0) engine.prepare(getSampleRate(), oversampling);
    suspendProcessing(false);
    sendChangeMessage();
}

void WildpanelProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int i = 0; i < engine.numParams(); ++i) engine.setParam(i, raw[size_t(i)]->load(std::memory_order_relaxed));

    events.clear();
    for (const auto meta : midi) {
        const auto& msg = meta.getMessage();
        wp::MidiEvent e; e.offset = meta.samplePosition;
        if (msg.isNoteOn()) { e.type = wp::MidiEvent::NoteOn; e.a = msg.getNoteNumber(); e.v = msg.getFloatVelocity(); }
        else if (msg.isNoteOff()) { e.type = wp::MidiEvent::NoteOff; e.a = msg.getNoteNumber(); }
        else if (msg.isController()) { e.type = wp::MidiEvent::CC; e.a = msg.getControllerNumber(); e.v = msg.getControllerValue() / 127.f; }
        else if (msg.isPitchWheel()) { e.type = wp::MidiEvent::PitchBend; e.v = (msg.getPitchWheelValue() - 8192) / 8192.f; }
        else if (msg.isChannelPressure()) { e.type = wp::MidiEvent::ChannelPressure; e.v = msg.getChannelPressureValue() / 127.f; }
        else if (msg.isAftertouch()) { e.type = wp::MidiEvent::ChannelPressure; e.v = msg.getAfterTouchValue() / 127.f; }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) { e.type = wp::MidiEvent::AllNotesOff; }
        else continue;
        if (events.size() < events.capacity()) events.push_back(e);
    }

    const int inCh = getTotalNumInputChannels();
    const float* inL = inCh > 0 ? buffer.getReadPointer(0) : nullptr;
    const float* inR = inCh > 1 ? buffer.getReadPointer(1) : inL;
    // the engine reads inputs sample by sample before writing that sample, so in-place is safe
    float* outL = buffer.getWritePointer(0);
    float* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : outL;
    engine.process(inL, inR, outL, outR, n, events.data(), int(events.size()));
}

// ------------------------------------------------------------------ patching
void WildpanelProcessor::pushPatch() {
    auto errors = engine.setPatch(patch);
    if (!errors.empty()) {
        // drop cables that reference ports that no longer exist
        patch = engine.patch();
        for (auto& e : errors) { juce::ignoreUnused(e); DBG(e); }
    }
    sendChangeMessage();
}

void WildpanelProcessor::addCable(const std::string& src, const std::string& dst, float amount) {
    for (auto& c : patch) if (c.src == src && c.dst == dst) return;
    patch.push_back({ src, dst, amount });
    pushPatch();
}
void WildpanelProcessor::removeCable(int index) {
    if (index < 0 || index >= int(patch.size())) return;
    patch.erase(patch.begin() + index);
    pushPatch();
}
void WildpanelProcessor::setCableAmount(int index, float amount) {
    if (index < 0 || index >= int(patch.size())) return;
    patch[size_t(index)].amount = amount;
    pushPatch();
}
void WildpanelProcessor::clearPatch() { patch.clear(); pushPatch(); }
void WildpanelProcessor::resetToDefaultPatch() { patch = wp::Engine::defaultPatch(); pushPatch(); }

// ------------------------------------------------------------------ tuning
bool WildpanelProcessor::loadScalaText(const juce::String& text, const juce::String& fileName, juce::String& error) {
    wp::Scale s; std::string err;
    if (!wp::parseScala(text.toStdString(), s, err)) { error = err; return false; }
    engine.setScale(s);
    scaleText = text;
    scaleLabel = fileName.isNotEmpty() ? fileName : juce::String(s.name);
    sendChangeMessage();
    return true;
}

bool WildpanelProcessor::loadScala(const juce::File& file, juce::String& error) {
    if (!file.existsAsFile()) { error = "File not found"; return false; }
    if (file.getSize() > 1024 * 1024) { error = "File too large for a Scala scale"; return false; }
    return loadScalaText(file.loadFileAsString(), file.getFileNameWithoutExtension(), error);
}

// ------------------------------------------------------------------ state
void WildpanelProcessor::getStateInformation(juce::MemoryBlock& destData) {
    juce::ValueTree root("Wildpanel");
    root.setProperty("version", 1, nullptr);
    root.setProperty("oversampling", oversampling, nullptr);
    root.appendChild(apvts.copyState(), nullptr);
    juce::ValueTree p("Patch");
    for (auto& c : patch) {
        juce::ValueTree cable("Cable");
        cable.setProperty("src", juce::String(c.src), nullptr);
        cable.setProperty("dst", juce::String(c.dst), nullptr);
        cable.setProperty("amt", c.amount, nullptr);
        p.appendChild(cable, nullptr);
    }
    root.appendChild(p, nullptr);
    juce::ValueTree sc("Scale");
    sc.setProperty("name", scaleLabel, nullptr);
    sc.setProperty("scl", scaleText, nullptr);
    root.appendChild(sc, nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary(*xml, destData);
}

void WildpanelProcessor::setStateInformation(const void* data, int sizeInBytes) {
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml) return;
    auto root = juce::ValueTree::fromXml(*xml);
    if (!root.hasType("Wildpanel")) return;
    auto params = root.getChildWithName(apvts.state.getType());
    if (params.isValid()) apvts.replaceState(params);
    setOversampling(int(root.getProperty("oversampling", 2)));
    patch.clear();
    for (auto cable : root.getChildWithName("Patch"))
        patch.push_back({ cable["src"].toString().toStdString(), cable["dst"].toString().toStdString(), float(cable["amt"]) });
    pushPatch();
    auto sc = root.getChildWithName("Scale");
    juce::String err;
    if (sc.isValid() && sc["scl"].toString().isNotEmpty()) loadScalaText(sc["scl"].toString(), sc["name"].toString(), err);
    else { engine.setScale(wp::Scale()); scaleText.clear(); scaleLabel = "12-TET"; sendChangeMessage(); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WildpanelProcessor(); }
