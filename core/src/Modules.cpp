#include "wp/Modules.h"
#include "wp/Scala.h"

#include <cmath>

namespace wp {

namespace {
ParamDesc F(const char* id, const char* name, float mn, float mx, float def, const char* unit = "") {
    ParamDesc d; d.id = id; d.name = name; d.min = mn; d.max = mx; d.def = def; d.unit = unit; return d;
}
ParamDesc B(const char* id, const char* name, bool def) {
    ParamDesc d; d.id = id; d.name = name; d.min = 0; d.max = 1; d.def = def ? 1.f : 0.f; d.type = ParamType::Bool; return d;
}
ParamDesc I(const char* id, const char* name, int mn, int mx, int def) {
    ParamDesc d; d.id = id; d.name = name; d.min = float(mn); d.max = float(mx); d.def = float(def); d.type = ParamType::Int; return d;
}
ParamDesc C(const char* id, const char* name, std::vector<std::string> ch, int def) {
    ParamDesc d; d.id = id; d.name = name; d.min = 0; d.max = float(ch.size() - 1); d.def = float(def);
    d.type = ParamType::Choice; d.choices = std::move(ch); return d;
}
PortDesc A(const char* id, const char* name) { return { id, name, true }; }
PortDesc P(const char* id, const char* name) { return { id, name, false }; }
} // namespace

// =================================================================== MIDI
ModuleDesc MidiModule::describe() const {
    return { "midi", "MIDI",
             {},
             { P("pitch", "Pitch"), P("gate", "Gate"), P("trig", "Trig"), P("vel", "Velocity"),
               P("mod", "Mod Wheel"), P("press", "Pressure"), P("bend", "Bend") },
             { F("glide", "Glide", 0.f, 1.f, 0.f), I("bendRange", "Bend Range", 0, 24, 2),
               F("tune", "Tune", -1.f, 1.f, 0.f, "st"), B("useScale", "Scale Tuning", false),
               B("retrig", "Legato Retrig", false) } };
}

void MidiModule::reset() {
    stackSize = 0; gate = false; trig.reset(); vel = mod = press = bend = 0.f; first = true;
}

float MidiModule::noteToVolts(int note) const {
    if (p[pUseScale] > 0.5f && scale)
        return float(scale->stepToCents(note - 60) / 1200.0);
    return (note - 60) / 12.f;
}

void MidiModule::startNote(int note, float v, bool legato) {
    target = noteToVolts(note);
    if (first) { pitch = target; first = false; }
    vel = v * 5.f;
    if (!legato || p[pRetrig] > 0.5f) trig.fire(sampleRate);
    gate = true;
}

void MidiModule::handle(const MidiEvent& e) {
    switch (e.type) {
    case MidiEvent::NoteOn: {
        // remove if already held, then push (last-note priority)
        for (int i = 0; i < stackSize; ++i)
            if (stack[i] == e.a) { for (int j = i; j < stackSize - 1; ++j) stack[j] = stack[j + 1]; --stackSize; break; }
        bool legato = stackSize > 0;
        if (stackSize == int(stack.size())) { for (int j = 0; j < stackSize - 1; ++j) stack[j] = stack[j + 1]; --stackSize; }
        stack[stackSize++] = e.a;
        startNote(e.a, e.v, legato);
        break;
    }
    case MidiEvent::NoteOff: {
        bool wasTop = stackSize > 0 && stack[stackSize - 1] == e.a;
        for (int i = 0; i < stackSize; ++i)
            if (stack[i] == e.a) { for (int j = i; j < stackSize - 1; ++j) stack[j] = stack[j + 1]; --stackSize; break; }
        if (stackSize == 0) gate = false;
        else if (wasTop) target = noteToVolts(stack[stackSize - 1]);
        break;
    }
    case MidiEvent::CC: if (e.a == 1) mod = e.v * 5.f; break;
    case MidiEvent::PitchBend: bend = e.v; break;
    case MidiEvent::ChannelPressure: press = e.v * 5.f; break;
    case MidiEvent::AllNotesOff: stackSize = 0; gate = false; break;
    }
}

void MidiModule::tick() {
    float g = p[pGlide];
    if (g <= 0.0001f) pitch = target;
    else {
        float t = knobToTime(g) * 0.25f;
        pitch += (target - pitch) * float(1.0 - std::exp(-1.0 / (t * sampleRate)));
    }
    float bendV = bend * p[pBendRange] / 12.f;
    out[oPitch] = pitch + bendV + p[pTune] / 12.f;
    out[oGate] = gate ? 5.f : 0.f;
    out[oTrig] = trig.next();
    out[oVel] = vel; out[oMod] = mod; out[oPress] = press; out[oBend] = bend * 5.f;
}

// =================================================================== Host in
ModuleDesc HostInModule::describe() const {
    return { "hostin", "Audio In", {}, { A("l", "Left"), A("r", "Right") }, {} };
}

// =================================================================== Timbral oscillator
ModuleDesc TimbralOsc::describe() const {
    return { "nto", "Timbral Osc",
             { P("pitch1", "1V/Oct"), P("pitch2", "1V/Oct Porta"), P("cv", "CV"), A("linfm", "Lin FM"),
               P("linfmcv", "FM Depth CV"), P("expfm", "Exp FM"), A("sync", "Sync"), P("timbre", "Timbre CV"),
               P("sym", "Phase CV") },
             { A("sine", "Sine"), A("tri", "Tri"), A("saw", "Saw"), A("square", "Square") },
             { F("coarse", "Frequency", -5.f, 5.f, 0.f, "V"), F("fine", "Fine", -1.f, 1.f, 0.f, "st"),
               F("porta", "Portamento", 0.f, 1.f, 0.f), F("cvAmt", "CV Amount", -1.f, 1.f, 1.f),
               F("linFm", "Lin FM Depth", 0.f, 1.f, 0.f), F("expFm", "Exp FM Depth", 0.f, 1.f, 0.f),
               F("timbre", "Timbre", 0.f, 1.f, 0.f), F("sym", "Phase", 0.f, 1.f, 0.5f) } };
}

void TimbralOsc::tick() {
    const float sr = float(sampleRate);
    // portamento on the second pitch input
    float pt = p[pPorta];
    if (pt <= 0.0001f) porta = in[iPitch2];
    else porta += (in[iPitch2] - porta) * float(1.0 - std::exp(-1.0 / (knobToTime(pt) * 0.25 * sampleRate)));

    float v = p[pCoarse] + p[pFine] / 12.f + in[iPitch1] + porta + in[iCv] * p[pCvAmt] + in[iExpFm] * p[pExpFm];
    float hz = pitchToHz(clampf(v, -10.f, 7.f));
    // linear FM through an internal VCA; can go through zero
    float depth = clampf(p[pLinFm] + in[iLinFmCv] * 0.2f, 0.f, 2.f);
    hz += hz * (in[iLinFm] * 0.2f) * depth * 4.f;
    hz = clampf(hz, -0.45f * sr, 0.45f * sr);
    double dt = hz / sr;

    if (sync(in[iSync])) phase = 0.0;
    phase += dt;
    phase -= std::floor(phase);

    const double adt = std::fabs(dt);
    float saw = float(2.0 * phase - 1.0 - polyBlep(phase, adt));
    double ph2 = phase + 0.5; ph2 -= std::floor(ph2);
    float sq = float((phase < 0.5 ? 1.0 : -1.0) + polyBlep(phase, adt) - polyBlep(ph2, adt));
    float tri = float(1.0 - 4.0 * std::fabs(phase - 0.5));

    // timbre: sine derived from the triangle, then folded; "phase" adds asymmetry (even harmonics)
    float timbre = clampf(p[pTimbre] + in[iTimbre] * 0.2f, 0.f, 1.5f);
    float sym = clampf(p[pSym] + in[iSym] * 0.1f, 0.f, 1.f) - 0.5f;
    float drive = 1.f + timbre * 6.f;
    float sine = std::sin(float(kPi) * 0.5f * (tri * drive + sym * timbre * 2.f));

    out[oSine] = -sine * 5.f;
    out[oTri] = tri * 5.f;
    out[oSaw] = saw * 5.f;
    out[oSquare] = sq * 5.f;
}

// =================================================================== 3-channel mixer
ModuleDesc Mixer3::describe() const {
    return { "mix3", "Mixer 3",
             { A("in1", "In 1"), A("in2", "In 2"), A("in3", "In 3") },
             { A("out", "Out"), A("inv", "Inverted") },
             { F("lvl1", "Level 1", 0.f, 1.5f, 1.f), F("lvl2", "Level 2", 0.f, 1.5f, 1.f), F("lvl3", "Level 3", 0.f, 1.5f, 1.f) } };
}
void Mixer3::tick() {
    float s = in[0] * p[0] + in[1] * p[1] + in[2] * p[2];
    out[oOut] = s; out[oInv] = -s;
}

// =================================================================== Wave multiplier
ModuleDesc WaveMultiplier::describe() const {
    return { "wm", "Wave Multiplier",
             { A("a", "A In"), P("acv", "A CV"), A("b1", "B In 1"), A("b2", "B In 2"), P("bcv", "B CV"),
               A("c1", "C In 1"), A("c2", "C In 2"), P("ccv", "C CV") },
             { A("aout", "A Out"), A("bout", "B Out"), A("cout", "C Out"), A("csq", "C Square") },
             { F("aGain", "A Gain", 0.f, 1.f, 0.f), B("aHi", "A Hi (Square)", false),
               F("bFold", "B Fold", 0.f, 1.f, 0.f), F("cTimbre", "C Timbre", 0.f, 1.f, 0.f) } };
}
void WaveMultiplier::tick() {
    // A: linear VCA (LO) or rounded squarer (HI)
    float g = clampf(p[pAGain] + in[iACv] * 0.2f, 0.f, 2.f);
    float a = in[iA] * g;
    if (p[pAHi] > 0.5f) a = 5.f * std::tanh(a * 0.6f) / std::tanh(3.f);
    out[oA] = a;
    // B: sine folder, sweeps odd harmonics
    float xb = (in[iB1] + in[iB2]) * 0.2f;
    float fold = clampf(p[pBFold] + in[iBCv] * 0.2f, 0.f, 1.5f);
    out[oB] = 5.f * std::sin(float(kPi) * 0.5f * xb * (1.f + fold * 6.f));
    // C: full-wave rectifier crossfade, even harmonics; squared-up copy
    float xc = clampf((in[iC1] + in[iC2]) * 0.2f, -2.f, 2.f);
    float t = clampf(p[pCTimbre] + in[iCCv] * 0.2f, 0.f, 1.f);
    float y = (1.f - t) * xc + t * (2.f * std::fabs(xc) - 1.f);
    out[oC] = 5.f * y;
    out[oCSq] = 5.f * std::tanh(4.f * y);
}

// =================================================================== Smooth & stepped
ModuleDesc SmoothStepped::describe() const {
    return { "ssg", "Smooth / Stepped",
             { P("smin", "Smooth In"), P("smcv", "Smooth CV"), P("hold", "Hold"),
               P("stin", "Stepped In"), P("sample", "Sample"), P("stcv", "Stepped CV") },
             { P("smooth", "Smooth"), P("stepped", "Stepped"), P("coupler", "Coupler"),
               P("couplerinv", "Coupler Inv"), P("cycle", "Cycle") },
             { F("smSlew", "Smooth Slew", 0.f, 1.f, 0.3f), F("stSlew", "Stepped Slew", 0.f, 1.f, 0.f),
               B("cycle", "Cycle", false) } };
}
void SmoothStepped::tick() {
    const float sr = float(sampleRate);
    // smooth: linear slew limiter, 1V/oct-ish CV on rate
    float tSm = knobToTime(p[pSmSlew]) * std::exp2(-clampf(in[iSmCv], -10.f, 10.f));
    float stepSm = 5.f / (tSm * sr);
    bool holding = in[iHold] > 1.5f;
    float target = in[iSmIn];
    if (p[pCycle] > 0.5f) {
        target += cyc ? 5.f : 0.f;
        if (std::fabs(sm - target) < 1e-4f) cyc = !cyc;
    }
    if (!holding) sm = slewToward(sm, target, stepSm, stepSm);

    // stepped: sample & hold followed by slew
    if (samp(in[iSample])) held = in[iStIn];
    float tSt = knobToTime(p[pStSlew]) * std::exp2(-clampf(in[iStCv], -10.f, 10.f));
    float stepSt = p[pStSlew] <= 0.0001f ? 1e9f : 5.f / (tSt * sr);
    st = slewToward(st, held, stepSt, stepSt);

    // coupler: comparator with a little hysteresis
    if (sm > st + 0.01f) coupler = true; else if (sm < st - 0.01f) coupler = false;

    out[oSmooth] = sm;
    out[oStepped] = st;
    out[oCoupler] = coupler ? 5.f : 0.f;
    out[oCouplerInv] = coupler ? 0.f : 5.f;
    out[oCycle] = (p[pCycle] > 0.5f && cyc) ? 5.f : 0.f;
}

// =================================================================== Noise
ModuleDesc NoiseSource::describe() const {
    return { "noise", "Noise x3",
             { P("clock", "Clock"), P("colorcv", "Colour CV") },
             { A("white", "White"), A("pink", "Pink"), A("colored", "Coloured"), P("random", "Random"), P("randsmooth", "Random Smooth") },
             { F("color", "Colour", -1.f, 1.f, -0.5f), F("rate", "Clock Rate", 0.f, 1.f, 0.5f), F("smooth", "Random Slew", 0.f, 1.f, 0.4f) } };
}
void NoiseSource::reset() { b0=b1=b2=b3=b4=b5=b6=0; lp=hp=hpPrev=0; held=smooth=0; clk=0; clock.reset(); }
void NoiseSource::tick() {
    const double sr = sampleRate;
    float w = rng.bipolar();
    // Paul Kellet pink filter
    b0 = 0.99886f * b0 + w * 0.0555179f; b1 = 0.99332f * b1 + w * 0.0750759f;
    b2 = 0.96900f * b2 + w * 0.1538520f; b3 = 0.86650f * b3 + w * 0.3104856f;
    b4 = 0.55000f * b4 + w * 0.5329522f; b5 = -0.7616f * b5 - w * 0.0168980f;
    float pink = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f) * 0.11f;
    b6 = w * 0.115926f;

