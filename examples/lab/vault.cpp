#include "paint.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>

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
    const double max_off = grid.max_offset();
    const double ratio = double(model.anchor) / scroll_units;
    const double stride = double(h) + gap;
    const double middle = std::round(max_off * .5 / stride) * stride;
    const double anchor = model.anchor == scroll_units / 2 ? middle : max_off * ratio;
    const double move = double(model.time_ms) * stride / 520.;
    grid.offset = move == 0 || max_off == 0 ? anchor : std::fmod(anchor + move, max_off);
    if (model.selected) {
        (void)grid.reveal(model.selected - 1);
    }
    return grid;
}

void vault(App& app, const Grid& grid) {
    auto& ui = app.ui;
    constexpr std::string_view names[]{"Blade", "Ember", "Crystal", "Shield", "Tonic", "Boots",
                                       "Bow",   "Staff", "Ring",    "Scroll", "Codex", "Star",
                                       "Cloak", "Key",   "Violet",  "Satchel"};
    constexpr Color quality[]{rgb(0x79a9dc), rgb(0x7fdcb6), rgb(0xd797ed), rgb(0xf6bc68)};
    constexpr Image icons[]{
        tile(4 + 128 * 0, 260, 120, 120), tile(4 + 128 * 1, 260, 120, 120),
        tile(4 + 128 * 2, 260, 120, 120), tile(4 + 128 * 3, 260, 120, 120),
        tile(4 + 128 * 4, 260, 120, 120), tile(4 + 128 * 5, 260, 120, 120),
        tile(4 + 128 * 6, 260, 120, 120), tile(4 + 128 * 7, 260, 120, 120),
        tile(4 + 128 * 0, 388, 120, 120), tile(4 + 128 * 1, 388, 120, 120),
        tile(4 + 128 * 2, 388, 120, 120), tile(4 + 128 * 3, 388, 120, 120),
        tile(4 + 128 * 4, 388, 120, 120), tile(4 + 128 * 5, 388, 120, 120),
        tile(4 + 128 * 6, 388, 120, 120), tile(4 + 128 * 7, 388, 120, 120)};
    const auto range = grid.visible();
    const Clip clip(ui, grid.viewport);
    if (range.first >= range.end) {
        return;
    }
    const uint32_t cols = grid.columns;
    const float cell_w = (grid.viewport.w - float(cols - 1) * grid.gap) / float(cols);
    const float col_stride = cell_w + grid.gap;
    const double row_stride = double(grid.cell_height) + grid.gap;
    const double limit = grid.max_offset();
    const double top = grid.offset < 0. ? 0. : (grid.offset > limit ? limit : grid.offset);
    const float min_hit_h = std::min(33.f, grid.cell_height * .72f);
    for (uint32_t i = range.first; i < range.end; ++i) {
        const Rect cell{grid.viewport.x + float(i % cols) * col_stride,
                        grid.viewport.y + float(double(i / cols) * row_stride - top), cell_w,
                        grid.cell_height};
        // The catalogue is implicit. A slot has no object outside this loop.
        const uint32_t seed = (i + 119) * 2654435769u;
        const auto type = ((seed ^ (seed >> 16)) * 2246822519u) >> 28;
        const auto rim = quality[(seed >> 14) % 4];
        const uint32_t slot = i + 1;
        const bool selected = app.model.selected == slot;
        State state{};
        if (intersect(cell, grid.viewport).h >= min_hit_h) {
            char key[20];
            std::memcpy(key, "slot.", 5);
            char* const key_end = std::to_chars(key + 5, key + sizeof key, slot).ptr;
            char title[48];
            const auto name = names[type];
            std::memcpy(title, name.data(), name.size());
            char* tp = title + name.size();
            std::memcpy(tp, " / slot ", 8);
            tp += 8;
            const size_t digits = size_t(key_end - (key + 5));
            std::memcpy(tp, key + 5, digits);
            tp += digits;
            state = ui.control({key, size_t(key_end - key)}, {title, size_t(tp - title)}, cell,
                               Role::item, true, selected);
        }
        const bool high = selected || state.hot || state.focused;
        ui.fill(cell, selected ? aqua : high ? rim : rgb(0x253541));
        const auto inner = cell.inset(high ? 2.f : 1.f);
        ui.gradient(inner, high ? rgb(0x315566) : rgb(0x152330), ink);
        const float size = std::min(inner.w, inner.h);
        const Point center = cell.center();
        light(ui, center, size * 1.24f, {rim.r, rim.g, rim.b, 65});
        const float side = size * (state.pressed ? .76f : .94f);
        ui.image(centered(center, side, side), icons[type]);
        ui.fill({cell.x + 5, cell.y + 5, 3, 9}, rim);
        // A shape as well as a color distinguishes a pick from hover or focus.
        if (selected) {
            const auto at = Point{cell.right() - 11, cell.y + 11};
            dot(ui, at, 18, aqua);
            ui.line({at.x - 4, at.y}, {at.x - 1, at.y + 3}, 2, ink);
            ui.line({at.x - 1, at.y + 3}, {at.x + 4, at.y - 3}, 2, ink);
        }
        const uint32_t qty = 1u + (seed >> 19) % 99u;
        char count[4];
        size_t count_len = 1;
        if (qty >= 10u) {
            count[0] = char('0' + qty / 10u);
            count[1] = char('0' + qty % 10u);
            count_len = 2;
        } else {
            count[0] = char('0' + qty);
        }
        const auto box = cell.inset(5);
        text(ui, {count, count_len}, {box.x, box.bottom() - 14, box.w, 14}, 14, paper, Align::end);
    }
}
} // namespace project::paint
