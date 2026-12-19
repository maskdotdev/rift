#include "scenery.hpp"

namespace project::paint {
namespace {
struct District {
    Ui& ui;
    Isometric iso;
    float span, time, dawn, iso_ratio, inv_side, day_dim;
    int side;
    Color c_shade, c_left_a, c_left_b, c_right_a, c_right_b, c_roof_a, c_roof_b, c_win_dim, c_mast;
    Color c_street_bg, c_street_fg;

    District(Ui& u, Isometric i, float sp, float tm, float dw, int s)
        : ui(u), iso(i), span(sp), time(tm), dawn(dw), iso_ratio(i.height / i.width),
          inv_side(1.f / float(s)), day_dim(1.f - .41f * dw), side(s),
          c_shade(sun(0x080f2d, 0x553e66)), c_left_a(sun(0x18305d, 0xe98770)),
          c_left_b(sun(0x286791, 0xffc17c)), c_right_a(sun(0x0c1534, 0x55406b)),
          c_right_b(sun(0x252755, 0x915674)), c_roof_a(sun(0x365682, 0xf0ad93)),
          c_roof_b(sun(0x63b9c9, 0xffe1a1)), c_win_dim(sun(0x3479ab, 0x835476)),
          c_mast(sun(0xa6d5fd, 0x673e60)), c_street_bg(sun(0x0c1a3a, 0x594b69)),
          c_street_fg(sun(0x4482a4, 0xffbf99)) {}

    Color sun(uint32_t midnight, uint32_t sunrise) const {
        return tint(rgb(midnight), rgb(sunrise), dawn);
    }
    // A box has two visible faces and a diamond roof. All offsets use the
    // ground projection, including the elevated crowns and the traffic lanes.
    void block(Point p, float w, float h, Color left, Color right, Color roof) const {
        const float d = w * iso_ratio;
        const Point a{p.x - w, p.y - h}, b{p.x, p.y + d - h}, c{p.x + w, p.y - h};
        ui.polygon({a, b, {p.x, p.y + d}, {p.x - w, p.y}}, left, tint(left, c_shade, .48f));
        ui.polygon({b, c, {p.x + w, p.y}, {p.x, p.y + d}}, right, tint(right, c_shade, .71f));
        ui.polygon({a, {p.x, p.y - d - h}, c, b}, roof, roof);
    }
    void avenues() const {
        const float n = float(side), w = iso.width;
        const Point center = iso.project({n * .5f, n * .5f});
        light(ui, center, span * 1.3f, sun(0x134680, 0xf19a7b));
        block({center.x, center.y + span * .028f}, span * .504f, span * .023f, sun(0x0f264a, 0x966378),
              sun(0x080e26, 0x543863), sun(0x4279b4, 0xffc292));
        block(center, span * .502f, w * .055f, sun(0x4795bb, 0xffc896), sun(0x314783, 0x996485),
              sun(0x182f53, 0x87698a));
        const float st_w0 = w * .05f, st_w1 = std::max(.6f, w * .009f);
        const float car_glow = w * .29f, car_w = std::max(1.2f, w * .024f);
        for (int j = 0; j <= side; ++j) {
            const float line = float(j);
            for (bool across : {false, true}) {
                const Point s0 = iso.project(across ? Point{0.f, line} : Point{line, 0.f});
                const Point s1 = iso.project(across ? Point{n, line} : Point{line, n});
                const float sdx = s1.x - s0.x, sdy = s1.y - s0.y;
                ui.line(s0, s1, st_w0, c_street_bg);
                ui.line(s0, s1, st_w1, c_street_fg);
                const auto color = across ? rgb(0xff916b) : rgb(0x91fdff);
                const auto glow_c = fade(color, .66f);
                for (uint32_t k = 0; k < 4; ++k) {
                    const auto seed = scatter(uint32_t(j) * 15 + k + (across ? 75 : 0));
                    const float speed = 9 + float(seed % 15);
                    const float u = fraction(unit(seed, 16) + time * (across ? speed : -speed));
                    const float tu = std::max(0.f, u - .023f);
                    const Point h{s0.x + sdx * u, s0.y + sdy * u};
                    const Point tail{s0.x + sdx * tu, s0.y + sdy * tu};
                    light(ui, h, car_glow, glow_c);
                    ui.line(tail, h, car_w, color);
                }
            }
        }
    }

