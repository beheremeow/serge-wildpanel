// Scala (.scl) tuning file support.
#pragma once

#include <string>

namespace wp {

struct Scale {
    static constexpr int kMaxDegrees = 256;
    char   name[128] = "12-TET";
    int    count = 12;                 // number of degrees, last one is the period
    double cents[kMaxDegrees] = {};    // cents[i] for degree i+1; cents[count-1] = period

    Scale();                           // 12-TET
    double period() const { return cents[count - 1]; }
    // Cents of a (possibly negative) scale step relative to degree 0.
    double stepToCents(int step) const;
    // Nearest scale pitch (in cents) to the given cents value.
    double quantizeCents(double c) const;
};

// Parses .scl text. Returns false and fills `error` on failure.
bool parseScala(const std::string& text, Scale& out, std::string& error);

} // namespace wp
