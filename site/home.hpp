#pragma once
#include "project.hpp"

namespace site {
struct Flight {
    static constexpr uint32_t duration = 2200;
    uint32_t remaining = 0;
    rift::Point target{}, tilt{};
    float progress() const { return 1 - float(remaining) / duration; }
    uint32_t advance(uint32_t ms);
};
rift::Error home(project::App& lab, rift::Viewport view, const Flight& flight);
} // namespace site
