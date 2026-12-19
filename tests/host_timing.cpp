#include "../hosts/render.hpp"
#include <cstdio>
#include <cstdlib>

#define CHECK(test)                                                                                    \
    do {                                                                                               \
        if (!(test)) {                                                                                 \
            std::fprintf(stderr, "check failed on line %d\n", __LINE__);                               \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

namespace {
using namespace rift;
struct Clock {
    static inline int calls = 0;
    static auto now() { return std::chrono::nanoseconds(137 * ++calls); }
};
struct Game {
    Error status = Error::ok;
    int frames = 0;
    Error render(Viewport) {
        ++frames;
        return status;
    }
};
struct Measured : Game {
    int recorded = 0;
    void record_build(uint64_t ns) {
        CHECK(ns == 137);
        ++recorded;
    }
};
} // namespace

int main() {
    Game game;
    CHECK(host::render<Clock>(game, {}, true) == Error::ok);
    CHECK(Clock::calls == 0 && game.frames == 1);
    Measured lab;
    CHECK(host::render<Clock>(lab, {}, false) == Error::ok);
    CHECK(Clock::calls == 0 && lab.recorded == 0 && lab.frames == 1);
    CHECK(host::render<Clock>(lab, {}, true) == Error::ok);
    CHECK(Clock::calls == 2 && lab.recorded == 1 && lab.frames == 2);
    lab.status = Error::layout;
    CHECK(host::render<Clock>(lab, {}, true) == Error::layout);
    CHECK(lab.recorded == 1 && lab.frames == 3);
}
