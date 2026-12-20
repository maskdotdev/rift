// A little-endian reference stream for exact comparisons with WebAssembly.
#include "../pixel-fx/check.hpp"
#include <bit>
#include <cstdio>
#include <rift/fx/library.hpp>

namespace fx = rift::fx;
using namespace fx::library;
int main(int argc, char** argv) {
    if (argc != 2 || std::endian::native != std::endian::little) {
        return 2;
    }
    static_assert(sizeof(fx::Mark) == 12);
    auto* out = std::fopen(argv[1], "wb");
    CHECK(out);
    constexpr fx::Palette colors[]{fx::jade,   fx::rose,
                                   fx::solar,  fx::electric,
                                   fx::violet, {1, 224, 0x334455, 0xabcdef, 0xfdecaa, 0xfffff1}};
    std::array<fx::Mark, full_marks> dst;
    for (const auto& e : catalog) {
        for (uint32_t i = 0; i < 232; ++i) {
            const auto seed = fx::noise(uint32_t(e.kind) * 7123 + 83, i);
            const auto t = e.time;
            const uint32_t edges[]{0, t.impact_ms, t.decay_ms, t.end_ms - 1, t.end_ms, UINT32_MAX};
            uint32_t age = i < 6 ? edges[i] : fx::noise(seed, 32) % t.end_ms;
            const uint32_t start = i < 6 ? 0u : (seed & 1);
            auto cue = start ? contact(e.kind, age, seed) : cast(e.kind, age, seed);
            cue.surface = Surface(i % 5);
            cue.intensity = (i % 17 == 5) ? uint8_t(seed) : 255;
            cue.mirror = bool(seed & 2);
            cue.source_x = int16_t(int(seed % 385) - 192);
            cue.source_y = int16_t(int((seed >> 9) % 385) - 192);
            const uint32_t index = i % 7;
            if (index) {
                cue.palette = colors[index - 1];
            }
            fx::Budget budget{i % 19 == 4 ? seed % 17 : 8192u, i % 23 == 2  ? 143u
                                                               : i % 3 == 0 ? 144u
                                                                            : 1024u};
            const auto s = sample(dst, cue, budget);
            const auto r = s.omitted ? Response{} : response(cue);
            const auto pos =
                s.omitted || !cue.intensity ? projectiles::Position{} : projectiles::position(cue);
            const uint32_t words[]{uint32_t(e.kind),
                                   age,
                                   seed,
                                   start | (uint32_t(cue.mirror) << 1),
                                   uint32_t(cue.surface),
                                   cue.intensity,
                                   index,
                                   budget.particles,
                                   budget.marks,
                                   uint32_t(cue.source_x),
                                   uint32_t(cue.source_y),
                                   uint32_t(s.marks.size()),
                                   uint32_t(s.ground_end),
                                   uint32_t(s.body_end),
                                   s.particles,
                                   s.dropped,
                                   uint32_t(s.omitted),
                                   uint32_t(r.light),
                                   uint32_t(r.gust),
                                   uint32_t(r.lift),
                                   uint32_t(pos.x),
                                   uint32_t(pos.y),
                                   uint32_t(pos.active),
                                   t.impact_ms,
                                   t.decay_ms,
                                   t.end_ms,
                                   uint32_t(e.loop),
                                   uint32_t(e.pack)};
            static_assert(std::size(words) == 28);
            CHECK(std::fwrite(words, sizeof(words), 1, out) == 1);
            if (!s.marks.empty()) {
                CHECK(std::fwrite(s.marks.data(), sizeof(fx::Mark), s.marks.size(), out) ==
                      s.marks.size());
            }
        }
    }
    CHECK(std::fclose(out) == 0);
}
