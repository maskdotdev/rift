#pragma once
#include "ford.hpp"
#include <rift/agent.hpp>
#include <rift/client.hpp>
#include <rift/reload.hpp>

namespace project {
using Snapshot = rift::agent::Snapshot;
inline constexpr std::array pages{
    rift::TexturePage{"atlas.png", 1024, 256},
    rift::TexturePage{"quiet.png", 640, 384, rift::TextureFilter::nearest},
    rift::TexturePage{"channel.png", 640, 384, rift::TextureFilter::nearest},
    rift::TexturePage{"objects.png", 512, 256, rift::TextureFilter::nearest}};
rift::Viewport viewport(int width, int height, rift::Insets safe = {}, float density = 1);

struct Walk {
    static constexpr uint32_t duration = 6200;
    uint32_t position = 0;
    bool moving = false, right = true;
    rift::Point at() const;
};
struct Model {
    Walk walk{};
    bool night = false, day_shade = true, night_shade = true, water = true;
    bool reduced = false, paused = false, hidden = false;
    uint64_t time = 0;
    bool shaded() const { return night ? night_shade : day_shade; }
    bool wet() const {
        const auto a = walk.at();
        return ford::water_at(int(a.x), int(a.y));
    }
};
class App final {
  public:
    App() { ford::mask(depth); }
    rift::Ui ui;
    Model scene{};
    rift::water::Stats stats{};
    [[nodiscard]] rift::Error render(rift::Viewport v);
    void intent(rift::Name target);
    void advance(uint32_t ms);
    bool shortcut(rift::Shortcut key);
    void record_build(uint64_t ns) {
        if (!scene.paused && scene.water) {
            pressure.record(uint32_t(std::min(ns / 1000, uint64_t(UINT32_MAX))), 4000);
        }
    }
    void record_present(uint64_t, bool interrupted) {
        if (interrupted) {
            pressure.reset();
        }
    }
    bool expect(std::string_view key, std::string_view value) const;
    bool animating() const {
        return !scene.paused && (scene.walk.moving || scene.water || (scene.shaded() && scene.night));
    }
    uint32_t animation_hz() const {
        return scene.walk.moving ? 60u : scene.reduced || pressure.low() ? 12u : 24u;
    }
    static constexpr uint32_t state_schema = 1;
    void save(rift::reload::Writer& out) const;
    bool restore(rift::reload::Reader& in);

  private:
    ford::Map depth;
    rift::water::Wake wake{};
    rift::water::Pressure pressure{};
    rift::water::Stats river(rift::Viewport view);
    void controls(rift::Viewport view);
};
} // namespace project