    // coloured: <0 darker (lowpass towards red), >0 brighter (highpass towards blue)
    float c = clampf(p[pColor] + in[iColorCv] * 0.2f, -1.f, 1.f);
    float col;
    if (c < 0.f) {
        double fc = 20000.0 * std::exp2(c * 10.0);
        float a = onePoleCoef(fc, sr);
        lp += (w - lp) * a;
        col = lp * std::sqrt(std::max(1.f, 0.5f / std::max(a, 1e-6f))) * 0.7f;
    } else {
        double fc = 20.0 * std::exp2(c * 10.0);
        float a = onePoleCoef(fc, sr);
        hp = (1.f - a) * (hp + w - hpPrev);
        hpPrev = w;
        col = hp * (1.f + c * 1.5f);
    }

    // random voltages: S&H clocked by input or by an internal clock
    bool tick;
    if (conn[iClock]) tick = clock(in[iClock]);
    else {
        double hz = 0.1 * std::pow(500.0, p[pRate]); // 0.1 .. 50 Hz
        clk += hz / sr; tick = clk >= 1.0; if (tick) clk -= 1.0;
    }
    if (tick) held = rng.bipolar() * 5.f;
    float ts = knobToTime(p[pSmooth]) * 0.2f;
    smooth += (held - smooth) * float(1.0 - std::exp(-1.0 / (ts * sr)));

