#pragma once
#include <SDL3/SDL.h>
#include <rift/client.hpp>
#include <rift/input.hpp>

namespace rift::sdl {

struct Stats {
    uint32_t draws = 0, quads = 0, clips = 0;
};

// Borrows the renderer and textures for the duration of draw(). Use with a
// full-target, unscaled SDL_Renderer. Page n maps to textures[n - 1].
class Presenter final {
  public:
    Presenter();
    [[nodiscard]] bool draw(SDL_Renderer* renderer, View view, std::span<SDL_Texture* const> textures,
                            float scale);
    Stats stats() const { return stats_; }

  private:
    static constexpr size_t chunk = 2048;
    std::array<SDL_Vertex, chunk * 4> vertices_{};
    std::array<int, chunk * 6> indices_{};
    Stats stats_{};
};

[[nodiscard]] bool sample(SDL_Gamepad* pad, Stick& stick, uint64_t now_ms, Event& out);
// A–Z or zero. Check first when the client supports letters. A recognized
// letter consumes the event even if unbound, so B cannot also trigger Menu.
[[nodiscard]] char accelerator(const SDL_Event& raw);
[[nodiscard]] bool shortcut(const SDL_Event& raw, Shortcut& out);

// Translate device events to logical UI events. Window sizes are in SDL
// coordinates and can differ from drawable pixels on high DPI displays.
[[nodiscard]] bool translate(const SDL_Event& raw, Rect screen, int window_w, int window_h,
                             Event& output);
} // namespace rift::sdl
