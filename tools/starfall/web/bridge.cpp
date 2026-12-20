// A single fixed arena per WebAssembly instance. Compile one pack or all
// six. No heap, imports, renderer, timing source or retained game state.
#include <rift/fx/library.hpp>
#include <type_traits>

namespace fx = rift::fx;
namespace lib = fx::library;
namespace {
using fx::Mark;
static_assert(sizeof(void*) == 4 && std::is_standard_layout_v<Mark>);
static_assert(sizeof(Mark) == 12 && offsetof(Mark, x) == 0 && offsetof(Mark, y) == 2);
static_assert(offsetof(Mark, w) == 4 && offsetof(Mark, h) == 5 && offsetof(Mark, alpha) == 6);
static_assert(offsetof(Mark, light) == 7 && offsetof(Mark, rgb) == 8);
static_assert(lib::full_marks == 1024 && lib::compact_marks == 144 && lib::source_limit == 192);
std::array<Mark, lib::full_marks> storage;
std::array<uint32_t, 13> header;
constexpr fx::Palette presets[]{fx::jade, fx::rose, fx::solar, fx::electric, fx::violet};
constexpr uint32_t version = 0x52465801;
constexpr bool included(lib::Pack p) {
    return RIFT_FX_PACK == 6 || unsigned(p) == RIFT_FX_PACK;
}
fx::Sample paint(const lib::Cue& c, fx::Budget b) {
#if RIFT_FX_PACK == 0
    return lib::combat::sample(storage, c, b);
#elif RIFT_FX_PACK == 1
    return lib::elemental::sample(storage, c, b);
#elif RIFT_FX_PACK == 2
    return lib::projectiles::sample(storage, c, b);
#elif RIFT_FX_PACK == 3
    return lib::environment::sample(storage, c, b);
#elif RIFT_FX_PACK == 4
    return lib::status::sample(storage, c, b);
#elif RIFT_FX_PACK == 5
    return lib::rewards::sample(storage, c, b);
#elif RIFT_FX_PACK == 6
    return lib::sample(storage, c, b);
#else
#error "Unsupported Rift FX pack"
#endif
}
} // namespace

extern "C" const uint32_t* fx_info(uint32_t kind) {
    if (kind >= lib::catalog.size()) {
        return nullptr;
    }
    const auto& e = lib::catalog[kind];
    if (!included(e.pack)) {
        return nullptr;
    }
    const auto& t = e.time;
    header = {version,
              uintptr_t(storage.data()),
              uint32_t(e.pack),
              t.impact_ms,
              t.decay_ms,
              t.end_ms,
              uint32_t(e.loop),
              uintptr_t(e.name.data()),
              uint32_t(e.name.size())};
    return header.data();
}
extern "C" const uint32_t* fx_sample(uint32_t kind, uint32_t age, uint32_t seed, uint32_t flags,
                                     uint32_t surface, uint32_t intensity, uint32_t palette,
                                     uint32_t particles, uint32_t marks, int sx, int sy, uint32_t rim,
                                     uint32_t shade, uint32_t mid, uint32_t bright, uint32_t pale,
                                     uint32_t core) {
    if (kind >= lib::catalog.size() || !included(lib::catalog[kind].pack) || flags > 3 ||
        surface > uint32_t(lib::Surface::snow) || intensity > 255 || palette > std::size(presets) + 1 ||
        marks > lib::full_marks || sx < -lib::source_limit || sx > lib::source_limit ||
        sy < -lib::source_limit || sy > lib::source_limit) {
        return nullptr;
    }
    auto c =
        (flags & 1) ? lib::contact(lib::Kind(kind), age, seed) : lib::cast(lib::Kind(kind), age, seed);
    c.mirror = (flags & 2) != 0;
    c.surface = lib::Surface(surface);
    c.intensity = uint8_t(intensity);
    c.source_x = int16_t(sx);
    c.source_y = int16_t(sy);
    if (palette == std::size(presets) + 1) {
        if ((rim | shade | mid | bright | pale | core) > 0xffffff) {
            return nullptr;
        }
        c.palette = {rim, shade, mid, bright, pale, core};
    } else if (palette) {
        c.palette = presets[palette - 1];
    }
    const auto result = paint(c, {particles, marks});
    const auto r = result.omitted ? lib::Response{} : lib::response(c);
    lib::projectiles::Position pos{};
    if constexpr (included(lib::Pack::projectiles)) {
        if (!result.omitted && intensity) {
            pos = lib::projectiles::position(c);
        }
    }
    header = {version,
              uint32_t(result.marks.size()),
              uint32_t(result.ground_end),
              uint32_t(result.body_end),
              result.particles,
              result.dropped,
              uint32_t(result.omitted),
              uint32_t(r.light),
              uint32_t(r.gust),
              uint32_t(r.lift),
              uint32_t(pos.x),
              uint32_t(pos.y),
              uint32_t(pos.active)};
    return header.data();
}
