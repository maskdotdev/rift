#pragma once
#include "art.hpp"
#include <algorithm>
#include <cmath>

namespace reader {
// The three stops use their actual Waystone tile coordinates. The labels
// are the controls, so a finger, a D-pad and Tab all travel the same route.
class Island {
  public:
    explicit Island(rift::Rect bounds)
        : sea_(bounds), scale_(std::min(1.23f, std::min((bounds.w - 12) / 318, bounds.h / 212))),
          map_{{bounds.center().x, bounds.center().y - 67 * scale_}, 44 * scale_, 22 * scale_} {}

    rift::Point stop(uint32_t i) const {
        constexpr rift::Point tiles[]{{1, 5}, {5, 3}, {6, 1}};
        return map_.project(tiles[i]);
    }
    rift::Rect tag(uint32_t i) const {
        const auto p = stop(i);
        // Keep the space above every destination clear for the beacon.
        // The Grove and Reef markers are closer than a button width on phones.
        const float reef = std::min(stop(2).x + 8, sea_.right() - 44);
        const float grove = std::min(stop(1).x, reef - 85);
        const float x = i == 2 ? reef : i == 1 ? grove : std::min(p.x, grove - 85);
        return rift::centered({x, p.y + 45}, 78, 40);
    }

    void paint(rift::Ui& ui, uint32_t start, uint32_t end, float t) const {
        using namespace rift;
        using namespace art;
        const Clip clip(ui, sea_);
        const auto z = scale_;
        // A still reflection field stays quiet until the player travels.
        ui.gradient(sea_, rgb(0x101d36), rgb(0x0c3042));
        ui.image(centered(sea_.center(), 470 * z, 267 * z), glow, rgb(0x147686, 228));
        for (uint32_t i = 0; i < 112; ++i) {
            const auto n = fx::noise(561, i);
            const auto x = sea_.x + sea_.w * float(n & 1023) / 1024;
            const auto y = sea_.y + sea_.h * float((n >> 10) & 1023) / 1024;
            ui.fill({x, y, 2 + float((n >> 20) & 15), 1.5f}, rgb(0x70dbdf, uint8_t(18 + n % 58)));
            if (i % 11 == 0) {
                star(ui, {x, y}, 3, rgb(0x8bffeb, 150));
            }
        }
        // Draw the two visible faces of each cliff from the back to the front.
        const auto tile = [&](Point p, float w, Color c) {
            ui.polygon({{{p.x, p.y - w * .5f}, {p.x + w, p.y}, {p.x, p.y + w * .5f}, {p.x - w, p.y}}},
                       c, c);
        };
        constexpr uint32_t moss[]{0x3b9975, 0x338969, 0x318066, 0x277162, 0x2d846b};
        for (int y = 0; y < 7; ++y) {
            for (int x = 0; x < 7; ++x) {
                const auto p = map_.project({float(x), float(y)});
                const uint32_t n = fx::noise(34, uint32_t(7 * y + x));
                if ((x == 0 || x == 6) && (y == 0 || y == 6)) {
                    tile({p.x, p.y + 14 * z}, 14 * z, rgb(0x257381));
                    tile({p.x, p.y + 11 * z}, 9 * z, rgb(0x439e93));
                    continue;
                }
                const bool shore = (x == 6 || x == 0 || y == 6 || y == 0);
                tile({p.x, p.y + 17 * z}, 24 * z, rgb(0x35908b));
                tile({p.x, p.y + 14 * z}, 22 * z, rgb(0x102733));
                tile({p.x, p.y + 9 * z}, 22 * z, rgb(0x394348));
                tile({p.x, p.y + 4 * z}, 22 * z, rgb(0x254943));
                tile(p, 21.8f * z, rgb(shore ? 0xb79861 : moss[n % std::size(moss)]));
                for (int i = 0; i < 3; ++i) {
                    const float dx = float((n >> (4 * i)) & 15) - 8;
                    const float dy = float((n >> (15 + 3 * i)) & 7) - 4;
                    ui.fill({p.x + dx * z, p.y + dy * z, 3 * z, 1.6f * z},
                            rgb(shore ? 0xffe2a3 : 0x85c670, 158));
                }
            }
        }
        // Split the canopy into lit and shaded facets.
        const auto pine = [&](Point p, float k) {
            tile(p, 9 * k, rgb(0x092737, 126));
            ui.fill({p.x - 1.5f * k, p.y - 12 * k, 3 * k, 13 * k}, rgb(0x653e32));
            for (int i = 0; i < 3; ++i) {
                const float w = (10 - float(i) * 2) * k;
                const Point a{p.x, p.y - (6 + 7 * float(i)) * k};
                const Point b{p.x, a.y - 14 * k};
                ui.polygon({{{a.x - w, a.y}, {a.x, a.y + 4 * k}, b, b}},
                           rgb(i < 2 ? 0x16705a : 0x338864), rgb(0x96e381));
                ui.polygon({{{a.x, a.y + 4 * k}, {a.x + w, a.y}, b, b}}, rgb(0x123f45), rgb(0x359562));
            }
        };
        for (Point tree :
             {Point{1, 1}, {2, 1}, {1, 2}, {1, 3}, {2, 2}, {4, 1}, {5, 2}, {4, 3}, {3, 5}, {4, 5}}) {
            pine(map_.project(tree), z * (.72f + .15f * float(int(tree.x + 2 * tree.y) % 4)));
        }
        // Harbor beacon and the lights on the reef.
        const auto light = map_.project({1, 4});
        ui.fill({light.x - 4 * z, light.y - 27 * z, 8 * z, 28 * z}, rgb(0xe4cb95));
        ui.fill({light.x, light.y - 27 * z, 4 * z, 28 * z}, rgb(0xa37664));
        for (float dy : {9.f, 20.f}) {
            ui.fill({light.x - 4 * z, light.y - dy * z, 8 * z, 4 * z}, rgb(0xb54935));
        }
        tile({light.x, light.y - 28 * z}, 8 * z, rgb(0xff9056));
        ui.image(centered({light.x, light.y - 28 * z}, 53, 53), glow, rgb(0xff9145));
        star(ui, {light.x, light.y - 28 * z}, 6, rgb(0xffefbd));
        for (const auto at : {Point{6, 2}, {5, 1}, {5, 0}}) {
            const auto p = map_.project(at);
            const float h = (at.y + 2) * 3 * z;
            ui.polygon({{{p.x - 5, p.y}, {p.x, p.y + 3}, {p.x + 5, p.y - 3}, {p.x - 2, p.y - h}}},
                       rgb(0x3e6696), mint);
        }
        const auto a = stop(start), b = stop(end);
        const auto travel = [&](float f) {
            return Point{a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f};
        };
        if (start != end) {
            const float steps = std::max(5.f, std::round(std::abs(b.x - a.x) / 9));
            for (int i = 1; float(i) < steps; ++i) {
                const float f = float(i) / steps;
                diamond(ui, travel(f), 3.5f, ink);
                diamond(ui, travel(f), 2.5f, f < t ? mint : gold);
            }
        }
        for (uint32_t i = 0; i < 3; ++i) {
            const auto p = stop(i);
            const auto frame = tag(i);
            const auto c = end == i ? gold : mint;
            const Point to{frame.center().x, frame.y};
            ui.line(p, to, 3, ink);
            ui.line(p, to, 1, c);
            tile(p, 16 * z, ink);
            tile(p, 13 * z, c);
            tile(p, 8 * z, ink);
        }
        const Point p = travel(t);
        ui.image(centered({p.x, p.y - 19}, 78, 75), glow, rgb(0xffb056, 204));
        ui.line(p, {p.x, p.y - 26}, 2, gold);
        diamond(ui, {p.x, p.y - 26}, 12, rgb(0x67312b));
        diamond(ui, {p.x, p.y - 26}, 10, gold);
        diamond(ui, {p.x, p.y - 26}, 5, paper);
    }

  private:
    rift::Rect sea_;
    float scale_;
    rift::Isometric map_;
};
} // namespace reader
