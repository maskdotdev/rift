#pragma once
// All six packs, no renderer or platform dependencies. Include one pack's
// header and call its sample function directly to opt in to just that pack.
#include <rift/fx/elemental.hpp>
#include <rift/fx/environment.hpp>
#include <rift/fx/library/combat.hpp>
#include <rift/fx/projectiles.hpp>
#include <rift/fx/rewards.hpp>
#include <rift/fx/status.hpp>

namespace rift::fx::library {
// The returned views borrow dst. Consume them before reusing that buffer.
// Too little room omits the whole effect. Finished or invisible cues are
// ordinary empty results. An active compact sample remains a complete pose.
[[nodiscard]] inline Sample sample(std::span<Mark> dst, const Cue& c, Budget budget = {}) {
    const auto* e = lookup(c.kind);
    if (e) {
        switch (e->pack) {
        case Pack::combat:
            return combat::sample(dst, c, budget);
        case Pack::elemental:
            return elemental::sample(dst, c, budget);
        case Pack::projectiles:
            return projectiles::sample(dst, c, budget);
        case Pack::environment:
            return environment::sample(dst, c, budget);
        case Pack::status:
            return status::sample(dst, c, budget);
        case Pack::rewards:
            return rewards::sample(dst, c, budget);
        }
    }
    return {.marks = {}, .omitted = true};
}
} // namespace rift::fx::library
