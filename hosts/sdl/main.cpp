#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL_main.h>

#ifdef RIFT_LIVE
#include <live/game.hpp>
#else
#include "game.hpp"
#endif
#include <rift/textures.hpp>
#if defined(__APPLE__) && !defined(RIFT_LIVE)
#include "apple_access.hpp"
#elif defined(__ANDROID__) && !defined(RIFT_LIVE)
#include "android_access.hpp"
#endif
#ifdef __EMSCRIPTEN__
#include "../accessible.hpp"
#include <emscripten/emscripten.h>
#include <rift/agent.hpp>
// Runtime initialization precedes window creation, texture upload and drawing.
EM_JS(void, rift_ready, (), { Module['riftReady'](); });
EM_JS(void, rift_failed, (), { Module['riftFailed'](); });
EM_JS(void, rift_controls, (const char* data, unsigned generation), {
    Module['riftControls'](data ? JSON.parse(UTF8ToString(data)) : null, generation);
});
EM_JS(void, rift_focus, (const char* name), { Module['riftFocus'](UTF8ToString(name)); });
EM_JS(void, rift_status, (const char* text), { Module['riftStatus'](UTF8ToString(text)); });
#endif
#include <rift/inbox.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

namespace {
using namespace rift;
struct Runtime final {
#ifdef RIFT_LIVE
    live::Module game;
    live::Control control;
    live::Display display{};
#else
    rift::sdl::Game game;
#endif
    rift::sdl::Presenter painter;
    rift::sdl::Inbox inbox;
    rift::sdl::Events events;
    rift::sdl::Textures textures;
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Gamepad* pad = nullptr;
    Stick stick;
    Viewport port{};
    int w = 0, h = 0;
    uint64_t last_ms = 0;
#ifndef RIFT_LIVE
    host::Cadence cadence;
#endif
    bool dirty = true, paused = false, reset_pending = false;
    bool interrupted = true;
#if defined(__EMSCRIPTEN__) || ((defined(__APPLE__) || defined(__ANDROID__)) && !defined(RIFT_LIVE))
    host::AccessibleControls access;
#endif
#if defined(__APPLE__) && !defined(RIFT_LIVE)
    sdl::AppleAccess apple;
#elif defined(__ANDROID__) && !defined(RIFT_LIVE)
    sdl::AndroidAccess android;
#elif defined(__EMSCRIPTEN__)
    Name announced_focus{};
#endif
    const char* snapshot = nullptr;
    // Captures and manually stepped previews must start from the same pose
    // as a replay, regardless of startup time or the speed of the host.
    bool use_wall_clock() const {
#ifdef RIFT_LIVE
        return !snapshot && !control.manual_clock;
#else
        return !snapshot;
#endif
    }
    bool animating() const { return use_wall_clock() && game.animating(); }
    bool load();
    void controllers();
    bool resize();
    bool handle(const SDL_Event& event);
    bool iterate();
    ~Runtime() {
#if defined(__APPLE__) && !defined(RIFT_LIVE)
        apple.detach();
#endif
        if (pad) {
            SDL_CloseGamepad(pad);
        }
#ifndef RIFT_LIVE
        sdl::release_pages(game.client.app);
#endif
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
#if defined(RIFT_LIVE)
    return game.textures(textures, renderer);
#elif defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    return textures.load(renderer, "assets/", game.pages(), game.shaders());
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
    return textures.load(renderer, path, game.pages(), game.shaders());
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
    const auto density = SDL_GetWindowDisplayScale(window);
#ifdef RIFT_LIVE
    display = {width, height, edges, density};
#endif
    port = game.viewport(width, height, edges, density);
    return true;
}

bool Runtime::handle(const SDL_Event& e) {
    const bool pad_button = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    if (pad_button && (!pad || e.gbutton.which != SDL_GetGamepadID(pad))) {
        return false;
    }
    if (e.type == SDL_EVENT_KEY_DOWN && SDL_TextInputActive(window)) {
        return false;
    }
    if (const char letter = rift::sdl::accelerator(e)) {
        const bool acted = game.accelerator(letter);
        dirty |= acted;
        return acted;
    }
    Shortcut shortcut{};
    if (rift::sdl::shortcut(e, shortcut)) {
        dirty = true;
        return game.shortcut(shortcut);
    }
    Event action{};
    if (!rift::sdl::translate(e, port.screen, w, h, action)) {
        return false;
    }
    const auto before = game.ui().hovered();
    const bool nav = game.ui().navigation();
    const bool acted = game.input(action);
    dirty |= acted || action.kind != EventKind::move || nav || before != game.ui().hovered();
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
        interrupted = true;
        stick.reset();
        game.ui().cancel();
    }
#if defined(__EMSCRIPTEN__) || ((defined(__APPLE__) || defined(__ANDROID__)) && !defined(RIFT_LIVE))
#if defined(__ANDROID__)
    if (paused || events.cancel) {
        android.cancel();
    } else {
        android.receive(access, game.ui());
    }
#endif
    if (paused || events.cancel) {
        access.cancel();
    }
#endif
    dirty |= events.redraw || reset_pending;
    const auto now = SDL_GetTicks();
    auto elapsed = uint32_t(std::min<uint64_t>(now - last_ms, 100));
    last_ms = now;
#ifndef RIFT_LIVE
    if (paused || events.cancel) {
        cadence.reset();
    }
#endif
    if (paused) {
        return true;
    }
    if (reset_pending) {
#ifndef RIFT_LIVE
        sdl::release_pages(game.client.app);
#endif
        if (!load()) {
            return false;
        }
        reset_pending = false;
    }
#ifdef RIFT_LIVE
    // Preflight the candidate against the latest safe area on a rotation.
    if (events.redraw && !resize()) {
        return false;
    }
    bool switched = false;
    if (control.poll(game, renderer, painter, textures, display, switched)) {
        dirty = true;
        if (switched) {
            interrupted = true;
            // Events delivered for the previous layout cannot reach the new one.
            events.count = 0;
            stick.reset();
            game.ui().cancel();
        }
    }
#endif
    // Sample axes directly instead of filling the bounded inbox with motion
    // noise. Button and pointer input takes priority over a held direction.
    const bool held = stick.held();
    if (events.count) {
        stick.reset();
    }
    Event direction{};
    const bool focused = pad && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS);
    const bool moved = rift::sdl::sample(focused ? pad : nullptr, stick, now, direction);
    dirty |= moved || held != stick.held();
#if defined(__EMSCRIPTEN__) || ((defined(__APPLE__) || defined(__ANDROID__)) && !defined(RIFT_LIVE))
    // A device event takes precedence over a queued accessibility action.
    if (events.count || moved) {
        access.cancel();
    } else if (access.dispatch(game.client)) {
        stick.reset();
        dirty = true;
    }
#endif
    if (animating()) {
#ifndef RIFT_LIVE
        if (!cadence.due(game.client.app, elapsed, dirty || events.count || moved)) {
            return true;
        }
#endif
        game.advance(elapsed);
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
        const auto err = game.render(port, use_wall_clock());
        return err == Error::ok || SDL_SetError("Rift: frame rejected (%s)", describe(err));
    };
    if (events.cancel || !game.ui().view().revision) {
        if (!compose()) {
            return false;
        }
    }
    if (moved) {
        (void)game.input(direction);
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
    const auto frame = game.ui().view();
    auto pages = textures.pages();
#ifndef RIFT_LIVE
    pages = sdl::draw_pages(game.client.app, renderer, pages);
#endif
    if (!SDL_SetRenderDrawColor(renderer, 6, 18, 22, 255) || !SDL_RenderClear(renderer) ||
        !painter.draw(renderer, frame, pages, port.scale, &textures.shaders())) {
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
#ifdef RIFT_LIVE
    control.capture(renderer);
#endif
    if (!SDL_RenderPresent(renderer)) {
        return false;
    }
    if (use_wall_clock()) {
        game.presented(interrupted);
        interrupted = false;
    }
#if defined(__APPLE__) && !defined(RIFT_LIVE)
    apple.publish();
    if (access.update_status(game.client.app)) {
        apple.announce(access.status());
    }
#elif defined(__ANDROID__) && !defined(RIFT_LIVE)
    const bool changed = access.publish(game.ui());
    const bool feedback = access.update_status(game.client.app);
    android.publish(game.ui(), port.scale, access.status(), changed, feedback);
#elif defined(__EMSCRIPTEN__)
    static bool announced = false;
    if (!announced) {
        rift_ready();
        announced = true;
    }
    // No polling or serialization on ordinary animation frames. This works
    // even for a project whose custom inspection document omits the UI.
    const auto& ui = game.ui();
    const bool changed = access.publish(ui);
    if (changed) {
        static std::array<char, agent::snapshot_bytes> buffer{};
        const auto data = agent::inspect(ui, port.scale, buffer);
        rift_controls(data.empty() ? nullptr : data.data(), access.generation());
    }
    const auto focus = ui.navigation() ? ui.focused() : Name{};
    if (changed || focus != announced_focus) {
        announced_focus = focus;
        rift_focus(focus.data.data());
    }
    if (access.update_status(game.client.app)) {
        rift_status(access.status());
    }
#endif
    dirty = false;
#if defined(RIFT_LIVE)
    if (!control.presented(game, port.scale)) {
        return false;
    }
    SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, animating() ? "120" : stick.held() ? "60" : "20");
#elif !defined(__EMSCRIPTEN__) && !defined(__ANDROID__) && !defined(SDL_PLATFORM_IOS)
    const auto hz = host::idle_hz(game.client.app);
    char idle[4]{};
    if (hz) SDL_snprintf(idle, sizeof idle, "%u", unsigned(hz));
    SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE,
                animating() ? "120" : stick.held() ? "60" : hz ? idle : "waitevent");
#endif
    return true;
}
SDL_AppResult error() {
#ifdef __EMSCRIPTEN__
    rift_failed();
#endif
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Rift: %s", SDL_GetError());
    return SDL_APP_FAILURE;
}
} // namespace

