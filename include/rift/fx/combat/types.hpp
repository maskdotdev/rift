#pragma once
// Optional combat cues. The caller owns storage, timing, placement and the outcome.
// Like pulse.hpp this can feed any renderer that consumes fx::Mark.
#include <algorithm>
#include <rift/fx/types.hpp>

namespace rift::fx::combat {
enum class Kind : uint8_t { slash, impact, critical, block, dodge, heal, miss };

inline constexpr size_t compact_marks = 56;
inline constexpr size_t full_marks = 320;
constexpr Timing timing(Kind kind) {
    switch (kind) {
    case Kind::slash:
        return {124, 254, 558};
    case Kind::impact:
        return {76, 173, 465};
    case Kind::critical:
        return {146, 307, 730};
    case Kind::block:
        return {130, 305, 660};
    case Kind::dodge:
        return {88, 218, 483};
    case Kind::heal:
        return {220, 480, 1060};
    case Kind::miss:
        return {67, 156, 394};
    }
    return {};
}
constexpr Phase phase(Kind kind, uint32_t age_ms) {
    const auto t = timing(kind);
    return age_ms < t.impact_ms  ? Phase::gather
           : age_ms < t.decay_ms ? Phase::impact
           : age_ms < t.end_ms   ? Phase::decay
                                 : Phase::done;
}
constexpr Palette natural(Kind kind) {
    switch (kind) {
    case Kind::slash:
        return {0x192979, 0x145ab0, 0x009ddd, 0x35f5ff, 0xbbffff, 0xfffcee};
    case Kind::impact:
        return {0x7f2631, 0xe34519, 0xff7721, 0xffba3e, 0xffea7e, 0xffffeb};
    case Kind::critical:
        return {0x640e40, 0xd41748, 0xff2248, 0xff6134, 0xffd06a, 0xfffede};
    case Kind::block:
        return {0x382497, 0x5937d8, 0x527bff, 0x60d6ff, 0xc1faff, 0xffffff};
    case Kind::dodge:
        return {0x342477, 0x832bd9, 0xce62ff, 0xf5a2ff, 0xffdbff, 0xffffff};
    case Kind::heal:
        return {0x045344, 0x01835d, 0x12c47d, 0x60ffa5, 0xd1ff98, 0xffffde};
    case Kind::miss:
        return {0x3b446d, 0x486796, 0x7d9ab7, 0xbad0e9, 0xdde7ff, 0xfffaff};
    }
    return {};
}
struct Cue {
    Kind kind;
    uint32_t age_ms, seed;
    Palette palette;
    bool mirror = false;
};
constexpr Cue cast(Kind kind, uint32_t age_ms, uint32_t seed = 1) {
    return {kind, age_ms, seed, natural(kind)};
}
// For a hit that has already been confirmed, skip the wind-up without wrapping a late age.
constexpr Cue contact(Kind kind, uint32_t elapsed_ms, uint32_t seed = 1) {
    const auto t = timing(kind);
    return cast(kind, t.impact_ms + std::min(elapsed_ms, t.end_ms), seed);
}
} // namespace rift::fx::combat
