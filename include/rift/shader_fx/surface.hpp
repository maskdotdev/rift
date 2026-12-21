#pragma once
#include <algorithm>
#include <cmath>
#include <rift/lighting.hpp>
#include <rift/shader_fx/common.hpp>

namespace rift::shader_fx {

// Points and radii are in logical display units. The same material lights
// adjacent quads in a continuous coordinate system, even on different pages.
struct Lighting {
    Color ambient = rgb(0x6f80ad);
    std::array<lighting::Light, 3> lights{};

    static constexpr FragmentShader program{R"(
    vec4 ink = readPage(uv);
    if (ink.a == 0.0) return vec4(0.0);
    vec3 light = param[0].rgb;
    light += fxLight(pos,param[1],param[2]);
    light += fxLight(pos,param[3],param[4]);
    light += fxLight(pos,param[5],param[6]);
    return vec4(min(ink.rgb*light,vec3(1.0)),ink.a)*tint;
)",
                                            R"(
vec3 fxLight(vec2 p, vec4 source, vec4 color) {
    vec2 d = (p-source.xy)*source.z;
    float a = max(0.0,1.0-dot(d,d));
    return color.rgb*(color.a*a*a);
}
)"};
    [[nodiscard]] Material material(uint16_t id) const {
        Material m{id};
        auto& base = m.params[0];
        base = detail::rgba(ambient);
        for (size_t i = 0; i < 3; ++i) {
            base[i] = 1.f + (base[i] - 1.f) * base[3];
        }
        for (size_t i = 0; i < lights.size(); ++i) {
            const auto& light = lights[i];
            if (!valid(light.at) || !(light.radius >= 0 && light.radius <= coordinate_limit)) {
                return {};
            }
            if (light.radius > 0 && light.color.a) {
                m.params[1 + i * 2] = {light.at.x, light.at.y, 1.f / std::max(.001f, light.radius), 0};
                m.params[2 + i * 2] = detail::rgba(light.color);
            }
        }
        return m;
    }
};

struct Ripple {
    static constexpr uint32_t duration_ms = 1800;
    Point center{};
    float radius = 160;
    uint32_t age_ms = duration_ms;
};

// Reuse the same clock and ripple for a lake and its mirrored sprites.
// Only pass a cover rectangle that a later opaque draw completely hides.
struct Water {
    Rect tile = detail::page;
    uint32_t time_ms = 0;
    float strength = 1;
    Color glint = rgb(0xc2f4ff, 135);
    Ripple ripple{};
    Rect cover{};

    static constexpr FragmentShader program{R"(
    vec4 cover = param[4];
    if (pos.x > cover.x && pos.y > cover.y && pos.x < cover.z && pos.y < cover.w)
        return vec4(0.0);
    vec4 tile = param[0];
    float t = param[1].x;
    float amount = param[1].y;
    if (amount == 0.0) return readPage(fxClamp(uv,tile,texel))*tint;
    vec2 q = floor(pos*vec2(0.55,0.85));
    float a = fxNoise(q*vec2(0.044,0.42)+param[5].xy);
    float b = fxNoise(q*vec2(0.080,0.96)+param[5].zw);
    float crest = sin(q.x*0.037+q.y*0.96+5.0*t+a*6.0);
    vec2 shift = vec2((a-0.5)*9.0+(b-0.5)*4.0+crest,(b-0.5)*3.0+0.55*crest);
    float streak = smoothstep(0.65,0.87,a*0.56+b*0.32+crest*0.12);
    vec4 wave = param[3];
    if (wave.w > 0.0) {
        vec2 delta = (pos-wave.xy)*vec2(1.0,2.3);
        float radius = length(delta);
        float distanceToRing = radius-wave.z;
        if (abs(distanceToRing) < 40.0) {
            float spread = (1.0-smoothstep(0.0,40.0,abs(distanceToRing)))*wave.w;
            shift += delta/max(radius,1.0)*sin(distanceToRing*0.31)*(spread*13.0);
            streak += smoothstep(0.49,1.0,cos(distanceToRing*0.31))*spread;
        }
    }
    vec4 ink = readPage(fxClamp(uv+texel*shift*amount,tile,texel));
    vec3 light = param[2].rgb*(param[2].a*streak*amount);
    return vec4(min(ink.rgb+light,vec3(1.0)),ink.a)*tint;
)",
                                            detail::sampling};
    [[nodiscard]] Material material(uint16_t id) const {
        if (!detail::region(tile) || !detail::unit(strength) || !valid(cover) ||
            !valid(ripple.center) || !(ripple.radius > 0 && ripple.radius <= coordinate_limit)) {
            return {};
        }
        Material m{id};
        m.params[0] = detail::bounds(tile);
        // Pack the two current offsets once per material, outside the pixel loop.
        const float phase = detail::phase(time_ms);
        m.params[1] = {phase, strength, 0, 0};
        m.params[5] = {std::sin(phase) * 2.4f, std::cos(phase) * 2.4f, std::cos(phase * 2) * 1.7f,
                       std::sin(phase * 2) * 1.7f};
        m.params[2] = detail::rgba(glint);
        if (ripple.age_ms < Ripple::duration_ms) {
            const float t = float(ripple.age_ms) / float(Ripple::duration_ms);
            m.params[3] = {ripple.center.x, ripple.center.y, ripple.radius * t, 1 - t};
        }
        if (!cover.empty()) {
            m.params[4] = {cover.x, cover.y, cover.right(), cover.bottom()};
        }
        return m;
    }
};
} // namespace rift::shader_fx
