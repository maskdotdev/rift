#include "atlas.hpp"
#include "project.hpp"
#include <algorithm>
#include <cstdio>
#include <rift/widgets.hpp>

namespace project {
using namespace rift;
namespace {
constexpr auto amber = rgb(0xffcc73), mint = rgb(0x9df1d1);
constexpr uint32_t duration = 750;
struct Destination {
    const char* id;
    const char* name;
    Point tile;
};
constexpr Destination stops[]{{"waypoint.1", "Harbor", {1, 5}},  {"waypoint.2", "Summit", {2, 1}},
                              {"waypoint.3", "Grove", {5, 3}},   {"waypoint.4", "Shrine", {3, 6}},
                              {"waypoint.5", "Quarry", {1, 3}},  {"waypoint.6", "Reef", {6, 1}},
                              {"waypoint.7", "Lookout", {0, 1}}, {"waypoint.8", "Foundry", {3, 3}},
                              {"waypoint.9", "Falls", {5, 5}},   {"waypoint.10", "Grotto", {4, 0}},
                              {"waypoint.11", "Beacon", {6, 4}}, {"waypoint.12", "Meadow", {3, 4}}};
constexpr uint32_t count = std::size(stops);
Grid destinations(Point center, double offset) {
    return {centered(center, 350, 104), count, 3, 48, 8, offset};
}
void diamond(Ui& u, Point p, float x, float y, Color c) {
    u.polygon({{{p.x, p.y - y}, {p.x + x, p.y}, {p.x, p.y + y}, {p.x - x, p.y}}}, c, c);
}
void island(Ui& u, Point center, Point cursor, uint32_t selected) {
    const Isometric map{{center.x, center.y - 79}, 52, 26};
    for (int y = 0; y < 7; ++y) {
        for (int x = 0; x < 7; ++x) {
            const Point p = map.project({float(x), float(y)});
            const auto c = (x * 9 + y * 7) % 5;
            const auto top = c == 0 ? rgb(0x2b6562) : c < 3 ? rgb(0x255454) : rgb(0x23494e);
            diamond(u, {p.x, p.y + 12}, 26, 13, rgb(0x102730));
            diamond(u, {p.x, p.y + 4}, 26, 13, rgb(0x18363f));
            diamond(u, p, 25, 12, top);
        }
    }
    for (size_t i = 0; i < std::size(stops); ++i) {
        const auto p = map.project(stops[i].tile);
        const float size = selected == i ? 20.f : 9.f;
        diamond(u, p, size, size * .5f, selected == i ? amber : mint);
        diamond(u, p, size - 6, (size - 6) * .5f, rgb(0x19343b));
    }
    const auto at = map.project(cursor);
    u.line(at, {at.x, at.y - 28}, 2, amber);
    diamond(u, {at.x, at.y - 27}, 10, 14, amber);
    diamond(u, {at.x, at.y - 27}, 5, 8, rgb(0xfff8c7));
}
} // namespace

Viewport viewport(int w, int h, Insets edges, float) {
    const auto width = float(w) - edges.left - edges.right;
    const auto height = float(h) - edges.top - edges.bottom;
    const bool wide = width >= height * 1.35f;
    const float scale = std::min(width / (wide ? 840 : 420), height / (wide ? 408 : 580));
    return Viewport::fit(w, h, edges, scale);
}

Error App::render(Viewport v) {
    const Point c = v.safe.center();
    const bool wide = v.safe.w >= v.safe.h * 1.35f;
    const Point map = wide ? Point{c.x - 206, c.y + 38} : Point{c.x, c.y - 71};
    const Point menu = wide ? Point{c.x + 206, c.y - 16} : Point{c.x, c.y + 110};
    grid = destinations({menu.x - 5, menu.y}, grid.offset);
    const auto result = compose(
        ui, v, 1, atlas::white,
        [&] {
            ui.gradient(v.screen, rgb(0x0c202b), rgb(0x081219));
            label(ui, atlas::body, "WAYSTONE", centered({map.x, map.y - 171}, 360, 40),
                  {28, amber, Align::center, 5});
            label(ui, atlas::body, "Choose a destination",
                  centered(wide ? Point{menu.x, menu.y - 92} : Point{map.x, map.y - 134}, 360, 28),
                  {18, mint, Align::center});
            const auto a = stops[origin].tile, b = stops[selected].tile;
            const float t = remaining ? 1 - float(remaining) / duration : 0;
            const float f = t * t * (3 - 2 * t);
            island(ui, map, {a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f}, selected);
            {
                Clip clip(ui, grid.viewport);
                const auto visible = grid.visible();
                for (auto i = visible.first; i < visible.end; ++i) {
                    widgets::button(ui, atlas::body, grid.cell(i), stops[i].id, stops[i].name, {},
                                    !remaining, i == selected, Role::item);
                }
            }
            const auto rail = Rect{grid.viewport.right() + 6, grid.viewport.y, 4, grid.viewport.h};
            ui.fill(rail, rgb(0x203840));
            const auto thumb = rail.h * rail.h / float(grid.max_offset() + rail.h);
            const auto progress = grid.max_offset() > 0 ? float(grid.offset / grid.max_offset()) : 0.f;
            ui.fill({rail.x, rail.y + progress * (rail.h - thumb), rail.w, thumb}, mint);
            widgets::ButtonStyle style;
            style.surface = rgb(0x146457);
            style.border = mint;
            const auto travel = centered({menu.x, menu.y + 101}, 360, 54);
            char title[64];
            const char* verb = remaining            ? "Traveling to"
                               : origin == selected ? "Arrived at"
                                                    : "Travel to";
            std::snprintf(title, sizeof title, "%s %s", verb, stops[selected].name);
            widgets::button(ui, atlas::body, travel, "travel", title, style,
                            !remaining && origin != selected);
            if (remaining) {
                widgets::meter(ui, {travel.x, travel.bottom() + 6, travel.w, 7}, t, 1, {mint, mint});
            }
        },
        request_focus ? request_focus : "");
    if (result == Error::ok) {
        request_focus = nullptr;
    }
    return result;
}
bool App::intercept(Event event) {
    if (remaining) {
        return false;
    }
    if (ui.scroll(grid, event)) {
        return true;
    }
    // Reveal a destination before requesting focus so the controller can reach
    // rows that did not have any controls in the old viewport.
    int delta = 0;
    switch (event.kind) {
    case EventKind::above:
        delta = -int(grid.columns);
        break;
    case EventKind::below:
        delta = int(grid.columns);
        break;
    case EventKind::previous:
        delta = -1;
        break;
    case EventKind::next:
        delta = 1;
        break;
    default:
        return false;
    }
    const auto focused = ui.focused();
    for (int i = 0; i < int(count); ++i) {
        if (focused.view() == stops[i].id && i + delta >= 0 && i + delta < int(count)) {
            const uint32_t next = uint32_t(i + delta);
            if (grid.reveal(next)) {
                request_focus = stops[next].id;
                return true;
            }
        }
    }
    return false;
}
void App::intent(Name key) {
    if (remaining) {
        return;
    }
    if (key.view() == "travel" && origin != selected) {
        remaining = duration;
    }
    for (uint32_t i = 0; i < std::size(stops); ++i) {
        if (key.view() == stops[i].id) {
            selected = i;
        }
    }
}
void App::advance(uint32_t ms) {
    if (!remaining) {
        return;
    }
    remaining -= std::min(remaining, ms);
    if (!remaining) {
        origin = selected;
    }
}
void App::save(reload::Writer& out) const {
    out.write(origin);
    out.write(selected);
    out.write(remaining);
    out.write(uint32_t(grid.offset * 64 + .5));
}
bool App::restore(reload::Reader& in) {
    const auto from = in.read(count - 1);
    const auto destination = in.read(count - 1);
    const auto time = in.read(duration);
    const auto offset = in.read(uint32_t(destinations({}, 0).max_offset() * 64));
    if (!in.done() || (from == destination && time)) {
        return false;
    }
    origin = from;
    selected = destination;
    remaining = time;
    grid.offset = double(offset) / 64;
    return true;
}
} // namespace project
