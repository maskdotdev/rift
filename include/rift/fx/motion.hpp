#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace rift::fx {

// Index each particle directly. Removing the tail of an emitter never changes
// the trajectory of a retained particle or the seed of a later cue.
constexpr uint32_t noise(uint32_t seed, uint32_t index = 0) {
    uint32_t n = seed + index * 0x9e3779b9u;
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    return n ^ (n >> 16);
}

// A turn is 1024 ticks. A compact quarter-wave table avoids libm differences
// in the high-count inner loops. Bhaskara's sine approximation, max error .002.
namespace detail {
inline constexpr auto quarter = [] {
    std::array<float, 257> table{};
    for (int i = 0; i <= 256; ++i) {
        const int product = i * (512 - i);
        table[size_t(i)] = float(16 * product) / float(5 * 512 * 512 - 4 * product);
    }
    return table;
}();
} // namespace detail
constexpr float wave(int angle) {
    const unsigned a = unsigned(angle) & 511u;
    const float v = detail::quarter[a > 256 ? 512 - a : a];
    return unsigned(angle) & 512u ? -v : v;
}
constexpr float cosine(int angle) {
    return wave(int(unsigned(angle) & 1023u) + 256);
}

} // namespace rift::fx
