#include "skin.hpp"

namespace ruins::skin {
namespace {
void header(Ui& u, Rect r) {
    title(u, "Inventory", {r.x, r.y, r.w - 55, r.h}, 33);
    const auto button_rect = square({r.right() - 22, r.center().y}, 44);
    const auto state = u.control("pack.close", "Close inventory", button_rect);
    panel(u, button_rect.inset(3), state.hot || state.focused ? rgb(0x375456) : rgb(0x1f3338));
    const auto p = button_rect.center();
    const auto color = state.focused ? gold : ivory;
    u.line({p.x - 7, p.y - 7}, {p.x + 7, p.y + 7}, 2, color);
    u.line({p.x - 7, p.y + 7}, {p.x + 7, p.y - 7}, 2, color);
}
void tabs(Ui& u, Rect r, Group filter) {
    constexpr const char* names[]{"All", "Gear", "Supplies"};
    std::array<Rect, 3> columns{};
    const std::array<Track, 3> tracks{Track::grow(), Track::grow(), Track::grow()};
    if (!split(r, Axis::horizontal, 5, tracks, columns)) {
        return u.reject(Error::layout);
    }
    for (size_t i = 0; i < columns.size(); ++i) {
        const bool selected = i == size_t(filter);
        const Rect cell = columns[i];
        const auto state = u.control(tab_keys[i], names[i], cell, Role::tab, true, selected);
        const auto c = selected ? gold : state.hot || state.focused ? ivory : quiet;
        if (state.hot || state.focused || selected) {
            panel(u, cell, selected ? rgb(0x253a3c) : rgb(0x182e34), 5);
        }
        body(u, names[i], cell, 18, c, Align::center, .35f);
        if (selected) {
            u.fill({cell.x + 4, cell.bottom() - 2, cell.w - 8, 2}, gold);
        }
        if (state.focused) {
            u.stroke(cell, 1, gold);
        }
    }
}

void inventory(Ui& u, const Model& m, Rect r, float gap) {
    const float side = (r.w - gap * 3) / 4;
    const Grid grid{r, uint32_t(std::size(items)), 4, side, gap};
    Clip clip(u, r);
    uint32_t position = 0;
    for (size_t i = 0; i < std::size(items); ++i) {
        const auto& item = items[i];
        if (m.filter != Group::all && item.group != m.filter) {
            continue;
        }
        const Rect cell = grid.cell(position++);
        const bool selected = i == m.selected;
        const auto s = u.control(item.key, item.name, cell, Role::item, true, selected);
        panel(u, cell, s.focused ? ivory : selected ? gold : s.hot ? blue : rgb(0x415658));
        panel(u,
              cell.inset(s.focused  ? 3
                         : selected ? 2
                                    : 1.25f),
              selected ? rgb(0x394838)
              : s.hot  ? rgb(0x1f3e46)
                       : rgb(0x14292f),
              7);
        u.image(cell, glow, selected ? rgb(0xf3ad47, 96) : rgb(0x588892, 74));
        u.image(cell.inset(side * (s.pressed ? .20f : .12f)), icon(item.icon),
                m.counts[i] ? Color{} : rgb(0x737b7d, 140));
        if (m.equipped == i) {
            const auto p = Point{cell.x + 10, cell.y + 10};
            diamond(u, p, 9, ink);
            diamond(u, p, 6, blue);
        }
        if (item.group == Group::supplies) {
            const Rect count{cell.right() - 21, cell.bottom() - 19, 20, 18};
            panel(u, count, rgb(0x051016, 224), 5);
            const char value[]{char('0' + m.counts[i]), 0};
            body(u, value, count, 15, ivory, Align::center);
        }
    }
}

void details(Ui& u, const Model& m, Rect r, bool compact) {
    const auto& it = items[m.selected];
    const bool gear = it.group == Group::gear;
    const bool worn = m.selected == m.equipped;
    const bool enabled = m.usable();
    const float top = r.y;
    const float size = compact ? 76.f : 69.f;
    if (compact) {
        u.image(square({r.center().x, top + size * .5f}, size), icon(it.icon));
        title(u, it.name, {r.x, top + size + 4, r.w, 31}, 25, ivory, Align::center);
        body(u, it.effect, {r.x, top + size + 36, r.w, 22}, 17, blue, Align::center);
    } else {
        ornament(u, {r.center().x, top + 3}, r.w);
        u.image({r.x, top + 13, size, size}, icon(it.icon));
        const float x = r.x + size + 13;
        const float width = r.right() - x;
        body(u, gear ? "EQUIPMENT" : "SUPPLY", {x, top + 13, width, 16}, 13, gold, Align::start, 1.6f);
        title(u, it.name, {x, top + 28, width, 32}, 25);
        body(u, it.effect, {x, top + 60, width, 22}, 17, blue);
    }
    const char* action = gear                    ? (worn ? "Equipped" : "Equip")
                         : !m.counts[m.selected] ? "Depleted"
                         : enabled               ? "Use item"
                                                 : "Already full";
    const Rect use{r.x, r.bottom() - 46, r.w, 46};
    const auto state = u.control("pack.use", action, use, Role::button, enabled);
    button(u, use, state, action, enabled);
}
} // namespace

void pack(App& app, Rect safe) {
    auto& u = app.ui;
    const auto& model = app.model;
    const bool compact = safe.h < 550;
    const bool center = compact || safe.w < 650;
    const float gap = compact ? 6.f : 8.f;
    const float inset = compact ? 18.f : 22.f;
    const float height = std::min(safe.h - 20, compact ? 370.f : 602.f);
    const float width = compact ? std::min(682.f, safe.w - 30) : std::min(424.f, safe.w - 22);
    Rect r = centered(safe.center(), width, height);
    if (!center) {
        r.x = safe.right() - r.w - 30;
    }
    framed(u, r, rgb(0x0a1c23, 251), edge, 2);
    u.gradient(r.inset(9), rgb(0x214042, 120), rgb(0x09171f, 0));
    const Rect inner = r.inset(inset);
    header(u, {inner.x, inner.y - 6, inner.w, 46});
    const float tab_y = inner.y + (compact ? 43 : 50);
    const float y = tab_y + (compact ? 49 : 55);
    const float space = inner.bottom() - y;
    const float grid_height =
        std::min((inner.w - gap * 3) * .75f + 2 * gap, compact ? space : space - 158);
    const float grid_width = (grid_height - 2 * gap) * (4.f / 3) + 3 * gap;
    const float grid_x = compact ? inner.x : inner.center().x - grid_width / 2;
    tabs(u, {grid_x, tab_y, grid_width, 42}, model.filter);
    inventory(u, model, {grid_x, y, grid_width, grid_height}, gap);
    if (compact) {
        const float x = grid_x + grid_width + 25;
        details(u, model, {x, tab_y + 7, inner.right() - x, inner.bottom() - tab_y - 7}, true);
    } else {
        details(u, model, {inner.x, inner.bottom() - 147, inner.w, 147}, false);
    }
}

void result(App& app, Rect safe) {
    auto& u = app.ui;
    const bool won = app.model.page == Page::reward;
    const Rect r = centered(safe.center(), std::min(390.f, safe.w - 26), 328);
    framed(u, r, ink, edge, 2);
    const auto x = r.center().x;
    const auto image = square({x, r.y + 84}, 103);
    u.image(image.inset(-36), glow, rgb(0xf4af38, 95));
    u.image(image, icon(won ? 11 : 0));
    title(u, won ? "The sunstone" : "Aster has fallen", {r.x, r.y + 134, r.w, 44}, 32, ivory,
          Align::center);
    const auto message = won ? "The Warden falls. The sunstone lights the path through the gate."
                             : "Raise a ward before you strike to block the Warden's next blow.";
    const auto text = paragraph(u, atlas::body, message, {r.x + 29, r.y + 176, r.w - 58, 44},
                                {18, quiet, Align::center}, 22);
    if (text.truncated) {
        return u.reject(Error::layout);
    }
    ornament(u, {x, r.y + 225}, r.w * .70f);
    const auto restart = centered({x, r.bottom() - 53}, r.w - 70, 46);
    const auto state = u.control("run.again", "Play again", restart);
    button(u, restart, state, "Play again");
}
} // namespace ruins::skin
