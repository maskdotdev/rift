#include "duel.hpp"
#include "insignia.hpp"
#include "pass.hpp"
#include <SDL3/SDL.h>
#include <cstdio>

int main(int argc, char** argv) {
    if (argc != 2) {
        return 2;
    }
    art::pass();
    art::heroes();
    art::sentinels();
    art::insignia();
    static_assert(sizeof(art::Texel) == 4);
    auto* surface = SDL_CreateSurfaceFrom(art::width, art::height, SDL_PIXELFORMAT_RGBA32, art::image,
                                          art::width * 4);
    if (!surface) {
        return 1;
    }
    const bool ok = SDL_SavePNG(surface, argv[1]);
    if (!ok) {
        std::fprintf(stderr, "%s\n", SDL_GetError());
    }
    SDL_DestroySurface(surface);
    return !ok;
}
