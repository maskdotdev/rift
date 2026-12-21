#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <rift/fx/draw.hpp>
#include <rift/fx/elemental.hpp>

namespace waystone {
inline void beacon(rift::Ui& ui, rift::Point target, float t, float scale) {
    namespace lib = rift::fx::library;
    constexpr auto fire = lib::Kind::inferno;
    constexpr auto end = lib::lookup(fire)->time.end_ms;
    std::array<rift::fx::Mark, lib::compact_marks> marks;
    const auto cue = lib::cast(fire, uint32_t(t * end), 42);
    const auto frame = lib::elemental::sample(marks, cue);
    const int px = std::max(1, int(std::round(scale * .75f)));
    rift::fx::draw(ui, frame.marks, {target, px, scale});
}
} // namespace waystone