    out[oWhite] = w * 5.f;
    out[oPink] = clampf(pink, -1.5f, 1.5f) * 5.f;
    out[oColored] = clampf(col, -1.5f, 1.5f) * 5.f;
    out[oRandom] = held;
    out[oRandSmooth] = smooth;
}

// =================================================================== Dual slope
ModuleDesc DualSlope::describe() const {
    std::vector<std::string> dest { "Both", "Rise", "Fall" };
    return { "dusg", "Dual Slope",
             { P("trigA", "A Trig"), P("inA", "A In"), P("expA", "A 1V/Oct"), P("varA", "A Var CV"),
               P("trigB", "B Trig"), P("inB", "B In"), P("expB", "B 1V/Oct"), P("varB", "B Var CV") },
             { P("outA", "A Out"), P("endA", "A End"), P("outB", "B Out"), P("endB", "B End"), P("or", "Max A/B") },
             { F("riseA", "A Rise", 0.f, 1.f, 0.2f), F("fallA", "A Fall", 0.f, 1.f, 0.45f),
               F("amtA", "A Var Amount", -1.f, 1.f, 0.5f), C("destA", "A Var Dest", dest, 0), B("cycleA", "A Cycle", false),
               F("riseB", "B Rise", 0.f, 1.f, 0.2f), F("fallB", "B Fall", 0.f, 1.f, 0.45f),
               F("amtB", "B Var Amount", -1.f, 1.f, 0.5f), C("destB", "B Var Dest", dest, 0), B("cycleB", "B Cycle", false) } };
}
void DualSlope::tickChan(int c) {
    Chan& s = ch[c];
    const float* ip = in + c * 4;
    const float* pp = p + c * 5;
    const float sr = float(sampleRate);
    float expCv = clampf(ip[2], -10.f, 10.f);
    float var = clampf(ip[3] * pp[2], -10.f, 10.f);
    int dest = int(pp[3] + 0.5f);
    float riseT = knobToTime(pp[0]) * std::exp2(-expCv - (dest != 2 ? var : 0.f));
    float fallT = knobToTime(pp[1]) * std::exp2(-expCv - (dest != 1 ? var : 0.f));
    float up = 5.f / (riseT * sr), down = 5.f / (fallT * sr);

    bool cycle = pp[4] > 0.5f;
    if (s.trig(ip[0])) s.rising = true;
    float follow = ip[1];
    if (cycle && !s.rising && s.out <= follow + 1e-4f) s.rising = true;

    float target = s.rising ? std::max(5.f, follow) : follow;
    s.out = slewToward(s.out, target, up, down);
    if (s.rising && s.out >= target - 1e-4f) s.rising = false;

    bool settled = !s.rising && std::fabs(s.out - follow) < 1e-3f;
    if (settled && !s.wasSettled) s.end.fire(sampleRate, 0.002);
    s.wasSettled = settled;
    float endPulse = s.end.next();
    out[c * 2] = s.out;
    out[c * 2 + 1] = (settled || endPulse > 0.f) ? 5.f : 0.f;
}
void DualSlope::tick() {
    tickChan(0); tickChan(1);
    out[oOr] = std::max(out[oOutA], out[oOutB]);
}

