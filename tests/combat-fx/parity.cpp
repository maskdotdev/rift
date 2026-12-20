// Write a transient reference stream from a native build for tests/combat-fx/web.mjs.
// File bytes have explicit little-endian layout, independent of the native ABI.
#include <array>
#include <cstdio>
#include <rift/fx/combat.hpp>
namespace fx = rift::fx;
namespace c = fx::combat;
int main(int argc, char** argv) {
    if (argc != 2) {
        return 2;
    }
    auto* file = std::fopen(argv[1], "wb");
    if (!file) {
        return 1;
    }
    const auto byte = [&](uint32_t n) { std::fputc(int(n & 255), file); };
    const auto word = [&](uint32_t n) {
        byte(n);
        byte(n >> 8);
    };
    std::array<fx::Mark, c::full_marks> scratch;
    for (uint32_t i = 0; i < 7; ++i) {
        const auto kind = c::Kind(i);
        const auto t = c::timing(kind);
        word(t.impact_ms);
        word(t.decay_ms);
        word(t.end_ms);
        for (uint32_t cap : {uint32_t(c::compact_marks), uint32_t(c::full_marks)}) {
            for (uint32_t age = 0; age <= t.end_ms; ++age) {
                auto cue = c::cast(kind, age, age * 1193u);
                if (age % 3 == 1) {
                    cue.palette = fx::rose;
                }
                if (age % 3 == 2) {
                    cue.palette = fx::jade;
                }
                cue.mirror = (age & 1u) != 0;
                const auto f = c::sample(scratch, cue, {.marks = cap});
                if (f.omitted) {
                    return 1;
                }
                word(uint32_t(f.marks.size()));
                word(uint32_t(f.ground_end));
                word(uint32_t(f.body_end));
                byte(f.particles);
                byte(f.dropped);
                for (auto m : f.marks) {
                    word(uint16_t(m.x));
                    word(uint16_t(m.y));
                    byte(m.w);
                    byte(m.h);
                    byte(m.alpha);
                    byte(m.light);
                    word(m.rgb);
                    word(m.rgb >> 16);
                }
            }
        }
    }
    const auto ok = std::ferror(file) == 0;
    return std::fclose(file) == 0 && ok ? 0 : 1;
}
