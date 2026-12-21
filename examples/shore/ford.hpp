#pragma once
#include <algorithm>
#include <array>
#include <rift/water.hpp>

// Shared by the terrain baker and the demo's wet-foot tests. The map is
// described in small integer coordinates, independent of display resolution.
namespace ford {
constexpr int width = 640, height = 384;
struct Banks {
    int west, east;
};
constexpr Banks banks(int y) {
    constexpr Banks rows[]{{236, 374}, {257, 354}, {268, 342}, {254, 334}, {223, 346},
                           {214, 369}, {231, 392}, {246, 386}, {252, 404}, {239, 419},
                           {217, 430}, {208, 418}, {215, 395}, {235, 388}, {258, 394},
                           {266, 415}, {259, 439}, {245, 460}, {251, 470}, {278, 454},
                           {299, 427}, {322, 413}, {315, 419}, {303, 451}, {310, 488}};
    const int row = y / 16, part = y % 16;
    const auto a = rows[row], b = rows[row + 1];
    const int notch[]{0, 1, 2, 2, 0, -2, -1, 0, 2, 3, 3, 2, 1, 0, -1, -1, 0};
    return {a.west + (b.west - a.west) * part / 16 + notch[(y / 3) % 17],
            a.east + (b.east - a.east) * part / 16 + notch[(y / 2 + 3) % 17]};
}
constexpr int pier_start = 191, pier_end = 273, pier_y = 198;
constexpr bool pier(int x, int y) {
    return x >= pier_start && x < pier_end && y >= pier_y - 11 && y <= pier_y + 11;
}
constexpr bool water_at(int x, int y) {
    const auto row = banks(y);
    return x >= row.west && x < row.east && !pier(x, y);
}
using Map = std::array<uint8_t, width * height>;
inline void mask(Map& data) {
    for (int y = 0; y < height; ++y) {
        const auto [a, b] = banks(y);
        auto* row = data.data() + y * width;
        std::fill_n(row, width, 0);
        std::fill(row + a, row + b, 255);
        if (pier(pier_start, y)) {
            std::fill(row + pier_start, row + pier_end, 0);
        }
    }
    (void)rift::water::distance(data, width, height);
}
} // namespace ford
