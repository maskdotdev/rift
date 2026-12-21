#pragma once
#include <cmath>
#include <rift/shader_fx/common.hpp>

namespace rift::shader_fx {

// Single-sample effects can share one material across many sprites and pages.
struct Flash {
    Color color{};
    float amount = 1;

    static constexpr FragmentShader program{R"(
    vec4 ink = readPage(uv);
    return vec4(mix(ink.rgb,param[0].rgb,param[0].a),ink.a)*tint;
)"};
    [[nodiscard]] Material material(uint16_t id) const {
        if (!detail::unit(amount)) {
            return {};
        }
        Material m{id};
        m.params[0] = detail::rgba(color);
        m.params[0][3] *= amount;
        return m;
    }
};

struct Duotone {
    Color shadows = rgb(0x171349), highlights = rgb(0x76fff1);
    float amount = 1;

    static constexpr FragmentShader program{R"(
    vec4 ink = readPage(uv);
    float luma = dot(ink.rgb,vec3(0.2126,0.7152,0.0722));
    vec4 dye = mix(param[0],param[1],luma);
    return vec4(mix(ink.rgb,dye.rgb,dye.a),ink.a)*tint;
)"};
    [[nodiscard]] Material material(uint16_t id) const {
        if (!detail::unit(amount)) {
            return {};
        }
        Material m{id};
        m.params[0] = detail::rgba(shadows);
        m.params[1] = detail::rgba(highlights);
        m.params[0][3] *= amount;
        m.params[1][3] *= amount;
        return m;
    }
};

// Allocate transparent padding inside the source tile for the exterior rim.
// Width is in source texels. Zero leaves the sprite unchanged.
struct Outline {
    Rect tile = detail::page;
    Color color = rgb(0xffce61);
    float width = 1;

    static constexpr FragmentShader program{R"(
    vec4 tile = param[0];
    vec2 q = fxClamp(uv,tile,texel);
    vec4 ink = readPage(q);
    if (ink.a >= 1.0 || param[2].x <= 0.0) return ink*tint;
    vec2 d = texel*param[2].x;
    float a = max(readPage(fxClamp(q+vec2(d.x,0.0),tile,texel)).a,
                  readPage(fxClamp(q-vec2(d.x,0.0),tile,texel)).a);
    float b = max(readPage(fxClamp(q+vec2(0.0,d.y),tile,texel)).a,
                  readPage(fxClamp(q-vec2(0.0,d.y),tile,texel)).a);
    float rim = max(a,b)*param[1].a*(1.0-ink.a);
    float alpha = ink.a+rim;
    vec3 rgb = (ink.rgb*ink.a+param[1].rgb*rim)/max(alpha,0.00001);
    return vec4(rgb,alpha)*tint;
)",
                                            detail::sampling};
    [[nodiscard]] Material material(uint16_t id) const {
        if (!detail::region(tile) || !(width >= 0 && width <= 16)) {
            return {};
        }
        Material m{id};
        m.params[0] = detail::bounds(tile);
        m.params[1] = detail::rgba(color);
        m.params[2][0] = width;
        return m;
    }
};

// Progress sweeps a tilted band all the way off both sides of the tile.
struct Shine {
    Rect tile = detail::page;
    Color color = rgb(0xffebac);
    float progress = .5f, width = .13f;

    static constexpr FragmentShader program{R"(
    vec4 tile = param[0];
    vec4 ink = readPage(fxClamp(uv,tile,texel));
    vec2 p = fxLocal(uv,tile);
    float x = p.x*0.74+p.y*0.26;
    float band = 1.0-smoothstep(0.0,param[2].y,abs(x-param[2].x));
    vec3 lit = ink.rgb+param[1].rgb*(band*param[1].a);
    return vec4(min(lit,vec3(1.0)),ink.a)*tint;
)",
                                            detail::sampling};
    [[nodiscard]] Material material(uint16_t id) const {
        if (!detail::region(tile) || !detail::unit(progress) || !(width >= .001f && width <= 1)) {
            return {};
        }
        Material m{id};
        m.params[0] = detail::bounds(tile);
        m.params[1] = detail::rgba(color);
        m.params[2] = {progress * (1 + 2 * width) - width, width, 0, 0};
        return m;
    }
};

