#pragma once
// Optional, header-only pixel effects. No Rift platform or rendering headers.
#include <rift/fx/fire.hpp>
#include <rift/fx/gate.hpp>
#include <rift/fx/pulse.hpp>
#include <rift/fx/storm.hpp>

namespace rift::fx {

// Reuse this storage between frames. Each result borrows the buffer's marks
// until the next sample(). Render it before reusing the buffer. No simulation
// state, pointers to external assets or accumulated time survive a call.
template <size_t Capacity> class Buffer final {
  public:
    static_assert(Capacity <= UINT32_MAX);
    [[nodiscard]] Sample sample(const Cue& cue, Budget budget = {}) & {
        const auto capacity = std::min(size_t(budget.marks), Capacity);
        detail::Writer w{std::span<Mark>(marks_).first(capacity),
                         std::min(budget.particles, particle_limit)};
        if (cue.kind == Kind::embers) {
            detail::embers(w, cue);
        } else if (phase(cue.kind, cue.age_ms) != Phase::done) {
            const int ms = int(cue.age_ms) - int(timing(cue.kind).impact_ms);
            tile_.reset();
            switch (cue.kind) {
            case Kind::fire:
                detail::fire(tile_, w, cue, ms);
                break;
            case Kind::storm:
                detail::storm(tile_, w, cue, ms);
                break;
            case Kind::gate:
                detail::gate(tile_, w, cue, ms);
                break;
            case Kind::embers:
                break;
            }
            w.flush(tile_, cue.palette);
            // Never expose a half-painted silhouette. Trailing decoration
            // can degrade independently, one complete particle at a time.
            if (w.stats.omitted) {
                return {.marks = {}, .omitted = true};
            }
            w.stats.body_end = w.size;
            if (cue.kind == Kind::gate) {
                detail::orbit(w, cue, ms);
            } else {
                detail::shower(w, cue, ms);
            }
        }
        w.stats.marks = w.out.first(w.size);
        return w.stats;
    }

  private:
    detail::Tile tile_;
    std::array<Mark, Capacity> marks_{};
};

} // namespace rift::fx
