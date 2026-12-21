#pragma once

#include "api.hpp"
#include <rift/textures.hpp>

namespace rift::live {
class Module final {
  public:
    Module() = default;
    ~Module();
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;
    bool open(uint32_t generation);
    void swap(Module& other);
    Ui& ui() { return api_->ui(data_); }
    std::span<const TexturePage> pages() const { return api_->pages(); }
    std::span<const FragmentShader> shaders() const { return api_->shaders(); }
    Viewport viewport(int w, int h, Insets edges, float density) {
        return api_->viewport(w, h, edges, density);
    }
    Error render(Viewport v, bool measure = false) { return api_->render(data_, v, measure); }
    void presented(bool interrupted) { api_->presented(data_, interrupted); }
    bool input(Event e) { return api_->input(data_, e); }
    bool shortcut(Shortcut k) { return api_->shortcut(data_, k); }
    bool accelerator(char letter) { return api_->accelerator(data_, letter); }
    bool animating() const { return api_->animating(data_); }
    void advance(uint32_t ms) { api_->advance(data_, ms); }
    bool textures(sdl::Textures& target, SDL_Renderer* renderer) const;
    bool save(reload::State& state) { return api_->save(data_, state); }
    bool restore(const reload::State& state) { return api_->restore(data_, state); }
    bool tap(std::string_view name) { return api_->tap(data_, name); }
    const char* inspect(float scale) { return api_->inspect(data_, scale); }
    uint32_t generation() const { return generation_; }

  private:
    SDL_SharedObject* object_ = nullptr;
    const Api* api_ = nullptr;
    void* data_ = nullptr;
    uint32_t generation_ = 0;
};

struct Display {
    int width, height;
    Insets edges;
    float density;
};

class Control final {
  public:
    bool start(Module& game);
    // Poll on the main thread between frames. Only a fully prepared candidate
    // may replace the live game. A request is answered after the next paint.
    bool poll(Module& game, SDL_Renderer* renderer, sdl::Presenter& painter, sdl::Textures& textures,
              Display display, bool& switched);
    void capture(SDL_Renderer* renderer);
    [[nodiscard]] bool presented(Module& game, float scale);
    bool manual_clock = false;
    bool quit = false;

  private:
    bool replace(Module& game, SDL_Renderer* renderer, sdl::Presenter& painter, sdl::Textures& textures,
                 Display display);
    uint32_t attempted_ = 0, reported_ = 0;
    const char* failure_ = "";
    uint64_t next_poll_ = 0;
    std::array<char, 33> request_{};
    bool capture_ = false, ok_ = false;
};
} // namespace rift::live