// =================================================================== Slope filter (VCFS)
ModuleDesc SlopeFilter::describe() const {
    return { "vcfs", "Slope Filter",
             { A("in1", "In 1"), A("in2", "In 2"), P("mixcv", "Mix CV"), P("freq1", "1V/Oct"), P("freq2", "Freq CV"), P("slopecv", "Slope CV") },
             { A("lp", "Low"), A("bp", "Band"), A("hp", "High") },
             { F("freq", "Frequency", -4.f, 6.f, 1.f, "V"), F("mix", "In 1 / In 2", 0.f, 1.f, 0.5f),
               F("slope", "Slope", 0.f, 1.f, 0.5f), F("freq2Amt", "Freq CV Amount", -1.f, 1.f, 1.f) } };
}
void SlopeFilter::tick() {
    const double sr = sampleRate;
    float mix = clampf(p[pMix] + in[iMixCv] * 0.2f, 0.f, 1.f);
    float x = clampf((in[iIn1] * std::min(1.f, 2.f - 2.f * mix) + in[iIn2] * std::min(1.f, 2.f * mix)) * 0.2f, -3.f, 3.f);
    float v = p[pFreq] + in[iFreq1] + in[iFreq2] * p[pFreq2Amt];
    double fc = std::min(double(pitchToHz(clampf(v, -6.f, 8.f))), sr * 0.45);
    float g = float(std::tan(kPi * fc / sr));

    float slope = clampf(p[pSlope] + in[iSlopeCv] * 0.2f, 0.f, 1.f);
    // one-pole section (6 dB/oct)
    float vv = (x - z) * g / (1.f + g);
    float lp1 = vv + z; z = lp1 + vv;
    float hp1 = x - lp1;
    // two-pole SVF section (12 dB/oct, resonance above centre)
    float q = slope <= 0.5f ? 0.7071f : 0.7071f * std::pow(30.f, (slope - 0.5f) * 2.f);
    float k = 1.f / q;
    float hp2 = (x - (k + g) * s1 - s2) / (1.f + g * (g + k));
    float bp2 = g * hp2 + s1; s1 = g * hp2 + bp2;
    float lp2 = g * bp2 + s2; s2 = g * bp2 + lp2;
    s1 = clampf(s1, -20.f, 20.f); s2 = clampf(s2, -20.f, 20.f);

    float a = std::min(1.f, slope * 2.f);
    float lp = lerpf(lp1, lp2, a), hp = lerpf(hp1, hp2, a);
    float bp = bp2 * k * lerpf(0.5f, 1.f, a);
    out[oLp] = std::tanh(lp * 0.5f) * 10.f;
    out[oBp] = std::tanh(bp * 0.5f) * 10.f;
    out[oHp] = std::tanh(hp * 0.5f) * 10.f;
}