#ifdef __EMSCRIPTEN__
static Runtime* live = nullptr;
extern "C" EMSCRIPTEN_KEEPALIVE bool rift_control(unsigned generation, unsigned index, bool press) {
    return live && !live->paused && live->access.request(live->game.ui(), generation, index, press);
}
extern "C" EMSCRIPTEN_KEEPALIVE void rift_cancel_control() {
    if (live) {
        live->access.cancel();
    }
}
extern "C" EMSCRIPTEN_KEEPALIVE const char* rift_inspect() {
    static project::Snapshot snapshot;
    if (!live || live->game.ui().view().revision == 0) {
        return nullptr;
    }
    return snapshot.read(live->game.client.app, live->port.scale);
}
#ifdef RIFT_WEB_LIVE
#include <live/web.hpp>
#endif
#endif

SDL_AppResult SDL_AppInit(void** state, int argc, char** argv) {
    SDL_SetAppMetadata(RIFT_TITLE, RIFT_APP_VERSION, RIFT_APP_ID);
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
#ifndef __EMSCRIPTEN__
    // Leave web builds on requestAnimationFrame. An explicit rate makes SDL
    // use setTimeout, which can draw twice between refreshes and skip the next.
    SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, "60");
#endif
    SDL_InitFlags systems = SDL_INIT_VIDEO | SDL_INIT_GAMEPAD;
