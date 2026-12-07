#pragma once
#include "SurfaceAppearance.hpp"
#include <algorithm>
namespace appearance {
using Options = surface_appearance::Settings;
inline Options options{};
inline float Round(float radius) {
    return radius * options.rounding / 10.f;
}
inline float Font(float value) {
    return value * std::clamp(options.fontScale, .75f, 1.f);
}
} // namespace appearance
