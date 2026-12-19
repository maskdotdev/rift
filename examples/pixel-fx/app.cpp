#include "paint.hpp"

#include <algorithm>
#include <cmath>

namespace project {
using namespace rift;
Viewport viewport(int width, int height, Insets safe, float density) {
    if (!(density >= .25f && density <= 16)) {
        return {};
    }
    const float w = float(width) - safe.left - safe.right;
    const float h = float(height) - safe.top - safe.bottom;
    const bool portrait = w < h * 1.13f;
    const bool compact = w / density < 1024 || h / density < 575;
    const float design_w = portrait ? 420 : compact ? 820 : 1280;
    const float design_h = portrait ? 610 : compact ? 390 : 670;
    return Viewport::fit(width, height, safe, std::min(w / design_w, h / design_h));
}

namespace paint {
namespace {
int round_px(float v) {
    return int(std::round(v));
}
Stage stage_for(Viewport v) {
    const auto s = v.safe;
    const bool tall = s.w < 1.13f * s.h;
    const float cell = std::min(s.w / (tall ? 185.f : 334.f), s.h / (tall ? 274.f : 226.f));
    const int pixel = std::clamp(int(std::floor(cell * v.scale + .5f)), 1, 256);
    const float x = std::round(s.center().x * v.scale) / v.scale;
    const float y = std::round((s.y + s.h * (tall ? .587f : .644f)) * v.scale) / v.scale;
    return {{{x, y}, pixel, v.scale}, float(pixel) / v.scale};
}
void sky(Ui& ui, const Model& m, Viewport v, Stage s) {
    const auto landscape_box = s.box(-320, -256, 640, 384);
    ui.fill(v.screen, rgb(0x0a1027));
    if (landscape_box.x > v.screen.x) {
        const float edge = landscape_box.x;
        ui.image({0, landscape_box.y, edge, landscape_box.h}, sprite(0, 0, 51, 1152));
    }
    if (landscape_box.right() < v.screen.right()) {
        ui.image({landscape_box.right(), landscape_box.y, v.screen.right() - landscape_box.right(),
                  landscape_box.h},
                 sprite(1869, 0, 51, 1152));
    }
    ui.image(landscape_box, landscape);
    const bool tall = v.safe.w < v.safe.h * 1.13f;
    const int mx = -std::min(95, int(v.safe.w / s.cell * .31f));
    const int my = tall ? -std::min(168, int(v.safe.h / s.cell * .34f))
                        : std::max(-107, int((v.safe.y + 79 - s.grid.anchor.y) / s.cell));
    ui.image(s.box(mx - 67, my - 67, 134, 134), glow, rgb(0x8aa9e8, 162));
    ui.image(s.box(mx - 18, my - 18, 37, 37), sprite(1404, 1194, 74, 74));
    // A few pinpoints wink independently. The landscape itself costs one quad.
    const int tick = int(m.time_ms);
    for (int i = 0; i < 52; ++i) {
        const int x = int(fx::noise(72, uint32_t(i)) % 407) - 203;
        const int y = -int(fx::noise(61, uint32_t(i)) % 117) - 93;
        const float t = fx::wave(tick * 1024 / 2400 + i * 85);
        if (t > 0) {
            ui.fill(s.box(x, y, 1, 1), rgb(0xcbdcff, uint8_t(231 * t)));
            if (t > .92f && i % 4 == 0) {
                ui.fill(s.box(x - 1, y, 3, 1), rgb(0xcbdcff, 92));
                ui.fill(s.box(x, y - 1, 1, 3), rgb(0xcbdcff, 92));
            }
        }
    }
    for (int dir : {-1, 1}) {
        const int x = dir * 108;
        const int frame = (tick / 100 + (dir == 1 ? 3 : 0)) % 8;
        ui.image(s.box(x - 36, -58, 72, 85), glow, rgb(0xff6523, uint8_t(135 + 9 * frame)));
        ui.image(s.box(x - 14, -42, 29, 28), sprite(6 + 96 * frame, 1155, 87, 84));
        ui.image(s.box(x - 22, -42, 44, 38), glow, rgb(0xff9f32, 110));
        for (int j = 0; j < 6; ++j) {
            const int age = (tick + j * 337 + dir * 129 + 1200) % 1200;
            const int drift = round_px(6 * fx::wave(age / 2 + 720 * j));
            ui.fill(s.box(x + drift, -25 - age / 40, 1, 1), rgb(0xffc556, uint8_t(240 - age / 5)));
        }
    }
}
void actor(Ui& ui, const Model& m, Stage s, int shift) {
    const int tick = int(m.time_ms);
    const int frame = (tick / 150) % 8;
    const auto color = m.colors();
    const int ms = tick - int(fx::timing(m.kind()).impact_ms);
    const float charge = ms < 0 ? 1 + float(ms) / 600 : std::clamp(1 - float(ms) / 600, 0.f, 1.f);
    ui.image(s.box(-95, 3, 34, 9), glow, rgb(0x000011, 232));
    ui.image(s.box(-101, -39, 42, 48), sprite(1921, 144 * frame, 126, 144));
    ui.image(s.box(-80, -42, 36, 36), glow, rgb(color.mid, uint8_t(93 + charge * 142)));
    ui.fill(s.box(-63, -25, 3, 3), rgb(color.bright));
    ui.fill(s.box(-62, -26, 1, 5), rgb(color.pale));
    ui.fill(s.box(-62, -24, 1, 1), rgb(color.core));
    if (ms < 0) {
        const int duration = int(fx::timing(m.kind()).impact_ms);
        for (int i = 10; i >= 0; --i) {
            const float f = 1 + float(ms - i * 11) / float(duration);
            if (f <= 0) {
                continue;
            }
            const int x = -62 + round_px(float(62 - shift) * f);
            const int y = -24 + round_px(f * 12 - 86 * f * (1 - f));
            ui.image(s.box(x - 9, y - 9, 18, 18), glow, rgb(color.mid, uint8_t(170 - 14 * i)));
            ui.fill(s.box(x, y, 1, i < 4 ? 2 : 1), rgb(i < 4 ? color.core : color.bright));
        }
    }
}

Counts scene(App& app, Viewport v, Stage s) {
    auto& ui = app.ui;
    const auto& model = app.model;
    Counts counts;
    sky(ui, model, v, s);
    const auto motes =
        app.buffer.sample(model.cloud(), {.particles = cloud_limit, .marks = cloud_marks});
    counts.add(motes);
    fx::draw(ui, motes.marks, s.grid, glow);
    auto cue = model.cue();
    // Leave enough sky above the contact point for the source star on
    // short landscape screens. The floor and art grid stay fixed.
    if (cue.kind == fx::Kind::storm) {
        const bool tall = v.safe.w < v.safe.h * 1.13f;
        const bool compact = v.safe.w < 1050 || v.safe.h < 545;
        const float top = v.safe.y + (tall ? 132 : compact ? 69 : 35);
        const int visible = int((s.grid.anchor.y - top) / s.cell);
        cue.source_y = int16_t(-std::clamp(visible, 14, -int(cue.source_y)));
    }
    const auto spell = app.buffer.sample(cue);
    counts.add(spell);
    fx::draw(ui, spell.ground(), s.grid, glow);
    auto keeper_stage = s;
    const float margin = v.safe.w / (2 * s.cell);
    const int shift = int(std::clamp(std::ceil(106 - margin), 0.f, 14.f));
    keeper_stage.grid.anchor.x += float(shift) * s.cell;
    actor(ui, model, keeper_stage, shift);
    fx::draw(ui, spell.body(), s.grid, glow);
    fx::draw(ui, spell.front(), s.grid, glow);
    return counts;
}
} // namespace
} // namespace paint

Error App::render(Viewport v) {
    Counts next;
    const auto result = compose(ui, v, 1, paint::white, [&] {
        const auto stage = paint::stage_for(v);
        next = paint::scene(*this, v, stage);
        paint::hud(ui, model, next, v, stage);
    });
    if (result == Error::ok) {
        counts = next;
    }
    return result;
}
} // namespace project
