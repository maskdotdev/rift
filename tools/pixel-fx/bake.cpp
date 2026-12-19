// Run from the Rift root. See docs/pixel-fx.md for the full build command.
#include "figures.hpp"
#include "lettering.hpp"
#include "shrine.hpp"
#include "valley.hpp"

int main(int argc, char** argv) {
    using namespace art;
    if (argc != 2) {
        std::fputs("usage: fx_bake destination.png\n", stderr);
        return 2;
    }
    page = SDL_CreateSurface(page_w, page_h, SDL_PIXELFORMAT_RGBA32);
    if (!page) {
        std::fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }
    valley();
    steps();
    ruins();
    foreground();
    icons();
    lettering();
    const bool ok = SDL_SavePNG(page, argv[1]);
    SDL_DestroySurface(page);
    return ok ? 0 : 1;
}
