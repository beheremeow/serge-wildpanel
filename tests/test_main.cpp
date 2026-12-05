// Headless tests for the Wildpanel DSP core.
#include "wp/Engine.h"

#include <cmath>
#include <cstdio>
#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace wp;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL %s:%d: %s  ", __FILE__, __LINE__, #cond); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

// Runs a single module outside the engine.
struct Harness {
    std::unique_ptr<Module> m; ModuleDesc d;
    std::vector<float> in, out, p; std::vector<uint8_t> conn; Scale sc;
    explicit Harness(Module* mod, double sr = 48000.0) : m(mod), d(mod->describe()) {
        in.assign(d.inputs.size() + 1, 0.f); out.assign(d.outputs.size() + 1, 0.f);
        conn.assign(d.inputs.size() + 1, 0);
        for (auto& pd : d.params) p.push_back(pd.def);
        p.push_back(0.f);
        m->in = in.data(); m->out = out.data(); m->p = p.data(); m->conn = conn.data(); m->scale = &sc;
        m->prepare(sr);
    }
    int par(const std::string& id) { for (size_t i = 0; i < d.params.size(); ++i) if (d.params[i].id == id) return int(i); return -1; }
};

static double measureFreq(const std::vector<float>& x, double sr) {
    // rising zero crossings with linear interpolation
    std::vector<double> t;
    for (size_t i = 1; i < x.size(); ++i)
        if (x[i - 1] <= 0.f && x[i] > 0.f) t.push_back(double(i - 1) + x[i - 1] / double(x[i - 1] - x[i]));
    if (t.size() < 3) return 0.0;
    return sr * double(t.size() - 1) / (t.back() - t.front());
}

static std::vector<float> render(Engine& e, int n, std::vector<MidiEvent> ev = {}, std::vector<float>* right = nullptr) {
    std::vector<float> L(static_cast<size_t>(n)), R(static_cast<size_t>(n));
    const int block = 256;
    for (int s = 0; s < n; s += block) {
        int len = std::min(block, n - s);
        std::vector<MidiEvent> be;
        for (auto x : ev) if (x.offset >= s && x.offset < s + len) { x.offset -= s; be.push_back(x); }
        e.process(nullptr, nullptr, L.data() + s, R.data() + s, len, be.data(), int(be.size()));
    }
    if (right) *right = R;
    return L;
}

static void testScala() {
    const char* txt =
        "! test.scl\n!\nPentatonic test with comments\n 5\n!\n 200.0 cents\n 9/8\n 3/2\n 1800/1000 extra\n 2/1\n";
    Scale s; std::string err;
    bool ok = parseScala(txt, s, err);
    CHECK(ok, "%s", err.c_str());
    CHECK(s.count == 5, "count %d", s.count);
    CHECK(std::fabs(s.cents[1] - 203.91) < 0.01, "9/8 = %f", s.cents[1]);
    CHECK(std::fabs(s.period() - 1200.0) < 1e-9, "period %f", s.period());
    CHECK(std::string(s.name) == "Pentatonic test with comments", "name '%s'", s.name);
    CHECK(std::fabs(s.quantizeCents(690.0) - 701.955) < 0.01, "q %f", s.quantizeCents(690.0));
    CHECK(std::fabs(s.quantizeCents(-10.0) - 0.0) < 1e-9, "q %f", s.quantizeCents(-10.0));
    CHECK(std::fabs(s.quantizeCents(1190.0) - 1200.0) < 1e-9, "q %f", s.quantizeCents(1190.0));
    CHECK(std::fabs(s.stepToCents(-1) - (1800/1000.0 > 0 ? 1200.0 * std::log2(1.8) - 1200.0 : 0)) < 0.01, "step -1 %f", s.stepToCents(-1));
    CHECK(std::fabs(s.stepToCents(5) - 1200.0) < 1e-9, "step 5 %f", s.stepToCents(5));
    Scale bad; CHECK(!parseScala("desc\n3\n100.0\n", bad, err), "should fail on short file");
    CHECK(!parseScala("desc\n1\n-3/2\n", bad, err), "negative ratio should fail");
    // empty description line is valid
    CHECK(parseScala("!c\n\n2\n600.\n2/1\n", s, err) && s.count == 2, "%s", err.c_str());
}

