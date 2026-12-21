#pragma once
#include <rift/sdl.hpp>

namespace rift::sdl {
// The same winding and index order on every backend. One read-only table
// replaces a private 32-bit index buffer in each presenter.
static_assert(Presenter::chunk * 4 <= UINT16_MAX);
inline constexpr auto quad_indices = [] {
    std::array<uint16_t, Presenter::chunk * 6> result{};
    constexpr uint16_t quad[]{0, 1, 2, 0, 2, 3};
    for (size_t i = 0; i < result.size(); ++i) {
        result[i] = uint16_t(i / 6 * 4 + quad[i % 6]);
    }
    return result;
}();
} // namespace rift::sdl
