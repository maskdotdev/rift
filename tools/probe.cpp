#include "commands.hpp"
#include "project.hpp"
#include <rift/agent.hpp>
#include <rift/client.hpp>
#ifdef RIFT_WITH_SDL
#include "raster.hpp"
#endif

#include <array>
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
#ifdef RIFT_WITH_SDL
    std::unique_ptr<tools::Raster> canvas;
    int fps = 0;
    uint32_t clock_ms = 0, frames = 0;

    // Sample [start, end) at global frame boundaries. Rounding each wait
    // independently would accumulate drift over long sequences of short waits.
    bool film(uint32_t delay) {
        constexpr uint32_t duration_limit_ms = 120000;
        if (delay > duration_limit_ms - clock_ms) {
            std::fputs("recordings are limited to 120 seconds\n", stderr);
            return false;
        }
        const uint32_t end = clock_ms + delay;
        while (frames * 1000 / uint32_t(fps) < end) {
            const auto at = frames * 1000 / uint32_t(fps);
            if (at != clock_ms) {
                client.advance(at - clock_ms);
                if (!refresh()) {
                    return false;
                }
            }
            if (!canvas->stream(app.ui.view(), port.scale)) {
                std::fprintf(stderr, "record: %s\n", SDL_GetError());
                return false;
            }
            clock_ms = at;
            ++frames;
        }
        client.advance(end - clock_ms);
        clock_ms = end;
        return refresh();
    }
#endif
    bool refresh() {
        port = viewport(width, height);
        const auto result = app.render(port);
        if (result != Error::ok) {
            std::fprintf(stderr, "frame rejected: %s\n", describe(result));
        }
        return result == Error::ok;
    }
};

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
    if (op == "wheel" || op == "down" || op == "move" || op == "up") {
        return commands::pointer(p.client, app.ui, op, arg, extra) && p.refresh();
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
    } else if (op == "size") {
        int w, h;
        if (!commands::size(arg, w, h)) {
            return false;
        }
#ifdef RIFT_WITH_SDL
        if (p.fps && (p.width != w || p.height != h)) {
            std::fputs("a recording must keep the same pixel dimensions\n", stderr);
            return false;
        }
#endif
        p.width = w;
        p.height = h;
        app.ui.cancel();
    } else if (op == "wait") {
        int elapsed;
        if (!commands::number(arg, elapsed, 0, 60000)) {
            return false;
        }
#ifdef RIFT_WITH_SDL
        if (p.fps) {
            return p.film(uint32_t(elapsed));
        }
#endif
        p.client.advance(uint32_t(elapsed));
    } else if (op == "back") {
        if (!arg.empty() || !p.client.shortcut(Shortcut::back)) {
            return false;
        }
    } else if (op == "key") {
        return commands::key(p.client, arg) && p.refresh();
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
int usage() {
    std::fputs(
        "rift_probe [--size 1280x720] [--trace PATH|-] [--renderer gpu] "
        "[--capture IMAGE.png | --fps N --report PATH]\n",
        stderr);
    return 2;
}
} // namespace

int main(int argc, char** argv) {
    auto p = std::make_unique<Probe>();
    const char* trace = nullptr;
    const char* output = nullptr;
#ifdef RIFT_WITH_SDL
    const char* report = nullptr;
    bool gpu = false;
#endif
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 == argc) {
            return usage();
        }
        const Str flag = argv[i];
        if (flag == "--size") {
            if (!commands::size(argv[i + 1], p->width, p->height)) {
                return usage();
            }
        } else if (flag == "--trace") {
            trace = argv[i + 1];
        } else if (flag == "--capture") {
            output = argv[i + 1];
#ifdef RIFT_WITH_SDL
        } else if (flag == "--renderer") {
            if (Str(argv[i + 1]) != "gpu") {
                return usage();
            }
            gpu = true;
        } else if (flag == "--report") {
            report = argv[i + 1];
        } else if (flag == "--fps") {
            if (!commands::number(argv[i + 1], p->fps, 1, 60)) {
                return usage();
            }
#endif
        } else {
            return usage();
        }
    }
#ifdef RIFT_WITH_SDL
    if (p->fps || report) {
        if (!report || !p->fps || output || !trace) {
            return usage();
        }
#ifdef _WIN32
        if (_setmode(_fileno(stdout), _O_BINARY) < 0) {
            return 1;
        }
#endif
        p->canvas = std::make_unique<tools::Raster>();
        if (!p->canvas->open(p->width, p->height, project::pages, project_shaders<App>(), gpu)) {
            std::fprintf(stderr, "record: %s\n", SDL_GetError());
            return 1;
        }
    }
#endif
    if (!p->refresh() || (trace && !replay(*p, trace))) {
        return 1;
    }
    if (output) {
#ifdef RIFT_WITH_SDL
        auto canvas = std::make_unique<tools::Raster>();
        if (!canvas->open(p->width, p->height, project::pages, project_shaders<App>(), gpu) ||
            !canvas->save(p->app.ui.view(), p->port.scale, output)) {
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
#ifdef RIFT_WITH_SDL
    if (report) {
        if (!p->frames || std::fflush(stdout) != 0) {
            std::fputs("recording requires a positive wait and a working encoder\n", stderr);
            return 1;
        }
        FILE* file = std::fopen(report, "wbx");
        if (!file) {
            std::perror(report);
            return 1;
        }
        const int written = std::fprintf(file, "{\"frames\":%u,\"elapsed_ms\":%u,\"state\":%s}\n",
                                         p->frames, p->clock_ms, value);
        return std::fclose(file) == 0 && written > 0 ? 0 : 1;
    }
#endif
    std::puts(value);
}
