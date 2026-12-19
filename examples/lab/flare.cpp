#include "scenery.hpp"

namespace project::paint {
namespace {
constexpr float waterline = .745f;

void lake(Ui& ui, Rect f, float time) {
    const float size = std::min(f.w, f.h);
    const float shore = at(f, 0, waterline).y;
    ui.gradient({f.x, f.y, f.w, shore - f.y}, rgb(0x060c23), rgb(0x462758));
    ui.gradient({f.x, shore, f.w, f.bottom() - shore}, rgb(0x271e44), rgb(0x060f21));
    light(ui, at(f, .46f, .3f), size * 1.59f, rgb(0x243674, 118));
    for (uint32_t i = 0; i < 185; ++i) {
        const auto seed = scatter(700 + i);
        const auto p = at(f, unit(seed), unit(seed, 8) * .64f);
        const float shimmer = .62f + .33f * std::sin(float(i) + time * tau * 45);
        const auto c = fade(rgb(0xbddfff), shimmer);
        dot(ui, p, .7f + 1.6f * unit(seed, 16), c);
        if (i % 21 == 0) {
            light(ui, p, 14, c);
        }
    }
    // A broken ridgeline and its reflection leave a dark edge behind the light.
    for (int ridge = 0; ridge < 3; ++ridge) {
        const float k = float(ridge);
        const auto peak = [&](int index) {
            const float u = float(index) / 88;
            const float h = .15f + .054f * std::sin(15 * u + 3 * k) + .027f * std::sin(31 * u + k) +
                            .025f * unit(scatter(uint32_t(index) + 143)) - .052f * k;
            return at(f, u, waterline - h * (.59f + std::abs(u - .5f)));
        };
        for (int i = 0; i < 88; ++i) {
            const auto a = peak(i), b = peak(i + 1);
            const auto top = ridge == 0 ? rgb(0x372458) : ridge == 1 ? rgb(0x1b2042) : rgb(0x070f23);
            ui.polygon({a, b, {b.x, shore}, {a.x, shore}}, top, rgb(0x0b132d));
            if (ridge == 2) {
                ui.polygon({{{a.x, shore},
                             {b.x, shore},
                             {b.x, shore + (shore - b.y) * .42f},
                             {a.x, shore + (shore - a.y) * .42f}}},
                           rgb(0x081121), rgb(0x10172b, 92));
            }
        }
    }
    for (uint32_t i = 0; i < 87; ++i) {
        const auto seed = scatter(i + 312);
        const float x = f.x + unit(seed) * f.w;
        const float height = size * (.003f + .014f * unit(seed, 8));
        ui.fill({x, shore - height, height * .71f, height}, rgb(0x080e1c));
        const auto c = i % 3 ? rgb(0xffbb7b) : rgb(0xff6547);
        dot(ui, {x, shore - 2}, 1 + unit(seed, 16), c);
        ui.fill({x, shore + 2, 1, unit(seed, 8) * 12}, fade(c, .34f));
    }
    for (uint32_t i = 0; i < 165; ++i) {
        const auto seed = scatter(i + 4321);
        const auto p = at(f, unit(seed) + .013f * std::sin(time * tau * 27 + float(i)),
                          waterline + unit(seed, 8) * .25f);
        ui.image(centered(p, size * (.01f + .17f * unit(seed, 16)), 1.6f), disc, rgb(0x61bcff, 24));
    }
}

struct Burst {
    Point center;
    Color fire, core;
    float age, reach, strength, gravity;
};

void bloom(Ui& ui, Rect f, const Burst& shell, uint32_t n, uint32_t seed, float finale, float time) {
    const float u = shell.age;
    const float size = std::min(f.w, f.h);
    const float ground = at(f, 0, waterline).y;
    const float tail = std::max(0.f, u - .165f);
    // Radial drag slows the head as gravity bends each trail downward.
    const float radius = 1 - std::exp(-4.1f * u);
    const float previous = 1 - std::exp(-4.1f * tail);
    const float intensity = shell.strength;
    light(ui, shell.center, shell.reach * (1.3f + radius), fade(shell.fire, intensity * .55f));
    light(ui, shell.center, shell.reach * (.2f + radius * .52f), fade(shell.core, intensity * .77f));
    const float x = shell.center.x;
    const float lift = std::clamp((u - .85f) / .15f, 0.f, 1.f);
    if (lift > 0) {
        const float height = ground - shell.center.y;
        const float y = ground - height * lift * (2 - lift);
        const Point head{x, y};
        ui.line({x, y + std::min(54.f, ground - y)}, head, 1.3f, gold);
        light(ui, head, 31, shell.fire);
        dot(ui, head, 4, paper);
    }
    for (uint32_t i = 0; i < n; ++i) {
        const auto bits = scatter(i + seed);
        const float rnd = unit(bits, 16);
        const float angle = tau * (float(i) / float(n) + .007f * unit(bits, 8));
        const float z = unit(bits) * 2 - 1;
        const float sphere = std::sqrt(1 - z * z) * (.78f + .22f * rnd);
        const float ring_radius = i % 3 == 0 ? .49f : .93f;
        const float speed = sphere + (ring_radius - sphere) * finale;
        const float vx = std::cos(angle) * speed, vy = std::sin(angle) * speed;
        const float drift = (rnd - .5f) * .35f;
        const float sx = shell.reach * (vx + drift * u);
        const float sy = shell.reach * vy;
        const auto p = Point{x + sx * radius, shell.center.y + sy * radius + shell.gravity * u * u};
        const Point q{x + shell.reach * (vx + drift * tail) * previous,
                      shell.center.y + sy * previous + shell.gravity * tail * tail};
        const float still = .59f + .41f * unit(bits, 24);
        const float alpha =
            intensity * (.72f + .28f * std::sin(2.9f * float(i) + time * tau * 179)) * still;
        const auto fire = i % 7 == 0 ? shell.core : shell.fire;
        const auto color = tint(fire, shell.core, .62f * rnd);
        const float w = std::clamp(size * .0037f, .92f, 2.7f) * (.54f + .64f * rnd);
        // One tapered streak and a hot particle head, plus a sparse glow pass.
        const float dx = p.x - q.x, dy = p.y - q.y;
        const float inv = .55f * w / std::sqrt(.0001f + dx * dx + dy * dy);
        const Point side{-dy * inv, dx * inv};
        ui.polygon({q, q, {p.x + side.x, p.y + side.y}, {p.x - side.x, p.y - side.y}},
                   fade(fire, .10f * alpha), fade(color, alpha));
        dot(ui, p, w * 1.5f, fade(shell.core, alpha * 1.53f));
        if (i % 4 == 0) {
            light(ui, p, w * 8, fade(fire, alpha * .87f));
        }
        if (i % 3 == 0) {
            const float y = ground + (ground - p.y) * .34f;
            const float shift = size * (.004f + .023f * rnd) * std::sin(float(i) + time * tau * 69);
            const float width = size * (.006f + .04f * rnd);
            ui.image(centered({p.x + shift, y}, width, 1.1f + 1.1f * rnd), disc,
                     fade(color, alpha * .83f));
        }
    }
}

} // namespace

void flare(Ui& ui, const Model& m, Rect f) {
    const float time = float(m.time_ms) / float(cycle_ms);
    const float size = std::min(f.w, f.h);
    const float finale = m.blend();
    lake(ui, f, time);
    struct Shell {
        float x, y, offset, radius;
        uint32_t color, core;
    };
    constexpr Shell pattern[]{{.16f, .43f, .68f, .195f, 0x489cff, 0x99feff},
                              {.74f, .25f, .17f, .217f, 0xff325e, 0xffddaa},
                              {.82f, .51f, .85f, .17f, 0x905aff, 0xe3beff},
                              {.31f, .29f, .41f, .235f, 0x1dd5db, 0xf2ffff},
                              {.53f, .39f, .25f, .275f, 0xff8025, 0xfff3bd}};
    // Split the exact preset between five shells. The last shell receives
    // any remainder so changing the load never changes the launch sequence.
    const uint32_t each = m.workload() / uint32_t(std::size(pattern));
    for (uint32_t i = 0; i < std::size(pattern); ++i) {
        const auto& shape = pattern[i];
        const float u = fraction(time * 40 + shape.offset);
        const float gain = std::min(1.f, u * 13) * std::clamp((1 - u) * 1.88f, 0.f, 1.f);
        const float reach = size * shape.radius * (1 + .17f * finale);
        const Burst burst{
            at(f, shape.x, shape.y),       rgb(shape.color), rgb(shape.core), u, reach, gain,
            reach * (.81f - .61f * finale)};
        const auto count = i + 1 == std::size(pattern) ? m.workload() - each * i : each;
        bloom(ui, f, burst, count, 1501 * (i + 1), finale, time);
    }
}
} // namespace project::paint
