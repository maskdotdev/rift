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
} // namespace rift::host
