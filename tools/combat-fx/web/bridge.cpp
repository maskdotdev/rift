// Optional standalone WebAssembly entry points. No UI, host imports or hidden time.
#include <optional>
#include <rift/fx/combat.hpp>
#include <type_traits>

namespace fx = rift::fx;
namespace c = fx::combat;
namespace {
using fx::Mark;
static_assert(sizeof(void*) == 4 && std::is_standard_layout_v<Mark>);
static_assert(sizeof(Mark) == 12 && offsetof(Mark, x) == 0 && offsetof(Mark, y) == 2);
static_assert(offsetof(Mark, w) == 4 && offsetof(Mark, h) == 5 && offsetof(Mark, alpha) == 6);
static_assert(offsetof(Mark, light) == 7 && offsetof(Mark, rgb) == 8);
static_assert(c::full_marks == 320 && c::compact_marks == 56);
std::array<Mark, c::full_marks> storage;
std::array<uint32_t, 8> header;
std::optional<c::Group> group;
constexpr fx::Palette colors[]{fx::jade, fx::rose, fx::solar, fx::electric, fx::violet};
} // namespace

extern "C" const uint32_t* combat_timing(uint32_t kind) {
    if (kind > uint32_t(c::Kind::miss)) {
        return nullptr;
    }
    const auto t = c::timing(c::Kind(kind));
    static std::array<uint32_t, 3> result;
    result = {t.impact_ms, t.decay_ms, t.end_ms};
    return result.data();
}
extern "C" const uint32_t* combat_variant(uint32_t seed) {
    if (!group) {
        return nullptr;
    }
    const auto s = group->sample(seed);
    header = {1,
              uintptr_t(s.marks.data()),
              uint32_t(s.marks.size()),
              uint32_t(s.ground_end),
              uint32_t(s.body_end),
              s.particles,
              s.dropped,
              uint32_t(s.omitted)};
    return header.data();
}
extern "C" const uint32_t* combat_sample(uint32_t kind, uint32_t age, uint32_t seed, uint32_t flags,
                                         uint32_t palette, uint32_t particles, uint32_t marks) {
    group.reset();
    if (kind > uint32_t(c::Kind::miss) || flags > 3 || palette > std::size(colors) ||
        marks > c::full_marks) {
        return nullptr;
    }
    auto cue = (flags & 1) ? c::contact(c::Kind(kind), age, seed) : c::cast(c::Kind(kind), age, seed);
    cue.mirror = (flags & 2) != 0;
    if (palette) {
        cue.palette = colors[palette - 1];
    }
    group.emplace(storage, cue, fx::Budget{particles, marks});
    return combat_variant(seed);
}