// Stable noise in sprite coordinates. Reversing progress recreates the same
// boundary, even when the sprite moves or the frame rate changes.
struct Dissolve {
    Rect tile = detail::page;
    Color edge = rgb(0xff9735);
    float progress = .5f, cells = 14;

    static constexpr FragmentShader program{R"(
    float t = param[2].x;
    if (t >= 1.0) return vec4(0.0);
    vec4 tile = param[0];
    vec4 ink = readPage(fxClamp(uv,tile,texel));
    if (t <= 0.0 || ink.a == 0.0) return ink*tint;
    vec2 p = fxLocal(uv,tile);
    vec2 cell = p*param[2].y;
    float field = fxNoise(cell)*0.44+fxNoise(cell*2.67)*0.22+(1.0-p.y)*0.34;
    float d = field-(t*1.18-0.14);
    float hot = 1.0-smoothstep(0.0,0.12,d);
    vec3 fire = mix(param[1].rgb,vec3(1.0),hot*hot);
    vec3 rgb = mix(ink.rgb,fire,hot*param[1].a);
    return vec4(rgb,ink.a*smoothstep(-0.015,0.015,d))*tint;
)",
                                            detail::sampling};
    [[nodiscard]] Material material(uint16_t id) const {
        if (!detail::region(tile) || !detail::unit(progress) || !(cells >= 1 && cells <= 256)) {
            return {};
        }
        Material m{id};
        m.params[0] = detail::bounds(tile);
        m.params[1] = detail::rgba(edge);
        m.params[2] = {progress, cells, 0, 0};
        return m;
    }
};

// A moving elemental sheen and a narrow emissive edge. All four neighbour
// reads remain in the source rectangle, including on a mirrored sprite.
struct Aura {
    Rect tile = detail::page;
    Color color = rgb(0x53e4ff);
    uint32_t time_ms = 0;
    float strength = 1;

    static constexpr FragmentShader program{R"(
    vec4 tile = param[0];
    vec2 q = fxClamp(uv,tile,texel);
    vec4 ink = readPage(q);
    float power = param[1].a;
    if (power == 0.0) return ink*tint;
    vec2 d = texel*2.0;
    float sides = readPage(fxClamp(q+vec2(d.x,0.0),tile,texel)).a
                + readPage(fxClamp(q-vec2(d.x,0.0),tile,texel)).a
                + readPage(fxClamp(q+vec2(0.0,d.y),tile,texel)).a
                + readPage(fxClamp(q-vec2(0.0,d.y),tile,texel)).a;
    if (ink.a == 0.0 && sides == 0.0) return vec4(0.0);
    vec2 p = fxLocal(uv,tile);
    float t = param[2].x;
    float swirl = fxNoise(p*vec2(8.0,5.0)+param[2].yz);
    float shimmer = 0.5+0.5*cos(p.y*19.0+p.x*6.0+swirl*5.0+t*4.0);
    float rim = max(0.0,ink.a-0.25*sides);
    float edge = min(1.0,sides*0.61)*(1.0-ink.a)*power;
    float luma = dot(ink.rgb,vec3(0.21,0.72,0.07));
    vec3 dye = param[1].rgb;
    vec3 body = ink.rgb*0.58+dye*(0.09+0.45*luma+0.34*shimmer*shimmer+rim*1.3);
    body += vec3(0.6,0.87,1.0)*(shimmer*shimmer*luma*0.45);
    vec3 lit = mix(ink.rgb,min(vec3(1.0),body),power);
    float alpha = ink.a+edge;
    return vec4((lit*ink.a+dye*edge)/max(alpha,0.00001),alpha)*tint;
)",
                                            detail::sampling};
    [[nodiscard]] Material material(uint16_t id) const {
        if (!detail::region(tile) || !detail::unit(strength)) {
            return {};
        }
        Material m{id};
        m.params[0] = detail::bounds(tile);
        m.params[1] = detail::rgba(color);
        m.params[1][3] *= strength;
        const float phase = detail::phase(time_ms);
        m.params[2] = {phase, std::sin(phase * 2) * 1.8f, std::cos(phase * 3) * 1.8f, 0};
        return m;
    }
};
} // namespace rift::shader_fx
