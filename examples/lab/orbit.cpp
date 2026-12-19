#include "scenery.hpp"
#include <algorithm>
#include <cmath>

namespace project::paint {
namespace {
struct Disc {
    Point center;
    float radius;
    float cosine, sine;
    Point project(float x, float y) const {
        return {center.x + radius * (cosine * x + sine * y),
                center.y + radius * (cosine * y - sine * x)};
    }
};

const auto ring144 = [] {
    std::array<Point, 145> out{};
    for (size_t i = 0; i <= 144; ++i) {
        const float a = float(i) * tau / 144.f;
        out[i] = {std::cos(a), .332f * std::sin(a)};
    }
    return out;
}();

void sky(Ui& ui, Disc d, float time) {
    const float r = d.radius;
    light(ui, d.center, r * 2.95f, rgb(0x0c2e4a, 135));
    light(ui, d.project(-.47f, .03f), r * 1.25f, rgb(0x12647a, 88));
    light(ui, d.project(.35f, .08f), r * 1.05f, rgb(0x9a423f, 74));
    for (uint32_t i = 0; i < 260; ++i) {
        const auto seed = scatter(i + 327u);
        const Point at{d.center.x + (unit(seed, 0) - .5f) * r * 2.28f,
                       d.center.y + (unit(seed, 8) - .5f) * r * 1.40f};
        const float flare = unit(seed, 16);
        const auto c = rgb(0xcbdcea, uint8_t(30 + flare * 130));
        dot(ui, at, 1 + flare * 1.6f, c);
        if (flare > .957f) {
            const float arm = 2 + 2 * std::abs(fast_sin(time * 3 + float(i)));
            ui.line({at.x - arm, at.y}, {at.x + arm, at.y}, .7f, c);
            ui.line({at.x, at.y - arm}, {at.x, at.y + arm}, .7f, c);
        }
    }
    std::array<Point, 145> unit_ring;
    const float rc = r * d.cosine, rs = r * d.sine;
    for (size_t i = 0; i <= 144; ++i) {
        const Point p = ring144[i];
        unit_ring[i] = {rc * p.x + rs * p.y, rc * p.y - rs * p.x};
    }
    for (float orbit : {.46f, .69f, .9f, 1.04f}) {
        Point prev{d.center.x + orbit * unit_ring[0].x, d.center.y + orbit * unit_ring[0].y};
        for (int i = 1; i <= 144; ++i) {
            const Point next{d.center.x + orbit * unit_ring[size_t(i)].x,
                             d.center.y + orbit * unit_ring[size_t(i)].y};
            ui.line(prev, next, 1.2f, rgb(0x9adbe4, i < 72 ? 62 : 30));
            prev = next;
        }
    }
    // The single opaque body is sorted with the cloud. The lit limb and
    // atmosphere remain behind it and are hidden by near-side particles.
    const float body = .478f * r;
    light(ui, d.center, r * 1.06f, rgb(0xf48d4b, 100));
    light(ui, d.project(-.08f, -.21f), r * .62f, rgb(0xff9143, 168));
    ui.image(centered(d.center, body + 4, body + 4), eclipse, rgb(0xe7945a));
    ui.image(centered(d.project(-.003f, -.005f), body + 2, body + 2), eclipse, rgb(0xffedba));
    const auto sun = d.project(-.128f, -.19f);
    light(ui, sun, r * .42f, rgb(0xff905b, 178));
    light(ui, sun, r * .16f, rgb(0xffe493));
    ui.line({sun.x - r * .16f, sun.y}, {sun.x + r * .16f, sun.y}, 1.1f, rgb(0xffd795, 128));
    dot(ui, sun, 6, paper);
}
} // namespace

// Cache initial positions once. The size of this catalogue is included in
// sizeof(App). A preset uses a prefix, so existing particles stay in place.
Orbit::Orbit() {
    for (uint32_t i = 1; i <= cloud_.size(); ++i) {
        const auto seed = scatter(i);
        const auto jitter = scatter(i + 9199);
        const float band = unit(seed, 8);
        const float spread = unit(seed, 16);
        const float radius = .32f + .634f * band + .06f * (spread - .5f);
        const float angle = float(scatter(i + 11377) & 65535u) * (tau / 65536);
        const float wave = 3 * angle + band * 15;
        const float thickness = (.45f + spread) * (.055f + band * .092f);
        const float size = unit(jitter, 0);
        const auto hue = band < .25f   ? 0xff9b54u
                         : band < .43f ? 0xffcf79u
                         : band < .67f ? 0x7dfae8u
                         : band < .83f ? 0x4ad8ecu
                                       : 0x6c91ffu;
        cloud_[i - 1] = {radius * std::cos(angle),
                         radius * std::sin(angle),
                         .047f * std::sin(wave),
                         .047f * std::cos(wave),
                         (unit(jitter, 8) - .5f) * thickness,
                         1.65f + size * size * 3.85f,
                         hue,
                         uint8_t(((seed >> 24) % 4u) + uint32_t((1 - band) * 16)),
                         uint8_t(108 + 132 * unit(jitter, 16)),
                         size > .925f};
    }
}

void Orbit::draw(Ui& ui, Scene& scene, const Model& m, Rect field) const {
    const float t = tau * float(m.time_ms) / float(cycle_ms);
    const bool tall = field.h > field.w;
    const Disc d{field.center(),
                 tall ? std::min(field.w * .68f, field.h * .555f)
                      : std::min(field.w * .48f, field.h * .81f),
                 tall ? .537f : .925f, tall ? .843f : .38f};
    const float r = d.radius;
    const float scale = std::clamp(r / 375.f, .54f, 1.5f);
    sky(ui, d, t);
    scene.reset();
    scene.add({centered(d.center, .478f * r, .478f * r), eclipse, 0, 0, rgb(0x060d16)});
    // All particles share twenty angular speeds. Compute each rotation
    // and vertical oscillation once per frame, without integrating drift.
    struct Motion {
        float cosine, sine, drift_cos, drift_sin;
    };
    std::array<Motion, 20> motion;
    for (size_t i = 0; i < motion.size(); ++i) {
        const float angle = t * float(5 + i), drift = 3 * angle + 4 * t;
        float sa, ca, sd, cd;
        fast_sincos(angle, sa, ca);
        fast_sincos(drift, sd, cd);
        motion[i] = {ca, sa, cd, sd};
    }
    static_assert(experiments[size_t(Mode::orbit)].values.back() <= sprite_limit);
    for (uint32_t i = 1; i < m.workload(); ++i) {
        const auto& body = cloud_[i - 1];
        const auto& v = motion[body.speed];
        const float x = body.x * v.cosine - body.z * v.sine;
        const float z = body.z * v.cosine + body.x * v.sine;
        const float drift = body.drift_sin * v.drift_cos + body.drift_cos * v.drift_sin;
        const Point p = d.project(x, .332f * z + drift + body.offset);
        const float diameter = scale * body.diameter * (1 + .32f * z);
        if (body.bright) {
            light(ui, p, diameter * 6, rgb(body.hue, 118));
        }
        const auto color = rgb(body.bright ? 0xfff9ddu : body.hue, body.alpha);
        scene.add({centered(p, diameter, diameter), disc, z * r, 0, color});
    }
    scene.paint(ui);
}
} // namespace project::paint
