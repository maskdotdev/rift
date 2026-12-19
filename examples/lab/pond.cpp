#include "scenery.hpp"
#include <array>

namespace project::paint {
namespace {
struct Skin {
    Color flank, belly, patch, spot;
};
constexpr Skin skins[]{{rgb(0xfff6dd), rgb(0xbcbfa4), rgb(0xff5128), rgb(0xe43720)},
                       {rgb(0xffad21), rgb(0xff6826), rgb(0xffe466), rgb(0xffefad)},
                       {rgb(0xe3f2ec), rgb(0x7eb8c1), rgb(0x274765), rgb(0xef4627)},
                       {rgb(0xff763a), rgb(0xc5331e), rgb(0xffe7ac), rgb(0x911e20)},
                       {rgb(0xffefe1), rgb(0xc4ac9a), rgb(0x24243b), rgb(0xff5539)}};

struct SinCos {
    float s, c;
};
struct SpineCoeff {
    float amp, s, c;
};
const auto spine_coeff = [] {
    std::array<SpineCoeff, 13> out{};
    for (size_t i = 0; i < out.size(); ++i) {
        const float u = float(i) / 12.f;
        const float a = u * 7.8f;
        out[i] = {.055f + .78f * u * u, std::sin(a), std::cos(a)};
    }
    return out;
}();
const auto hex16 = [] {
    std::array<SinCos, 16> out{};
    for (size_t i = 0; i < 16; ++i) {
        const float a = float(i) * tau / 16.f;
        out[i] = {std::sin(a), std::cos(a)};
    }
    return out;
}();
const auto petal14 = [] {
    std::array<SinCos, 14> out{};
    for (size_t i = 0; i < 14; ++i) {
        const float a = float(i) * tau / 7.f + (i < 7 ? 0.f : .47f);
        out[i] = {std::sin(a), std::cos(a)};
    }
    return out;
}();
const auto int_phase = [] {
    std::array<SinCos, 132> out{};
    for (size_t i = 0; i < out.size(); ++i) {
        const float a = float(i);
        out[i] = {std::sin(a), std::cos(a)};
    }
    return out;
}();

// A chain of rigid links follows the swimming direction. Wave amplitude
// increases toward the tail. Both sides of a joint share the same spine.
struct Spine {
    struct Joint {
        Point p, normal;
        Point side(float w) const { return {p.x + w * normal.x, p.y + w * normal.y}; }
    };
    std::array<Joint, 13> bone;
    float sin_beat, cos_beat;
    Spine(Point center, Point forward, float length, float beat) {
        fast_sincos(beat, sin_beat, cos_beat);
        const float link = length / 12.f;
        Point p{center.x + forward.x * link * 4.f, center.y + forward.y * link * 4.f};
        for (size_t i = 0; i < bone.size(); ++i) {
            const auto& k = spine_coeff[i];
            const float bend = k.amp * (sin_beat * k.c - cos_beat * k.s);
            const float scale = 1.f / std::sqrt(1.f + bend * bend);
            const float dx = (forward.x - bend * forward.y) * scale;
            const float dy = (forward.y + bend * forward.x) * scale;
            bone[i] = {p, {-dy, dx}};
            p.x -= dx * link;
            p.y -= dy * link;
        }
    }
};

void koi(Ui& ui, Point p, Point dir, float length, float beat, uint32_t i, float depth) {
    const auto& hue = skins[i % std::size(skins)];
    const float w = length * .116f;
    const auto armature = Spine(p, dir, length, beat);
    const auto& b = armature.bone;
    const auto water = [depth](Color color) { return tint(color, rgb(0x085261, 187), depth); };
    const auto silk = water(hue.flank), fin = fade(silk, .8f);
    const auto shade = water(hue.belly);
    const auto fin_fade_40 = fade(fin, .4f);
    const auto fin_fade_34 = fade(fin, .34f);
    const auto silk_fade_55 = fade(silk, .55f);
    const auto silk_fade_70 = fade(silk, .7f);
    const float sb_c1 = armature.sin_beat * 0.540302306f;
    const float cb_s1 = armature.cos_beat * 0.841470985f;
    light(ui, {p.x + w * .4f, p.y + w * 1.4f}, length * .95f, rgb(0x00121e, 193));
    // Split tail, trailing rays and the paired steering fins.
    for (float sign : {-1.f, 1.f}) {
        const float s = w * sign;
        const auto tip = b[12].side(s * 1.1f);
        ui.polygon({b[9].p, b[9].side(.26f * s), tip, b[11].p}, shade, fin);
        ui.polygon({b[9].side(.18f * s), b[10].side(.52f * s), tip, b[11].side(.46f * s)}, fin,
                   silk_fade_55);
        ui.line(b[9].p, b[12].side(.87f * s), length * .011f, silk_fade_70);
        const float swim = 1.68f + .24f * (sb_c1 + sign * cb_s1);
        ui.polygon({b[2].side(s * .75f), b[3].side(s * swim), b[4].side(s * 1.8f), b[4].side(s * .62f)},
                   silk, fin_fade_40);
        ui.polygon({b[5].side(s * .5f), b[6].side(s * 1.2f), b[7].side(s * 1.12f), b[7].side(.22f * s)},
                   fin, fin_fade_34);
    }
    constexpr float radius[]{.20f, .67f, .94f, 1.f, .93f, .82f, .66f, .48f, .30f, .20f};
    for (size_t n = 0; n < 9; ++n) {
        const auto& a = b[n];
        const auto& z = b[n + 1];
        const float wa = w * radius[n], wz = w * radius[n + 1];
        // Longitudinal tone makes the back convex even at the small preset.
        ui.polygon({a.side(-wa), z.side(-wz), z.p, a.p}, shade, silk);
        ui.polygon({a.p, z.p, z.side(wz), a.side(wa)}, silk, shade);
    }
    const auto color = water(hue.patch);
    const auto spot = water(hue.spot);
    dot(ui, b[1].p, w * (i % 2 ? .82f : 1.12f), spot);
    const float side = i % 2 ? -1.f : 1.f;
    dot(ui, b[3].side(side * w * .36f), w * 1.04f, color);
    dot(ui, b[4].side(.03f * w), .95f * w, color);
    dot(ui, b[5].side(-side * .31f * w), .91f * w, spot);
    dot(ui, b[7].side(.1f * w), .62f * w, color);
    ui.polygon({b[3].p, b[5].side(.19f * w), b[7].p, b[5].side(-.10f * w)}, fade(silk, .80f),
               fade(silk, .17f));
    const float eye_d = std::max(1.3f, w * .26f);
    const auto whisker_c = fade(silk, .82f);
    for (float sign : {-1.f, 1.f}) {
        const Point eye = b[1].side(.58f * sign * w);
        dot(ui, eye, eye_d, rgb(0x051d29));
        if (w > 7.f) {
            dot(ui, {eye.x - .3f, eye.y - .3f}, w * .10f, paper);
            ui.line(b[0].side(.14f * sign * w), b[1].side(.95f * sign * w), .65f, whisker_c);
        }
    }
    ui.line(b[2].side(w * -.42f), b[4].side(w * -.6f), w * .095f, rgb(0xffffff, 124));
}

void lily(Ui& ui, Point p, float r, float angle, bool flower) {
    light(ui, {p.x, p.y + r * .44f}, r * 3.4f, rgb(0x001921, 210));
    const auto leaf = flower ? rgb(0x29775a) : rgb(0x195954);
    float sa, ca;
    fast_sincos(angle, sa, ca);
    float cur_c = ca, cur_s = sa;
    Point cur_pt{p.x + cur_c * r, p.y + cur_s * r};
    for (int i = 0; i < 15; ++i) {
        const auto& h_next = hex16[size_t(i + 1)];
        const float next_c = ca * h_next.c - sa * h_next.s;
        const float next_s = sa * h_next.c + ca * h_next.s;
        const Point next_pt{p.x + next_c * r, p.y + next_s * r};
        const auto edge = tint(leaf, rgb(0x91cf61), .31f - .27f * cur_s);
        ui.polygon({p, p, next_pt, cur_pt}, leaf, edge);
        if (i % 3 == 0) {
            ui.line(p, {p.x + cur_c * (r * .97f), p.y + cur_s * (r * .97f)}, .8f, rgb(0xb0eb82, 93));
        }
        cur_c = next_c;
        cur_s = next_s;
        cur_pt = next_pt;
    }
    if (!flower) {
        return;
    }
    for (int i = 0; i < 14; ++i) {
        const auto& ph = petal14[size_t(i)];
        const float dx = ca * ph.c - sa * ph.s;
        const float dy = sa * ph.c + ca * ph.s;
        const float size = r * (i < 7 ? .86f : .56f);
        const Point tip{p.x + dx * size, p.y + dy * size};
        const Point mid{p.x + dx * (size * .55f), p.y + dy * (size * .55f)};
        const float perp = size * .24f;
        const Point side_l{mid.x + dy * perp, mid.y - dx * perp};
        const Point side_r{mid.x - dy * perp, mid.y + dx * perp};
        ui.polygon({p, side_l, tip, side_r}, i < 7 ? rgb(0xd53165) : rgb(0xff6382),
                   i < 7 ? rgb(0xffacb4) : rgb(0xffefe4));
    }
    dot(ui, p, r * .39f, gold);
    dot(ui, p, r * .21f, rgb(0xfff9b7));
}
} // namespace

void pond(Ui& ui, const Model& m, Rect f) {
    const float t = float(m.time_ms) / float(cycle_ms);
    const float time = tau * t, feed = m.blend();
    const float size = std::min(f.w, f.h);
    const Point center = f.center();
    ui.gradient(f, rgb(0x0c4750), rgb(0x031728));
    light(ui, at(f, .40f, .24f), f.w, rgb(0x00aca5, 139));
    light(ui, at(f, .76f, .65f), size * 1.09f, rgb(0x204a86, 157));
    // Submerged stones and bands of light refracted across the pool.
    for (uint32_t i = 0; i < 225; ++i) {
        const auto seed = scatter(i + 47);
        auto p = at(f, unit(seed), unit(seed, 8));
        const float width = size * (.018f + .11f * unit(seed, 16));
        ui.image(centered(p, width, width * .68f), disc, rgb(0x021d28, 38));
        ui.image(centered({p.x, p.y - width * .09f}, width, width * .61f), disc, rgb(0x74d9c1, 13));
    }
    float ray_s, ray_c;
    fast_sincos(time * 7, ray_s, ray_c);
    for (uint32_t i = 0; i < 22; ++i) {
        const auto& ph = int_phase[i];
        const float x = unit(scatter(i + 891)) + .03f * (ray_s * ph.c + ray_c * ph.s);
        const float w = .013f + .095f * unit(scatter(i + 419));
        ui.polygon({at(f, x, 0), at(f, x + w, 0), at(f, x + w - .32f, .89f), at(f, x - .4f, .89f)},
                   rgb(0xbbffe5, 12), rgb(0xbbffe5, 0));
    }
    const float scale = m.level() == 2 ? .70f : m.level() == 0 ? 1.25f : 1.f;
    for (uint32_t n = m.workload(); n > 0; --n) {
        const auto i = n - 1;
        const auto seed = scatter(i + 238);
        const float lane = unit(seed), off = unit(seed, 16);
        const float speed = 4.f + float((seed >> 12) % 6u);
        const float angle = time * speed + 2.399963f * float(i) + .37f * fast_sin(time * 9 + off * tau);
        const float radius = i < 3 ? .21f + .055f * float(i) : .12f + .35f * lane;
        // Stagger the trips in and out of the feeding circle. The three
        // largest fish cruise a wider arc while the smaller ones dart in.
        const float appetite = i < 3 ? .65f : .65f + .34f * fast_sin(time * 15 + float(i) * 1.827f);
        const float pull = feed * appetite;
        const float rx = f.w * (radius * (1 - .64f * pull) + .026f * fast_sin(time * 8 + lane * tau));
        const float ry = f.h * (radius * (1 - .58f * pull) + .03f * fast_sin(time * 11 + off * tau));
        float y, x;
        fast_sincos(angle, y, x);
        const auto p = Point{center.x + rx * x, center.y + ry * y};
        const float inv = 1 / std::sqrt(rx * rx * y * y + ry * ry * x * x);
        const float length = size * (i < 3 ? .31f - float(i) * .033f : scale * (.08f + .103f * off));
        koi(ui, p, {-rx * y * inv, ry * x * inv}, length,
            time * (112 + float(i % 35)) + float(i) * 3.1f, i, i < 3 ? 0.f : .08f + .44f * (1 - off));
    }
    for (uint32_t i = 0; i < 7; ++i) {
        const auto seed = scatter(i + 4189);
        const bool central = i < 3;
        const Point origin = central ? center : at(f, unit(seed), unit(seed, 8));
        const float u = fraction(t * 61.f + float(i) * .337f);
        const float r = size * (.016f + .15f * u);
        const float alpha = (1 - u) * (central ? feed : .52f);
        ui.image(centered(origin, r * 2, r * 2), ring, fade(rgb(0xb6fff7, 125), alpha));
        ui.image(centered(origin, r * 1.7f, r * 1.7f), ring, fade(rgb(0x8beeff, 75), alpha));
    }
    const auto gold_feed = fade(gold, feed);
    for (uint32_t i = 0; i < 18; ++i) {
        const auto seed = scatter(i + 812);
        const auto p = polar(center, unit(seed) * tau + time * 4, unit(seed, 8) * .12f * size);
        dot(ui, p, size * .009f, gold_feed);
    }
    const Point base0 = at(f, .06f, .11f), base1 = at(f, .93f, .81f), base2 = at(f, .16f, .98f);
    for (uint32_t i = 0; i < 19; ++i) {
        const auto seed = scatter(i + 561);
        const float a = unit(seed) * tau;
        const auto base = i < 7 ? base0 : i < 14 ? base1 : base2;
        auto p = polar(base, a, size * .20f * unit(seed, 8));
        p.y += 2 * fast_sin(time * 16 + a);
        lily(ui, p, size * (.027f + unit(seed, 16) * .053f), a, i == 6 || i == 13 || i == 18);
    }
    float sp15_s, sp15_c, sp43_s, sp43_c;
    fast_sincos(time * 15, sp15_s, sp15_c);
    fast_sincos(time * 43, sp43_s, sp43_c);
    for (uint32_t i = 0; i < 132; ++i) {
        const auto seed = scatter(i + 1221);
        const auto& ph = int_phase[i];
        const auto p = at(f, unit(seed) + .008f * (sp15_s * ph.c + sp15_c * ph.s), unit(seed, 8));
        const float d = .5f + .5f * (ph.s * sp43_c + ph.c * sp43_s);
        if (i % 13 == 0) {
            spark(ui, p, 1.8f + d * 3, rgb(0xd4ffff, 185));
        } else {
            ui.image(centered(p, 3 + d * 9, 1.5f), disc, fade(rgb(0xc2fff3, 119), d));
        }
    }
}
} // namespace project::paint