// =================================================================== Q filter (VCFQ)
ModuleDesc QFilter::describe() const {
    return { "vcfq", "Q Filter",
             { A("agc", "In (Level)"), A("drive", "In (Drive)"), P("ping", "Ping"), P("freq1", "1V/Oct"), P("freq2", "Freq CV"), P("qcv", "Q CV") },
             { A("lp", "Low"), A("bp", "Band"), A("hp", "High"), A("notch", "Notch") },
             { F("freq", "Frequency", -4.f, 6.f, 1.f, "V"), F("q", "Q", 0.f, 1.f, 0.2f), F("drive", "Drive", 0.f, 1.f, 0.5f),
               F("freq2Amt", "Freq CV Amount", -1.f, 1.f, 1.f), F("qCvAmt", "Q CV Amount", -1.f, 1.f, 1.f) } };
}
void QFilter::tick() {
    const double sr = sampleRate;
    float v = p[pFreq] + in[iFreq1] + in[iFreq2] * p[pFreq2Amt];
    double fc = std::min(double(pitchToHz(clampf(v, -6.f, 8.f))), sr * 0.45);
    float g = float(std::tan(kPi * fc / sr));
    float qn = clampf(p[pQ] + in[iQCv] * 0.2f * p[pQCvAmt], 0.f, 1.f);
    // damping: 2 (Q=0.5) down to slightly negative => self-oscillation bounded by saturation
    float k = 2.f * (1.f - qn) * (1.f - qn) - 0.03f * std::max(0.f, (qn - 0.95f) / 0.05f);
    float agc = std::max(k, 0.02f);

    float x = in[iAgc] * 0.2f * std::min(1.f, 1.4f * agc) + std::tanh(in[iDrive] * 0.2f * (0.5f + p[pDrive] * 4.f));
    if (ping(in[iPing])) s1 += 1.5f;

    float hp = (x - (k + g) * s1 - s2) / (1.f + g * (g + k));
    float bp = g * hp + s1;
    float lp = g * bp + s2;
    s1 = g * hp + bp; s2 = g * bp + lp;
    // gentle saturation of the integrators keeps high-Q / self-oscillation bounded
    s1 = 2.f * std::tanh(s1 * 0.5f);
    s2 = 2.f * std::tanh(s2 * 0.5f);

    out[oLp] = lp * 5.f;
    out[oBp] = bp * 5.f;
    out[oHp] = hp * 5.f;
    out[oNotch] = (lp + hp) * 5.f;
}

