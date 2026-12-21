#include "atlas.hpp"
#include "project.hpp"

namespace project {
using namespace rift;
Viewport viewport(int w, int h, Insets edges, float) {
    const float width = float(w) - edges.left - edges.right,
                height = float(h) - edges.top - edges.bottom;
    const bool wide = width > height * 1.3f;
    return Viewport::fit(w, h, edges,
                         std::min(width / (wide ? 840 : 398), height / (wide ? 412 : 590)));
}
void App::controls(Viewport view) {
    if (scene.hidden) {
        ui.control("view.hide", "Show controls", view.safe, Role::toggle, true, true);
        return;
    }
    const bool wide = view.safe.w >= 800;
    const auto n = wide ? 8 : 4;
    const float w = wide ? 96.f : 90.f, h = 46, gap = 3;
    const float width = (w + gap) * float(n) - gap + 12;
    const Rect panel{view.safe.center().x - width * .5f, view.safe.bottom() - (wide ? 72.f : 119.f),
                     width, wide ? h + 12 : h * 2 + gap + 12};
    const auto border = rgb(0xf5cb81), shell = rgb(0x0c1c26, 240), mint = rgb(0x8ae2c6);
    ui.fill(panel.shifted(0, 3), rgb(0x081725, 128));
    ui.fill(panel, border);
    ui.fill(panel.inset(1.5f), shell);
    int i = 0;
    const auto item = [&](const char* key, const char* title, Role role, bool on = false,
                          bool gold = false) {
        Rect box{panel.x + 6 + float(i % n) * (w + gap), panel.y + 6 + float(i / n) * (h + gap), w, h};
        ++i;
        const auto state = ui.control(key, title, box, role, true, on);
        const auto accent = gold ? border : mint;
        auto fill = on ? accent : gold ? rgb(0x594434) : rgb(0x1d3641);
        if (state.pressed) {
            fill = rgb(0xe6b675);
        }
        const auto outline = state.focused || state.hot;
        if (outline) {
            ui.fill(box, rgb(0xffedc1));
        }
        ui.fill(box.inset(outline ? 2 : 0), fill);
        label(ui, atlas::body, title, box,
              {17,
               on || state.pressed ? rgb(0x0c2831)
               : gold              ? border
                                   : rgb(0xe1f0ee),
               Align::center});
    };
    item("look.day", "Day", Role::tab, !scene.night, true);
    item("look.night", "Night", Role::tab, scene.night, true);
    item("look.shade", "Lighting", Role::toggle, scene.shaded());
    item("look.water", "Water", Role::toggle, scene.water);
    item("look.detail",
         scene.reduced    ? "Low FX"
         : pressure.low() ? "Auto low"
                          : "Full FX",
         Role::toggle, !scene.reduced && !pressure.low());
    item("walk.cross",
         scene.walk.moving     ? "Turn back"
         : scene.walk.position ? "Return"
                               : "Cross",
         Role::button, false, true);
    item("view.pause", scene.paused ? "Resume" : "Pause", Role::toggle, scene.paused);
    item("view.hide", "Hide", Role::toggle);
}
Error App::render(Viewport v) {
    water::Stats sample;
    const auto e = compose(ui, v, uint16_t(pages.size()), atlas::white, [&] {
        sample = river(v);
        controls(v);
    });
    if (e == Error::ok) {
        stats = sample;
    }
    return e;
}
} // namespace project
