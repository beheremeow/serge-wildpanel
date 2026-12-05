// Wildpanel — module base class and descriptors.
// Signal convention (Serge-like): audio and bipolar CV are about +/-5 V,
// gates/triggers are 0/5 V (threshold ~1.5 V), pitch is 1 V/oct with 0 V = C4.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace wp {

enum class ParamType { Float, Bool, Int, Choice };

struct ParamDesc {
    std::string id;     // local id, e.g. "coarse" (global id is "<module>.<id>")
    std::string name;   // display name
    float min = 0.f, max = 1.f, def = 0.f;
    ParamType type = ParamType::Float;
    std::vector<std::string> choices; // for Choice
    std::string unit;
};

struct PortDesc {
    std::string id;     // local id, e.g. "saw"
    std::string name;   // display label
    bool audio = false; // hint for UI cable colour
};

struct ModuleDesc {
    std::string id;     // e.g. "nto"
    std::string name;   // display name
    std::vector<PortDesc> inputs;
    std::vector<PortDesc> outputs;
    std::vector<ParamDesc> params;
};

struct Scale;

// Per-sample processing module. The engine binds the pointers before use.
class Module {
public:
    virtual ~Module() = default;
    virtual ModuleDesc describe() const = 0;
    virtual void prepare(double sr) { sampleRate = sr; reset(); }
    virtual void reset() {}
    virtual void tick() = 0;

    // Bound by the engine.
    const float*   in   = nullptr;  // this module's inputs (summed patch cables)
    float*         out  = nullptr;  // this module's outputs
    const float*   p    = nullptr;  // this module's smoothed parameter values
    const uint8_t* conn = nullptr;  // 1 if the input has at least one cable
    const Scale*   scale = nullptr; // shared tuning (Scala)
    double sampleRate = 48000.0;
};

} // namespace wp
