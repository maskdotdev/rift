// Render a guided run as RGBA frames. The timeline uses exact poses at 60 Hz.
// Timings in the HUD come from actual frame builds on the recording host.
#include "../../hosts/render.hpp"
#include "offscreen.hpp"
#include <cstdio>
#include <memory>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
using namespace rift;
constexpr int width = 1920, height = 1080, rate = 60, frames = 36 * rate;
constexpr size_t frame_bytes = size_t(width) * height * 4;
struct Cue {
    int at;
    const char* target;
};
constexpr Cue cues[]{
    {150, "load.low"},     {210, "load.medium"},  {270, "load.high"},    {360, "scene.vault"},
    {492, "vault.middle"}, {564, "vault.last"},   {602, "slot.1000000"}, {690, "motion.pause"},
    {690, "scene.loom"},   {807, "load.medium"},  {884, "load.high"},    {996, "load.low"},
    {1080, "scene.pond"},  {1170, "load.high"},   {1240, "pond.feed"},   {1350, "load.low"},
    {1440, "scene.city"},  {1530, "load.high"},   {1620, "city.dawn"},   {1800, "scene.flare"},
    {1890, "load.high"},   {1970, "flare.finale"}};

struct Reel {
    project::App app;
    lab::Offscreen output;
    const Viewport port = project::viewport(width, height);
    std::array<unsigned char, frame_bytes> rgba;

    bool render() {
        const auto error = host::render(app, port, true);
        return error == Error::ok || SDL_SetError("Lab frame rejected (%s)", describe(error));
    }
    bool activate(const char* name) {
        const auto tap = agent::tap(app.ui, name);
        if (tap.status != agent::Status::activated) {
            return SDL_SetError("Cannot reach %s", name);
        }
        app.intent(tap.action.target);
        return render();
    }
    bool write_frame() {
        if (!output.submit(app.ui.view(), port.scale)) {
            return false;
        }
        auto* pixels = output.read(nullptr);
        if (!pixels) {
            return false;
        }
        const bool ok = SDL_ConvertPixels(width, height, pixels->format, pixels->pixels, pixels->pitch,
                                          SDL_PIXELFORMAT_RGBA32, rgba.data(), width * 4);
        SDL_DestroySurface(pixels);
        return ok && (std::fwrite(rgba.data(), 1, rgba.size(), stdout) == rgba.size() ||
                      SDL_SetError("Cannot write frame"));
    }
    bool run() {
        if (!output.open(width, height) || !render()) {
            return false;
        }
        std::fprintf(stderr, "Rift Lab | %s | %d frames at %dx%d\n", output.name(), frames, width,
                     height);
        for (size_t i = 0; i < project::History::capacity; ++i) {
            app.advance(16);
            if (!render()) {
                return false;
            }
        }
        size_t next = 0;
        for (int i = 0; i < frames; ++i) {
            while (next < std::size(cues) && cues[next].at == i) {
                if (!activate(cues[next++].target)) {
                    return false;
                }
            }
            if (app.animating()) {
                app.advance(uint32_t((i + 1) * 1000 / rate - i * 1000 / rate));
                if (!render()) {
                    return false;
                }
            }
            if (!write_frame()) {
                return false;
            }
        }
        return next == std::size(cues) && std::fflush(stdout) == 0;
    }
};
} // namespace

int main() {
#ifdef _WIN32
    if (_setmode(_fileno(stdout), _O_BINARY) == -1) {
        return 1;
    }
#endif
    auto reel = std::make_unique<Reel>();
    if (!reel->run()) {
        std::fprintf(stderr, "reel: %s\n", SDL_GetError());
        return 1;
    }
    return 0;
}
