#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL_main.h>

#include "project.hpp"
#include <rift/textures.hpp>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif
#include <rift/inbox.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

namespace {
using ProjectClient = rift::Client<project::App>;
using namespace rift;
struct Runtime final {
    ProjectClient client;
    project::App& app = client.app;
    rift::sdl::Presenter painter;
    rift::sdl::Inbox inbox;
    rift::sdl::Events events;
    rift::sdl::Textures textures;
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Gamepad* pad = nullptr;
    Viewport port{};
    int w = 0, h = 0;
    uint64_t last_ms = 0;
    bool dirty = true, paused = false, reset_pending = false;
    const char* snapshot = nullptr;
    bool load();
    void controllers();
    bool resize();
    bool handle(const SDL_Event& event);
    bool iterate();
    ~Runtime() {
        if (pad) {
            SDL_CloseGamepad(pad);
        }
        textures.release();
        if (renderer) {
            SDL_DestroyRenderer(renderer);
        }
        if (window) {
            SDL_DestroyWindow(window);
        }
    }
};

bool Runtime::load() {
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    return textures.load(renderer, "assets/", project::pages);
#else
    const auto* base = SDL_GetBasePath();
    if (!base) {
        return false;
    }
    char path[2048];
    const int n = std::snprintf(path, sizeof path, "%sassets/", base);
    if (n < 0 || size_t(n) >= sizeof path) {
        return SDL_SetError("asset root too long");
    }
    return textures.load(renderer, path, project::pages);
#endif
}
void Runtime::controllers() {
    if (pad && SDL_GamepadConnected(pad)) {
        return;
    }
    if (pad) {
        SDL_CloseGamepad(pad);
    }
    pad = nullptr;
    int count = 0;
    auto* ids = SDL_GetGamepads(&count);
    if (!ids) {
        return;
    }
    for (int i = 0; i < std::min(count, 8) && !pad; ++i) {
        pad = SDL_OpenGamepad(ids[i]);
    }
    SDL_free(ids);
}
bool Runtime::resize() {
    int width = 0, height = 0;
    if (!SDL_GetWindowSize(window, &w, &h) || !SDL_GetRenderOutputSize(renderer, &width, &height)) {
        return false;
    }
    if (w < 1 || h < 1 || width < 1 || height < 1) {
        port = {};
        return true;
    }
    SDL_Rect safe{0, 0, w, h};
    if (!SDL_GetWindowSafeArea(window, &safe)) {
        return false;
    }
    const float sx = float(width) / float(w), sy = float(height) / float(h);
    const Insets edges{float(safe.x) * sx, float(safe.y) * sy, float(w - safe.x - safe.w) * sx,
                       float(h - safe.y - safe.h) * sy};
    port = project::viewport(width, height, edges, SDL_GetWindowDisplayScale(window));
    return true;
}

bool Runtime::handle(const SDL_Event& e) {
    const bool key = e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat;
    const bool pad_button = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    if (pad_button && (!pad || e.gbutton.which != SDL_GetGamepadID(pad))) {
        return false;
    }
    if ((key && (e.key.key == SDLK_ESCAPE || e.key.key == SDLK_AC_BACK)) ||
        (pad_button && e.gbutton.button == SDL_GAMEPAD_BUTTON_EAST)) {
        dirty = true;
        return client.shortcut(Shortcut::back);
    }
    if ((key && e.key.key == SDLK_B) || (pad_button && e.gbutton.button == SDL_GAMEPAD_BUTTON_NORTH)) {
        dirty = true;
        return client.shortcut(Shortcut::menu);
    }
    if (key && e.key.key >= SDLK_1 && e.key.key <= SDLK_5) {
        dirty = true;
        return client.shortcut(Shortcut(unsigned(Shortcut::slot1) + e.key.key - SDLK_1));
    }
    Event action{};
    if (!rift::sdl::translate(e, port.screen, w, h, action)) {
        return false;
    }
    const auto before = app.ui.hovered();
    const bool nav = app.ui.navigation();
    const bool acted = client.input(action);
    dirty |= action.kind != EventKind::move || nav || before != app.ui.hovered();
    return acted;
}

bool Runtime::iterate() {
    inbox.take(events);
    if (events.lost) {
        return SDL_SetError("render device lost");
    }
    reset_pending |= events.reset;
    if (events.devices_changed) {
        controllers();
    }
    if (events.activity != rift::sdl::Events::Activity::unchanged) {
        paused = events.activity == rift::sdl::Events::Activity::background;
    }
    if (events.cancel) {
        app.ui.cancel();
    }
    dirty |= events.redraw || reset_pending;
    const auto now = SDL_GetTicks();
    const auto elapsed = uint32_t(std::min<uint64_t>(now - last_ms, 100));
    last_ms = now;
    if (paused) {
        return true;
    }
    if (reset_pending) {
        if (!load()) {
            return false;
        }
        reset_pending = false;
    }
    if (client.animating()) {
        client.advance(elapsed);
        dirty = true;
    }
    if (!dirty && !events.count) {
        return true;
    }
    if (dirty || port.scale == 0) {
        if (!resize()) {
            return false;
        }
        if (port.scale == 0) {
            return true;
        }
    }
    const auto compose = [&]() {
        const auto err = app.render(port);
        return err == Error::ok || SDL_SetError("Rift: frame rejected (%s)", describe(err));
    };
    if (events.cancel || !app.ui.view().revision) {
        if (!compose()) {
            return false;
        }
    }
    for (size_t i = 0; i < events.count; ++i) {
        if (handle(events.input[i]) && i + 1 < events.count && !compose()) {
            return false;
        }
    }
    if (!dirty) {
        return true;
    }
    if (!compose()) {
        return false;
    }
    const auto frame = app.ui.view();
    if (!SDL_SetRenderDrawColor(renderer, 6, 18, 22, 255) || !SDL_RenderClear(renderer) ||
        !painter.draw(renderer, frame, textures.pages(), port.scale)) {
        return false;
    }
    if (snapshot) {
        auto* image = SDL_RenderReadPixels(renderer, nullptr);
        if (!image) {
            return false;
        }
        const bool written = SDL_SavePNG(image, snapshot);
        SDL_DestroySurface(image);
        if (!written) {
            return false;
        }
        const auto stats = painter.stats();
        SDL_Log("Rift | %s | %u quads | %u draws", SDL_GetRendererName(renderer), stats.quads,
                stats.draws);
    }
    if (!SDL_RenderPresent(renderer)) {
        return false;
    }
    dirty = false;
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__) && !defined(SDL_PLATFORM_IOS)
    SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, client.animating() ? "120" : "waitevent");
