#include "paint.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace project::paint {
Grid table(Rect field, const Model& model) {
    const float gap = field.w < 540 ? 5.f : 8.f;
    const uint32_t cols = std::clamp(uint32_t(field.w / 76), 4u, 12u);
    const float w = (field.w - gap * float(cols - 1)) / float(cols);
    // Fit full rows at both stops. While scrolling, at most one extra
    // row straddles the clip, independent of the size of the catalogue.
    const float rows = std::clamp(std::round((field.h + gap) / (w * .91f + gap)), 2.f, 8.f);
    const float h = (field.h + gap) / rows - gap;
    Grid grid{field, model.workload(), cols, h, gap, 0};
    const double ratio = double(model.anchor) / scroll_units;
    const double stride = double(h) + gap;
    const double middle = std::round(grid.max_offset() * .5 / stride) * stride;
    const double anchor = model.anchor == scroll_units / 2 ? middle : grid.max_offset() * ratio;
    const double move = double(model.time_ms) * (double(h) + gap) / 520.;
    grid.offset =
        move == 0 || grid.max_offset() == 0 ? anchor : std::fmod(anchor + move, grid.max_offset());
    if (model.selected) {
        (void)grid.reveal(model.selected - 1);
    }
    return grid;
}

void vault(App& app, const Grid& grid) {
    auto& ui = app.ui;
    constexpr const char* names[]{"Blade", "Ember", "Crystal", "Shield", "Tonic", "Boots",
                                  "Bow",   "Staff", "Ring",    "Scroll", "Codex", "Star",
                                  "Cloak", "Key",   "Violet",  "Satchel"};
    constexpr Color quality[]{rgb(0x79a9dc), rgb(0x7fdcb6), rgb(0xd797ed), rgb(0xf6bc68)};
    const auto range = grid.visible();
    const Clip clip(ui, grid.viewport);
    for (uint32_t i = range.first; i < range.end; ++i) {
        const Rect cell = grid.cell(i);
        // The catalogue is implicit. A slot has no object outside this loop.
        const uint32_t seed = (i + 119) * 2654435769u;
        const auto type = ((seed ^ (seed >> 16)) * 2246822519u) >> 28;
        const auto rim = quality[(seed >> 14) % 4];
        const bool selected = app.model.selected == i + 1;
        char key[28], title[48];
        std::snprintf(key, sizeof key, "slot.%u", i + 1);
        std::snprintf(title, sizeof title, "%s / slot %u", names[type], i + 1);
        State state{};
        if (intersect(cell, grid.viewport).h >= std::min(33.f, cell.h * .72f)) {
            state = ui.control(key, title, cell, Role::item, true, selected);
        }
        const bool high = selected || state.hot || state.focused;
        ui.fill(cell, selected ? aqua : high ? rim : rgb(0x253541));
        const auto inner = cell.inset(high ? 2.f : 1.f);
        ui.gradient(inner, high ? rgb(0x315566) : rgb(0x152330), ink);
        const float size = std::min(inner.w, inner.h);
        light(ui, cell.center(), size * 1.24f, {rim.r, rim.g, rim.b, 65});
        const auto icon = tile(4 + 128 * int(type % 8), 260 + 128 * int(type / 8), 120, 120);
        const float side = size * (state.pressed ? .76f : .94f);
        ui.image(centered(cell.center(), side, side), icon);
        ui.fill({cell.x + 5, cell.y + 5, 3, 9}, rim);
        // A shape as well as a color distinguishes a pick from hover or focus.
        if (selected) {
            const auto at = Point{cell.right() - 11, cell.y + 11};
            dot(ui, at, 18, aqua);
            ui.line({at.x - 4, at.y}, {at.x - 1, at.y + 3}, 2, ink);
            ui.line({at.x - 1, at.y + 3}, {at.x + 4, at.y - 3}, 2, ink);
        }
        char count[8];
        std::snprintf(count, sizeof count, "%u", 1u + (seed >> 19) % 99);
        const auto box = cell.inset(5);
        text(ui, count, {box.x, box.bottom() - 14, box.w, 14}, 14, paper, Align::end);
    }
}
} // namespace project::paint
