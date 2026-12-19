#pragma once
// The benchmark and reel share the same SDL target and draw path. Only the
// caller chooses how many pixels to read and what to include in the timing.
#include "project.hpp"
#include <rift/textures.hpp>

namespace lab {
class Offscreen final {
  public:
    bool open(int width, int height) {
        if (!SDL_Init(SDL_INIT_VIDEO) ||
            !SDL_CreateWindowAndRenderer("Rift Lab", width, height, SDL_WINDOW_HIDDEN, &window_,
                                         &renderer_)) {
            return false;
        }
        target_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET,
                                    width, height);
        return target_ && textures_.load(renderer_, RIFT_SOURCE_ASSETS, project::pages) &&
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

    bool submit(rift::View view, float scale) {
        return SDL_RenderClear(renderer_) && painter_.draw(renderer_, view, textures_.pages(), scale) &&
               SDL_FlushRenderer(renderer_);
    }
    [[nodiscard]] SDL_Surface* read(const SDL_Rect* region) const {
        return SDL_RenderReadPixels(renderer_, region);
    }
    const char* name() const { return SDL_GetRendererName(renderer_); }
    uint32_t draws() const { return painter_.stats().draws; }

  private:
    rift::sdl::Presenter painter_;
    rift::sdl::Textures textures_;
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* target_ = nullptr;
};
} // namespace lab
