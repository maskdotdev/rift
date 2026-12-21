// Optional release measurement. A readback serializes CPU and GPU work.
#include "project.hpp"
#include <rift/textures.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <memory>
#include <string_view>

namespace {
using namespace rift;
using Clock = std::chrono::steady_clock;
constexpr size_t samples = 600, warmup = 60;
struct Profile {
    std::string_view name;
    int width, height;
    float density;
};
constexpr Profile profiles[]{{"720p", 1280, 720, 1},
                             {"1080p", 1920, 1080, 1},
                             {"1440p", 2560, 1440, 1},
                             {"portrait", 1206, 2622, 3},
                             {"landscape", 2622, 1206, 3}};

struct Timing {
    double frame, submit, total;
};

#ifdef RIFT_PRISM_BENCH
constexpr auto scene = "prism";
bool step(project::App& app, std::string_view mode, size_t n) {
    // Six equal, consecutive segments in the measured interval. The
    // unshaded reference receives exactly the same inputs and geometry.
    app.model.original = false;
    app.advance(uint32_t((n + 1) * 1000 / 60 - n * 1000 / 60));
    if (mode != "ambient" && n >= warmup) {
        const auto frame = n - warmup;
        constexpr auto segment = samples / std::size(project::effects);
        static_assert(segment * std::size(project::effects) == samples);
        if (frame % segment == 0 &&
            (!app.shortcut(Shortcut(size_t(Shortcut::slot1) + frame / segment)) ||
             (frame && (!app.accelerator('D') || !app.accelerator('T'))))) {
            return false;
        }
        if (frame % 120 == 0 && !app.accelerator('F')) {
            return false;
        }
    }
    app.model.original = mode == "original";
    app.model.water = mode != "still";
    app.model.lights = mode != "unlit";
    return true;
}
#else
constexpr auto scene = "moonwake";
bool step(project::App& app, std::string_view mode, size_t n) {
    // Ambient keeps the water moving without casts or companion changes.
    app.model.compare = false;
    app.advance(uint32_t((n + 1) * 1000 / 60 - n * 1000 / 60));
    if (mode != "ambient" && n % 120 == 0 && !app.accelerator('F')) {
        return false;
    }
    if (mode != "ambient" && n % 200 == 0 &&
        (!app.shortcut(Shortcut::slot3) || !app.shortcut(Shortcut::slot4))) {
        return false;
    }
    // Cast and aura inputs leave comparison mode in the interactive app.
    app.model.compare = mode == "original";
    app.model.water = mode != "still";
    app.model.light = mode != "unlit";
    return true;
}
#endif

bool measure(SDL_Renderer* renderer, std::string_view mode, const Profile& profile) {
    const int width = profile.width, height = profile.height;
    auto app = std::make_unique<project::App>();
    auto presenter = std::make_unique<sdl::Presenter>();
    sdl::Textures textures;
    if (!textures.load(renderer, RIFT_SOURCE_ASSETS, project::pages, project::App::shaders) ||
        !textures.shaders().accelerated()) {
        return false;
    }
    std::array<Timing, samples> times{};
    std::array<Batch, batch_limit> batches{};
    const auto port = project::viewport(width, height, {}, profile.density);
    if (app->render(port) != Error::ok) {
        return SDL_SetError("initial frame rejected");
    }
    const SDL_Rect pixel{width / 2, height * 3 / 5, 1, 1};
    size_t draws = 0, quads = 0, over60 = 0, over120 = 0;
    for (size_t n = 0; n < warmup + samples; ++n) {
        const auto before = Clock::now();
        if (!step(*app, mode, n)) {
            return SDL_SetError("input failed");
        }
        if (app->render(port) != Error::ok) {
            return SDL_SetError("frame rejected");
        }
        const auto built = Clock::now();
        auto view = app->ui.view();
        // Unlike the Original button, this diagnostic preserves every vertex,
        // texture and batch boundary. Never change the published display list.
        if (mode == "unshaded") {
            auto copy = std::span(batches).first(view.batches.size());
            std::copy(view.batches.begin(), view.batches.end(), copy.begin());
            for (auto& batch : copy) {
                batch.material = 0;
            }
            view.batches = copy;
            view.materials = {};
        }
        const auto render = Clock::now();
        if (!SDL_RenderClear(renderer) ||
            !presenter->draw(renderer, view, textures.pages(), port.scale, &textures.shaders()) ||
            !SDL_FlushRenderer(renderer)) {
            return false;
        }
        const auto submitted = Clock::now();
        auto* readback = SDL_RenderReadPixels(renderer, &pixel);
        if (!readback) {
            return false;
        }
        SDL_DestroySurface(readback);
        const auto end = Clock::now();
        if (n >= warmup) {
            const auto us = [](auto delta) {
                return std::chrono::duration<double, std::micro>(delta).count();
            };
            const double total = us(built - before) + us(end - render);
            times[n - warmup] = {us(built - before), us(submitted - render), total};
            over60 += total > 1e6 / 60;
            over120 += total > 1e6 / 120;
            draws += presenter->stats().draws;
            quads += presenter->stats().quads;
        }
        if (!SDL_RenderPresent(renderer)) {
            return false;
        }
    }
    const auto metric = [&](const char* name, double Timing::* field) {
        std::sort(times.begin(), times.end(), [=](Timing a, Timing b) { return a.*field < b.*field; });
        const auto p = [&](size_t percentile) { return times[samples * percentile / 100 - 1].*field; };
        std::printf(",\"%s\":{\"p50_us\":%.3f,\"p95_us\":%.3f,\"p99_us\":%.3f,\"max_us\":%.3f}", name,
                    p(50), p(95), p(99), times.back().*field);
    };
    size_t bytes = 0;
    for (const auto& page : project::pages) {
        bytes += size_t(page.width) * size_t(page.height) * 4;
    }
    std::printf("{\"driver\":\"%s\",\"workload\":\"%s_%dx%d\",\"mode\":\"%s\","
                "\"samples\":%zu,\"warmup\":%zu,\"app_bytes\":%zu,\"presenter_bytes\":%zu,"
                "\"rgba_page_bytes\":%zu,\"draws_total\":%zu,\"quads_total\":%zu,"
                "\"over_60hz_budget\":%zu,\"over_120hz_budget\":%zu",
                SDL_GetGPUDeviceDriver(SDL_GetGPURendererDevice(renderer)), scene, width, height,
                mode.data(), samples, warmup, sizeof(project::App), sizeof(sdl::Presenter), bytes,
                draws, quads, over60, over120);
    std::printf(",\"density\":%.2f,\"scale\":%.4f", double(profile.density), double(port.scale));
    metric("model_and_display_list", &Timing::frame);
    metric("submission_and_flush", &Timing::submit);
    metric("total_with_one_pixel_readback", &Timing::total);
    std::puts("}");
    return true;
}
} // namespace

