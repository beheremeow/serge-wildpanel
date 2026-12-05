#include "wp/Engine.h"

#include <cmath>
#include <cstring>

namespace wp {

Engine::Engine() {
    // Processing order follows a typical signal flow; any cable that points
    // "backwards" in this order sees a one-sample delay, which makes feedback
    // patches (a Serge staple) well defined.
    auto add = [this](Module* m) { mods.emplace_back(m); return m; };
    hostIn = static_cast<HostInModule*>(add(new HostInModule));
    midi   = static_cast<MidiModule*>(add(new MidiModule));
    add(new NoiseSource);
    add(new DualSlope);
    add(new SmoothStepped);
    add(new CompDivider);
    add(new Quantizer);
    add(new MatrixMixer);
    add(new TimbralOsc);
    add(new Mixer3);
    add(new WaveMultiplier);
    add(new SlopeFilter);
    add(new QFilter);
    add(new CrossfadeProc);
    outMix = static_cast<StereoMixer*>(add(new StereoMixer));

    int ni = 0, no = 0, np = 0;
    for (auto& m : mods) {
        descs.push_back(m->describe());
        const auto& d = descs.back();
        inBase.push_back(ni); outBase.push_back(no); parBase.push_back(np);
        ni += int(d.inputs.size()); no += int(d.outputs.size()); np += int(d.params.size());
    }
    inBuf.assign(size_t(ni) + 1, 0.f);   // +1 so empty modules still get a valid pointer
    outBuf.assign(size_t(no) + 1, 0.f);
    connBuf.assign(size_t(ni) + 1, 0);
    paramTarget.assign(size_t(np) + 1, 0.f);
    paramCur.assign(size_t(np) + 1, 0.f);
    snapshot.reset(new std::atomic<float>[size_t(no) + 1]);
    for (int i = 0; i <= no; ++i) snapshot[size_t(i)].store(0.f);

    for (size_t m = 0; m < mods.size(); ++m) {
        for (auto& pd : descs[m].params) {
            paramIds.push_back(descs[m].id + "." + pd.id);
            paramDescs.push_back(&pd);
            paramSmooth.push_back(pd.type == ParamType::Float ? 1 : 0);
        }
        mods[m]->in = inBuf.data() + inBase[m];
        mods[m]->out = outBuf.data() + outBase[m];
        mods[m]->p = paramCur.data() + parBase[m];
        mods[m]->conn = connBuf.data() + inBase[m];
        mods[m]->scale = &scaleLive;
    }
    for (int i = 0; i < np; ++i) paramTarget[size_t(i)] = paramCur[size_t(i)] = paramDescs[size_t(i)]->def;

    outL = findOutput("smix.l").global;
    outR = findOutput("smix.r").global;
    current = new Routing;
    current->start.assign(size_t(ni) + 1, 0);
    current->connected.assign(size_t(ni), 0);
    prepare(48000.0, 2);
}

Engine::~Engine() {
    delete current;
    delete pending.exchange(nullptr);
    delete retired.exchange(nullptr);
}

int Engine::findParam(const std::string& id) const {
    for (size_t i = 0; i < paramIds.size(); ++i) if (paramIds[i] == id) return int(i);
    return -1;
}

static bool splitId(const std::string& id, std::string& mod, std::string& port) {
    auto dot = id.find('.');
    if (dot == std::string::npos) return false;
    mod = id.substr(0, dot); port = id.substr(dot + 1);
    return true;
}

PortRef Engine::findOutput(const std::string& id) const {
    std::string mod, port; PortRef r;
    if (!splitId(id, mod, port)) return r;
    for (size_t m = 0; m < descs.size(); ++m) {
        if (descs[m].id != mod) continue;
        for (size_t o = 0; o < descs[m].outputs.size(); ++o)
            if (descs[m].outputs[o].id == port) return { int(m), int(o), outBase[m] + int(o) };
    }
    return r;
}

PortRef Engine::findInput(const std::string& id) const {
    std::string mod, port; PortRef r;
    if (!splitId(id, mod, port)) return r;
    for (size_t m = 0; m < descs.size(); ++m) {
        if (descs[m].id != mod) continue;
        for (size_t i = 0; i < descs[m].inputs.size(); ++i)
            if (descs[m].inputs[i].id == port) return { int(m), int(i), inBase[m] + int(i) };
    }
    return r;
}

void Engine::prepare(double hostSampleRate, int oversample) {
    hostSr = hostSampleRate > 0 ? hostSampleRate : 48000.0;
    os = oversample < 1 ? 1 : (oversample > 4 ? 4 : oversample);
    const double sr = hostSr * os;
    for (auto& m : mods) m->prepare(sr);
    smoothCoef = onePoleCoef(30.0, sr); // ~5 ms parameter smoothing

    // windowed-sinc decimation filter (Blackman)
    fir.clear();
    if (os > 1) {
        int taps = 32 * os + 1;
        double fc = 0.45 / os; // cycles per internal sample
        double sum = 0.0;
        for (int i = 0; i < taps; ++i) {
            double x = i - (taps - 1) / 2.0;
            double sinc = x == 0.0 ? 2.0 * fc : std::sin(2.0 * kPi * fc * x) / (kPi * x);
            double w = 0.42 - 0.5 * std::cos(2.0 * kPi * i / (taps - 1)) + 0.08 * std::cos(4.0 * kPi * i / (taps - 1));
            fir.push_back(float(sinc * w)); sum += sinc * w;
        }
        for (auto& f : fir) f = float(f / sum);
    }
    histL.assign(fir.size() * 2 + 2, 0.f);
    histR.assign(fir.size() * 2 + 2, 0.f);
    histPos = 0;
    reset();
}

void Engine::reset() {
    for (auto& m : mods) m->reset();
    std::fill(inBuf.begin(), inBuf.end(), 0.f);
    std::fill(outBuf.begin(), outBuf.end(), 0.f);
    std::fill(histL.begin(), histL.end(), 0.f);
    std::fill(histR.begin(), histR.end(), 0.f);
    for (size_t i = 0; i < paramCur.size(); ++i) paramCur[i] = paramTarget[i];
}

std::vector<std::string> Engine::setPatch(const std::vector<Connection>& cables) {
    std::vector<std::string> errors;
    const int nIn = int(inBuf.size()) - 1;
    std::vector<std::vector<std::pair<int, float>>> per(size_t(nIn) + 0);
    std::vector<Connection> accepted;
    for (const auto& c : cables) {
        PortRef s = findOutput(c.src), d = findInput(c.dst);
        if (s.global < 0) { errors.push_back("Unknown output: " + c.src); continue; }
        if (d.global < 0) { errors.push_back("Unknown input: " + c.dst); continue; }
        if (!std::isfinite(c.amount)) { errors.push_back("Bad amount on " + c.src + " -> " + c.dst); continue; }
        per[size_t(d.global)].push_back({ s.global, c.amount });
        accepted.push_back(c);
    }
    auto* r = new Routing;
    r->start.resize(size_t(nIn) + 1);
    r->connected.assign(size_t(nIn), 0);
    int k = 0;
    for (int i = 0; i < nIn; ++i) {
        r->start[size_t(i)] = k;
        for (auto& sg : per[size_t(i)]) { r->src.push_back(sg.first); r->gain.push_back(sg.second); ++k; }
        r->connected[size_t(i)] = per[size_t(i)].empty() ? 0 : 1;
    }
    r->start[size_t(nIn)] = k;
    delete pending.exchange(r);  // an untaken previous routing was never seen by the audio thread
    collectGarbage();
    currentPatch = std::move(accepted);
    return errors;
}

void Engine::collectGarbage() { delete retired.exchange(nullptr); }

void Engine::applyRouting(Routing* r) {
    Routing* old = current;
    current = r;
    std::memcpy(connBuf.data(), r->connected.data(), r->connected.size());
    // Hand the old table back to the message thread. If it has not collected
    // the previous one yet, free that here (rare).
    delete retired.exchange(old);
}

void Engine::setScale(const Scale& s) {
    while (scaleLock.test_and_set(std::memory_order_acquire)) {}
    scaleShared = s;
    scaleLock.clear(std::memory_order_release);
    scaleVersion.fetch_add(1);
}

Scale Engine::scaleCopy() const {
    while (scaleLock.test_and_set(std::memory_order_acquire)) {}
    Scale s = scaleShared;
    scaleLock.clear(std::memory_order_release);
    return s;
}

void Engine::tickAll() {
    const Routing& r = *current;
    for (size_t i = 0; i < paramCur.size() - 1; ++i)
        paramCur[i] = paramSmooth[i] ? paramCur[i] + (paramTarget[i] - paramCur[i]) * smoothCoef : paramTarget[i];
    const size_t nm = mods.size();
    for (size_t m = 0; m < nm; ++m) {
        const int b = inBase[m];
        const int e = (m + 1 < nm) ? inBase[m + 1] : int(inBuf.size()) - 1;
        for (int i = b; i < e; ++i) {
            float s = 0.f;
            for (int k = r.start[size_t(i)]; k < r.start[size_t(i) + 1]; ++k) s += outBuf[size_t(r.src[size_t(k)])] * r.gain[size_t(k)];
            inBuf[size_t(i)] = s;
        }
        mods[m]->tick();
        // analogue-style supply rails: nothing leaves a module beyond +/-12 V
        const int ob = outBase[m];
        const int oe = (m + 1 < nm) ? outBase[m + 1] : int(outBuf.size()) - 1;
        for (int o = ob; o < oe; ++o) outBuf[size_t(o)] = clampf(outBuf[size_t(o)], -12.f, 12.f);
    }
}

void Engine::process(const float* inL, const float* inR, float* oL, float* oR, int n,
                     const MidiEvent* events, int numEvents) {
    if (Routing* r = pending.exchange(nullptr)) applyRouting(r);
    if (scaleVersion.load() != scaleSeen && !scaleLock.test_and_set(std::memory_order_acquire)) {
        scaleLive = scaleShared;
        scaleSeen = scaleVersion.load();
        scaleLock.clear(std::memory_order_release);
    }

    const int taps = int(fir.size());
    int ev = 0;
    for (int i = 0; i < n; ++i) {
        while (ev < numEvents && events[ev].offset <= i) midi->handle(events[ev++]);
        hostIn->l = inL ? inL[i] : 0.f;
        hostIn->r = inR ? inR[i] : 0.f;
        float yl, yr;
        if (os == 1) {
            tickAll();
            yl = outBuf[size_t(outL)]; yr = outBuf[size_t(outR)];
        } else {
            for (int k = 0; k < os; ++k) {
                tickAll();
                // double-write ring buffer so the FIR reads a contiguous window
                histL[size_t(histPos)] = histL[size_t(histPos + taps)] = outBuf[size_t(outL)];
                histR[size_t(histPos)] = histR[size_t(histPos + taps)] = outBuf[size_t(outR)];
                if (++histPos >= taps) histPos = 0;
            }
            yl = yr = 0.f;
            const float* hl = histL.data() + histPos;
            const float* hr = histR.data() + histPos;
            for (int t = 0; t < taps; ++t) { yl += hl[t] * fir[size_t(t)]; yr += hr[t] * fir[size_t(t)]; }
        }
        yl *= 0.2f; yr *= 0.2f; // 5 V = full scale
        if (!std::isfinite(yl) || !std::isfinite(yr)) { reset(); yl = yr = 0.f; }
        oL[i] = clampf(yl, -2.f, 2.f);
        oR[i] = clampf(yr, -2.f, 2.f);
    }
    while (ev < numEvents) midi->handle(events[ev++]);
    for (size_t i = 0; i + 1 < outBuf.size(); ++i) snapshot[i].store(outBuf[i], std::memory_order_relaxed);
}

std::vector<Connection> Engine::defaultPatch() {
    return {
        { "midi.pitch", "nto.pitch1", 1.f },
        { "midi.gate",  "dusg.inA",   1.f },
        { "nto.saw",    "vcfq.drive", 1.f },
        { "dusg.outA",  "vcfq.freq2", 0.5f },
        { "vcfq.lp",    "wm.a",       1.f },
        { "dusg.outA",  "wm.acv",     1.f },
        { "wm.aout",    "smix.in1",   1.f },
    };
}

} // namespace wp
