#include "atlas.hpp"
#include "project.hpp"
#include <algorithm>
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
constexpr Destination stops[]{{"waypoint.1", "Harbor", {1, 5}},
                              {"waypoint.2", "Summit", {2, 1}},
                              {"waypoint.3", "Grove", {5, 3}}};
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
        diamond(u, p, 20, 10, selected == i ? amber : mint);
        diamond(u, p, 15, 7, rgb(0x19343b));
    }
    const auto at = map.project(cursor);
    u.line(at, {at.x, at.y - 28}, 2, amber);
    diamond(u, {at.x, at.y - 27}, 10, 14, amber);
    diamond(u, {at.x, at.y - 27}, 5, 8, rgb(0xfff8c7));
}
} // namespace

Viewport viewport(int w, int h, Insets edges, float) {
    const float scale = std::min((float(w) - edges.left - edges.right) / 420,
                                 (float(h) - edges.top - edges.bottom) / 520);
    return Viewport::fit(w, h, edges, scale);
}

Error App::render(Viewport v) {
    return compose(ui, v, 1, atlas::white, [&] {
        const Point c = v.safe.center();
        ui.gradient(v.screen, rgb(0x0c202b), rgb(0x081219));
        label(ui, atlas::body, "WAYSTONE", centered({c.x, c.y - 208}, 360, 40),
              {28, amber, Align::center, 5});
        label(ui, atlas::body, "Choose a destination", centered({c.x, c.y - 171}, 360, 28),
              {18, mint, Align::center});
        const auto a = stops[origin].tile, b = stops[selected].tile;
        const float t = remaining ? 1 - float(remaining) / duration : 0;
        const float f = t * t * (3 - 2 * t);
        island(ui, {c.x, c.y - 35}, {a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f}, selected);
        std::array<Rect, 3> cells{};
        constexpr std::array tracks{Track::grow(), Track::grow(), Track::grow()};
        if (!split(centered({c.x, c.y + 109}, 360, 48), Axis::horizontal, 8, tracks, cells)) {
            return ui.reject(Error::layout);
        }
        for (size_t i = 0; i < cells.size(); ++i) {
            widgets::button(ui, atlas::body, cells[i], stops[i].id, stops[i].name, {}, !remaining,
                            i == selected, Role::tab);
        }
        widgets::ButtonStyle style;
        style.surface = rgb(0x146457);
        style.border = mint;
        const auto travel = centered({c.x, c.y + 176}, 360, 54);
        widgets::button(ui, atlas::body, travel, "travel",
                        remaining            ? "Traveling"
                        : origin == selected ? "Arrived"
                                             : "Travel",
                        style, !remaining && origin != selected);
        if (remaining) {
            widgets::meter(ui, {travel.x, travel.bottom() + 6, travel.w, 7}, t, 1, {mint, mint});
        }
    });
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
}
bool App::restore(reload::Reader& in) {
    origin = in.read(2);
    selected = in.read(2);
    remaining = in.read(duration);
    return in.done();
}
} // namespace project