#ifdef RIFT_LIVE
    const bool headless = argc == 2 && std::strcmp(argv[1], "--headless") == 0;
    if (headless) {
        // A deterministic preview must never depend on a monitor or real gamepad.
        systems = SDL_INIT_VIDEO;
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
        SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
    }
#endif
    if (!SDL_Init(systems)) {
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
#ifdef __EMSCRIPTEN__
    // Request WebGL up front. Recreating the window for GLES leaves a 1px
    // inline canvas size at high density, hiding the page's viewport sizing.
    flags |= SDL_WINDOW_OPENGL;
#endif
#ifdef RIFT_LIVE
    if (!rt->control.start(rt->game)) {
        return error();
    }
    rt->control.manual_clock = headless;
    if (headless || (argc == 2 && std::strcmp(argv[1], "--hidden") == 0)) {
        flags |= SDL_WINDOW_HIDDEN;
    }
#endif
    if (rt->snapshot) {
        flags |= SDL_WINDOW_HIDDEN;
    }
    // Only shader projects request a particular backend. Browser and Android
    // builds share SDL's GLES context. Headless replay stays on software.
    if (!rt->game.shaders().empty()
#ifdef RIFT_LIVE
        && !headless
#endif
    ) {
#ifdef RIFT_SDL_GLES
        if (!SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES) ||
            !SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3) ||
            !SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0)) {
            return error();
        }
        rt->window = SDL_CreateWindow(RIFT_TITLE, 1280, 720, flags | SDL_WINDOW_OPENGL);
        if (!rt->window || !(rt->renderer = SDL_CreateRenderer(rt->window, "opengles2"))) {
            return error();
        }
#elif defined(RIFT_SDL_SIMULATOR_METAL)
        // Attach the Metal view before UIKit starts the appearance transition.
        rt->window =
            SDL_CreateWindow(RIFT_TITLE, 1280, 720, flags | SDL_WINDOW_METAL | SDL_WINDOW_HIDDEN);
        if (!rt->window || !(rt->renderer = SDL_CreateRenderer(rt->window, "metal")) ||
            (!(flags & SDL_WINDOW_HIDDEN) && !SDL_ShowWindow(rt->window))) {
            return error();
        }
#else
        rt->window = SDL_CreateWindow(RIFT_TITLE, 1280, 720, flags);
        if (!rt->window || !(rt->renderer = SDL_CreateGPURenderer(nullptr, rt->window))) {
            return error();
        }
#endif
    } else if (!SDL_CreateWindowAndRenderer(RIFT_TITLE, 1280, 720, flags, &rt->window, &rt->renderer)) {
        return error();
    }
    SDL_SetRenderVSync(rt->renderer, 1);
    if (!rt->load()) {
        return error();
    }
    if (systems & SDL_INIT_GAMEPAD) {
        rt->controllers();
    }
    rt->last_ms = SDL_GetTicks();
#if defined(__APPLE__) && !defined(RIFT_LIVE)
    if (!rt->snapshot && !rt->apple.attach(rt->window, rt->access, rt->game.ui())) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "This video driver has no Apple accessibility view");
    }
#elif defined(__EMSCRIPTEN__)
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
#ifdef RIFT_LIVE
    if (runtime.control.quit) {
        return SDL_APP_SUCCESS;
    }
#endif
    return runtime.snapshot ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
}
void SDL_AppQuit(void* state, SDL_AppResult) {
#ifdef __EMSCRIPTEN__
    live = nullptr;
#endif
    delete static_cast<Runtime*>(state);
}
