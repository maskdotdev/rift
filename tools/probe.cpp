#include "project.hpp"
#include <rift/agent.hpp>
#include <rift/client.hpp>
#ifdef RIFT_WITH_SDL
#include <rift/textures.hpp>
#endif

#include <array>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string_view>

namespace {
using namespace rift;
using namespace project;
using Str = std::string_view;
constexpr size_t max_steps = 4096;

struct Probe {
    Client<App> client;
    App& app = client.app;
    int width = 1280, height = 720;
    Viewport port{};
    size_t line = 0;
    bool refresh() {
        port = viewport(width, height);
        const auto result = app.render(port);
        if (result != Error::ok) {
            std::fprintf(stderr, "frame rejected: %s\n", describe(result));
        }
        return result == Error::ok;
    }
};

bool dimension(Str text, int& out, int minimum = 240, int maximum = 4096) {
    if (text.empty()) {
        return false;
    }
    int n = 0;
    auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), n);
    if (ec != std::errc{} || ptr != text.data() + text.size() || n < minimum || n > maximum) {
        return false;
    }
    out = n;
    return true;
}
bool size(Probe& p, Str word) {
    const size_t sep = word.find('x');
    if (sep == Str::npos) {
        return false;
    }
    return dimension(word.substr(0, sep), p.width) && dimension(word.substr(sep + 1), p.height) &&
           p.width <= p.height * 4 && p.height <= p.width * 4;
}
bool check(const Probe& p, Str property, Str value) {
    const auto& app = p.app;
    if (property == "focus") {
        return value == app.ui.focused().view();
    }
    if (p.client.expect(property, value)) {
        return true;
    }
    const Control* c = app.ui.view().find(value);
    if (property == "absent") {
        return !c;
    }
    if (!c) {
        return false;
    }
    if (property == "visible") {
        return true;
    }
    if (property == "enabled") {
        return c->enabled;
    }
    if (property == "disabled") {
        return !c->enabled;
    }
    if (property == "actionable") {
        return !app.ui.pointer_active() && app.ui.view().actionable(*c);
    }
    if (property == "selected") {
        return c->selected;
    }
    return false;
}
bool step(Probe& p, Str line) {
    auto token = [&]() -> Str {
        const auto start = line.find_first_not_of(" \t\r\n");
        if (start == Str::npos) {
            return {};
        }
        line.remove_prefix(start);
        const auto end = line.find_first_of(" \t\r\n");
        Str value = line.substr(0, end);
        line.remove_prefix(value.size());
        return value;
    };
    const auto op = token();
    if (op.empty() || op.front() == '#') {
        return true;
    }
    const auto arg = token();
    const auto extra = token();
    if (!token().empty()) {
        return false;
    }
    if (op == "expect") {
        return !extra.empty() && check(p, arg, extra);
    }
    auto& app = p.app;
    if (op == "wheel") {
        int rows;
        const auto* control = app.ui.view().find(arg);
        if (!control || !dimension(extra, rows, -4096, 4096) || rows == 0) {
            return false;
        }
        return p.client.input({EventKind::wheel, control->bounds.center(), 0, 0, float(rows)}) &&
               p.refresh();
    }
    if (!extra.empty()) {
        return false;
    }
    if (op == "tap") {
        const auto result = agent::tap(app.ui, arg);
        if (result.status != agent::Status::activated) {
            return false;
        }
        app.intent(result.action.target);
    } else if (op == "down" || op == "up" || op == "move") {
        const Control* control = app.ui.view().find(arg);
        if (!control || !control->enabled) {
            return false;
        }
        const auto center = control->bounds.center();
        if (op == "down") {
            (void)p.client.input({EventKind::down, center});
        }
        if (op == "move") {
            (void)p.client.input({EventKind::move, center});
        }
        if (op == "up") {
            (void)p.client.input({EventKind::up, center});
        }
    } else if (op == "size") {
        if (!size(p, arg)) {
            return false;
        }
        app.ui.cancel();
    } else if (op == "wait") {
        int elapsed;
        if (!dimension(arg, elapsed, 0, 60000)) {
            return false;
        }
        p.client.advance(uint32_t(elapsed));
    } else if (op == "back") {
        if (!arg.empty() || !p.client.shortcut(Shortcut::back)) {
            return false;
        }
    } else if (op == "key") {
        if (arg == "menu" || arg == "back") {
            return p.client.shortcut(arg == "menu" ? Shortcut::menu : Shortcut::back) && p.refresh();
        }
        struct Pair {
            Str name;
            EventKind kind;
        };
        constexpr Pair keys[]{{"up", EventKind::above},      {"down", EventKind::below},
                              {"left", EventKind::left},     {"right", EventKind::right},
                              {"next", EventKind::next},     {"previous", EventKind::previous},
                              {"accept", EventKind::accept}, {"cancel", EventKind::cancel}};
        for (const Pair& pair : keys) {
            if (arg != pair.name) {
                continue;
            }
            (void)p.client.input({pair.kind});
            return p.refresh();
        }
        return false;
    } else {
        return false;
    }
    return p.refresh();
}
bool replay(Probe& p, const char* path) {
    FILE* in = std::strcmp(path, "-") == 0 ? stdin : std::fopen(path, "rb");
    if (!in) {
        std::perror(path);
        return false;
    }
    char line[257];
    bool ok = true;
    // Byte-at-a-time on a buffered stream avoids accepting hidden input
    // beyond an embedded NUL. Scripts are intentionally small and bounded.
    for (;;) {
        int ch = std::fgetc(in);
        if (ch == EOF) {
            break;
        }
        ++p.line;
        size_t n = 0;
        while (ch != '\n' && ch != EOF && ch != 0 && n < sizeof line - 1) {
            line[n++] = char(ch);
            ch = std::fgetc(in);
        }
        line[n] = 0;
        if ((ch != '\n' && ch != EOF) || p.line > max_steps || !step(p, {line, n})) {
            std::fprintf(stderr, "%s:%zu: rejected step '%s' (focus %s)\n", path, p.line, line,
                         p.app.ui.focused().data.data());
            ok = false;
            break;
        }
    }
    ok = ok && !std::ferror(in);
    if (in != stdin) {
        std::fclose(in);
    }
    return ok;
}
#ifdef RIFT_WITH_SDL
bool capture(Probe& p, const char* path) {
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
        SDL_CreateSurface(p.width, p.height, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!surface) {
        return false;
    }
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateSoftwareRenderer(surface.get()), SDL_DestroyRenderer);
    if (!renderer) {
        return false;
    }
    rift::sdl::Textures textures;
    auto painter = std::make_unique<rift::sdl::Presenter>();
    return textures.load(renderer.get(), RIFT_SOURCE_ASSETS, project::pages) &&
           present(*painter, renderer.get(), textures, p.app.ui.view(), p.port.scale) &&
           SDL_SavePNG(surface.get(), path);
}
#endif
int usage() {
    std::fputs("rift_probe [--size 1280x720] [--trace PATH|-] [--capture IMAGE.png]\n", stderr);
    return 2;
}
} // namespace

int main(int argc, char** argv) {
    auto p = std::make_unique<Probe>();
    const char* trace = nullptr;
    const char* output = nullptr;
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 == argc) {
            return usage();
        }
        const Str flag = argv[i];
        if (flag == "--size") {
            if (!size(*p, argv[i + 1])) {
                return usage();
            }
        } else if (flag == "--trace") {
            trace = argv[i + 1];
        } else if (flag == "--capture") {
            output = argv[i + 1];
        } else {
            return usage();
        }
    }
    if (!p->refresh() || (trace && !replay(*p, trace))) {
        return 1;
    }
    if (output) {
#ifdef RIFT_WITH_SDL
        if (!capture(*p, output)) {
            std::fprintf(stderr, "capture: %s\n", SDL_GetError());
            return 1;
        }
#else
        std::fputs("capture requires RIFT_SDL=ON\n", stderr);
        return 2;
#endif
    }
    auto snapshot = std::make_unique<Snapshot>();
    const char* value = snapshot->read(p->app, p->port.scale);
    if (!value) {
        return 1;
    }
    std::puts(value);
}