int main(int argc, char** argv) {
    const std::string_view mode = argc > 1 ? argv[1] : "full";
    const std::string_view size = argc > 2 ? argv[2] : "720p";
    const auto* profile = std::find_if(std::begin(profiles), std::end(profiles),
                                       [&](const Profile& p) { return p.name == size; });
    if (argc > 3 ||
        (mode != "full" && mode != "original" && mode != "unshaded" && mode != "still" &&
         mode != "unlit" && mode != "ambient") ||
        profile == std::end(profiles)) {
        std::fprintf(stderr,
                     "usage: %s [full|ambient|original|unshaded|still|unlit] "
                     "[720p|1080p|1440p|portrait|landscape]\n",
                     argv[0]);
        return 2;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }
    auto* renderer = SDL_CreateGPURenderer(nullptr, nullptr);
    auto* target = renderer
                       ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET,
                                           profile->width, profile->height)
                       : nullptr;
    const bool ok =
        target && SDL_SetRenderTarget(renderer, target) && measure(renderer, mode, *profile);
    if (!ok) {
        std::fprintf(stderr, "%s GPU: %s\n", scene, SDL_GetError());
    }
    if (target) {
        SDL_SetRenderTarget(renderer, nullptr);
        SDL_DestroyTexture(target);
    }
    if (renderer) {
        SDL_DestroyRenderer(renderer);
    }
    SDL_Quit();
    return ok ? 0 : 1;
}
