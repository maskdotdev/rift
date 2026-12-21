#pragma once
#include <array>
#include <cstdio>
#include <rift/client.hpp>
#include <rift/sdl.hpp>

namespace rift::sdl {
class Textures final {
  public:
    Textures() = default;
    Textures(const Textures&) = delete;
    Textures& operator=(const Textures&) = delete;
    ~Textures() { release(); }
    std::span<SDL_Texture* const> pages() const { return {textures_.data(), count_}; }
    void swap(Textures& other) {
        textures_.swap(other.textures_);
        std::swap(count_, other.count_);
    }
    void release() {
        for (auto& page : textures_) {
            if (page) {
                SDL_DestroyTexture(page);
            }
            page = nullptr;
        }
        count_ = 0;
    }
    bool load(SDL_Renderer* renderer, const char* directory, std::span<const TexturePage> pages) {
        if (!renderer || !directory || pages.size() > page_limit) {
            return SDL_SetError("invalid renderer, asset root or page count");
        }
        // A failed reload leaves the existing set untouched.
        Textures next;
        if (!next.load_pages(renderer, directory, pages)) {
            return false;
        }
        textures_.swap(next.textures_);
        count_ = pages.size();
        return true;
    }

  private:
    std::array<SDL_Texture*, page_limit> textures_{};
    size_t count_ = 0;
    bool load_pages(SDL_Renderer* renderer, const char* directory, std::span<const TexturePage> pages) {
        for (size_t i = 0; i < pages.size(); ++i) {
            const auto& spec = pages[i];
            if (!spec.filename || !spec.filename[0] || spec.width < 1 || spec.height < 1 ||
                spec.width > 16384 || spec.height > 16384 ||
                (spec.filter != TextureFilter::linear && spec.filter != TextureFilter::nearest)) {
                return SDL_SetError("invalid Rift texture specification");
            }
            char path[2048];
            const auto n = std::snprintf(path, sizeof path, "%s%s", directory, spec.filename);
            if (n < 0 || size_t(n) >= sizeof path) {
                return SDL_SetError("asset path too long");
            }
            SDL_Surface* image = SDL_LoadPNG(path);
            if (!image) {
                return false;
            }
            const bool valid = image->w == spec.width && image->h == spec.height;
            if (!valid) {
                SDL_DestroySurface(image);
                return SDL_SetError("incompatible asset dimensions for %s", path);
            }
            auto& page = textures_[i];
            page = SDL_CreateTextureFromSurface(renderer, image);
            SDL_DestroySurface(image);
            const auto filter = spec.filter == TextureFilter::nearest ? SDL_SCALEMODE_NEAREST
                                                                      : SDL_SCALEMODE_LINEAR;
            if (!page || !SDL_SetTextureBlendMode(page, SDL_BLENDMODE_BLEND) ||
                !SDL_SetTextureScaleMode(page, filter)) {
                return false;
            }
        }
        return true;
    }
};
// A native game can supply additional renderer-owned pages between composing
// and drawing. The returned span and its textures must live through the draw.
// Never replace a page used by the published view with a different image.
template <typename App>
std::span<SDL_Texture* const> draw_pages(App& app, SDL_Renderer* renderer,
                                         std::span<SDL_Texture* const> fixed) {
    if constexpr (requires { app.texture_pages(renderer, fixed); }) {
        static_assert(requires { app.release_textures(); });
        return app.texture_pages(renderer, fixed);
    } else {
        return fixed;
    }
}

// The renderer is still alive. Called before reset and before shutdown.
template <typename App> void release_pages(App& app) {
    if constexpr (requires { app.release_textures(); }) {
        app.release_textures();
    }
}
inline bool present(rift::sdl::Presenter& painter, SDL_Renderer* renderer, const Textures& textures,
                    rift::View view, float scale) {
    return SDL_SetRenderDrawColor(renderer, 6, 18, 22, 255) && SDL_RenderClear(renderer) &&
           painter.draw(renderer, view, textures.pages(), scale) && SDL_RenderPresent(renderer);
}
} // namespace rift::sdl
