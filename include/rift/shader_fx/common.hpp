#pragma once
#include <rift/ui.hpp>

namespace rift::shader_fx::detail {
using Row = std::array<float, 4>;
inline constexpr Rect page{0, 0, 1, 1};

inline bool unit(float x) {
    return x >= 0 && x <= 1;
}
inline bool region(Rect r) {
    return r.x >= 0 && r.y >= 0 && r.right() > r.x && r.bottom() > r.y && r.right() <= 1 &&
           r.bottom() <= 1;
}
inline Row bounds(Rect r) {
    return {r.x, r.y, r.w, r.h};
}
inline Row rgba(Color c) {
    return {c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f};
}
// Reduce on the CPU while the clock is still integral. All harmonics in the
// looping shaders complete a whole number of turns in this interval.
inline float phase(uint32_t ms) {
    return float(ms % 12000) * (6.28318530718f / 12000.f);
}

// Sampling at the last texel center keeps linear filtering inside the tile.
// Degenerate one-texel axes collapse to their center.
inline constexpr std::string_view sampling = R"(
vec2 fxClamp(vec2 q, vec4 tile, vec2 pixel) {
    vec2 pad = min(pixel, tile.zw)*0.5;
    vec2 lo = tile.xy+pad;
    return clamp(q,lo,max(lo,tile.xy+tile.zw-pad));
}
vec2 fxLocal(vec2 q, vec4 tile) {
    return clamp((q-tile.xy)/max(tile.zw,vec2(0.0000001)),vec2(0.0),vec2(1.0));
}
float fxHash(vec2 cell) {
    vec3 a = fract(cell.xyx * vec3(0.1031,0.1030,0.0973));
    a += dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float fxNoise(vec2 p) {
    vec2 cell = floor(p);
    vec2 f = fract(p);
    f = f*f*(3.0-2.0*f);
    float a = mix(fxHash(cell),fxHash(cell+vec2(1.0,0.0)),f.x);
    float b = mix(fxHash(cell+vec2(0.0,1.0)),fxHash(cell+vec2(1.0,1.0)),f.x);
    return mix(a,b,f.y);
}
)";
} // namespace rift::shader_fx::detail
