// Context for sampling one combat cue for many targets.
#include <rift/fx/combat.hpp>

#include <array>
#include <span>

namespace fx = rift::fx;
namespace combat = fx::combat;
void draw_at_target(uint32_t target, const fx::Sample& pose);

[[maybe_unused]] static void frame(std::span<const uint32_t> visible_target_ids) {
// @snippet
}
