#include "paint.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <rift/textures.hpp>

#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "line %d: %s (%s)\n", __LINE__, #__VA_ARGS__, SDL_GetError());        \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

namespace {
using namespace rift;
// Compare only the scene. The selected control and the batch counters in
// the interactive overlay are supposed to differ.
void compare(int width, int height) {
    const auto bytes = size_t(width) * 4;
    auto reference = std::make_unique<unsigned char[]>(bytes * size_t(height));
    auto surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
    CHECK(surface);
    auto renderer = SDL_CreateSoftwareRenderer(surface);
    CHECK(renderer);
    sdl::Textures textures;
    CHECK(textures.load(renderer, RIFT_SOURCE_ASSETS, project::pages));
    auto painter = std::make_unique<sdl::Presenter>();
    auto ui = std::make_unique<Ui>();
    project::Model m;
    m.mode = project::Mode::loom;
    const Rect region{0, 0, float(width), float(height)};
    const auto compare_pixels = [&](bool save) {
        size_t changed = 0;
        for (int y = 0; y < height; ++y) {
            auto* original = reference.get() + size_t(y) * bytes;
            const auto* current =
                static_cast<const unsigned char*>(surface->pixels) + y * surface->pitch;
            if (save) {
                std::memcpy(original, current, bytes);
            } else {
                for (size_t x = 0; x < bytes; x += 4) {
                    changed += std::memcmp(original + x, current + x, 4) != 0;
                }
            }
        }
        return changed;
    };
    for (uint32_t tick : {0u, 1440u, 3427u, 72166u}) {
        m.time_ms = tick;
        for (uint32_t level = 0; level < 3; ++level) {
            m.loads[size_t(m.mode)] = level;
            CHECK(ui->begin(region, 1, project::paint::white) == Error::ok);
            project::paint::loom(*ui, m, region);
            CHECK(ui->finish() == Error::ok);
            CHECK(ui->view().quads.size() == 8193);
            CHECK(ui->view().batches.size() == m.workload() + 1);
            CHECK(sdl::present(*painter, renderer, textures, ui->view(), 1));
            CHECK(painter->stats().draws == std::max(4u, m.workload()) + 1);
            CHECK(compare_pixels(level == 0) == 0);
        }
    }
    // Two draws at a fixed pose must agree exactly. Moving time forward and
    // changing only the style must both change pixels inside the scene.
    const auto motion = [&](project::Mode mode, auto draw) {
        m.mode = mode;
        m.loads[size_t(mode)] = 2;
        const auto differences = [&](uint32_t time, uint32_t blend, bool save = false) {
            m.time_ms = time;
            m.blend_ms = blend;
            CHECK(ui->begin(region, 1, project::paint::white) == Error::ok);
            draw(*ui, m, region);
            CHECK(ui->finish() == Error::ok);
            CHECK(sdl::present(*painter, renderer, textures, ui->view(), 1));
            return compare_pixels(save);
        };
        const auto minimum = size_t(width) * size_t(height) / 200;
        differences(1234, 0, true);
        CHECK(differences(1234, 0) == 0);
        CHECK(differences(1734, 0) > minimum);
        CHECK(differences(1234, project::transition_ms) > minimum);
    };
    motion(project::Mode::pond, project::paint::pond);
    motion(project::Mode::city, project::paint::city);
    motion(project::Mode::flare, project::paint::flare);
    textures.release();
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
}
} // namespace
int main() {
    compare(831, 506);
    compare(362, 477);
    compare(530, 212);
}