    // The two trains are half a circuit apart. Project each carriage's
    // endpoints separately so the cars articulate through the corners.
    void transit(bool front) const {
        const float n = float(side);
        const float r = n * .021f;
        const Point track[]{{-r, -r}, {n + r, -r}, {n + r, n + r}, {-r, n + r}};
        const auto on_track = [&](float phase) {
            const auto i = size_t(phase) % 4;
            const auto a = track[i], b = track[(i + 1) % 4];
            const float u = fraction(phase);
            return iso.project({a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u}, span * .009f);
        };
        const float h = span * .009f;
        const Color pillar_c = sun(0x344878, 0x895a6a);
        const Color rail_bg = sun(0x091831, 0x774c64);
        const Color rail_fg = sun(0x67acc9, 0xffdfac);
        for (int i = 0; i < 4; ++i) {
            if (front != (i == 1 || i == 2)) {
                continue;
            }
            const auto a = on_track(float(i)), b = on_track(float(i + 1));
            for (int j = 0; j < 12; ++j) {
                const auto p = on_track(float(i) + float(j) / 12);
                ui.line(p, {p.x, p.y + h * 2.3f}, h * .4f, pillar_c);
            }
            ui.line(a, b, h * .86f, rail_bg);
            ui.line(a, b, h * .31f, rail_fg);
        }
        for (int train = 0; train < 2; ++train) {
            const float lead = time * 48.f + float(train) * 2 + .42f;
            const auto paint = train ? rgb(0xff8f59) : rgb(0x5ef2f4);
            for (int car = 5; car >= 0; --car) {
                const float pos = lead - float(car) * .058f;
                const int edge = int(pos - .026f) % 4;
                if (front != (edge == 1 || edge == 2)) {
                    continue;
                }
                const auto a = on_track(pos - .052f), b = on_track(pos);
                ui.polygon({{{a.x, a.y - h}, {b.x, b.y - h}, b, a}}, paper, paint);
                const auto glass = [&](float x) {
                    return Point{a.x + x * (b.x - a.x), a.y + x * (b.y - a.y) - h * .52f};
                };
                ui.line(glass(.1f), glass(.9f), h * .36f, rgb(0x13345a));
                if (!car) {
                    light(ui, b, h * 6, paint);
                    dot(ui, b, h * .73f, paper);
                }
            }
        }
    }

