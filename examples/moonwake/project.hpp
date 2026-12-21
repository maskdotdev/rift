#pragma once
#include <rift/agent.hpp>
#include <rift/client.hpp>
#include <rift/reload.hpp>

namespace project {
using rift::TextureFilter;
using rift::TexturePage;
inline constexpr std::array pages{
    TexturePage{"atlas.png", 1024, 512},
    TexturePage{"valley.png", 1672, 941},
    TexturePage{"islet.png", 2172, 724},
    TexturePage{"lighthouse-cottage-night-v1.png", 711, 784},
    TexturePage{"healing-spruce-v2.png", 140, 140, TextureFilter::nearest},
    TexturePage{"amber-tree.png", 128, 161, TextureFilter::nearest},
    TexturePage{"nightmint-established-v1.png", 256, 256},
    TexturePage{"prop-tideglass-lamp-post-v1.png", 256, 256},
    TexturePage{"moonfrost-wolf-apex-v1.png", 256, 256},
    TexturePage{"veilfox-apex-v1.png", 256, 256},
    TexturePage{"dragon-elder-v1.png", 256, 256},
    TexturePage{"heretic-grace-v1.png", 140, 140},
    TexturePage{"composure-v1.png", 140, 140},
    TexturePage{"riftweaving-v1.png", 140, 140},
    TexturePage{"dragon-fire-v1.png", 140, 140},
    TexturePage{"heretic-ruin-v1.png", 140, 140},
};
inline constexpr rift::Image white{1, {412.f / 1024, 476.f / 512, 1.f / 1024, 1.f / 512}};
inline constexpr rift::Image halo{1, {128.f / 1024, 448.f / 512, 64.f / 1024, 64.f / 512}};
inline constexpr rift::Image disc{1, {0, 448.f / 512, 64.f / 1024, 64.f / 512}};
inline constexpr rift::Image ring{1, {256.f / 1024, 448.f / 512, 64.f / 1024, 64.f / 512}};
inline constexpr const char* companions[]{"wolf", "fox", "dragon"};
inline constexpr const char* effects[]{"frost", "ember", "phase", "none"};
inline constexpr uint32_t cycle_ms = 600'000, spent_ms = 7200;
rift::Viewport viewport(int width, int height, rift::Insets safe = {}, float density = 1);

struct Model {
    uint32_t ms = 0, age = spent_ms, casts = 0, companion = 0, aura = 0;
    uint32_t x = 5000, y = 5800;
    bool light = true, water = true, paused = false, compare = false, hidden = false;
};
class App final {
  public:
    static const std::array<rift::FragmentShader, 3> shaders;
    rift::Ui ui;
    Model model;
    [[nodiscard]] rift::Error render(rift::Viewport v);
    void intent(rift::Name name);
    bool intercept(rift::Event event);
    bool shortcut(rift::Shortcut key);
    bool accelerator(char key);
    void advance(uint32_t ms);
    bool animating() const { return !model.paused; }
    bool expect(std::string_view key, std::string_view value) const;
    static constexpr uint32_t state_schema = 1;
    void save(rift::reload::Writer& out) const;
    bool restore(rift::reload::Reader& in);

  private:
    rift::Point preview{};
    uint64_t pointer = 0, device = 0;
    void cast(rift::Point aim);
    bool activate(std::string_view id);
};
struct Snapshot {
    std::array<char, rift::agent::snapshot_bytes + 512> bytes{};
    const char* read(const App& app, float scale);
};
rift::Rect control_dock(rift::Rect safe);
void hud(rift::Ui& ui, rift::Viewport v, const Model& m);
} // namespace project
