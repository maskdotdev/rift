// Build-time art only. The application loads the resulting ordinary RGBA pages.
#include "sprites.hpp"
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstring>
#include <string>

namespace art::ford_art {
void brush(ford::Cut c) {
    auto p = sprite(c);
    constexpr auto white = 0xffffff;
    for (int iy = 0; iy < c.h; iy++) {
        for (int ix = 0; ix < c.w; ix++) {
            const double x = (ix + .5) * 2 / c.w - 1, y = (iy + .5) * 2 / c.h - 1;
            const double d = x * x + y * y;
            double k = 0.;
            if (c.x == ford::globe.x) {
                k = std::pow(std::max(0., 1. - d), 2.5);
            } else if (c.x == ford::wave.x) {
                const double r = std::sqrt(d);
                k = std::max(0., 1. - std::abs(.84 - r + .04 * std::sin(x * 8 + y * 2)) * 10);
                if (x < -.66 || x > .72 || (y < 0 && x > .22 && x < .36)) {
                    k *= .22;
                } else if (y < 0) {
                    k *= .73;
                }
            } else if (c.x == ford::crest.x) {
                k = std::max(0., 1. - std::abs(y + .18 * std::sin(x * 5) + .25 * std::cos(x * 3)) *
                                          (1.75 + std::abs(x)));
                k *= std::min(1., (1. - std::abs(x)) * 4);
                if (x < -.52 && x > -.64) {
                    k *= .18;
                }
            } else if (c.x == ford::lattice.x) {
                const auto a = 2.66 * x + .13 * std::sin(y * 12 + x * 6),
                           b = 2.48 * y + .16 * std::sin(x * 9 - y * 4);
                auto f = 10., s = 10.;
                for (int j = -4; j <= 4; j++) {
                    for (int i = -4; i <= 4; i++) {
                        const auto u = i - a + .72 * hash(i, j + 7), v = j - b + .7 * hash(j + 3, i);
                        const auto dist = std::sqrt(u * u + v * v);
                        if (dist < f) {
                            s = f;
                            f = dist;
                        } else if (dist < s) {
                            s = dist;
                        }
                    }
                }
                k = std::min(1., .94 * std::exp(-12 * (s - f)) + .7 * std::exp(-4 * (s - f))) *
                    std::max(0., 1. - d);
            }
            p.dot(ix - c.w / 2, iy - c.h + 1, white, rnd(255 * std::clamp(k, 0., 1.)));
        }
    }
}
void objects() {
    std::memset(image, 0, sizeof image);
    state = 7251;
    house(sprite(ford::cottage));
    hardwood(sprite(ford::oak), false);
    hardwood(sprite(ford::birch), true);
    evergreen(sprite(ford::pine), false);
    evergreen(sprite(ford::fir), true);
    lantern(sprite(ford::lamp), false);
    lantern(sprite(ford::light), true);
    pane(sprite(ford::window), true);
    boulder(sprite(ford::rock));
    tiny();
    auto p = sprite(ford::pebble);
    p.oval(-2, -5, 9, 4, 0x0c4258);
    p.oval(-3, -7, 7, 4, 0x3a7274);
    p.oval(-4, -9, 5, 3, 0x87ae91);
    p.line(-8, -10, -4, -12, 0xc5e5a8);
    p.oval(7, -4, 4, 2, 0x184956);
    p.oval(7, -5, 3, 2, 0x6b917f);
    p.line(6, -7, 8, -7, 0xabc897);
    p.dot(-9, -2, 0x95bbb1);
    p.box(2, -12, 2, 1, 0x93d8b9);
    for (int i = 0; i < 3; i++) {
        starfall::mage(sprite(ford::traveller[i]).shift(-2, -1), i);
    }
    critter(sprite(ford::riverkin[0]), false);
    critter(sprite(ford::riverkin[1]), true);
    starfall::star(sprite(ford::motes), 0, -8, 5, 0xffffff);
    for (auto v : {ford::globe, ford::wave, ford::lattice, ford::crest}) {
        brush(v);
    }
}
bool save(const std::string& file, int w, int h) {
    auto* surface = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, image, width * 4);
    if (!surface) {
        return false;
    }
    const bool ok = SDL_SavePNG(surface, file.c_str());
    SDL_DestroySurface(surface);
    return ok;
}
bool generate(const std::string& dir) {
    for (bool rich : {false, true}) {
        state = 30912;
        ground();
        channel(rich);
        state = 215;
        dock();
        if (!save(dir + (rich ? "/channel.png" : "/quiet.png"), ford::width, ford::height)) {
            return false;
        }
    }
    objects();
    return save(dir + "/objects.png", 512, 256);
}
} // namespace art::ford_art
int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--brushes") {
        // A texture-page fragment for hosts that already own a packed atlas.
        using namespace art;
        ford_art::objects();
        static Texel page[112][192]{};
        for (const auto& region :
             std::array{std::pair{ford::globe, P{0, 0}}, std::pair{ford::wave, P{104, 0}},
                        std::pair{ford::crest, P{104, 40}}, std::pair{ford::motes, P{104, 56}},
                        std::pair{ford::pebble, P{100, 80}}}) {
            auto [v, origin] = region;
            for (int y = 0; y < v.h; ++y) {
                for (int x = 0; x < v.w; ++x) {
                    page[origin.y + y][origin.x + x] = image[v.y + y][v.x + x];
                }
            }
        }
        auto c = ford::lattice;
        // Copy the caustic patch below the crest, leaving a transparent gutter.
        for (int y = 0; y < 52; ++y) {
            for (int x = 0; x < 64; ++x) {
                page[60 + y][128 + x] = image[c.y + y * 80 / 52][c.x + x * 112 / 64];
            }
        }
        auto* surface = SDL_CreateSurfaceFrom(192, 112, SDL_PIXELFORMAT_RGBA32, page, 192 * 4);
        if (!surface) {
            return 1;
        }
        const auto ok = SDL_SavePNG(surface, argv[2]);
        SDL_DestroySurface(surface);
        return ok ? 0 : 1;
    }
    if (argc != 2 || !art::ford_art::generate(argv[1])) {
        std::fprintf(stderr, "Expected a writable assets directory. %s\n", SDL_GetError());
        return 1;
    }
}