// =================================================================== Comparator / divider
ModuleDesc CompDivider::describe() const {
    return { "ncom", "Comparator / Divider",
             { P("plus", "+ In"), P("minus", "- In"), P("clock", "Div In"), P("ncv", "N CV") },
             { P("comp", "Comp"), P("compinv", "Comp Inv"), P("div", "Div Out"), P("stair", "Staircase") },
             { F("thresh", "Threshold", -5.f, 5.f, 0.f, "V"), I("n", "N", 1, 31, 4) } };
}
void CompDivider::tick() {
    float d = in[iPlus] - in[iMinus] - p[pThresh];
    if (d > 0.01f) comp = true; else if (d < -0.01f) comp = false;
    float clkIn = conn[iClock] ? in[iClock] : (comp ? 5.f : 0.f);
    int n = int(std::lround(clampf(p[pN] + in[iNCv] * 6.2f, 1.f, 31.f)));
    if (clock(clkIn)) { ++count; if (count >= n) count = 0; }
    if (count >= n) count = 0;
    out[oComp] = comp ? 5.f : 0.f;
    out[oCompInv] = comp ? 0.f : 5.f;
    out[oDiv] = (count == 0 && clock.high) ? 5.f : 0.f;
    out[oStair] = count / 6.f; // whole-tone steps at 1V/oct
}

// =================================================================== Crossfade processor
ModuleDesc CrossfadeProc::describe() const {
    return { "ap", "Crossfade Proc",
             { A("a", "A"), A("b", "B"), P("fadecv", "Fade CV"), P("scalein", "Scale In") },
             { A("out", "Out"), P("scaled", "Scaled") },
             { F("fade", "A / B", 0.f, 1.f, 0.f), F("fadeAmt", "Fade CV Amount", -1.f, 1.f, 1.f),
               F("scale", "Scale", -2.f, 2.f, 1.f), F("offset", "Offset", -5.f, 5.f, 0.f, "V") } };
}
void CrossfadeProc::tick() {
    float f = clampf(p[pFade] + in[iFadeCv] * 0.2f * p[pFadeAmt], 0.f, 1.f);
    out[oOut] = in[iA] * (1.f - f) + in[iB] * f;
    out[oScaled] = in[iScaleIn] * p[pScale] + p[pOffset];
}

