#pragma once
// Independent of the Lab. Use the same SDL texture loader and presenter as play.
#include "project.hpp"
#include <atomic>
#include <rift/textures.hpp>

namespace measure {
inline std::atomic<uint64_t> requests{0};
inline SDL_malloc_func allocate;
inline SDL_calloc_func zeroed;
inline SDL_realloc_func resize;
inline SDL_free_func release;

inline bool count_sdl() {
    SDL_GetOriginalMemoryFunctions(&allocate, &zeroed, &resize, &release);
    return SDL_SetMemoryFunctions(
        [](size_t n) {
            requests.fetch_add(1, std::memory_order_relaxed);
            return allocate(n);
        },
        [](size_t n, size_t size) {
            requests.fetch_add(1, std::memory_order_relaxed);
            return zeroed(n, size);
        },
        [](void* p, size_t n) {
            requests.fetch_add(1, std::memory_order_relaxed);
            return resize(p, n);
        },
        release);
}

class Offscreen final {
  public:
    bool open(int width, int height) {
        if (!count_sdl() || !SDL_Init(SDL_INIT_VIDEO) ||
            !SDL_CreateWindowAndRenderer("Spellwell profiling", width, height, SDL_WINDOW_HIDDEN,
                                         &window_, &renderer_)) {
            return false;
        }
        target_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET,
                                    width, height);
        return target_ && textures_.load(renderer_, FX_ASSETS, project::pages) &&
               SDL_SetRenderTarget(renderer_, target_);
    }
    ~Offscreen() {
        textures_.release();
        if (target_) {
            SDL_SetRenderTarget(renderer_, nullptr);
            SDL_DestroyTexture(target_);
        }
        if (renderer_) {
            SDL_DestroyRenderer(renderer_);
        }
        if (window_) {
            SDL_DestroyWindow(window_);
        }
        SDL_Quit();
    }
    const char* name() const { return SDL_GetRendererName(renderer_); }
    bool submit(rift::View view, float scale) {
        return SDL_RenderClear(renderer_) &&
               presenter_.draw(renderer_, view, textures_.pages(), scale) &&
               SDL_FlushRenderer(renderer_);
    }
    bool read(const SDL_Rect* region, const char* path = nullptr) {
        auto* surface = SDL_RenderReadPixels(renderer_, region);
        const bool ok = surface && (!path || SDL_SavePNG(surface, path));
        if (surface) {
            SDL_DestroySurface(surface);
        }
        return ok;
    }
    uint32_t draws() const { return presenter_.stats().draws; }

  private:
    rift::sdl::Presenter presenter_;
    rift::sdl::Textures textures_;
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* target_ = nullptr;
};
} // namespace measure