    void tower(int x, int y) const {
        const uint32_t seed = scatter(uint32_t(x + 19 * y + 3401));
        const float a = float(x) + .5f, b = float(y) + .5f;
        const auto p = iso.project({a, b});
        const float dx = a * inv_side - .50f, dy = b * inv_side - .46f;
        const float middle = std::max(0.f, 1 - std::sqrt(dx * dx + dy * dy) * 1.84f);
        const bool landmark = x == side / 2 - 1 && y == side / 2;
        const bool beacon = landmark || (seed % 9 == 0 && middle > .22f);
        const float growth = .024f + middle * middle * .27f;
        const float h = span * (landmark ? .269f : growth * (.25f + .62f * unit(seed, 8)));
        const float w = iso.width * (.305f + .118f * unit(seed, 16));
        const float d = iso_ratio * w;
        const float v = unit(seed, 24);
        const Color color = v < .15f   ? rgb(0xff688b)
                            : v < .35f ? rgb(0xffc379)
                            : v < .69f ? rgb(0x62f1f6)
                                       : rgb(0x879bff);
        const Color neon = tint(color, rgb(0xffefbe), dawn * .66f);
        const Color left = tint(c_left_a, c_left_b, unit(seed));
        const Color right = tint(c_right_a, c_right_b, v);
        const Color roof = tint(c_roof_a, c_roof_b, unit(seed, 16));
        block(p, w, h, left, right, roof);
        const Point top{p.x, p.y - h};
        const int stories = std::clamp(int(h / (span * .009f)), 1, 10);
        const float step = h / float(stories + 1);
        const float thickness = std::clamp(.33f * step, .55f, 2.1f);
        const bool wide = w > 12.f;
        for (int i = 1; i <= stories; ++i) {
            const auto lights = scatter(seed + uint32_t(i));
            const float row_y = top.y + step * float(i);
            for (int side_sign : {-1, 1}) {
                const float sign = float(side_sign);
                const float sw = sign * w;
                const auto pt = [&](float u) {
                    return Point{p.x + sw * u, row_y + d * (1 - u)};
                };
                const float lit = unit(lights, side_sign == 1 ? 0 : 8);
                const auto windows = lit > .64f ? neon : c_win_dim;
                const float bright = (.42f + .52f * lit) * day_dim;
                ui.line(pt(.1f), pt(lit < .2f ? .53f : .89f), thickness, fade(windows, bright));
                if (wide && lit > .25f) {
                    const float slot = lit > .73f ? .34f : .60f;
                    ui.line(pt(slot), pt(slot + .09f), thickness, side_sign < 0 ? left : right);
                }
            }
        }
        if ((seed & 7u) == 0 || beacon) {
            ui.line({top.x - w, top.y}, {p.x - w, p.y}, std::max(.8f, w * .05f), fade(neon, .8f));
            ui.line({top.x, top.y + d}, {top.x + w, top.y}, std::max(.7f, w * .06f), neon);
            light(ui, top, 2.8f * w, fade(neon, .43f));
        }
        if ((seed & 3u) || beacon) {
            block(top, w * .59f, w * .22f, right, left, roof);
        }
        if (beacon) {
            const float level = .5f + .5f * fast_sin(time * tau * 40 + float(x + y * 3));
            const float m = landmark ? span * .064f : w * .84f;
            const Point tip{top.x, top.y - w * .22f - m};
            ui.line(tip, top, std::max(.9f, w * .06f), c_mast);
            ui.line(top, {top.x, top.y - m * .53f}, w * .23f, neon);
            light(ui, tip, w * (1.4f + level), fade(neon, .7f));
            dot(ui, tip, 1.5f + w * .075f, paper);
            if (landmark) {
                ui.image(centered({top.x, tip.y + m * .34f}, w * 2.2f, w * .83f), ring,
                         fade(neon, .87f));
                spark(ui, tip, 3 + level * 3, neon);
            }
        }
    }
};

void horizon(Ui& ui, Rect f, const District& town) {
    const float day = town.dawn;
    const float size = std::min(f.w, f.h);
    const Point sun = at(f, .24f, .25f - .105f * day);
    const auto sky = town.sun(0x090f2c, 0x6985c5);
    const auto mist = town.sun(0x574181, 0xffaa81);
    ui.gradient({f.x, f.y, f.w, f.h * .49f}, sky, mist);
    ui.gradient({f.x, f.y + f.h * .49f, f.w, f.h * .51f}, mist, town.sun(0x060f21, 0x342d53));
    light(ui, sun, size * 1.3f, town.sun(0x584693, 0xffb981));
    light(ui, sun, size * .52f, town.sun(0xb892fc, 0xffd38d));
    ui.image(centered(sun, size * .157f, size * .157f), eclipse, town.sun(0xfce5ff, 0xfff9bd));
    const float night = 1.f - day;
    for (uint32_t i = 0; i < 122; ++i) {
        const auto seed = scatter(i + 111);
        const auto p = at(f, unit(seed), unit(seed, 8) * .41f);
        dot(ui, p, 1 + unit(seed, 16) * 1.5f, fade(paper, night * (.23f + .64f * unit(seed, 24))));
    }
    const auto cloud_c = fade(town.sun(0xc78aea, 0xfff2c5), .34f);
    for (uint32_t i = 0; i < 34; ++i) {
        const auto seed = scatter(i + 1117);
        const auto p =
            at(f, fraction(unit(seed) + town.time) * 1.32f - .16f, .14f + .29f * unit(seed, 8));
        ui.image(centered(p, f.w * (.047f + .25f * unit(seed, 16)), 1 + 5 * unit(seed, 24)), disc,
                 cloud_c);
    }
    // Two receding bands of silhouettes frame the raised district.
    const auto sil_bottom = town.sun(0x071221, 0x332a52);
    const Color sil_top[]{town.sun(0x363665, 0xae7390), town.sun(0x19234d, 0x805379)};
    const float inv_78 = 1.f / 78.f;
    const float f_bot = f.bottom();
    for (uint32_t line_index = 0; line_index < 2; ++line_index) {
        const auto color = sil_top[line_index];
        const float y_base = .44f + float(line_index) * .12f;
        for (uint32_t i = 0; i < 78; ++i) {
            const auto seed = scatter(i + 124 + 315 * line_index);
            const float y = f.y + f.h * (y_base - .145f * unit(seed, 8));
            const float x = f.x + f.w * (float(i) * inv_78);
            const float width = f.w * ((1.2f + unit(seed) * 1.5f) * inv_78);
            ui.gradient({x, y, width, f_bot - y}, color, sil_bottom);
            if (i % 5 == 0) {
                ui.fill({x + width * .53f, y - f.h * .036f, 1, f.h * .04f}, color);
            }
        }
    }
}

} // namespace

void city(Ui& ui, const Model& m, Rect f) {
    const int side = int(std::sqrt(float(m.workload())));
    const float span = std::min(f.w * .945f, f.h * 1.48f);
    const float tile = span / float(side);
    const float aspect = std::clamp(f.h / f.w * .68f, .42f, .63f);
    const Isometric iso{{f.center().x, f.y + f.h * .61f - span * aspect * .5f}, tile, tile * aspect};
    const District town{ui, iso, span, float(m.time_ms) / float(cycle_ms), m.blend(), side};
    horizon(ui, f, town);
    town.avenues();
    town.transit(false);
    // Visit diagonals from the distant corner so nearer roofs occlude the
    // streets and windows behind them without sorting individual polygons.
    for (int depth = 0; depth < 2 * side - 1; ++depth) {
        for (int x = std::max(0, depth - side + 1); x <= std::min(side - 1, depth); ++x) {
            town.tower(x, depth - x);
        }
    }
    town.transit(true);
}
} // namespace project::paint
