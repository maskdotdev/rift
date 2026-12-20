#pragma once
#include <rift/fx/library/brush.hpp>

namespace rift::fx::library {
// Optional input to host-side lighting, nearby foliage and sprite motion.
// Units are art pixels. Illumination is an 8-bit weight for the cue tint.
struct Response {
    int light = 0, gust = 0, lift = 0;
};
namespace detail {
constexpr bool valid_cue(const Cue& c) {
    const auto& p = c.palette;
    const auto rgb = p.rim | p.shade | p.mid | p.bright | p.pale | p.core;
    return rgb <= 0xffffffu && c.surface <= Surface::snow && c.source_x >= -source_limit &&
           c.source_x <= source_limit && c.source_y >= -source_limit && c.source_y <= source_limit;
}
// Keep both flashes and the scenery on the same beat.
inline int storm_flash(int now) {
    const int offset = now < 1270 ? now - 1030 : now - 1510;
    return std::clamp(296 - std::abs(offset) * 2, 0, 255);
}
} // namespace detail
inline Response response(const Cue& c) {
    using namespace detail;
    const auto* e = lookup(c.kind);
    if (!e || !valid_cue(c) || !c.intensity || phase(c) == Phase::done) {
        return {};
    }
    const Frame f(c, *e);
    Response r;
    if (e->loop) {
        const int wobble = dy(f.turn * 2, 18);
        r.light = e->pack == Pack::status ? 110 + wobble : 50 + wobble;
        if (c.kind == Kind::wind || c.kind == Kind::storm || c.kind == Kind::petals) {
            r.gust = 5 + dy(f.turn * 2, 3);
        }
        if (c.kind == Kind::storm) {
            r.light = std::max(r.light, storm_flash(f.now));
        }
        if (c.kind == Kind::suspend) {
            r.lift = 11 + dy(f.turn, 3);
        }
        if (c.kind == Kind::haste) {
            r.gust = 4;
        }
    } else {
        const float impact = 1.f - smooth(f.life);
        const bool missed = c.kind == Kind::miss || c.kind == Kind::dodge;
        r.light = missed ? 0 : f.t < 0 ? scale(95, f.pre * f.pre) : scale(234, impact);
        r.gust = missed || f.t < 0 ? 0 : scale(8, (1.f - ramp(f.t, 0, 425)) * cosine(f.t * 2));
        if (c.kind == Kind::cyclone || c.kind == Kind::eclipse || c.kind == Kind::revive) {
            r.lift = scale(13, pulse(f.life));
        }
    }
    return {r.light * c.intensity / 255, r.gust * c.intensity / 255 * (c.mirror ? -1 : 1),
            r.lift * c.intensity / 255};
}
namespace detail {
// Ground contact is independent from the artwork. The caller chooses a
// material. Zero is a neutral plane for HUD or off-ground use.
inline void surface(Brush& b, const Frame& f) {
    const auto material = f.cue.surface;
    if (material == Surface::none || f.entry.loop || f.t < 0 || f.t >= 560 ||
        f.cue.kind == Kind::miss || f.cue.kind == Kind::dodge) {
        return;
    }
    const float t = std::max(f.life, ramp(f.t, 0, 560));
    const int r = 6 + scale(43, out(t)), a = scale(205, 1.f - smooth(t));
    const auto& p = f.p;
    if (material == Surface::water) {
        b.ring(0, 0, r, 2 + r / 6, p.bright, a);
        if (!b.small) {
            b.arc(0, 1, r * 2 / 3, 1 + r / 9, 50, 412, 1, 0xd7ffff, a);
        }
    }
    const int count = b.particles(14, material == Surface::water ? 4 : 8);
    for (int i = 0; i < count; ++i) {
        const auto n = f.hash(i + 640);
        const int s = i % 2 ? 1 : -1;
        const int x = s * mix(3, 19 + pick(n, 35), out(t));
        const int y = pick(n >> 7, 11) - 4 - scale(5 + pick(n >> 13, 18), pulse(t));
        if (material == Surface::snow) {
            b.rect(x, y, 2 + i % 4, 1 + i % 2, i % 3 ? 0xe3fffe : 0x93d4fe, a);
            if (!b.small) {
                b.glow(x, y, 10, 6, 0xf0ffff, a / 2);
            }
        } else if (material == Surface::meadow) {
            b.rect(x, y, 3, 1, i % 2 ? 0x95e33f : 0xefdc6b, a);
            if (!b.small) {
                b.dot(x + dx(f.t * 4 + i * 71, 2), y + 1, 0x37aa58, a);
            }
        } else if (material == Surface::stone) {
            b.rect(x, y, 2 + i % 3, 2, 0x534660, a);
            if (!b.small) {
                b.rect(x, y - 1, 2 + i % 2, 1, i % 3 ? 0xaa8291 : p.bright, a);
            }
        } else {
            b.rect(x, y, 1, 2 + i % 3, 0xc2faff, a);
        }
    }
}
template <Pack pack, class Recipe>
inline Sample render(std::span<Mark> dst, const Cue& c, Budget budget, Recipe paint) {
    const auto* e = lookup(c.kind);
    if (!e || e->pack != pack || !valid_cue(c)) {
        return {.marks = {}, .omitted = true};
    }
    if (!c.intensity || (!e->loop && c.age_ms >= e->time.end_ms)) {
        return {};
    }
    const size_t capacity = std::min(dst.size(), size_t(budget.marks));
    if (capacity < compact_marks) {
        return {.marks = {}, .omitted = true};
    }
    const bool small = capacity < full_marks;
    Brush b{dst.first(small ? compact_marks : full_marks), small, c.mirror, c.intensity,
            budget.particles};
    const Frame f(c, *e);
    surface(b, f);
    b.ground();
    paint(b, f);
    return b.finish();
}
} // namespace detail
} // namespace rift::fx::library
