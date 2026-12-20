#pragma once
#include <cstdio>
#include <rift/agent.hpp>
#include <rift/client.hpp>
#include <rift/fx/combat.hpp>
#include <rift/reload.hpp>

namespace project {
namespace fx = rift::fx;
namespace combat = fx::combat;
using Kind = combat::Kind;
inline constexpr std::array pages{
    rift::TexturePage{"pass.png", 768, 512, rift::TextureFilter::nearest}};
rift::Viewport viewport(int width, int height, rift::Insets safe = {}, float density = 1);

struct Move {
    const char* id;
    const char* title;
    Kind kind;
};
inline constexpr Move moves[]{{"fx.slash", "SLASH", Kind::slash},
                              {"fx.impact", "IMPACT", Kind::impact},
                              {"fx.critical", "CRITICAL", Kind::critical},
                              {"fx.block", "BLOCK", Kind::block},
                              {"fx.dodge", "DODGE", Kind::dodge},
                              {"fx.heal", "HEAL", Kind::heal},
                              {"fx.miss", "MISS", Kind::miss}};
inline constexpr const char* palette_names[]{"NATIVE", "JADE", "ROSE", "SOLAR", "ELECTRIC", "VIOLET"};
inline constexpr fx::Palette pigments[]{fx::jade, fx::rose, fx::solar, fx::electric, fx::violet};
static_assert(std::size(palette_names) == std::size(pigments) + 1);
inline constexpr uint32_t loads[]{1, 16, 64};
inline constexpr uint32_t contact_ms = 360, cycle_ms = 1680, wind_ms = cycle_ms * 4;
static_assert(16 * combat::full_marks + 2048 <= rift::quad_limit);
static_assert(64 * combat::compact_marks + 2048 <= rift::quad_limit);

struct Model {
    uint32_t selected = 0, time_ms = contact_ms + 48, wind = 1250, load = 0, fraction = 0;
    bool paused = false, tour = true, slow = false, mirror = false, cinema = false;
    uint32_t palette = 0;
    bool operator==(const Model&) const = default;
    Kind kind() const { return moves[selected].kind; }
    fx::Palette colors() const { return palette ? pigments[palette - 1] : combat::natural(kind()); }
    combat::Cue cue(uint32_t index = 0) const {
        const auto lead = contact_ms - combat::timing(kind()).impact_ms;
        auto c =
            combat::cast(kind(), time_ms < lead ? UINT32_MAX : time_ms - lead, fx::noise(41, index));
        c.palette = colors();
        c.mirror = mirror;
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
    std::array<fx::Mark, combat::full_marks> scratch;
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
            "{\"schema\":1,\"effect\":\"%s\",\"time_ms\":%u,\"phase\":\"%s\","
            "\"palette\":\"%s\",\"instances\":%u,\"marks\":%u,\"particles\":%u,\"dropped\":%u,"
            "\"omitted\":%s,"
            "\"paused\":%s,\"tour\":%s,\"slow\":%s,\"mirror\":%s,\"cinema\":%s,\"ui\":",
            moves[m.selected].id, m.time_ms, m.phase_name(), palette_names[m.palette], loads[m.load],
            c.marks, c.particles, c.dropped, c.omitted ? "true" : "false", m.paused ? "true" : "false",
            m.tour ? "true" : "false", m.slow ? "true" : "false", m.mirror ? "true" : "false",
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
};
} // namespace project
