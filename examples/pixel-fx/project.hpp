#pragma once
#include <cstdio>
#include <rift/agent.hpp>
#include <rift/client.hpp>
#include <rift/fx.hpp>
#include <rift/reload.hpp>

namespace project {
namespace fx = rift::fx;
inline constexpr std::array pages{rift::TexturePage{"well.png", 2048, 1280}};
rift::Viewport viewport(int width, int height, rift::Insets safe = {}, float density = 1);

struct Spell {
    const char* id;
    const char* name;
    fx::Kind kind;
};
inline constexpr Spell spells[]{{"spell.fire", "FIREBLOOM", fx::Kind::fire},
                                {"spell.storm", "SKYBREAK", fx::Kind::storm},
                                {"spell.gate", "STARFALL", fx::Kind::gate}};
inline constexpr uint32_t loads[]{64, 2048, 16384};
inline constexpr const char* palettes[]{"NATIVE", "JADE", "ROSE"};
inline constexpr uint32_t cycle_ms = 2400;
inline constexpr uint32_t cloud_limit = 4096;
inline constexpr uint32_t cloud_marks = 4864;
inline constexpr uint32_t spell_marks = 5376;
static_assert(cloud_marks + spell_marks + 2048 <= rift::quad_limit);

struct Model {
    uint32_t spell = 0, time_ms = 654, seed = 41, palette = 0, load = 0;
    bool paused = false, cinema = false;
    bool operator==(const Model&) const = default;
    fx::Kind kind() const { return spells[spell].kind; }
    fx::Palette colors() const {
        return palette == 1 ? fx::jade : palette == 2 ? fx::rose : fx::natural(kind());
    }
    fx::Cue cue() const {
        auto result = fx::cast(kind(), time_ms, seed);
        result.palette = colors();
        return result;
    }
    fx::Cue cloud() const {
        auto result = fx::cast(fx::Kind::embers, time_ms, seed);
        result.count = loads[load];
        result.palette = colors();
        return result;
    }
    fx::Pulse flash() const {
        const auto hit = fx::timing(kind()).impact_ms;
        return {time_ms < hit ? UINT32_MAX : time_ms - hit, seed, colors()};
    }
    const char* phase_name() const;
};
struct Counts {
    uint32_t particles = 0, dropped = 0, marks = 0;
    bool omitted = false;
    void add(const fx::Sample& s) {
        particles += s.particles;
        dropped += s.dropped;
        marks += uint32_t(s.marks.size());
        omitted |= s.omitted;
    }
    bool operator==(const Counts&) const = default;
};

class App final {
  public:
    rift::Ui ui;
    Model model;
    fx::Buffer<spell_marks> buffer;
    Counts counts;
    [[nodiscard]] rift::Error render(rift::Viewport);
    void advance(uint32_t ms);
    bool animating() const { return !model.paused; }
    void intent(rift::Name name);
    bool shortcut(rift::Shortcut key);
    bool expect(std::string_view key, std::string_view value) const;
    static constexpr uint32_t state_schema = 1;
    void save(rift::reload::Writer&) const;
    bool restore(rift::reload::Reader&);
};

struct Snapshot {
    std::array<char, rift::agent::snapshot_bytes + 512> bytes{};
    const char* read(const App&, float scale);
};

inline const char* Snapshot::read(const App& app, float scale) {
    const auto& m = app.model;
    const auto& c = app.counts;
    const int prefix = std::snprintf(
        bytes.data(), 510,
        "{\"schema\":1,\"spell\":\"%s\",\"time_ms\":%u,\"phase\":\"%s\",\"seed\":%u,"
        "\"palette\":\"%s\",\"ember_request\":%u,\"particles\":%u,\"dropped\":%u,\"marks\":%u,"
        "\"omitted\":%s,\"paused\":%s,\"cinema\":%s,\"ui\":",
        spells[m.spell].id, m.time_ms, m.phase_name(), m.seed, palettes[m.palette], loads[m.load],
        c.particles, c.dropped, c.marks, c.omitted ? "true" : "false", m.paused ? "true" : "false",
        m.cinema ? "true" : "false");
    if (prefix < 0 || prefix >= 510) {
        return nullptr;
    }
    const auto doc = rift::agent::inspect(
        app.ui, scale, std::span<char>(bytes).subspan(size_t(prefix), rift::agent::snapshot_bytes));
    if (doc.empty()) {
        return nullptr;
    }
    const auto end = size_t(prefix) + doc.size();
    bytes[end] = '}';
    bytes[end + 1] = '\0';
    return bytes.data();
}
} // namespace project
