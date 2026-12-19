#include "scenery.hpp"
#include <algorithm>
#include <cmath>

namespace project::paint {
namespace {
constexpr uint32_t columns = 128, rows = 64;
constexpr uint32_t patches = columns * rows;
static_assert(patches % 512 == 0 && patches + 2000 < quad_limit);
// sin(x+y) and cos(x+y) separate the fixed column terms from the animated
// row terms. Three trig pairs per row replace four trig calls per vertex.
struct Phase {
    float s, c;
    explicit Phase(float a = 0) { fast_sincos(a, s, c); }
    float sine(Phase b) const { return s * b.c + c * b.s; }
    float cosine(Phase b) const { return c * b.c - s * b.s; }
};
struct Column {
    float u, envelope;
    Phase a, b, c;
};
const auto basis = [] {
    std::array<Column, columns + 1> result;
    for (uint32_t i = 0; i <= columns; ++i) {
        const float x = float(i) / columns;
        result[i] = {x, std::sin(x * tau * .5f), Phase(x * 8.5f), Phase(x * 5.f), Phase(x * 17.f)};
    }
    return result;
}();

struct Edge {
    Point top, bottom;
};
struct Strip {
    std::array<Edge, columns + 1> points;
    Color color;
    void build(Rect field, float t, uint32_t row) {
        const float y = float(row) / float(rows - 1);
        const Phase a(y * 3.5f - t), b(y * 7 + t * .5f), c(t * .75f - y * 3.5f);
        const float thickness = std::max(1.1f, field.h * (.002f + .0038f * y));
        color = y < .48f   ? tint(rgb(0x657cfd, 161), aqua, y / .48f)
                : y < .74f ? tint(aqua, rgb(0xf7efa3), (y - .48f) / .26f)
                           : tint(rgb(0xf7efa3), rgb(0xff7556), (y - .74f) / .26f);
        const float base_x = field.x + field.w * (.04f + .14f * y);
        const float step_x = field.w * .78f;
        const float base_y = field.y + field.h * (.31f + y * .485f);
        const float slope_y = -field.h * .095f;
        const float fh = field.h;
        for (size_t i = 0; i < points.size(); ++i) {
            const auto& x = basis[i];
            const float wave =
                (.095f * x.a.sine(a) + .079f * x.b.cosine(b) + .031f * x.c.sine(c)) * x.envelope;
            const float px = base_x + step_x * x.u;
            const float py = base_y + slope_y * x.u + fh * wave;
            points[i] = {{px, py}, {px, py + thickness}};
        }
    }
};
} // namespace

void loom(Ui& ui, const Model& model, Rect field) {
    const float t = tau * float(model.time_ms) * 12 / float(cycle_ms);
    const auto groups = model.workload();
    const auto stride = patches / groups;
    light(ui, field.center(), field.w * .97f, rgb(0x0e675f, 84));
    // Compute every strip exactly once. Alternate two enclosing scissors to
    // force a batch boundary without hiding any ribbon pixels.
    Strip strip;
    uint32_t built_row = UINT32_MAX;
    for (uint32_t group = 0; group < groups; ++group) {
        const Clip clip(ui, field.inset((group & 1) ? 2.f : 1.f));
        const uint32_t start = group * stride;
        const uint32_t end = start + stride;
        uint32_t n = start;
        while (n < end) {
            const uint32_t row = n / columns;
            const uint32_t col0 = n - row * columns;
            if (row != built_row) {
                strip.build(field, t, row);
                built_row = row;
            }
            const uint32_t col_end = std::min(columns, col0 + (end - n));
            const Color col_c = strip.color;
            for (uint32_t col = col0; col < col_end; ++col) {
                const auto& a = strip.points[col];
                const auto& b = strip.points[col + 1];
                ui.polygon({a.top, b.top, b.bottom, a.bottom}, col_c, col_c);
            }
            n += col_end - col0;
        }
    }
}
} // namespace project::paint
