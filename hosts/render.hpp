#pragma once
#include <chrono>
#include <rift/ui.hpp>

namespace rift::host {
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
