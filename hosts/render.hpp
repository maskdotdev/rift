#pragma once
#include <algorithm>
#include <chrono>
#include <rift/ui.hpp>

namespace rift::host {
// Optional wall-clock pacing for a continuously animated scene. Fractional
// frames survive uneven callbacks. Input and surface changes always run now.
// Manual clocks and replays bypass the pacer.
struct Cadence {
    uint32_t pending = 0;
    int32_t fraction = 0;
    void reset() { *this = {}; }
    template <class App> bool due(const App& app, uint32_t& elapsed, bool urgent) {
        if constexpr (requires { app.animation_hz(); }) {
            const uint32_t hz = app.animation_hz();
            const auto ms = std::min(elapsed, 100u);
            pending = std::min(100u, pending + ms);
            const auto rate = int32_t(std::clamp(hz, 10u, 120u));
            const auto delta = int32_t(ms) * rate;
            if (hz && !urgent && delta < 2000) {
                // SDL ticks truncate both endpoints. Accept up to a tick
                // early, keeping that debt so the long-term rate is exact.
                // Never replay a queue of frames after a long callback.
                fraction += delta;
                if (fraction < 1000 - rate) {
                    return false;
                }
                fraction = std::min(fraction - 1000, 999 - rate);
            } else {
                fraction = 0;
            }
            elapsed = pending;
            pending = 0;
        }
        return true;
    }
};

// An optional polling rate for games with low-frequency ambient animation.
// Zero leaves a sleeping desktop host entirely event driven. Polling never
// implies an advance or render; the game must report that work is due.
template <class App> constexpr uint32_t idle_hz(const App& app) {
    if constexpr (requires { app.idle_hz(); }) {
        const uint32_t hz = app.idle_hz();
        return hz > 120 ? 120 : hz;
    } else {
        return 0;
    }
}

// Sampling belongs to an interactive host. Headless replay calls App::render
// directly and remains independent of the machine clock. Uninstrumented games
// compile to the direct call, including in a replaceable development module.
template <typename Clock = std::chrono::steady_clock, typename App>
[[nodiscard]] Error render(App& app, Viewport port, bool measure) {
    if constexpr (requires { app.record_build(uint64_t{}); }) {
        if (!measure) {
            return app.render(port);
        }
        const auto start = Clock::now();
        const auto result = app.render(port);
        const auto stop = Clock::now();
        if (result == Error::ok) {
            const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start);
            app.record_build(uint64_t(elapsed.count()));
        }
        return result;
    } else {
        return app.render(port);
    }
}

// A single present can follow several builds. Only the host can identify the
// successful one. Uninstrumented applications do not need another clock read.
template <typename Clock = std::chrono::steady_clock, typename App>
void presented(App& app, bool interrupted) {
    if constexpr (requires { app.record_present(uint64_t{}, interrupted); }) {
        const auto now =
            std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now().time_since_epoch());
        app.record_present(uint64_t(now.count()), interrupted);
    }
}
} // namespace rift::host
