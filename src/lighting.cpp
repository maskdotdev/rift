#include <algorithm>
#include <rift/lighting.hpp>

namespace rift::lighting {
namespace {
constexpr bool radius_ok(float r) {
    return r >= .001f && r <= coordinate_limit * .5f;
}
float weight(Point a, Point b, float inv) {
    const float x = a.x - b.x, y = a.y - b.y;
    const float k = std::max(0.f, 1.f - (x * x + y * y) * inv);
    return k * k;
}
Color blend(Color a, Color b, float t) {
    const auto mix = [t](uint8_t lo, uint8_t hi) {
        return uint8_t(float(lo) + (float(hi) - float(lo)) * t + .5f);
    };
    return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), mix(a.a, b.a)};
}
Color tint(Color a, Color b) {
    const auto mul = [](uint8_t x, uint8_t y) { return uint8_t((x * y + 127) / 255); };
    return {mul(a.r, b.r), mul(a.g, b.g), mul(a.b, b.b), mul(a.a, b.a)};
}
} // namespace

Rig::Rig(Sky sky) : sky_(sky) {
    valid_ = rift::valid(sky.focus) && radius_ok(sky.radius);
    if (valid_) {
        inverse_square_ = 1.f / (sky.radius * sky.radius);
    }
}
bool Rig::add(Light light) {
    if (!valid_ || !rift::valid(light.at) || !radius_ok(light.radius) || count_ == light_limit) {
        valid_ = false;
        return false;
    }
    lights_[count_++] = {light, 1.f / (light.radius * light.radius)};
    return true;
}

Shade Rig::sample(Point at, Color base, bool scenery) const {
    if (!valid_ || !rift::valid(at)) {
        return {base, base};
    }
    Shade result;
    if (scenery && inverse_square_ > 0) {
        const float focus = weight(at, sky_.focus, inverse_square_);
        result = {blend(sky_.far.top, sky_.near.top, focus),
                  blend(sky_.far.bottom, sky_.near.bottom, focus)};
    }
    for (size_t i = 0; i < count_; ++i) {
        const auto& s = lights_[i];
        const auto c = s.light.color;
        const float k = weight(at, s.light.at, s.inverse_square) * (float(c.a) / 255.f);
        if (k > 0) {
            const auto lit = [&](Color a, float t) { return blend(a, {c.r, c.g, c.b, a.a}, t); };
            result.top = lit(result.top, k);
            result.bottom = lit(result.bottom, k * .72f);
        }
    }
    if (base != Color{}) {
        result.top = tint(base, result.top);
        result.bottom = tint(base, result.bottom);
    }
    return result;
}
void Rig::pools(Ui& ui, Image falloff) const {
    if (!ui.validate_image(falloff)) {
        return;
    }
    if (!valid_) {
        return ui.reject(Error::geometry);
    }
    for (size_t i = 0; i < count_; ++i) {
        const auto& l = lights_[i].light;
        auto ink = l.color;
        ink.a = uint8_t(unsigned(ink.a) * 3 / 5);
        ui.image(centered(l.at, l.radius * 2, l.radius * 1.32f), falloff, ink);
    }
}
void Rig::image(Ui& ui, Rect box, Image source, Point feet, Color base, bool scenery) const {
    if (!valid_ || !rift::valid(feet)) {
        return ui.reject(Error::geometry);
    }
    const auto s = sample(feet, base, scenery);
    ui.image(box, source, s.top, s.bottom);
}
void contact(Ui& ui, Image falloff, Point feet, float width, float depth, Color ink) {
    if (!valid(feet) ||
        !(width >= 0 && width <= coordinate_limit && depth >= 0 && depth <= coordinate_limit)) {
        return ui.reject(Error::geometry);
    }
    ui.image(centered(feet, width, depth), falloff, ink);
}
void cast(Ui& ui, Rect box, Image source, Point offset, Color ink) {
    if (!valid(box) || !valid(offset)) {
        return ui.reject(Error::geometry);
    }
    const auto y = box.bottom();
    auto edge = ink;
    edge.a = uint8_t(unsigned(ink.a) * 2 / 5);
    ui.image_quad({{{box.x + offset.x, y + offset.y},
                    {box.right() + offset.x, y + offset.y},
                    {box.right(), y},
                    {box.x, y}}},
                  source, edge, ink);
}
} // namespace rift::lighting
