#include "game.hpp"
#include "../commands.hpp"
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

bool report(uint32_t attempted, uint32_t active, const char* reason) {
    FILE* out = std::fopen(Path("status.tmp").text, "wb");
    if (!out) {
        return false;
    }
    std::fprintf(out, "{\"attempt\":%u,\"active\":%u,\"reason\":\"%s\"}", attempted, active, reason);
    return finish(out, Path("status.tmp"), Path("status.json"));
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
    return target.load(renderer, Path(path).text, pages(), shaders());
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
    return true;
}
bool Control::replace(Module& game, SDL_Renderer* renderer, sdl::Presenter& painter,
                      sdl::Textures& textures, Display display) {
    Module next;
    if (!next.open(attempted_)) {
        failure_ = "module";
        return false;
    }
    reload::State transfer{};
    if (!game.save(transfer) || !next.restore(transfer)) {
        failure_ = "state";
        return SDL_SetError("state schema or data rejected");
    }
    const auto v = next.viewport(display.width, display.height, display.edges, display.density);
    if (v.scale <= 0 || next.render(v) != Error::ok) {
        failure_ = "frame";
        return SDL_SetError("candidate rejected its first frame");
    }
    if (game.ui().navigation() && next.ui().focus(game.ui().focused().view()) &&
        next.render(v) != Error::ok) {
        failure_ = "focus";
        return SDL_SetError("candidate rejected restored focus");
    }
    sdl::Textures replacement;
    if (!next.textures(replacement, renderer)) {
        failure_ = replacement.shader_error() ? "shader" : "texture";
        return false;
    }
    // Check actual geometry and page bindings on the back buffer before the
    // commit. The caller clears and paints the chosen game before presenting.
    if (!painter.draw(renderer, next.ui().view(), replacement.pages(), v.scale,
                      &replacement.shaders()) ||
        !SDL_FlushRenderer(renderer)) {
        failure_ = "renderer";
        return false;
    }
    failure_ = "";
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
        redraw = true;
    }

    FILE* in = std::fopen(Path("request").text, "rb");
    if (!in) {
        return redraw;
    }
    char op[16]{}, arg[64]{}, amount[8]{};
    const int fields = std::fscanf(in, "%32[0-9a-f] %15s %63s %7s", request_.data(), op, arg, amount);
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
    } else if (std::strcmp(op, "key") == 0) {
        ok_ = commands::key(game, arg);
    } else if (manual_clock && std::strcmp(op, "wait") == 0) {
        int ms;
        ok_ = commands::number(arg, ms, 0, 60000);
        if (ok_) {
            game.advance(uint32_t(ms));
        }
    } else if (manual_clock && std::strcmp(op, "size") == 0) {
        int width, height;
        auto* window = SDL_GetRenderWindow(renderer);
        ok_ = window && commands::size(arg, width, height) && SDL_SetWindowSize(window, width, height);
        if (ok_) {
            game.ui().cancel();
        }
    } else if (!ok_) {
        ok_ = commands::pointer(game, game.ui(), op, arg, amount);
    }
    return true;
}

void Control::capture(SDL_Renderer* renderer) {
    if (request_[0] && capture_) {
        SDL_Surface* frame = SDL_RenderReadPixels(renderer, nullptr);
        ok_ = frame && SDL_SavePNG(frame, Path("capture.tmp").text) &&
              SDL_RenamePath(Path("capture.tmp").text, Path("capture.png").text);
        if (frame) {
            SDL_DestroySurface(frame);
        }
    }
}
bool Control::presented(Module& game, float scale) {
    // Initialization and GPU upload can still fail after opening the module.
    if (reported_ != attempted_) {
        if (!report(attempted_, game.generation(), failure_)) {
            return SDL_SetError("failed to write live status");
        }
        reported_ = attempted_;
    }
    if (!request_[0]) {
        return true;
    }
    const auto* json = game.inspect(scale);
    if (FILE* result = std::fopen(Path("reply.tmp").text, "wb")) {
        std::fprintf(result, "{\"request\":\"%s\",\"ok\":%s,\"active\":%u,\"attempt\":%u,\"state\":%s}",
                     request_.data(), ok_ && json ? "true" : "false", game.generation(), attempted_,
                     json ? json : "null");
        if (!finish(result, Path("reply.tmp"), Path("reply.json"))) {
            return SDL_SetError("failed to publish a live reply");
        }
    } else {
        return SDL_SetError("failed to open a live reply");
    }
    request_.fill(0);
    return true;
}
} // namespace rift::live
