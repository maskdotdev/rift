#pragma once
// Time, colour and geometry only. The sampler has no dependency on a host or UI.
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace rift::fx {

enum class Kind : uint8_t { fire, storm, gate, embers };
enum class Phase : uint8_t { gather, impact, decay, sustain, done };

struct Timing {
    uint32_t impact_ms, decay_ms, end_ms;
};
constexpr Timing timing(Kind kind) {
    switch (kind) {
    case Kind::fire:
        return {420, 900, 2200};
    case Kind::storm:
        return {480, 960, 1820};
    case Kind::gate:
        return {580, 1770, 2400};
    case Kind::embers:
        return {0, 0, 0}; // A continuous emitter.
    }
    return {};
}
constexpr Phase phase(Kind kind, uint32_t age_ms) {
    if (kind == Kind::embers) {
        return Phase::sustain;
    }
    const auto t = timing(kind);
    return age_ms < t.impact_ms  ? Phase::gather
           : age_ms < t.decay_ms ? Phase::impact
           : age_ms < t.end_ms   ? Phase::decay
                                 : Phase::done;
}

// Six RGB stops, from the silhouette to the hottest highlight. No colour
// conversion or random decisions in the draw adapter.
struct Palette {
    uint32_t rim, shade, mid, bright, pale, core;
};
inline constexpr Palette solar{0x721632, 0xc31d32, 0xff5019, 0xffa314, 0xffec70, 0xffffdc};
inline constexpr Palette electric{0x352471, 0x5448cf, 0x318eff, 0x53daff, 0xb6ffff, 0xffffff};
inline constexpr Palette violet{0x30105a, 0x6715bf, 0xa03eff, 0xe97bff, 0xffbef8, 0xfffaf4};
inline constexpr Palette jade{0x084257, 0x007d87, 0x01c79a, 0x70ffac, 0xdbffa5, 0xffffec};
inline constexpr Palette rose{0x701449, 0xc32364, 0xff458b, 0xff8185, 0xffdb9d, 0xffffec};

constexpr Palette natural(Kind kind) {
    return kind == Kind::storm ? electric : kind == Kind::gate ? violet : solar;
}

struct Cue {
    Kind kind;
    uint32_t age_ms, seed;
    Palette palette;
    uint32_t count = 64; // Embers requested. Other recipes own their particle counts.
    int16_t source_x = -19, source_y = -139; // Storm origin, relative to contact.
};

constexpr Cue cast(Kind kind, uint32_t age_ms, uint32_t seed = 1) {
    return {kind, age_ms, seed, natural(kind)};
}

// One integer art-pixel rectangle or a tintable radial falloff. The origin
// (0, 0) is the ground contact. A non-textured sink may ignore the lights.
struct Mark {
    int16_t x, y;
    uint8_t w, h, alpha;
    bool light;
    uint32_t rgb;
    constexpr bool operator==(const Mark&) const = default;
};

inline constexpr uint32_t particle_limit = 8192;
struct Budget {
    uint32_t particles = particle_limit;
    uint32_t marks = UINT32_MAX;
};

struct Sample {
    std::span<const Mark> marks;
    uint32_t particles = 0, dropped = 0;
    bool omitted = false;
    size_t ground_end = 0, body_end = 0;

    // Insertion points for target sprites, damage numbers or a HUD icon.
    auto ground() const { return marks.first(ground_end); }
    auto body() const { return marks.subspan(ground_end, body_end - ground_end); }
    auto front() const { return marks.subspan(body_end); }
};

} // namespace rift::fx
