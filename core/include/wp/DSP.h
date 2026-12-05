// Small DSP helpers shared by modules.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace wp {

constexpr double kPi = 3.14159265358979323846;
constexpr float  kC4 = 261.6255653f;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float pitchToHz(float v) { return kC4 * std::exp2(v); }

// Knob 0..1 -> time in seconds, 0.5 ms .. 20 s, exponential.
inline float knobToTime(float k) { return 0.0005f * std::pow(40000.f, clampf(k, 0.f, 1.f)); }

// Schmitt-trigger edge detector for gate/trigger inputs.
struct EdgeDetector {
    bool high = false;
    // returns true on rising edge
    bool operator()(float v) {
        if (!high && v > 1.5f) { high = true; return true; }
        if (high && v < 0.5f) high = false;
        return false;
    }
    void reset() { high = false; }
};

// Fixed-length pulse generator (e.g. trigger outputs).
struct Pulse {
    int remaining = 0;
    void fire(double sr, double seconds = 0.002) { remaining = std::max(1, int(sr * seconds)); }
    float next() { if (remaining > 0) { --remaining; return 5.f; } return 0.f; }
    void reset() { remaining = 0; }
};

// Polynomial band-limited step residual.
inline double polyBlep(double t, double dt) {
    if (dt <= 0.0) return 0.0;
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}

struct Rng {
    uint32_t s = 0x9E3779B9u;
    uint32_t nextU() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float bipolar() { return float(int32_t(nextU())) * (1.0f / 2147483648.0f); } // -1..1
};

// Linear-rate slew (Serge-style slope): moves toward target at given V/s.
inline float slewToward(float cur, float target, float upPerSample, float downPerSample) {
    if (target > cur) return std::min(target, cur + upPerSample);
    return std::max(target, cur - downPerSample);
}

inline float onePoleCoef(double hz, double sr) {
    return float(1.0 - std::exp(-2.0 * kPi * hz / sr));
}

inline float softClip(float x) { return std::tanh(x); }

} // namespace wp
