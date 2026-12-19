#pragma once
#include <rift/fx/particles.hpp>

namespace rift::fx {

// A small UI accent with the same mark protocol as the world effects.
// Pass elapsed time since a level-up, a cooldown ending or a hit. No tile
// or persistent Buffer is needed. 32 marks fit all 16 sparks and the light.
struct Pulse {
    uint32_t age_ms = 0, seed = 1;
    Palette palette = solar;
    uint32_t radius = 18;
};
inline constexpr uint32_t pulse_ms = 464;

[[nodiscard]] inline Sample pulse(std::span<Mark> storage, Pulse cue, Budget budget = {}) {
    if (cue.age_ms >= pulse_ms) {
        return {};
    }
    const auto n = std::min(storage.size(), size_t(budget.marks));
    detail::Writer w{storage.first(n), budget.particles};
    const int radius = int(std::clamp(cue.radius, 3u, 64u));
    const float t = float(cue.age_ms) / pulse_ms;
    if (n) {
        w.glow(0, 0, radius + 8, radius + 8, cue.palette.bright, detail::round_px(184 * (1 - t)));
    }
    w.stats.ground_end = w.stats.body_end = w.size;
    for (int i = 0; i < 16; ++i) {
        const int angle = 64 * i + detail::roll(cue.seed, i, 51) + int(36 * t);
        const float r = float(radius) * (.62f + .38f * detail::ease(t)) +
                        float(detail::roll(cue.seed + 7, i, 7)) * t;
        detail::spark(w, cue.palette, detail::round_px(cosine(angle) * r),
                      detail::round_px(wave(angle) * r), 1 + detail::round_px(254 * (1 - t)),
                      i % 4 == 0 && t < .7f ? 2 : 1, 0, i % 5 == 0);
    }
    w.stats.marks = w.out.first(w.size);
    return w.stats;
}

} // namespace rift::fx
