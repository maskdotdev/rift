#include "actors.hpp"
#include "emblems.hpp"
#include "scenery.hpp"
#include <SDL3/SDL.h>
#include <cstdio>

int main(int argc, char** argv) {
    if (argc != 2) {
        return 2;
    }
    art::starfall::backdrop();
    art::starfall::actors();
    art::starfall::emblems();
    static_assert(sizeof(art::Texel) == 4);
    auto* surface = SDL_CreateSurfaceFrom(art::width, art::height, SDL_PIXELFORMAT_RGBA32, art::image,
                                          art::width * 4);
    if (!surface) {
        return 1;
    }
    const bool saved = SDL_SavePNG(surface, argv[1]);
    if (!saved) {
        std::fprintf(stderr, "%s\n", SDL_GetError());
    }
    SDL_DestroySurface(surface);
    return saved ? 0 : 1;
}
