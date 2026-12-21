#include "project.hpp"
#include "sheet.hpp"
#include <cmath>
#include <rift/lighting.hpp>

namespace project {
using namespace rift;
namespace {
using namespace ford;
struct Prop {
    Cut sprite;
    float x, y, scale = 1;
};
// Those rooted in the banks are in painter order. Their shadows are a
// separate pass so that the canopy of a neighbour never receives a decal.
constexpr Prop bankside[]{{pine, 60, 38},          {oak, 169, 41},           {pine, 104, 44, 1.2f},
                          {pine, 200, 49, .85f},   {fir, 236, 58, .78f},     {birch, 16, 60, .9f},
                          {oak, 463, 43, 1.25f},   {fir, 548, 44},           {pine, 615, 50, 1.2f},
                          {pine, 355, 53, .8f},    {birch, 409, 55, .78f},   {pine, 504, 61},
                          {pine, 578, 85, 1.15f},  {oak, 635, 86, 1.05f},    {fir, 441, 88, .89f},
                          {oak, 67, 90, 1.08f},    {pine, 127, 93, 1.12f},   {pine, 383, 96, .96f},
                          {shrub, 387, 99, .7f},   {oak, 2, 101, .93f},      {pine, 209, 104, .9f},
                          {shrub, 235, 105, .62f}, {fence, 513, 106},        {fence, 550, 106},
                          {rock, 31, 111, .86f},   {rock, 409, 112, .6f},    {oak, 473, 117, .85f},
                          {birch, 75, 120, .92f},  {shrub, 580, 121, .85f},  {rock, 414, 125, .68f},
                          {shrub, 100, 129, .74f}, {fence, 185, 132, .78f},  {fence, 214, 132, .78f},
                          {shrub, 412, 134, .77f}, {pine, 614, 135, .88f},   {cottage, 140, 143, .96f},
                          {fern, 165, 145, .71f},  {shrub, 87, 145, .84f},   {reeds, 225, 146, .8f},
                          {lamp, 439, 148, .9f},   {rock, 461, 148, .84f},   {pine, 539, 150, .91f},
                          {shrub, 17, 153, .9f},   {shrub, 194, 155, .62f},  {rock, 207, 158, .5f},
                          {reeds, 427, 164, .6f},  {lamp, 91, 165, .86f},    {fence, 494, 168, .86f},
                          {rock, 569, 168, .64f},  {birch, 604, 171, 1.03f}, {shrub, 451, 172, .7f},
                          {oak, 496, 174, .85f},   {reeds, 212, 179, .68f},  {lamp, 207, 184, .84f},
                          {shrub, 637, 186, .98f}, {fern, 34, 190},          {rock, 112, 192, .67f},
                          {shrub, 524, 192, .68f}, {rock, 422, 192, .64f},   {fence, 14, 209, .8f},
                          {shrub, 100, 209, .76f}, {reeds, 201, 221, .8f},   {lamp, 408, 217, 1.01f},
                          {fence, 77, 220, .83f},  {rock, 180, 222, .6f},    {shrub, 158, 223, .76f},
                          {reeds, 398, 225, .74f}, {rock, 432, 229, .7f},    {fir, 18, 235, 1.07f},
                          {rock, 229, 237, .75f},  {lamp, 592, 238, .83f},   {fern, 472, 241},
                          {shrub, 122, 243, .73f}, {shrub, 616, 245, .95f},  {fir, 90, 252, .84f},
                          {shrub, 218, 255, .65f}, {fence, 527, 257, .84f},  {fence, 561, 257, .84f},
                          {reeds, 259, 265, .63f}, {birch, 157, 268, .83f},  {rock, 563, 274, .86f},
                          {pine, 50, 275},         {oak, 488, 281, .91f},    {pine, 625, 287, 1.15f},
                          {shrub, 461, 288, .9f},  {oak, 193, 293, .86f},    {fir, 583, 294, .98f},
                          {lamp, 224, 296, .9f},   {reeds, 459, 300, .86f},  {shrub, 42, 302},
                          {pine, 92, 305, .9f},    {rock, 267, 307, .7f},    {shrub, 508, 311, .68f},
                          {rock, 450, 319, .6f},   {fir, 535, 321, .95f},    {pine, 6, 324, 1.25f},
                          {oak, 136, 331, .93f},   {pine, 502, 337, .95f},   {shrub, 292, 337, .7f},
                          {birch, 595, 342},       {pine, 237, 348, .96f},   {oak, 446, 350, .83f},
                          {rock, 556, 355},        {reeds, 318, 357, .86f},  {fir, 45, 378},
                          {oak, 96, 384},          {pine, 171, 388},         {pine, 284, 391},
                          {pine, 470, 397},        {oak, 540, 409},          {fir, 640, 410},
                          {birch, 26, 420},        {pine, 202, 430},         {fir, 155, 431},
                          {oak, 264, 434},         {birch, 506, 441},        {oak, 592, 446}};
constexpr Prop floating[]{{lily, 271, 43, .7f},   {lily, 281, 53, .44f},  {lily, 234, 78, .62f},
                          {lily, 358, 98, .7f},   {lily, 367, 107, .44f}, {lily, 252, 145, .85f},
                          {lily, 237, 153, .42f}, {lily, 373, 205, .58f}, {lily, 273, 243, .84f},
                          {lily, 292, 251, .51f}, {lily, 389, 268, .75f}, {lily, 439, 291, .82f},
                          {lily, 432, 303, .47f}, {lily, 325, 330, .56f}, {lily, 402, 363, .9f}};
constexpr Point crabs[]{{319, 89}, {370, 151}, {306, 224}, {397, 301}};
struct Lens {
    Point origin;
    float s;
    Point point(float x, float y) const { return {origin.x + s * x, origin.y + s * y}; }
    Rect sprite(Prop p) const {
        const auto a = point(p.x, p.y);
        const auto w = p.scale * s * float(p.sprite.w), h = p.scale * s * float(p.sprite.h);
        return {a.x - w * .5f, a.y - h, w, h};
    }
};
constexpr bool is(Cut a, Cut b) {
    return a.x == b.x && a.y == b.y;
}
float swell(uint64_t time, uint32_t offset = 0) {
    const float x = std::abs(1.f - float((time + offset) % 4096) / 2048.f);
    return x * x * (3 - 2 * x);
}
void terrain(Ui& ui, const Lens& lens, bool water, bool night, bool shade) {
    // Small common edges also keep software renderers in range at 4K.
    constexpr int n = 4;
    const auto tint = [&](int row) {
        if (!night) {
            return shade ? rgb(0xfff5e0) : Color{};
        }
        if (!shade) {
            return rgb(0x7585b4);
        }
        constexpr uint32_t tones[]{0x42558e, 0x535fa2, 0x6273ae, 0x495a99, 0x32396e};
        return rgb(tones[row]);
    };
    for (int y = 0; y < n; y++) {
        for (int x = 0; x < n; x++) {
            const float u = float(x) / n, v = float(y) / n;
            auto a = lens.point(width * u, height * v),
                 b = lens.point(width * (u + 1.f / n), height * (v + 1.f / n));
            ui.image({a.x, a.y, b.x - a.x, b.y - a.y},
                     {uint16_t(water ? 3 : 2), {u, v, 1.f / n, 1.f / n}}, tint(y), tint(y + 1));
        }
    }
}
} // namespace

water::Stats App::river(Viewport v) {
    const auto hero = scene.walk.at();
    const auto screen = v.screen;
    const float s = std::max(screen.w / width, screen.h / height);
    const auto anchor = [s](float c, float a, float size) {
        return std::clamp(a * .5f - s * c, std::min(0.f, a - s * size), 0.f);
    };
    const Lens lens{
        {screen.x + anchor(hero.x, screen.w, width), screen.y + anchor(206, screen.h, height)}, s};
    const auto foot = lens.point(hero.x, hero.y);
    const auto tick = scene.time;
    const bool reduced = scene.reduced || pressure.low();
    const bool lit = scene.shaded(), night = scene.night, water = scene.water;
    terrain(ui, lens, water, night, lit);
    const water::Field field{depth, width, height, lens.origin, s};
    water::Stats cost;
    if (water) {
        cost = water::paint(ui, field, brushes,
                            {tick, 243, 21, water::surface_limit,
                             reduced ? water::Detail::low : water::Detail::full, night});
        if (!reduced) {
            wake.draw(ui, field, brushes.ripple, tick, lens.origin, s, s * 19);
        }
    }
    const auto sun =
        night ? lighting::Sky{{rgb(0x9ebdfc), rgb(0x615ea0)},
                              {rgb(0x687fc3), rgb(0x383368)},
                              foot,
                              266 * s}
              : lighting::Sky{
                    {rgb(0xfffaca), rgb(0xb6c2b3)}, {rgb(0xb5d8ee), rgb(0x778ead)}, foot, 268 * s};
    lighting::Rig rig = lit ? lighting::Rig(sun) : lighting::Rig();
    if (lit && night) {
        for (auto p : bankside) {
            if (is(p.sprite, lamp) &&
                (p.x == 207 || p.x == 408 || p.x == 439 || p.x == 224 || p.x == 91)) {
                (void)rig.add({lens.point(p.x + 3, p.y - 6), s * 52, rgb(0xffa54a, 178)});
            }
        }
        (void)rig.add({lens.point(144, 141), s * 79, rgb(0xffb85f, 193)});
        (void)rig.add({foot, 69 * s, rgb(0x9afaff, 115)});
        rig.pools(ui, brushes.glow);
    }
    const auto shadow = [&](const Prop& prop, float scale) {
        const auto rect = lens.sprite(prop);
        const auto base = lens.point(prop.x, prop.y);
        const auto ink = rgb(night ? 0x0b1029 : 0x142239, night ? 190 : 153);
        if (lit && !night && !reduced && prop.sprite.h > 38) {
            lighting::cast(ui, rect, prop.sprite.art(), {rect.h * .42f, rect.h * .24f},
                           rgb(0x162736, 114));
        }
        lighting::contact(ui, brushes.glow, base, rect.w * scale, rect.w * .49f,
                          lit ? ink : rgb(0x172431, 92));
        if (lit && prop.sprite.h > 45) {
            lighting::contact(ui, brushes.glow, base, rect.w * .62f, rect.w * .19f, rgb(0x15172a, 201));
        }
    };
    for (auto p : bankside) {
        auto box = lens.sprite(p);
        box.w += box.h * .52f;
        box.h *= 1.38f;
        if (intersect(box, screen).empty()) {
            continue;
        }
        shadow(p, is(p.sprite, cottage) ? 1.35f : 1.04f);
    }
    const auto ambient = night && !lit ? rgb(0x8599c5) : Color{};
    // Shadowed and submerged actors share a single original sprite sample.
    const auto actor = [&](Prop p, bool player) {
        const auto body = lens.sprite(p);
        const auto at = lens.point(p.x, p.y);
        const auto sprite = p.sprite.art();
        const bool flip = player && !scene.walk.right;
        if (water && field.wet(at)) {
            if (!reduced) {
                water::reflect(ui, field, body, sprite, tick,
                               rgb(night ? 0x7eceff : 0xb5efff, player ? 117 : 156), flip);
            }
            water::waterline(ui, field, brushes, at, body.w * .94f, tick);
        } else {
            shadow(p, .78f);
        }
        const auto shade = rig.sample(at,
                                      player  ? Color{}
                                      : night ? rgb(0xc8cef4)
                                              : rgb(0xfff2de),
                                      false);
        if (flip) {
            ui.image_quad({{{body.right(), body.y},
                            {body.x, body.y},
                            {body.x, body.bottom()},
                            {body.right(), body.bottom()}}},
                          sprite, shade.top, shade.bottom);
        } else {
            ui.image(body, sprite, shade.top, shade.bottom);
        }
        if (water && field.wet(at)) {
            const auto safe = field.clearance(at);
            const float half = std::min({body.w * .3f, at.x - safe.x, safe.right() - at.x});
            if (half > 0 && at.y - safe.y > s * 2 && safe.bottom() - at.y > s) {
                ui.image(centered(at, half * 2, s * 2), brushes.crest, rgb(0xabf6f9, 206));
            }
        }
    };
    for (auto p : floating) {
        if (!field.wet(lens.point(p.x, p.y))) {
            continue;
        }
        p.y += water ? swell(tick, uint32_t(p.x * 33)) * .9f : 0;
        rig.image(ui, lens.sprite(p), p.sprite.art(), lens.point(p.x, p.y), ambient);
    }
    for (auto p : crabs) {
        const auto moving = water && !reduced;
        const auto a = moving ? swell(tick, uint32_t(p.x * 35)) : 0;
        actor({riverkin[a > .68f ? 1 : 0], p.x, p.y + 1.4f * a,
               p.y < 100   ? .55f
               : p.y > 260 ? .73f
               : p.y > 200 ? .84f
                           : .68f},
              false);
    }
    bool drawn = false;
    auto draw_hero = [&] {
        const auto pose = scene.walk.moving ? int((tick / 146) % 3) : 0;
        actor({traveller[pose], hero.x, hero.y, .65f}, true);
        drawn = true;
    };
    for (auto p : bankside) {
        if (!drawn && p.y > hero.y) {
            draw_hero();
        }
        auto box = lens.sprite(p);
        if (intersect(box, screen).empty()) {
            continue;
        }
        rig.image(ui, box, p.sprite.art(), lens.point(p.x, p.y), ambient);
        if (!night || !lit) {
            continue;
        }
        if (is(p.sprite, lamp)) {
            auto spot = lens.point(p.x + 7 * p.scale, p.y - 22 * p.scale);
            const auto glow = (38 + 8 * swell(tick * 3, uint32_t(p.x * 9))) * p.scale * s;
            ui.image(centered(spot, glow, glow), brushes.glow, rgb(0xff8c22, 130));
            ui.image(lens.sprite({light, p.x + 7 * p.scale, p.y - 17 * p.scale, p.scale}), light.art());
        } else if (is(p.sprite, cottage)) {
            for (int x : {-35, 14, 34}) {
                float a = p.x + float(x) * p.scale, b = p.y - 13 * p.scale;
                ui.image(centered(lens.point(a, b - 7), 42 * s, 38 * s), brushes.glow,
                         rgb(0xff972c, 134));
                ui.image(lens.sprite({window, a, b, p.scale}), window.art());
            }
        }
    }
    if (!drawn) {
        draw_hero();
    }
    if (night && lit && !reduced) {
        for (uint32_t j = 0; j < 62; ++j) {
            const auto k = swell(tick, j * 757);
            if (k < .43f) {
                continue;
            }
            Point a = lens.point(float(j * 173 % 635) + k * 7, float(j * 3271 % 329) + k * 4);
            if (field.wet(a)) {
                continue;
            }
            ui.image(centered(a, 13 * s, 13 * s), brushes.glow, rgb(0xffbe35, uint8_t(98 * k)));
            ui.image(centered(a, 4 * s, 4 * s), motes.art(), rgb(0xffec86, uint8_t(255 * k)));
        }
    }
    return cost;
}
} // namespace project
