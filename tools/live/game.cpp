#include "game.hpp"
#if defined(__ANDROID__) || defined(SDL_PLATFORM_IOS)
#include "mobile.hpp"
#endif
#include <charconv>
#include <cstdio>
#include <cstring>
#include <utility>

namespace rift::live {
namespace {
// SDL gives relative paths a platform-specific meaning on phones. All mobile
// operations use the same absolute root, including textures and atomic renames.
char root[1024] = "./";
struct Path {
    char text[sizeof root + 96];
    template <size_t n> explicit Path(const char (&suffix)[n]) {
        static_assert(n <= 96);
        std::snprintf(text, sizeof text, "%s%s", root, suffix);
    }
};

uint32_t published() {
    FILE* input = std::fopen(Path("current").text, "rb");
    if (!input) {
        return 0;
    }
    char data[16];
    const auto n = std::fread(data, 1, sizeof data, input);
    std::fclose(input);
    uint32_t generation = 0;
    const auto [end, err] = std::from_chars(data, data + n, generation);
    if (err != std::errc{} || n == sizeof data || end != data + n) {
        return 0;
    }
    return generation;
}

bool finish(FILE* file, const Path& temporary, const Path& path) {
    const bool success = std::ferror(file) == 0;
    return std::fclose(file) == 0 && success && SDL_RenamePath(temporary.text, path.text);
}

void report(uint32_t attempted, uint32_t active) {
    if (FILE* out = std::fopen(Path("status.tmp").text, "wb")) {
        std::fprintf(out, "{\"attempt\":%u,\"active\":%u}", attempted, active);
        if (!finish(out, Path("status.tmp"), Path("status.json"))) {
            SDL_Log("Rift: failed to write live status");
        }
    }
}

bool press(Module& game, std::string_view arg) {
    struct Binding {
        const char* name;
        EventKind action;
    };
    constexpr Binding bindings[]{{"accept", EventKind::accept},     {"next", EventKind::next},
                                 {"previous", EventKind::previous}, {"up", EventKind::above},
                                 {"down", EventKind::below},        {"left", EventKind::left},
                                 {"right", EventKind::right},       {"cancel", EventKind::cancel}};
    for (const auto& item : bindings) {
        if (item.name != arg) {
            continue;
        }
        game.input({item.action});
        return true;
    }
    if (arg == "menu") {
        return game.shortcut(Shortcut::menu);
    }
    if (arg == "back") {
        return game.shortcut(Shortcut::back);
    }
    return false;
}
} // namespace

Module::~Module() {
    if (data_) {
        api_->destroy(data_);
    }
    if (object_) {
        SDL_UnloadObject(object_);
    }
}

bool Module::open(uint32_t generation) {
    char path[80];
    std::snprintf(path, sizeof path, "rev-%u/game.riftmod", generation);
    object_ = SDL_LoadObject(Path(path).text);
    if (!object_) {
        return false;
    }
    const auto entry = reinterpret_cast<Entry>(SDL_LoadFunction(object_, "rift_entry"));
    if (!entry) {
        return false;
    }
    api_ = entry();
    if (!api_ || api_->version != protocol || api_->size != sizeof(Api) ||
        api_->ui_bytes != sizeof(Ui) || api_->state_bytes != sizeof(reload::State)) {
        return SDL_SetError("incompatible Rift host, restart the development command");
    }
    data_ = api_->create();
    if (!data_) {
        return SDL_SetError("new game instance could not be allocated");
    }
    generation_ = generation;
    return true;
}
void Module::swap(Module& other) {
    std::swap(object_, other.object_);
    std::swap(api_, other.api_);
    std::swap(data_, other.data_);
    std::swap(generation_, other.generation_);
}
bool Module::textures(sdl::Textures& target, SDL_Renderer* renderer) const {
    char path[80];
    std::snprintf(path, sizeof path, "rev-%u/assets/", generation_);
    return target.load(renderer, Path(path).text, pages());
}

bool Control::start(Module& game) {
#if defined(__ANDROID__) || defined(SDL_PLATFORM_IOS)
    if (!session_root(root)) {
        return false;
    }
#endif
    attempted_ = published();
    if (!attempted_ || !game.open(attempted_)) {
        return false;
    }
    report(attempted_, game.generation());
    return true;
}
bool Control::replace(Module& game, SDL_Renderer* renderer, sdl::Presenter& painter,
                      sdl::Textures& textures, Display display) {
    Module next;
    if (!next.open(attempted_)) {
        return false;
    }
    reload::State transfer{};
    if (!game.save(transfer) || !next.restore(transfer)) {
        return SDL_SetError("state schema or data rejected");
    }
    const auto v = next.viewport(display.width, display.height, display.edges, display.density);
    if (v.scale <= 0 || next.render(v) != Error::ok) {
        return SDL_SetError("candidate rejected its first frame");
    }
    if (game.ui().navigation() && next.ui().focus(game.ui().focused().view()) &&
        next.render(v) != Error::ok) {
        return SDL_SetError("candidate rejected restored focus");
    }
    sdl::Textures replacement;
    if (!next.textures(replacement, renderer)) {
        return false;
    }
    // Check actual geometry and page bindings on the back buffer before the
    // commit. The caller clears and paints the chosen game before presenting.
    if (!painter.draw(renderer, next.ui().view(), replacement.pages(), v.scale) ||
        !SDL_FlushRenderer(renderer)) {
        return false;
    }
    game.swap(next);
    textures.swap(replacement);
    return true;
}

bool Control::poll(Module& game, SDL_Renderer* renderer, sdl::Presenter& painter,
                   sdl::Textures& textures, Display display, bool& switched) {
    const auto now = SDL_GetTicks();
    if (now < next_poll_ || display.width < 1 || display.height < 1) {
        return false;
    }
    next_poll_ = now + 50;
    const uint32_t generation = published();
    bool redraw = false;
    if (generation > attempted_) {
        attempted_ = generation;
        switched = replace(game, renderer, painter, textures, display);
        if (!switched) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Rift: rejected revision %u, keeping %u. %s",
                         attempted_, game.generation(), SDL_GetError());
        }
        report(attempted_, game.generation());
        redraw = true;
    }

    FILE* in = std::fopen(Path("request").text, "rb");
    if (!in) {
        return redraw;
    }
    char op[16]{}, arg[64]{};
    const int fields = std::fscanf(in, "%32[0-9a-f] %15s %63s", request_.data(), op, arg);
    std::fclose(in);
    SDL_RemovePath(Path("request").text);
    if (fields < 2 || std::strlen(request_.data()) != 32) {
        request_.fill(0);
        return redraw;
    }
    capture_ = std::strcmp(op, "capture") == 0;
    quit = std::strcmp(op, "quit") == 0;
    ok_ = quit || capture_ || std::strcmp(op, "inspect") == 0;
    if (std::strcmp(op, "tap") == 0) {
        ok_ = game.tap(arg);
    }
    if (std::strcmp(op, "key") == 0) {
        ok_ = press(game, arg);
    }
    return true;
}

void Control::answer(Module& game, SDL_Renderer* renderer, float scale) {
    if (!request_[0]) {
        return;
    }
    if (capture_) {
        SDL_Surface* frame = SDL_RenderReadPixels(renderer, nullptr);
        ok_ = frame && SDL_SavePNG(frame, Path("capture.tmp").text) &&
              SDL_RenamePath(Path("capture.tmp").text, Path("capture.png").text);
        if (frame) {
            SDL_DestroySurface(frame);
        }
    }
    const auto* json = game.inspect(scale);
    if (FILE* result = std::fopen(Path("reply.tmp").text, "wb")) {
        std::fprintf(result, "{\"request\":\"%s\",\"ok\":%s,\"active\":%u,\"attempt\":%u,\"state\":%s}",
                     request_.data(), ok_ && json ? "true" : "false", game.generation(), attempted_,
                     json ? json : "null");
        if (!finish(result, Path("reply.tmp"), Path("reply.json"))) {
            SDL_Log("Rift: failed to write live reply");
        }
    }
    request_.fill(0);
}
} // namespace rift::live
