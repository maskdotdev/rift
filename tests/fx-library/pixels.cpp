// Render with the same texture loader, draw path and software renderer as
// the CLI. Compare pixels within this run so the gate is portable across SDLs.
#include "../pixel-fx/check.hpp"
#include "project.hpp"
#include <algorithm>
#include <cstring>
#include <memory>
#include <rift/textures.hpp>

namespace {
using namespace project;
using namespace rift;
void verify(int width, int height) {
    auto* screen = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
    CHECK(screen);
    auto* sw = SDL_CreateSoftwareRenderer(screen);
    CHECK(sw);
    sdl::Textures atlas;
    CHECK(atlas.load(sw, FX_ASSETS, pages));
    auto painter = std::make_unique<sdl::Presenter>();
    auto game = std::make_unique<App>();
    const auto port = viewport(width, height);
    const auto bytes = size_t(width) * 4;
    auto reference = std::make_unique<uint8_t[]>(bytes * size_t(height));
    auto draw = [&] {
        CHECK(game->render(port) == Error::ok && !game->counts.omitted);
        CHECK(sdl::present(*painter, sw, atlas, game->ui.view(), port.scale));
    };
    auto row = [&](int y) { return static_cast<uint8_t*>(screen->pixels) + y * screen->pitch; };
    auto equal = [&] {
        for (int y = 0; y < height; ++y) {
            if (std::memcmp(reference.get() + bytes * size_t(y), row(y), bytes)) {
                return false;
            }
        }
        return true;
    };
    for (uint32_t i = 0; i < std::size(moves); ++i) {
        for (uint32_t load = 0; load < std::size(loads); ++load) {
            // Hide the controls so a changed string or swatch cannot mask a missing effect.
            const uint32_t age = moves[i].peak;
            game->model = {.selected = i,
                           .time_ms = age,
                           .wind = age,
                           .load = load,
                           .paused = true,
                           .tour = false,
                           .mirror = bool(i & 1),
                           .cinema = true};
            draw();
            CHECK(game->counts.marks > 0);
            for (int y = 0; y < height; ++y) {
                std::memcpy(reference.get() + bytes * size_t(y), row(y), bytes);
            }
            game->advance(317);
            draw();
            CHECK(equal());
            game->model.palette = game->model.kind() == Kind::dodge ? 1 : 2;
            draw();
            if (equal()) {
                std::fprintf(stderr, "%s load %u did not change at line %d\n", moves[i].id, load,
                             __LINE__);
                std::abort();
            }
            game->model.palette = 0;
            draw();
            CHECK(equal());
            game->model.time_ms = game->model.wind = 0;
            game->model.paused = false;
            for (uint32_t ms = 0; ms < age; ms += 17) {
                game->advance(std::min(17u, age - ms));
            }
            draw();
            CHECK(equal());
            game->model.mirror = !game->model.mirror;
            draw();
            if (equal()) {
                std::fprintf(stderr, "%s load %u did not change at line %d\n", moves[i].id, load,
                             __LINE__);
                std::abort();
            }
        }
    }
    atlas.release();
    SDL_DestroyRenderer(sw);
    SDL_DestroySurface(screen);
}
} // namespace
int main() {
    verify(320, 568);
    verify(640, 360);

    std::puts("300 software poses, pause, palette, mirrored and replay pixels passed.");
}
