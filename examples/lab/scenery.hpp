#pragma once
#include "paint.hpp"
#include <algorithm>
#include <cmath>

namespace project::paint {
// The same index always describes the same object, independent of load,
// orientation, or how many intermediate frames the host displayed.
inline uint32_t scatter(uint32_t i) {
    i ^= i >> 16;
    i *= 0x7feb352du;
    i ^= i >> 15;
    i *= 0x846ca68bu;
    return i ^ (i >> 16);
}
inline float unit(uint32_t seed, unsigned shift = 0) {
    return float((seed >> shift) & 255) / 255;
}
inline float fraction(float f) {
    return f - std::floor(f);
}
inline Color fade(Color c, float alpha) {
    c.a = uint8_t(float(c.a) * std::clamp(alpha, 0.f, 1.f));
    return c;
}
inline Color tint(Color a, Color b, float t) {
    const auto lerp = [t](int x, int y) { return uint8_t(float(x) + float(y - x) * t); };
    return {lerp(a.r, b.r), lerp(a.g, b.g), lerp(a.b, b.b), lerp(a.a, b.a)};
}
inline Point at(Rect r, float u, float v) {
    return {r.x + u * r.w, r.y + v * r.h};
}
inline Point polar(Point p, float angle, float length) {
    return {p.x + std::cos(angle) * length, p.y + std::sin(angle) * length};
}
inline void spark(Ui& ui, Point p, float r, Color c) {
    ui.line({p.x - r, p.y}, {p.x + r, p.y}, r * .22f, c);
    ui.line({p.x, p.y - r}, {p.x, p.y + r}, r * .22f, c);
    dot(ui, p, r * .6f, paper);
}
} // namespace project::paint
