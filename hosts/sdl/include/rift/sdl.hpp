#pragma once
#include <SDL3/SDL.h>
#include <rift/client.hpp>
#include <rift/input.hpp>

#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
#define RIFT_SDL_GLES
#elif defined(SDL_PLATFORM_IOS) && TARGET_OS_SIMULATOR
#define RIFT_SDL_SIMULATOR_METAL
#endif
#if defined(RIFT_SDL_GLES) || defined(RIFT_SDL_SIMULATOR_METAL)
#define RIFT_SDL_DIRECT
#endif

namespace rift::sdl {

// Use this for a page that can be sampled by a custom fragment shader.
// The simulator shares its image storage between SDL and Metal.
#ifdef RIFT_SDL_SIMULATOR_METAL
SDL_Texture* shader_texture(SDL_Renderer* renderer, SDL_Surface* image);
#else
inline SDL_Texture* shader_texture(SDL_Renderer* renderer, SDL_Surface* image) {
    return SDL_CreateTextureFromSurface(renderer, image);
}
#endif

struct Stats {
    uint32_t draws = 0, quads = 0, clips = 0;
};

// Renderer-owned programs. Load and release on the renderer thread. A failed
// replacement preserves the installed set. Release before destroying renderer.
class Shaders final {
  public:
    Shaders() = default;
    Shaders(const Shaders&) = delete;
    Shaders& operator=(const Shaders&) = delete;
    ~Shaders() { release(); }
    [[nodiscard]] bool load(SDL_Renderer* renderer, std::span<const FragmentShader> programs);
    void release();
    void swap(Shaders& other);
    bool accelerated() const;

  private:
    friend class Presenter;
    struct Data;
    Data* data_ = nullptr;
    bool validate(SDL_Renderer* renderer, std::span<const Material> materials) const;
    bool texture_ready(SDL_Texture* texture) const;
#ifdef RIFT_SDL_DIRECT
    bool submit(std::span<const Batch> batches, std::span<const Material> materials,
                std::span<SDL_Texture* const> textures, float scale,
                std::span<const SDL_Vertex> vertices) const;
#ifdef RIFT_SDL_GLES
    bool finish() const;
#endif
#else
    bool bind(SDL_Texture* texture, const Material* material, float scale) const;
#endif
};

// Borrows the renderer and textures for the duration of draw(). Use with a
// full-target, unscaled SDL_Renderer. Page n maps to textures[n - 1].
class Presenter final {
  public:
    static constexpr size_t chunk = 2048;
    Presenter();
    [[nodiscard]] bool draw(SDL_Renderer* renderer, View view, std::span<SDL_Texture* const> textures,
                            float scale, const Shaders* shaders = nullptr);
    Stats stats() const { return stats_; }

  private:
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
