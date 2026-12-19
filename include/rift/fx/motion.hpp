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
inline constexpr auto full_wave = [] {
    std::array<float, 1024> table{};
    for (int i = 0; i < 1024; ++i) {
        const unsigned a = unsigned(i) & 511u;
        const int idx = int(a > 256 ? 512 - a : a);
        const int product = idx * (512 - idx);
        const float v = float(16 * product) / float(5 * 512 * 512 - 4 * product);
        table[size_t(i)] = (unsigned(i) & 512u) ? -v : v;
    }
    return table;
}();
} // namespace detail
constexpr float wave(int angle) {
    return detail::full_wave[unsigned(angle) & 1023u];
}
constexpr float cosine(int angle) {
    return detail::full_wave[(unsigned(angle) + 256u) & 1023u];
}

} // namespace rift::fx
