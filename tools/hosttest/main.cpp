#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>

static int fails = 0;
#define EXPECT(c, msg) do { if (!(c)) { ++fails; std::printf("FAIL: %s\n", msg); } else std::printf("ok:   %s\n", msg); } while (0)

static float renderPeak(juce::AudioPluginInstance& p, int blocks, int bs, bool noteOn, double* nanOut = nullptr) {
    juce::AudioBuffer<float> buf(2, bs);
    float peak = 0.f; bool nan = false;
    for (int b = 0; b < blocks; ++b) {
        juce::MidiBuffer midi;
        if (b == 0 && noteOn) midi.addEvent(juce::MidiMessage::noteOn(1, 48, (juce::uint8) 100), 10);
        buf.clear();
        p.processBlock(buf, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < bs; ++i) { float v = buf.getSample(c, i); if (!std::isfinite(v)) nan = true; peak = std::max(peak, std::abs(v)); }
    }
    if (nanOut) *nanOut = nan ? 1.0 : 0.0;
    return peak;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: wp_hosttest <plugin.vst3> [screenshot.png]\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI gui;
    juce::VST3PluginFormat fmt;
    juce::OwnedArray<juce::PluginDescription> found;
    fmt.findAllTypesForFile(found, argv[1]);
    EXPECT(found.size() == 1, "VST3 scanned");
    if (found.isEmpty()) return 1;
    std::printf("      name=%s instrument=%d\n", found[0]->name.toRawUTF8(), int(found[0]->isInstrument));
    juce::String err;
    auto inst = fmt.createInstanceFromDescription(*found[0], 48000.0, 256, err);
    EXPECT(inst != nullptr, "instance created");
    if (!inst) { std::printf("%s\n", err.toRawUTF8()); return 1; }
    std::printf("      parameters=%d\n", inst->getParameters().size());

    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        for (int bs : { 64, 256, 1024 }) {
            inst->setRateAndBufferSizeDetails(sr, bs);
            inst->prepareToPlay(sr, bs);
            double nan = 0;
            float pk = renderPeak(*inst, int(sr / bs) / 2, bs, true, &nan);
            EXPECT(pk > 0.01f && pk < 2.f && nan == 0, (juce::String("note renders at ") + juce::String(sr) + "/" + juce::String(bs) + " peak " + juce::String(pk, 3)).toRawUTF8());
            inst->releaseResources();
        }
    }

    // state round trip after changing a parameter
    inst->prepareToPlay(48000.0, 256);
    auto* p0 = inst->getParameters()[5];
    p0->setValueNotifyingHost(0.73f);
    juce::MemoryBlock state; inst->getStateInformation(state);
    p0->setValueNotifyingHost(0.1f);
    inst->setStateInformation(state.getData(), int(state.getSize()));
    EXPECT(std::abs(p0->getValue() - 0.73f) < 0.01f, "state restores parameters");
    EXPECT(state.toString().contains("Patch") || state.getSize() > 100, "state contains patch");

    // random parameter torture
    juce::Random rng(42);
    double nan = 0; float worst = 0.f;
    for (int round = 0; round < 20; ++round) {
        for (auto* p : inst->getParameters()) p->setValueNotifyingHost(rng.nextFloat());
        worst = std::max(worst, renderPeak(*inst, 40, 256, round % 3 == 0, &nan));
        if (nan != 0) break;
    }
    EXPECT(nan == 0 && worst <= 2.f, "random parameters stay finite");

    if (argc > 2) {
        std::unique_ptr<juce::AudioProcessorEditor> ed(inst->createEditorIfNeeded());
        EXPECT(ed != nullptr, "editor created");
        if (ed) {
            // restore defaults for a nice picture
            for (auto* p : inst->getParameters()) p->setValueNotifyingHost(p->getDefaultValue());
            renderPeak(*inst, 20, 256, true);
            for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
            auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.6f);
            juce::File out(juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]));
            out.deleteFile();
            juce::FileOutputStream os(out);
            juce::PNGImageFormat png;
            EXPECT(png.writeImageToStream(img, os), "editor screenshot written");
            std::printf("      editor %dx%d\n", ed->getWidth(), ed->getHeight());
        }
    }
    inst->releaseResources();
    inst.reset();
    std::printf("%s\n", fails ? "HOST TEST FAILED" : "HOST TEST PASSED");
    return fails ? 1 : 0;
}
