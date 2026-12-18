#pragma once
#include <rift/textures.hpp>

#include <cstdio>
#include <memory>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace rift::tools {
// A trace owns one software renderer for its entire capture. Stream bytes
// directly to the encoder with pipe backpressure. Never retain a second frame.
class Raster final {
  public:
    bool open(int width, int height, std::span<const TexturePage> pages) {
        surface_.reset(SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32));
        if (!surface_) {
            return false;
        }
        renderer_.reset(SDL_CreateSoftwareRenderer(surface_.get()));
        return renderer_ && textures_.load(renderer_.get(), RIFT_SOURCE_ASSETS, pages);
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
        return sdl::present(painter_, renderer_.get(), textures_, frame, scale);
    }

    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface_{nullptr, SDL_DestroySurface};
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer_{nullptr,
                                                                            SDL_DestroyRenderer};
    sdl::Textures textures_;
    sdl::Presenter painter_;
};
} // namespace rift::tools