static void testOscPitch() {
    Engine e; e.prepare(48000.0, 2);
    auto errs = e.setPatch({ { "nto.sine", "smix.in1", 1.f } });
    CHECK(errs.empty(), "patch errors");
    auto out = render(e, 48000);
    double f = measureFreq({ out.begin() + 4800, out.end() }, 48000.0);
    CHECK(std::fabs(f - 261.6256) < 0.5, "C4 got %f", f);

    // MIDI A4 -> 440 Hz
    e.setPatch({ { "midi.pitch", "nto.pitch1", 1.f }, { "nto.saw", "smix.in1", 1.f } });
    e.reset();
    MidiEvent on; on.offset = 0; on.type = MidiEvent::NoteOn; on.a = 69; on.v = 1.f;
    out = render(e, 48000, { on });
    // saw has a falling edge; measure on its negated version
    for (auto& v : out) v = -v;
    f = measureFreq({ out.begin() + 4800, out.end() }, 48000.0);
    CHECK(std::fabs(f - 440.0) < 1.0, "A4 got %f", f);
}

static void testSlope() {
    Harness h(new DualSlope);
    // rise 10 ms, fall 10 ms (knob for 10ms: 0.0005*40000^k = 0.01 -> k = log(20)/log(40000))
    float k = float(std::log(20.0) / std::log(40000.0));
    h.p[DualSlope::pRiseA] = k; h.p[DualSlope::pFallA] = k;
    h.in[DualSlope::iTrigA] = 5.f;
    int peakAt = -1, endAt = -1;
    for (int i = 0; i < 48000; ++i) {
        h.m->tick();
        if (i == 10) h.in[DualSlope::iTrigA] = 0.f;
        if (peakAt < 0 && h.out[DualSlope::oOutA] >= 4.999f) peakAt = i;
        if (peakAt >= 0 && endAt < 0 && h.out[DualSlope::oEndA] > 1.f) endAt = i;
    }
    CHECK(std::abs(peakAt - 480) < 5, "rise samples %d", peakAt);
    CHECK(std::abs(endAt - 960) < 8, "end samples %d", endAt);

    // cycle mode -> LFO at 1/(rise+fall) = 50 Hz
    Harness c(new DualSlope);
    c.p[DualSlope::pRiseA] = k; c.p[DualSlope::pFallA] = k; c.p[DualSlope::pCycleA] = 1.f;
    std::vector<float> x;
    for (int i = 0; i < 48000; ++i) { c.m->tick(); x.push_back(c.out[DualSlope::oOutA] - 2.5f); }
    double f = measureFreq(x, 48000.0);
    CHECK(std::fabs(f - 50.0) < 1.0, "cycle freq %f", f);
}

static void testDivider() {
    Harness h(new CompDivider);
    h.p[CompDivider::pN] = 3.f; h.conn[CompDivider::iClock] = 1;
    int divPulses = 0; bool prev = false; float maxStair = 0.f;
    for (int i = 0; i < 12 * 20; ++i) {
        h.in[CompDivider::iClock] = (i % 20) < 10 ? 5.f : 0.f;
        h.m->tick();
        bool d = h.out[CompDivider::oDiv] > 1.f;
        if (d && !prev) ++divPulses;
        prev = d;
        maxStair = std::max(maxStair, h.out[CompDivider::oStair]);
    }
    CHECK(divPulses == 4, "div pulses %d", divPulses);
    CHECK(std::fabs(maxStair - 2.f / 6.f) < 1e-5, "stair %f", maxStair);
    // comparator
    Harness c(new CompDivider);
    c.in[CompDivider::iPlus] = 1.f; c.p[CompDivider::pThresh] = 0.5f; c.m->tick();
    CHECK(c.out[CompDivider::oComp] > 4.f, "comp high");
    c.in[CompDivider::iMinus] = 1.f; c.m->tick();
    CHECK(c.out[CompDivider::oComp] < 1.f, "comp low");
}

