#pragma once
#include <rift/textures.hpp>

#include <cstdio>
#include <memory>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace rift::tools {
// A trace owns one renderer for its entire capture. Stream bytes
// directly to the encoder with pipe backpressure. Never retain a second frame.
class Raster final {
  public:
    bool open(int width, int height, std::span<const TexturePage> pages,
              std::span<const FragmentShader> shaders = {}, bool gpu = false) {
        if (gpu) {
            video_.active = SDL_InitSubSystem(SDL_INIT_VIDEO);
            if (!video_.active) {
                return false;
            }
            renderer_.reset(SDL_CreateGPURenderer(nullptr, nullptr));
            if (!renderer_) {
                return false;
            }
            target_.reset(SDL_CreateTexture(renderer_.get(), SDL_PIXELFORMAT_RGBA32,
                                            SDL_TEXTUREACCESS_TARGET, width, height));
            if (!target_ || !SDL_SetRenderTarget(renderer_.get(), target_.get())) {
                return false;
            }
        } else {
            surface_.reset(SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32));
            if (!surface_) {
                return false;
            }
            renderer_.reset(SDL_CreateSoftwareRenderer(surface_.get()));
        }
        return renderer_ && textures_.load(renderer_.get(), RIFT_SOURCE_ASSETS, pages, shaders);
    }

    bool save(View frame, float scale, const char* path) {
        return draw(frame, scale) && SDL_SavePNG(surface_.get(), path);
    }

    bool stream(View frame, float scale) {
        if (!draw(frame, scale)) {
            return false;
        }
        const auto& s = *surface_;
        const auto bytes = size_t(s.w) * 4;
        const auto* row = static_cast<const uint8_t*>(s.pixels);
        for (int y = 0; y < s.h; ++y) {
            if (std::fwrite(row, 1, bytes, stdout) != bytes) {
                return SDL_SetError("encoder pipe closed");
            }
            row += s.pitch;
        }
        return true;
    }

  private:
    bool draw(View frame, float scale) {
        auto* renderer = renderer_.get();
        if (!target_) {
            return sdl::present(painter_, renderer, textures_, frame, scale);
        }
        if (!SDL_SetRenderDrawColor(renderer, 6, 18, 22, 255) || !SDL_RenderClear(renderer) ||
            !painter_.draw(renderer, frame, textures_.pages(), scale, &textures_.shaders())) {
            return false;
        }
        surface_.reset(SDL_RenderReadPixels(renderer, nullptr));
        if (surface_ && surface_->format != SDL_PIXELFORMAT_RGBA32) {
            surface_.reset(SDL_ConvertSurface(surface_.get(), SDL_PIXELFORMAT_RGBA32));
        }
        return surface_ && SDL_RenderPresent(renderer);
    }

    struct Video {
        bool active = false;
        ~Video() {
            if (active) {
                SDL_QuitSubSystem(SDL_INIT_VIDEO);
            }
        }
    } video_;
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface_{nullptr, SDL_DestroySurface};
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer_{nullptr,
                                                                            SDL_DestroyRenderer};
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> target_{nullptr, SDL_DestroyTexture};
    sdl::Textures textures_;
    sdl::Presenter painter_;
};
} // namespace rift::tools
