#pragma once
#include <rift/water.hpp>

namespace ford {
struct Cut {
    int x, y, w, h;
    constexpr rift::Image art() const {
        return {4, {float(x) / 512, float(y) / 256, float(w) / 512, float(h) / 256}};
    }
};
constexpr Cut cottage{0, 0, 120, 100}, oak{120, 0, 88, 100}, birch{208, 0, 88, 100},
    pine{296, 0, 68, 100}, fir{364, 0, 68, 100}, lamp{432, 0, 32, 52}, rock{464, 0, 48, 32},
    shrub{432, 52, 48, 40}, reeds{480, 52, 32, 40},
    traveller[]{{0, 100, 80, 66}, {80, 100, 80, 66}, {160, 100, 80, 66}},
    riverkin[]{{240, 100, 40, 36}, {280, 100, 40, 36}}, lily{320, 100, 32, 20}, light{352, 100, 16, 20},
    window{368, 100, 16, 20}, motes{384, 100, 16, 16}, globe{400, 100, 96, 96}, wave{0, 168, 80, 36},
    lattice{80, 168, 112, 80}, crest{192, 168, 64, 12}, fence{256, 168, 52, 32}, fern{308, 168, 36, 32},
    pebble{352, 168, 24, 16};
constexpr rift::water::Brushes brushes{globe.art(), wave.art(),   lattice.art(),
                                       crest.art(), pebble.art(), motes.art()};
} // namespace ford