#endif
    return true;
}
SDL_AppResult error() {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Rift: %s", SDL_GetError());
    return SDL_APP_FAILURE;
}
} // namespace

#ifdef __EMSCRIPTEN__
static Runtime* live = nullptr;
extern "C" EMSCRIPTEN_KEEPALIVE const char* rift_inspect() {
    static project::Snapshot snapshot;
    if (!live || live->app.ui.view().revision == 0) {
        return nullptr;
    }
    return snapshot.read(live->app, live->port.scale);
}
#endif

SDL_AppResult SDL_AppInit(void** state, int argc, char** argv) {
    SDL_SetAppMetadata(RIFT_TITLE, "0.1.0", RIFT_APP_ID);
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, "60");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        return error();
    }
    auto* rt = new (std::nothrow) Runtime;
    *state = rt;
    if (!rt) {
        SDL_OutOfMemory();
        return error();
    }
    if (!rt->inbox.valid()) {
        return error();
    }
    if (argc == 3 && std::strcmp(argv[1], "--snapshot") == 0) {
        rt->snapshot = argv[2];
    }
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (rt->snapshot) {
        flags |= SDL_WINDOW_HIDDEN;
    }
    if (!SDL_CreateWindowAndRenderer(RIFT_TITLE, 1280, 720, flags, &rt->window, &rt->renderer)) {
        return error();
    }
    SDL_SetRenderVSync(rt->renderer, 1);
    if (!rt->load()) {
        return error();
    }
    rt->controllers();
    rt->last_ms = SDL_GetTicks();
#ifdef __EMSCRIPTEN__
    live = rt;
#endif
    return SDL_APP_CONTINUE;
}
SDL_AppResult SDL_AppEvent(void* state, SDL_Event* event) {
    if (event->type == SDL_EVENT_QUIT || event->type == SDL_EVENT_TERMINATING ||
        event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        return SDL_APP_SUCCESS;
    }
    if (state) {
        static_cast<Runtime*>(state)->inbox.post(*event);
    }
    return SDL_APP_CONTINUE;
}
SDL_AppResult SDL_AppIterate(void* state) {
    auto& runtime = *static_cast<Runtime*>(state);
    if (!runtime.iterate()) {
        return error();
    }
    return runtime.snapshot ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
}
void SDL_AppQuit(void* state, SDL_AppResult) {
#ifdef __EMSCRIPTEN__
    live = nullptr;
#endif
    delete static_cast<Runtime*>(state);
}
