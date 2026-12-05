// Wildpanel engine: owns all modules, the patch (cable) routing, parameter
// smoothing, oversampling and MIDI dispatch. JUCE-free so it can be unit tested.
#pragma once

#include "wp/Modules.h"
#include "wp/Scala.h"

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace wp {

struct Connection {
    std::string src;   // "module.output", e.g. "nto.saw"
    std::string dst;   // "module.input",  e.g. "vcfq.drive"
    float amount = 1.f;
};

struct PortRef { int module = -1; int port = -1; int global = -1; };

class Engine {
public:
    Engine();
    ~Engine();

    // ---- static layout (valid after construction, never changes)
    int numModules() const { return int(mods.size()); }
    const ModuleDesc& moduleDesc(int m) const { return descs[size_t(m)]; }
    int numParams() const { return int(paramIds.size()); }
    const std::string& paramId(int i) const { return paramIds[size_t(i)]; }   // "module.param"
    const ParamDesc& paramDesc(int i) const { return *paramDescs[size_t(i)]; }
    int findParam(const std::string& id) const;
    PortRef findOutput(const std::string& id) const;
    PortRef findInput(const std::string& id) const;
    int numOutputs() const { return int(outBuf.size()); }
    int numInputs() const { return int(inBuf.size()); }

    // ---- setup (not real-time)
    void prepare(double hostSampleRate, int oversample = 2);
    void reset();

    // ---- patching (message thread). Unknown ports are skipped and reported.
    std::vector<std::string> setPatch(const std::vector<Connection>& cables);
    const std::vector<Connection>& patch() const { return currentPatch; }
    void collectGarbage();

    // ---- tuning (message thread)
    void setScale(const Scale& s);
    Scale scaleCopy() const;

    // ---- real-time
    void setParam(int index, float value) { paramTarget[size_t(index)] = value; }
    void setParamImmediate(int index, float value) { paramTarget[size_t(index)] = paramCur[size_t(index)] = value; }
    void process(const float* inL, const float* inR, float* outL, float* outR, int n,
                 const MidiEvent* events, int numEvents);

    // Latest output values (volts) for UI scopes/LEDs; written once per block.
    float outputSnapshot(int global) const { return snapshot[size_t(global)].load(std::memory_order_relaxed); }

    // Default patch so the instrument makes sound on first load.
    static std::vector<Connection> defaultPatch();

private:
    struct Routing {
        std::vector<int> start;    // per input: start index into src/gain (size nIn+1)
        std::vector<int> src;      // global output indices
        std::vector<float> gain;
        std::vector<uint8_t> connected;
    };
    void tickAll();
    void applyRouting(Routing* r);

    std::vector<std::unique_ptr<Module>> mods;
    std::vector<ModuleDesc> descs;
    std::vector<int> inBase, outBase, parBase;
    std::vector<float> inBuf, outBuf;
    std::vector<uint8_t> connBuf;
    std::vector<std::string> paramIds;
    std::vector<const ParamDesc*> paramDescs;
    std::vector<uint8_t> paramSmooth;
    std::vector<float> paramTarget, paramCur;
    std::unique_ptr<std::atomic<float>[]> snapshot;

    MidiModule* midi = nullptr;
    HostInModule* hostIn = nullptr;
    StereoMixer* outMix = nullptr;
    int outL = 0, outR = 0;

    // routing hand-over: message thread -> audio thread
    Routing* current = nullptr;
    std::atomic<Routing*> pending { nullptr };
    std::atomic<Routing*> retired { nullptr };
    std::vector<Connection> currentPatch;

    // scale hand-over
    Scale scaleLive;               // audio thread copy, modules point here
    Scale scaleShared;             // guarded by scaleLock
    std::atomic<int> scaleVersion { 0 };
    int scaleSeen = 0;
    mutable std::atomic_flag scaleLock = ATOMIC_FLAG_INIT;

    // oversampling
    double hostSr = 48000.0;
    int os = 1;
    std::vector<float> fir;        // decimation lowpass
    std::vector<float> histL, histR;
    int histPos = 0;
    float smoothCoef = 0.f;
};

} // namespace wp
