// Wildpanel module set. Each module recreates the function of a classic
// Serge-format module; names and art are original.
#pragma once

#include "wp/DSP.h"
#include "wp/Module.h"

#include <array>

namespace wp {

// ---------------------------------------------------------------- MIDI
struct MidiEvent {
    enum Type : uint8_t { NoteOn, NoteOff, CC, PitchBend, ChannelPressure, AllNotesOff };
    int   offset = 0;   // sample offset in block
    Type  type = NoteOn;
    int   a = 0;        // note / cc number
    float v = 0.f;      // velocity 0..1, cc 0..1, bend -1..1, pressure 0..1
};

class MidiModule : public Module {
public:
    enum Out { oPitch, oGate, oTrig, oVel, oMod, oPress, oBend, kNumOut };
    enum Par { pGlide, pBendRange, pTune, pUseScale, pRetrig };
    ModuleDesc describe() const override;
    void reset() override;
    void tick() override;
    void handle(const MidiEvent& e);
private:
    void startNote(int note, float vel, bool legato);
    float noteToVolts(int note) const;
    std::array<int, 16> stack{}; int stackSize = 0;
    float target = 0.f, pitch = 0.f, vel = 0.f, mod = 0.f, press = 0.f, bend = 0.f;
    bool gate = false; Pulse trig; bool first = true;
};

// ---------------------------------------------------------------- Host audio in
class HostInModule : public Module {
public:
    enum Out { oL, oR };
    ModuleDesc describe() const override;
    void tick() override { out[oL] = l * 5.f; out[oR] = r * 5.f; }
    float l = 0.f, r = 0.f;
};

// ---------------------------------------------------------------- Timbral oscillator (NTO)
class TimbralOsc : public Module {
public:
    enum In { iPitch1, iPitch2, iCv, iLinFm, iLinFmCv, iExpFm, iSync, iTimbre, iSym };
    enum Out { oSine, oTri, oSaw, oSquare };
    enum Par { pCoarse, pFine, pPorta, pCvAmt, pLinFm, pExpFm, pTimbre, pSym };
    ModuleDesc describe() const override;
    void reset() override { phase = 0.0; porta = 0.f; sync.reset(); }
    void tick() override;
private:
    double phase = 0.0; float porta = 0.f; EdgeDetector sync;
};

// ---------------------------------------------------------------- 3-channel mixer
class Mixer3 : public Module {
public:
    enum In { i1, i2, i3 };
    enum Out { oOut, oInv };
    ModuleDesc describe() const override;
    void tick() override;
};

// ---------------------------------------------------------------- Wave multipliers (3 sections)
class WaveMultiplier : public Module {
public:
    enum In { iA, iACv, iB1, iB2, iBCv, iC1, iC2, iCCv };
    enum Out { oA, oB, oC, oCSq };
    enum Par { pAGain, pAHi, pBFold, pCTimbre };
    ModuleDesc describe() const override;
    void tick() override;
};

// ---------------------------------------------------------------- Smooth & stepped generator
class SmoothStepped : public Module {
public:
    enum In { iSmIn, iSmCv, iHold, iStIn, iSample, iStCv };
    enum Out { oSmooth, oStepped, oCoupler, oCouplerInv, oCycle };
    enum Par { pSmSlew, pStSlew, pCycle };
    ModuleDesc describe() const override;
    void reset() override { sm = st = held = 0.f; cyc = true; coupler = false; samp.reset(); hold.reset(); }
    void tick() override;
private:
    float sm = 0.f, st = 0.f, held = 0.f; bool cyc = true, coupler = false;
    EdgeDetector samp, hold;
};

// ---------------------------------------------------------------- Noise source
class NoiseSource : public Module {
public:
    enum In { iClock, iColorCv };
    enum Out { oWhite, oPink, oColored, oRandom, oRandSmooth };
    enum Par { pColor, pRate, pSmooth };
    ModuleDesc describe() const override;
    void reset() override;
    void tick() override;
private:
    Rng rng; float b0=0,b1=0,b2=0,b3=0,b4=0,b5=0,b6=0; float lp=0, hpPrev=0, hp=0;
    float held = 0.f, smooth = 0.f; double clk = 0.0; EdgeDetector clock;
};

// ---------------------------------------------------------------- Dual universal slope generator
class DualSlope : public Module {
public:
    // per channel: trig, in, 1V/oct, var cv  (channel B offset by 4)
    enum In { iTrigA, iInA, iExpA, iVarA, iTrigB, iInB, iExpB, iVarB };
    enum Out { oOutA, oEndA, oOutB, oEndB, oOr };
    // per channel: rise, fall, varAmt, varDest, cycle (channel B offset by 5)
    enum Par { pRiseA, pFallA, pAmtA, pDestA, pCycleA, pRiseB, pFallB, pAmtB, pDestB, pCycleB };
    ModuleDesc describe() const override;
    void reset() override { for (auto& c : ch) c = Chan{}; }
    void tick() override;
    struct Chan { float out = 0.f; bool rising = false; bool wasSettled = true; EdgeDetector trig; Pulse end; };
private:
    void tickChan(int c);
    Chan ch[2];
};

// ---------------------------------------------------------------- Variable-slope filter (VCFS)
class SlopeFilter : public Module {
public:
    enum In { iIn1, iIn2, iMixCv, iFreq1, iFreq2, iSlopeCv };
    enum Out { oLp, oBp, oHp };
    enum Par { pFreq, pMix, pSlope, pFreq2Amt };
    ModuleDesc describe() const override;
    void reset() override { z = s1 = s2 = 0.f; }
    void tick() override;
private:
    float z = 0.f, s1 = 0.f, s2 = 0.f;
};

// ---------------------------------------------------------------- Variable-Q filter (VCFQ)
class QFilter : public Module {
public:
    enum In { iAgc, iDrive, iPing, iFreq1, iFreq2, iQCv };
    enum Out { oLp, oBp, oHp, oNotch };
    enum Par { pFreq, pQ, pDrive, pFreq2Amt, pQCvAmt };
    ModuleDesc describe() const override;
    void reset() override { s1 = s2 = 0.f; ping.reset(); }
    void tick() override;
private:
    float s1 = 0.f, s2 = 0.f; EdgeDetector ping;
};

// ---------------------------------------------------------------- Comparator / divide-by-N (NCOM)
class CompDivider : public Module {
public:
    enum In { iPlus, iMinus, iClock, iNCv };
    enum Out { oComp, oCompInv, oDiv, oStair };
    enum Par { pThresh, pN };
    ModuleDesc describe() const override;
    void reset() override { comp = false; count = 0; clock.reset(); }
    void tick() override;
private:
    bool comp = false; int count = 0; EdgeDetector clock;
};

// ---------------------------------------------------------------- Crossfade / active processor
class CrossfadeProc : public Module {
public:
    enum In { iA, iB, iFadeCv, iScaleIn };
    enum Out { oOut, oScaled };
    enum Par { pFade, pFadeAmt, pScale, pOffset };
    ModuleDesc describe() const override;
    void tick() override;
};

// ---------------------------------------------------------------- Stereo output mixer
class StereoMixer : public Module {
public:
    // in1..in4 then pan cv 1..4
    enum Out { oL, oR };
    // level1..4, pan1..4, master
    ModuleDesc describe() const override;
    void tick() override;
};

// ---------------------------------------------------------------- 4x4 matrix mixer
class MatrixMixer : public Module {
public:
    ModuleDesc describe() const override;
    void tick() override;
};

// ---------------------------------------------------------------- Scala quantizer
class Quantizer : public Module {
public:
    enum In { iIn, iTrig, iTranspose };
    enum Out { oOut, oChanged };
    enum Par { pRoot, pRange };
    ModuleDesc describe() const override;
    void reset() override { held = 0.f; last = -1e9; trig.reset(); pulse.reset(); }
    void tick() override;
private:
    float held = 0.f; double last = -1e9; EdgeDetector trig; Pulse pulse;
};

} // namespace wp
