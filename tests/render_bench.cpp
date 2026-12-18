#include "project.hpp"
#include <rift/textures.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>

namespace {
using namespace rift;
using namespace ruins;
using rift::sdl::Textures;
using Clock = std::chrono::steady_clock;
constexpr size_t samples = 500;
struct Sample {
    double build, submit, complete;
};

bool render(SDL_Renderer* renderer, Textures& textures, SDL_Texture* target) {
    auto painter = std::make_unique<rift::sdl::Presenter>();
    auto app = std::make_unique<App>();
    app->model.page = Page::pack;
    const auto v = viewport(1280, 720);
    if (!SDL_SetRenderTarget(renderer, target)) {
        return false;
    }
    std::array<Sample, samples> data{};
    for (size_t n = 0; n < samples + 50; ++n) {
        app->model.selected = uint16_t(n % std::size(items));
        const auto start = Clock::now();
        if (app->render(v) != Error::ok) {
            return SDL_SetError("benchmark frame rejected");
        }
        const auto built = Clock::now();
        if (!SDL_RenderClear(renderer) ||
            !painter->draw(renderer, app->ui.view(), textures.pages(), v.scale) ||
            !SDL_FlushRenderer(renderer)) {
            return false;
        }
        const auto submitted = Clock::now();
        // Reading the current target makes this a serialized GPU workload.
        // Include the one-pixel transfer, exclude display scanout and vsync.
        const SDL_Rect point{982, 289, 1, 1};
        auto* pixel = SDL_RenderReadPixels(renderer, &point);
        if (!pixel) {
            return false;
        }
        SDL_DestroySurface(pixel);
        const auto finished = Clock::now();
        const auto us = [](auto t) { return std::chrono::duration<double, std::micro>(t).count(); };
        if (n >= 50) {
            data[n - 50] = {us(built - start), us(submitted - built), us(finished - start)};
        }
    }
    if (!SDL_SetRenderTarget(renderer, nullptr)) {
        return false;
    }
    std::printf("{\"renderer\":\"%s\",\"workload\":\"inventory_1280x720_offscreen\","
                "\"samples\":%zu,\"draws\":%u,\"quads\":%u,",
                SDL_GetRendererName(renderer), samples, painter->stats().draws, painter->stats().quads);
    auto print = [&](const char* name, double Sample::* field) {
        std::sort(data.begin(), data.end(), [=](Sample a, Sample b) { return a.*field < b.*field; });
        std::printf("\"%s\":{\"p50_us\":%.3f,\"p95_us\":%.3f,\"p99_us\":%.3f,\"max_us\":%.3f}", name,
                    data[249].*field, data[474].*field, data[494].*field, data.back().*field);
    };
    print("build", &Sample::build);
    std::putchar(',');
    print("submit", &Sample::submit);
    std::putchar(',');
    print("total_including_readback", &Sample::complete);
    std::puts("}");
    return true;
}
} // namespace

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return 1;
    }
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!SDL_CreateWindowAndRenderer("Rift GPU test", 1280, 720, SDL_WINDOW_HIDDEN, &window,
                                     &renderer)) {
        return 1;
    }
    SDL_Texture* target =
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, 1280, 720);
    Textures textures;
    const bool ok = target && textures.load(renderer, RIFT_SOURCE_ASSETS, project::pages) &&
                    render(renderer, textures, target);
    if (!ok) {
        std::fprintf(stderr, "render_bench: %s\n", SDL_GetError());
    }
    textures.release();
    if (target) {
        SDL_DestroyTexture(target);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return ok ? 0 : 1;
}
