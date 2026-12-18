#pragma once
#include <rift/text.hpp>

namespace rift::widgets {
struct ButtonStyle {
    Color surface = rgb(0x152932), border = rgb(0x467276), text = rgb(0xdef2ef);
    Color selected = rgb(0x1b5356), hover = rgb(0x265259), pressed = rgb(0x0e353a);
    Color focus = rgb(0xffda8c), disabled = rgb(0x778a8a);
    float size = 18;
};

inline State button(Ui& ui, const Font& font, Rect r, std::string_view id, std::string_view title,
                    const ButtonStyle& style = {}, bool enabled = true, bool selected = false,
                    Role role = Role::button) {
    const State state = ui.control(id, title, r, role, enabled, selected);
    if (ui.error() != Error::ok || intersect(ui.clip(), r).empty()) {
        return {};
    }
    const auto fill = state.pressed ? style.pressed
                      : state.hot   ? style.hover
                      : selected    ? style.selected
                                    : style.surface;
    const auto rim = state.focused || state.hot || selected ? style.focus : style.border;
    ui.fill(r, fill);
    ui.stroke(r, state.focused ? 3.f : 1.f, rim);
    label(ui, font, title, r.inset({5, 1, 5, 1}).shifted(0, state.pressed ? 1.f : 0.f),
          {style.size, enabled ? style.text : style.disabled, Align::center});
    return state;
}

struct MeterStyle {
    Color high, low;
    Color bed = rgb(0x090f14, 245), border = rgb(0x928065), shine = rgb(0xfffdd6, 130);
};

inline void meter(Ui& ui, Rect r, float current, float maximum, MeterStyle style) {
    if (!valid(r) || !(maximum > 0 && std::isfinite(maximum) && current >= 0 && current <= maximum)) {
        return ui.reject(Error::layout);
    }
    ui.fill(r, style.bed);
    ui.stroke(r, 1, style.border);
    const auto inner = r.inset(2);
    if (inner.empty() || current == 0) {
        return;
    }
    const Rect fill{inner.x, inner.y, inner.w * (current / maximum), inner.h};
    ui.gradient(fill, style.high, style.low);
    ui.fill({fill.x, fill.y, fill.w, inner.h < 1 ? inner.h : 1}, style.shine);
}
} // namespace rift::widgets
