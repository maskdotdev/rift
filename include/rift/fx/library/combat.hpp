#pragma once
// Adapt the original, smaller combat sampler to the six-pack cue contract.
#include <rift/fx/combat.hpp>
#include <rift/fx/library/surface.hpp>

namespace rift::fx::library {
namespace detail {
inline void duel_marks(Brush& b, const Frame& f) {
    const auto& c = f.cue;
    const ::rift::fx::combat::Cue cue{static_cast<::rift::fx::combat::Kind>(c.kind), c.age_ms, c.seed,
                                      c.palette, c.mirror};
    const auto slice = b.dst.subspan(b.used);
    const auto s = ::rift::fx::combat::sample(slice, cue, {.particles = b.limit - b.result.particles});
    if (s.omitted) {
        b.failed = true;
        return;
    }
    if (c.intensity < 255) {
        for (auto& m : slice.first(s.marks.size())) {
            m.alpha = uint8_t(std::max(1, (int(m.alpha) * c.intensity + 127) / 255));
        }
    }
    b.result.ground_end = b.used + s.ground_end;
    b.result.body_end = b.used + s.body_end;
    b.result.particles += s.particles;
    b.result.dropped += s.dropped;
    b.used += s.marks.size();
}
} // namespace detail

namespace combat {
[[nodiscard]] inline Sample sample(std::span<Mark> dst, const Cue& c, Budget budget = {}) {
    return detail::render<Pack::combat>(dst, c, budget, detail::duel_marks);
}
} // namespace combat
} // namespace rift::fx::library
