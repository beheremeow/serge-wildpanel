#include "wp/Scala.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace wp {

Scale::Scale() {
    std::strncpy(name, "12-TET", sizeof(name) - 1);
    count = 12;
    for (int i = 0; i < 12; ++i) cents[i] = 100.0 * (i + 1);
}

double Scale::stepToCents(int step) const {
    if (count <= 0) return step * 100.0;
    const double per = period();
    int oct = step >= 0 ? step / count : -((-step + count - 1) / count);
    int deg = step - oct * count; // 0..count-1
    double c = deg == 0 ? 0.0 : cents[deg - 1];
    return oct * per + c;
}

double Scale::quantizeCents(double c) const {
    const double per = period();
    if (count <= 0 || !(per > 0.0)) return c;
    double oct = std::floor(c / per);
    double r = c - oct * per;
    double best = 0.0, bestDist = std::fabs(r);
    for (int i = 0; i < count; ++i) {
        double d = std::fabs(r - cents[i]);
        if (d < bestDist) { bestDist = d; best = cents[i]; }
    }
    return oct * per + best;
}

namespace {
std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

bool parsePitch(const std::string& lineIn, double& centsOut) {
    std::string line = trim(lineIn);
    // first whitespace-delimited token is the pitch; the rest is a comment
    size_t sp = line.find_first_of(" \t");
    std::string tok = sp == std::string::npos ? line : line.substr(0, sp);
    if (tok.empty()) return false;
    if (tok.find('.') != std::string::npos) {
        char* end = nullptr;
        centsOut = std::strtod(tok.c_str(), &end);
        return end != tok.c_str();
    }
    size_t slash = tok.find('/');
    char* end = nullptr;
    double num = std::strtod(tok.c_str(), &end);
    if (end == tok.c_str()) return false;
    double den = 1.0;
    if (slash != std::string::npos) {
        const char* d = tok.c_str() + slash + 1;
        den = std::strtod(d, &end);
        if (end == d) return false;
    }
    if (!(num > 0.0) || !(den > 0.0)) return false;
    centsOut = 1200.0 * std::log2(num / den);
    return true;
}
} // namespace

bool parseScala(const std::string& text, Scale& out, std::string& error) {
    std::istringstream ss(text);
    std::string line;
    int stage = 0; // 0 = description, 1 = count, 2 = pitches
    int expected = 0, got = 0;
    Scale s;
    s.count = 0;
    while (std::getline(ss, line)) {
        if (!line.empty() && line[0] == '!') continue;
        if (stage == 0) {
            std::string d = trim(line);
            std::strncpy(s.name, d.empty() ? "Scala scale" : d.c_str(), sizeof(s.name) - 1);
            s.name[sizeof(s.name) - 1] = 0;
            stage = 1;
        } else if (stage == 1) {
            std::string t = trim(line);
            if (t.empty()) continue;
            expected = std::atoi(t.c_str());
            if (expected < 0 || expected > Scale::kMaxDegrees) {
                error = "Unsupported number of notes: " + t;
                return false;
            }
            stage = 2;
            if (expected == 0) break;
        } else {
            std::string t = trim(line);
            if (t.empty()) continue;
            double c;
            if (!parsePitch(t, c)) { error = "Could not parse pitch line: " + t; return false; }
            s.cents[got++] = c;
            if (got == expected) break;
        }
    }
    if (stage < 2) { error = "File ended before the note count"; return false; }
    if (got != expected) { error = "Expected " + std::to_string(expected) + " notes, found " + std::to_string(got); return false; }
    if (expected == 0) { // degenerate: a scale with only the 1/1; treat as octave
        s.cents[0] = 1200.0;
        expected = 1;
    }
    s.count = expected;
    if (!(s.period() > 0.0)) { error = "Scale period must be above 1/1"; return false; }
    out = s;
    return true;
}

} // namespace wp
