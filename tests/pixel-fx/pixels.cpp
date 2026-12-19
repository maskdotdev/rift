#include "check.hpp"
#include "project.hpp"

#include <cstring>
#include <memory>
#include <rift/textures.hpp>

namespace {
using namespace rift;
using namespace project;
void verify(int width, int height) {
    const auto port = viewport(width, height);
    const auto bytes = size_t(width) * 4;
    const auto copy = std::make_unique<uint8_t[]>(bytes * size_t(height));
    auto* target = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
    CHECK(target);
    auto* renderer = SDL_CreateSoftwareRenderer(target);
    CHECK(renderer);
    sdl::Textures textures;
    CHECK(textures.load(renderer, RIFT_SOURCE_ASSETS, pages));
    auto painter = std::make_unique<sdl::Presenter>();
    auto game = std::make_unique<App>();
    auto draw = [&] {
        CHECK(game->render(port) == Error::ok && !game->counts.omitted);
        CHECK(sdl::present(*painter, renderer, textures, game->ui.view(), port.scale));
    };
    auto row = [&](int i) { return static_cast<uint8_t*>(target->pixels) + target->pitch * i; };
    auto same = [&] {
        for (int y = 0; y < height; ++y) {
            if (std::memcmp(row(y), copy.get() + bytes * size_t(y), bytes)) {
                return false;
            }
        }
        return true;
    };
    for (uint32_t i = 0; i < 3; ++i) {
        for (uint32_t age : {288u, 593u, 884u, 1632u}) {
            game->model = {i, age, 41, i, i, true, true};
            draw();
            for (int y = 0; y < height; ++y) {
                std::memcpy(copy.get() + bytes * size_t(y), row(y), bytes);
            }
            game->advance(550);
            draw();
            CHECK(same());
            ++game->model.seed;
            draw();
            CHECK(!same());
            --game->model.seed;
            game->model.time_ms = 0;
            game->model.paused = false;
            for (uint32_t ms = 0; ms < age; ms += 17) {
                game->advance(std::min(17u, age - ms));
            }
            draw();
            CHECK(same());
        }
    }
    textures.release();
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(target);
}
} // namespace
int main() {
    verify(390, 720);
    verify(760, 560);
    verify(1280, 720);
    std::puts("36 software frames: exact pause, seed divergence and partitioned replay");
}
