#pragma once
#include <cmath>
#include <istream>
#include <ostream>

namespace surface_appearance {
struct Settings {
    float opacity = .99f, glow = .5f, rounding = 10.f;
    int background = 0, border = 0;
    float fontScale = 1.f;
    float backgroundTransparency = .65f, backgroundR = .24f, backgroundG = .24f, backgroundB = .26f;
};
inline bool Valid(const Settings& s) {
    const auto unit = [](float v) { return std::isfinite(v) && v >= 0.f && v <= 1.f; };
    return std::isfinite(s.fontScale) && s.fontScale >= .75f && s.fontScale <= 1.f && unit(s.backgroundTransparency) && unit(s.backgroundR) && unit(s.backgroundG) && unit(s.backgroundB) &&
           std::isfinite(s.opacity) && s.opacity >= .35f && s.opacity <= 1.f && std::isfinite(s.glow) && s.glow >= 0 &&
           s.glow <= 1 && std::isfinite(s.rounding) && s.rounding >= 0 && s.rounding <= 20 && s.background >= 0 &&
           s.background <= 7 && s.border >= 0 && s.border <= 2;
}
inline void Write(std::ostream& out, const Settings& s) {
    out << s.opacity << ' ' << s.glow << ' ' << s.rounding << ' ' << s.background << ' ' << s.border << ' ' << s.backgroundTransparency
        << ' ' << s.backgroundR << ' ' << s.backgroundG << ' ' << s.backgroundB << ' ' << s.fontScale;
}
inline bool Read(std::istream& in, Settings& result) {
    Settings s;
    if (!(in >> s.opacity >> s.glow >> s.rounding >> s.background >> s.border))
        return false;
    // Legacy records end after the original five values.
    if (!in.eof())
        in >> std::ws;
    if (!in.eof()) {
        if (!(in >> s.backgroundTransparency >> s.backgroundR >> s.backgroundG >> s.backgroundB))
            return false;
        if (!in.eof())
            in >> std::ws;
        if (!in.eof()) {
            if (!(in >> s.fontScale)) return false;
            if (!in.eof()) in >> std::ws;
            if (!in.eof()) return false;
        }
    }
    if (!Valid(s))
        return false;
    result = s;
    return true;
}
} // namespace surface_appearance
