#pragma once
#include <rift/agent.hpp>
#include <rift/client.hpp>
#include <rift/reload.hpp>
#include <rift/shader_fx.hpp>

namespace project {
namespace fx = rift::shader_fx;
using Kit = fx::Library<fx::Lighting, fx::Water, fx::Aura, fx::Outline, fx::Shine, fx::Flash,
                        fx::Dissolve, fx::Duotone>;
inline constexpr std::array pages{rift::TexturePage{"atlas.png", 2048, 512},
                                  rift::TexturePage{"valley.png", 1672, 941}};
rift::Viewport viewport(int width, int height, rift::Insets safe = {}, float density = 1);

struct Swatch {
    const char* id;
    const char* name;
    rift::Color light, shadow;
};
inline constexpr Swatch colors[]{{"glacier", "Glacier", rift::rgb(0x55eaff), rift::rgb(0x141852)},
                                 {"ember", "Ember", rift::rgb(0xff8b32), rift::rgb(0x530c2b)},
                                 {"orchid", "Orchid", rift::rgb(0xdd88ff), rift::rgb(0x321353)}};
enum class Effect : uint32_t { aura, outline, shine, flash, dissolve, duotone };
struct Choice {
    const char* id;
    const char* label;
    int icon;
};
inline constexpr Choice effects[]{{"aura", "Aura", 1},          {"outline", "Outline", 3},
                                  {"shine", "Shine", 11},       {"flash", "Flash", 0},
                                  {"dissolve", "Dissolve", 14}, {"duotone", "Duotone", 2}};
struct Subject {
    const char* id;
    const char* name;
    rift::Image image;
};
constexpr rift::Image tile(float x, float y, float size) {
    return {1, {x / 2048, y / 512, size / 2048, size / 512}};
}
constexpr rift::Image item(int i) {
    return tile(128.f * float(i % 8), 256 + 128.f * float(i / 8), 128);
}
inline constexpr Subject subjects[]{
    {"ranger", "Aster", tile(0, 0, 256)},      {"guardian", "Stone guardian", tile(512, 0, 256)},
    {"chest", "Sun chest", tile(768, 0, 256)}, {"blade", "Silver blade", item(0)},
    {"crystal", "Ice shard", item(2)},         {"tome", "Spellbook", item(10)}};
inline constexpr auto disc = tile(1024, 448, 64), glow = tile(1152, 448, 64),
                      ring = tile(1280, 448, 64);
inline constexpr auto white = tile(1440, 480, 1);
inline constexpr uint32_t cycle_ms = 120000;

struct Model {
    Effect effect = Effect::aura;
    uint32_t subject = 0, color = 0, ms = 0, age = fx::Ripple::duration_ms;
    uint32_t casts = 0, x = 3300, y = 7100;
    uint32_t effect_ms = 0;
    bool lights = true, water = true, original = false, paused = false;
};
class App final {
  public:
    static constexpr auto shaders = Kit::programs;
    rift::Ui ui;
    Model model;
    [[nodiscard]] rift::Error render(rift::Viewport v);
    void intent(rift::Name name);
    bool intercept(rift::Event e);
    void advance(uint32_t ms);
    bool animating() const { return !model.paused; }
    bool shortcut(rift::Shortcut key);
    bool accelerator(char letter);
    bool expect(std::string_view key, std::string_view value) const;
    static constexpr uint32_t state_schema = 1;
    void save(rift::reload::Writer& out) const;
    bool restore(rift::reload::Reader& in);

  private:
    bool activate(std::string_view id);
    void cast(rift::Point aim);
    rift::Point preview{};
    uint64_t pointer = 0, device = 0;
};
struct Snapshot {
    std::array<char, rift::agent::snapshot_bytes + 512> bytes{};
    const char* read(const App& app, float scale);
};
struct Layout {
    rift::Rect field, dock;
    rift::Point center;
    float size, waterline, sky_top;
    bool narrow, short_view;
    explicit Layout(rift::Rect safe);
};
void hud(rift::Ui& ui, const Layout& layout, const Model& model);
} // namespace project