static void testQuantizer() {
    Harness h(new Quantizer);
    std::string err;
    CHECK(parseScala("five\n5\n200.\n400.\n700.\n900.\n1200.\n", h.sc, err), "%s", err.c_str());
    h.in[Quantizer::iIn] = 0.55f / 1.f; // 660 cents -> 700
    h.m->tick();
    CHECK(std::fabs(h.out[Quantizer::oOut] - 700.f / 1200.f) < 1e-5, "q %f", h.out[Quantizer::oOut]);
    h.p[Quantizer::pRoot] = 2.f; // root D: 660-200=460 -> 400 -> +200 = 600
    h.m->tick();
    CHECK(std::fabs(h.out[Quantizer::oOut] - 600.f / 1200.f) < 1e-5, "q root %f", h.out[Quantizer::oOut]);
    // changed trigger fires
    int trig = 0; h.in[Quantizer::iIn] = 1.f;
    for (int i = 0; i < 10; ++i) { h.m->tick(); if (h.out[Quantizer::oChanged] > 1.f) ++trig; }
    CHECK(trig > 0, "no change trigger");
}

static void testFilters() {
    // VCFQ at max Q self-oscillates near its cutoff and stays bounded
    Harness q(new QFilter);
    q.p[QFilter::pQ] = 1.f; q.p[QFilter::pFreq] = std::log2(1000.f / kC4);
    q.in[QFilter::iPing] = 5.f;
    std::vector<float> x; float peak = 0.f;
    for (int i = 0; i < 96000; ++i) { q.m->tick(); if (i == 5) q.in[QFilter::iPing] = 0.f; x.push_back(q.out[QFilter::oBp]); peak = std::max(peak, std::fabs(q.out[QFilter::oBp])); }
    double f = measureFreq({ x.begin() + 48000, x.end() }, 48000.0);
    CHECK(std::fabs(f - 1000.0) < 30.0, "self-osc %f", f);
    CHECK(peak < 12.f && peak > 1.f, "self-osc level %f", peak);

    // VCFS lowpass attenuates a high tone more at 12 dB than at 6 dB
    auto lpGain = [](float slope, float hz) {
        Harness s(new SlopeFilter);
        s.p[SlopeFilter::pFreq] = 0.f; s.p[SlopeFilter::pSlope] = slope; s.p[SlopeFilter::pMix] = 0.f;
        double acc = 0.0;
        for (int i = 0; i < 48000; ++i) {
            s.in[SlopeFilter::iIn1] = 0.5f * std::sin(2.f * float(kPi) * hz * i / 48000.f);
            s.m->tick();
            if (i > 24000) acc += double(s.out[SlopeFilter::oLp]) * s.out[SlopeFilter::oLp];
        }
        return std::sqrt(acc / 24000.0) / (0.5 / std::sqrt(2.0));
    };
    double g6 = lpGain(0.f, 4186.f), g12 = lpGain(0.5f, 4186.f), gpass = lpGain(0.5f, 50.f);
    CHECK(g12 < g6 * 0.5, "6dB %f 12dB %f", g6, g12);
    CHECK(gpass > 0.8, "passband %f", gpass);
}

