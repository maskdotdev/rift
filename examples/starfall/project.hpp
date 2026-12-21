#pragma once
#include "catalog.hpp"
#include <cstdio>
#include <rift/agent.hpp>
#include <rift/client.hpp>
#include <rift/fx/library.hpp>
#include <rift/reload.hpp>

namespace project {
namespace fx = rift::fx;
namespace lib = fx::library;
using lib::Kind;
using lib::Pack;
using lib::Surface;
inline constexpr std::array pages{
    rift::TexturePage{"starfall.png", 768, 512, rift::TextureFilter::nearest}};
rift::Viewport viewport(int width, int height, rift::Insets safe = {}, float density = 1);

using starfall::Move;
using starfall::moves;
using starfall::Tab;
using starfall::tabs;
inline constexpr const char* palette_names[]{"Native", "Jade", "Rose", "Solar", "Storm", "Violet"};
inline constexpr fx::Palette pigments[]{fx::jade, fx::rose, fx::solar, fx::electric, fx::violet};
inline constexpr const char* surface_names[]{"Water", "Stone", "Grass", "Snow"};
inline constexpr Surface surfaces[]{Surface::water, Surface::stone, Surface::meadow, Surface::snow};
inline constexpr uint8_t intensities[]{255, 160, 80};
inline constexpr uint32_t loads[]{1, 6, 64};
static_assert(6 * lib::full_marks + 2048 <= rift::quad_limit);
static_assert(64 * lib::compact_marks + 2048 <= rift::quad_limit);
inline constexpr uint32_t sky_ms = 9600;
constexpr uint32_t cycle(const lib::Entry& e) {
    return e.loop ? e.time.end_ms * (e.time.end_ms <= 2400 ? 2u : 1u)
                  : e.time.end_ms + (e.pack == Pack::combat ? 513u : 251u);
}
inline constexpr auto tour_ms = [] {
    uint32_t total = 0;
    for (const auto& e : lib::catalog) {
        total += cycle(e);
    }
    return total;
}();
struct Model {
    uint32_t selected = uint32_t(Kind::inferno), time_ms = 601, wind = 1141, load = 0, fraction = 0;
    bool paused = false, tour = true, slow = false, mirror = false, cinema = false;
    uint32_t palette = 0, surface = 0, intensity = 0;
    bool operator==(const Model&) const = default;
    const lib::Entry& entry() const { return lib::catalog[selected]; }
    Kind kind() const { return entry().kind; }
    Pack pack() const { return entry().pack; }
    const Tab& tab() const { return tabs[size_t(pack())]; }
    fx::Palette colors() const { return palette ? pigments[palette - 1] : entry().palette; }
    lib::Cue cue(uint32_t index = 0) const {
        auto c = lib::cast(kind(), time_ms, fx::noise(345, index));
        c.mirror = mirror;
        c.palette = colors();
        c.surface = surfaces[surface];
        c.intensity = intensities[intensity];
        c.source_x = -104;
        c.source_y = kind() == Kind::blink ? -22 : -32;
        return c;
    }
    const char* phase_name() const;
};
struct Counts {
    uint32_t marks = 0, particles = 0, dropped = 0;
    bool omitted = false;
    bool operator==(const Counts&) const = default;
    void add(const fx::Sample& s) {
        marks += uint32_t(s.marks.size());
        particles += s.particles;
        dropped += s.dropped;
        omitted |= s.omitted;
    }
};
class App final {
  public:
    rift::Ui ui;
    Model model;
    Counts counts;
    std::array<fx::Mark, lib::full_marks> scratch;
    [[nodiscard]] rift::Error render(rift::Viewport);
    void advance(uint32_t ms);
    void record_present(uint64_t ns, bool interrupted);
    uint32_t fps() const { return model.paused ? 0 : rate.value; }
    bool animating() const { return !model.paused; }
    void intent(rift::Name name);
    bool shortcut(rift::Shortcut key);
    bool expect(std::string_view key, std::string_view value) const;
    static constexpr uint32_t state_schema = 1;
    void save(rift::reload::Writer&) const;
    bool restore(rift::reload::Reader&);

  private:
    struct Rate {
        uint64_t start = 0, last = 0;
        uint32_t intervals = 0, value = 0;
        bool started = false;
    } rate;
};
struct Snapshot {
    std::array<char, rift::agent::snapshot_bytes + 512> bytes{};
    const char* read(const App& app, float scale) {
        const auto& m = app.model;
        const auto& c = app.counts;
        const int prefix = std::snprintf(
            bytes.data(), 510,
            "{\"schema\":1,\"pack\":\"%s\",\"effect\":\"%s\",\"time_ms\":%u,\"phase\":\"%s\","
            "\"palette\":\"%s\",\"surface\":\"%s\",\"intensity\":%u,\"instances\":%u,\"marks\":%u,"
            "\"particles\":%u,\"dropped\":%u,"
            "\"omitted\":%s,\"paused\":%s,\"tour\":%s,\"slow\":%s,\"mirror\":%s,\"cinema\":%s,\"ui\":",
            m.tab().id, moves[m.selected].id, m.time_ms, m.phase_name(), palette_names[m.palette],
            surface_names[m.surface], unsigned(intensities[m.intensity]), loads[m.load], c.marks,
            c.particles, c.dropped, c.omitted ? "true" : "false", m.paused ? "true" : "false",
            m.tour ? "true" : "false", m.slow ? "true" : "false", m.mirror ? "true" : "false",
            m.cinema ? "true" : "false");
        if (prefix < 0 || prefix >= 510) {
            return nullptr;
        }
        auto doc = rift::agent::inspect(
            app.ui, scale, std::span<char>(bytes).subspan(size_t(prefix), rift::agent::snapshot_bytes));
        if (doc.empty()) {
            return nullptr;
        }
        const size_t end = size_t(prefix) + doc.size();
        bytes[end] = '}';
        bytes[end + 1] = '\0';
        return bytes.data();
    }
};
} // namespace project