// =================================================================== Stereo mixer
ModuleDesc StereoMixer::describe() const {
    ModuleDesc d { "smix", "Stereo Out", {}, { A("l", "Left"), A("r", "Right") }, {} };
    static const char* ins[] = { "in1", "in2", "in3", "in4" };
    static const char* pcs[] = { "pan1", "pan2", "pan3", "pan4" };
    static const char* lv[]  = { "lvl1", "lvl2", "lvl3", "lvl4" };
    for (int i = 0; i < 4; ++i) d.inputs.push_back(A(ins[i], ("In " + std::to_string(i + 1)).c_str()));
    for (int i = 0; i < 4; ++i) d.inputs.push_back(P(pcs[i], ("Pan CV " + std::to_string(i + 1)).c_str()));
    for (int i = 0; i < 4; ++i) d.params.push_back(F(lv[i], ("Level " + std::to_string(i + 1)).c_str(), 0.f, 1.f, i == 0 ? 0.8f : 0.f));
    for (int i = 0; i < 4; ++i) d.params.push_back(F(pcs[i], ("Pan " + std::to_string(i + 1)).c_str(), -1.f, 1.f, 0.f));
    d.params.push_back(F("master", "Master", 0.f, 1.f, 0.7f));
    return d;
}
void StereoMixer::tick() {
    float l = 0.f, r = 0.f;
    for (int i = 0; i < 4; ++i) {
        float pan = clampf(p[4 + i] + in[4 + i] * 0.2f, -1.f, 1.f);
        float ang = (pan + 1.f) * float(kPi) * 0.25f;
        float s = in[i] * p[i];
        l += s * std::cos(ang); r += s * std::sin(ang);
    }
    out[oL] = l * p[8]; out[oR] = r * p[8];
}

// =================================================================== Matrix mixer
ModuleDesc MatrixMixer::describe() const {
    ModuleDesc d { "matrix", "Matrix 4x4", {}, {}, {} };
    for (int i = 0; i < 4; ++i) d.inputs.push_back(P(("in" + std::to_string(i + 1)).c_str(), ("In " + std::to_string(i + 1)).c_str()));
    for (int o = 0; o < 4; ++o) d.outputs.push_back(P(("out" + std::to_string(o + 1)).c_str(), ("Out " + std::to_string(o + 1)).c_str()));
    for (int i = 0; i < 4; ++i)
        for (int o = 0; o < 4; ++o) {
            std::string id = "m" + std::to_string(i + 1) + std::to_string(o + 1);
            std::string nm = "In " + std::to_string(i + 1) + " > Out " + std::to_string(o + 1);
            d.params.push_back(F(id.c_str(), nm.c_str(), -1.f, 1.f, 0.f));
        }
    return d;
}
void MatrixMixer::tick() {
    for (int o = 0; o < 4; ++o) {
        float s = 0.f;
        for (int i = 0; i < 4; ++i) s += in[i] * p[i * 4 + o];
        out[o] = s;
    }
}

// =================================================================== Quantizer
ModuleDesc Quantizer::describe() const {
    return { "quant", "Scala Quantizer",
             { P("in", "In"), P("trig", "Trig"), P("transpose", "Transpose") },
             { P("out", "Out"), P("changed", "Changed") },
             { I("root", "Root", -12, 12, 0), F("range", "Input Range", 0.f, 2.f, 1.f) } };
}
void Quantizer::tick() {
    float x = in[iIn] * p[pRange];
    if (conn[iTrig]) { if (trig(in[iTrig])) held = x; }
    else held = x;
    double rootC = p[pRoot] * 100.0;
    double c = held * 1200.0 - rootC;
    double q = scale ? scale->quantizeCents(c) : std::round(c / 100.0) * 100.0;
    if (std::fabs(q - last) > 0.5) { if (last > -1e8) pulse.fire(sampleRate); last = q; }
    out[oOut] = float((q + rootC) / 1200.0) + in[iTranspose];
    out[oChanged] = pulse.next();
}

} // namespace wp