static void testDefaultPatchAndFuzz() {
    Engine e; e.prepare(44100.0, 2);
    CHECK(e.setPatch(Engine::defaultPatch()).empty(), "default patch errors");
    MidiEvent on; on.offset = 100; on.type = MidiEvent::NoteOn; on.a = 48; on.v = 0.8f;
    auto out = render(e, 22050, { on });
    float pk = 0.f; for (float v : out) pk = std::max(pk, std::fabs(v));
    CHECK(pk > 0.05f && pk < 2.f, "default patch peak %f", pk);

    // fuzz: random patches and parameters must stay finite
    std::mt19937 rng(1234);
    std::vector<std::string> outs, ins;
    for (int m = 0; m < e.numModules(); ++m) {
        auto& d = e.moduleDesc(m);
        for (auto& o : d.outputs) outs.push_back(d.id + "." + o.id);
        for (auto& i : d.inputs) ins.push_back(d.id + "." + i.id);
    }
    for (int round = 0; round < 30; ++round) {
        std::vector<Connection> cables;
        for (int c = 0; c < 40; ++c)
            cables.push_back({ outs[rng() % outs.size()], ins[rng() % ins.size()], std::uniform_real_distribution<float>(-2.f, 2.f)(rng) });
        cables.push_back({ "nto.saw", "smix.in1", 1.f });
        e.setPatch(cables);
        for (int i = 0; i < e.numParams(); ++i) {
            auto& pd = e.paramDesc(i);
            e.setParam(i, std::uniform_real_distribution<float>(pd.min, pd.max)(rng));
        }
        std::vector<MidiEvent> ev;
        for (int k = 0; k < 8; ++k) { MidiEvent m; m.offset = int(rng() % 8000); m.type = (k & 1) ? MidiEvent::NoteOff : MidiEvent::NoteOn; m.a = 30 + int(rng() % 60); m.v = 0.7f; ev.push_back(m); }
        std::sort(ev.begin(), ev.end(), [](auto& a, auto& b) { return a.offset < b.offset; });
        std::vector<float> R;
        auto L = render(e, 8820, ev, &R);
        bool finite = true;
        for (size_t i = 0; i < L.size(); ++i) if (!std::isfinite(L[i]) || !std::isfinite(R[i]) || std::fabs(L[i]) > 2.f) finite = false;
        for (int o = 0; o < e.numOutputs(); ++o) if (!std::isfinite(e.outputSnapshot(o)) || std::fabs(e.outputSnapshot(o)) > 1000.f) finite = false;
        CHECK(finite, "round %d produced non-finite/huge output", round);
        e.collectGarbage();
    }
}

static void testBench() {
    Engine e; e.prepare(48000.0, 2);
    std::vector<Connection> c = Engine::defaultPatch();
    c.push_back({ "noise.pink", "vcfs.in1", 1.f }); c.push_back({ "vcfs.bp", "smix.in2", 1.f });
    c.push_back({ "nto.sine", "wm.b1", 1.f }); c.push_back({ "wm.bout", "smix.in3", 1.f });
    e.setPatch(c);
    auto t0 = std::chrono::steady_clock::now();
    render(e, 48000 * 5);
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("bench: 5 s of audio at 2x oversampling rendered in %.3f s (%.1f%% of one core)\n", secs, secs / 5.0 * 100.0);
}

static void testBundledScales() {
#ifdef WP_SCALES_DIR
    for (const char* f : { "12-tet.scl", "just-pentatonic.scl", "19-edo.scl", "bohlen-pierce.scl" }) {
        std::string path = std::string(WP_SCALES_DIR) + "/" + f;
        FILE* fp = std::fopen(path.c_str(), "rb");
        CHECK(fp != nullptr, "missing %s", path.c_str());
        if (!fp) continue;
        std::string txt; char buf[4096]; size_t n;
        while ((n = std::fread(buf, 1, sizeof buf, fp)) > 0) txt.append(buf, n);
        std::fclose(fp);
        Scale s; std::string err;
        CHECK(parseScala(txt, s, err), "%s: %s", f, err.c_str());
    }
#endif
}

int main() {
    testScala();
    testBundledScales();
    testOscPitch();
    testSlope();
    testDivider();
    testQuantizer();
    testFilters();
    testDefaultPatchAndFuzz();
    testBench();
    std::printf("%d/%d checks passed\n", checks - failures, checks);
    return failures ? 1 : 0;
}
