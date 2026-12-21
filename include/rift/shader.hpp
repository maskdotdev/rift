#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace rift {
// Programs in a host table, material slots in one frame and vec4s per material.
// See docs/api.md#shader-materials.
inline constexpr size_t shader_limit = 16;
inline constexpr size_t material_limit = 32;
inline constexpr size_t parameter_count = 8;
using Parameters = std::array<std::array<float, 4>, parameter_count>;

// A one-based index into the host's immutable program table and eight vec4s.
// Only these values are copied into a frame. GPU handles stay in the host.
struct Material {
    uint16_t shader = 0;
    Parameters params{};

    bool valid(size_t programs) const {
        if (shader == 0 || shader > programs) {
            return false;
        }
        for (const auto& row : params) {
            for (const float value : row) {
                if (!std::isfinite(value)) {
                    return false;
                }
            }
        }
        return true;
    }
};

// Trusted project code, compiled at host setup or reload, never by Ui.
// See docs/shaders.md for the inputs and the portable fragment subset.
struct FragmentShader {
    std::string_view body;
    std::string_view helpers{};
};

// App::shaders when the project declares it, otherwise an empty table.
template <class App> constexpr std::span<const FragmentShader> project_shaders() {
    if constexpr (requires { App::shaders; }) {
        return App::shaders;
    } else {
        return {};
    }
}
} // namespace rift
