// With no UI, window or external dependencies, feed one spell into a draw list.
#include <array>
#include <cstdio>
#include <rift/fx/elemental.hpp>

int main() {
    namespace fx = rift::fx;
    namespace lib = fx::library;
    std::array<fx::Mark, lib::full_marks> scratch;
    auto cue = lib::contact(lib::Kind::glacier, 211, 42);
    cue.surface = lib::Surface::water;
    const auto pose = lib::elemental::sample(scratch, cue);
    if (pose.omitted || pose.marks.empty()) {
        return 1;
    }
    const auto draw = [](std::span<const fx::Mark> layer) {
        // Your renderer can append a rectangle for each mark at
        // (foot.x + mark.x * scale, foot.y + mark.y * scale).
        // Soft lights use a tinted radial mask in place of the solid fill.
        size_t lights = 0;
        for (const auto& mark : layer) {
            lights += size_t(mark.light);
        }
        std::printf("%zu rectangles, %zu lights\n", layer.size() - lights, lights);
    };
    draw(pose.ground());
    // Draw actor here.
    draw(pose.body());
    draw(pose.front());
    return 0;
}
