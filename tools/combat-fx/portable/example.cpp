// A renderer-free consumer. Replace draw() with your renderer's rectangle
// or sprite batch. Use a radial mask for light and a flat tint for ink.
#include <array>
#include <cstdio>
#include <rift/fx/combat.hpp>

namespace fx = rift::fx;
namespace combat = fx::combat;
struct Foot {
    int x, y;
};
void draw(std::span<const fx::Mark> marks, Foot foot) {
    if (marks.empty()) {
        return;
    }
    const auto& m = marks.front();
    std::printf("  %zu marks, first %s at %d,%d, size %ux%u, #%06x, alpha %u\n", marks.size(),
                m.light ? "light" : "solid", foot.x + m.x, foot.y + m.y, unsigned(m.w), unsigned(m.h),
                unsigned(m.rgb), unsigned(m.alpha));
}
int main() {
    std::array<fx::Mark, combat::full_marks> scratch;
    auto cue = combat::contact(combat::Kind::critical, 54, 7);
    cue.palette = fx::jade;
    combat::Group hit{scratch, cue};
    constexpr Foot targets[]{{96, 208}, {272, 212}};
    for (uint32_t i = 0; i < std::size(targets); ++i) {
        const auto layer = hit.sample(fx::noise(cue.seed, i));
        if (layer.omitted || layer.body().empty()) {
            return 1;
        }
        std::printf("Target %u\n", unsigned(i));
        draw(layer.ground(), targets[i]);
        // Draw the target sprite here.
        draw(layer.body(), targets[i]);
        draw(layer.front(), targets[i]);
    }
}
