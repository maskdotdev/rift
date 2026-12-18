#include "project.hpp"
#include <rift/reload.hpp>

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <memory>

#define CHECK(x)                                                                                       \
    do {                                                                                               \
        if (!(x)) {                                                                                    \
            std::fprintf(stderr, "reload test failed at %d: %s\n", __LINE__, #x);                      \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

int main() {
    using namespace rift;
    using namespace ruins;
    auto source = std::make_unique<App>();
    auto next = std::make_unique<App>();
    const auto port = viewport(1280, 720);
    CHECK(source->render(port) == Error::ok);
    for (const char* key : {"act.ember", "pack.open", "gear.ring", "pack.use", "tab.supplies",
                            "supply.tonic", "pack.use"}) {
        CHECK(source->shortcut(key));
        CHECK(source->render(port) == Error::ok);
    }
    const auto& model = source->model;
    CHECK(model.hero == 100 && model.foe == 138 && model.counts[2] == 2 && model.equipped == 1);
    reload::State state{};
    CHECK(reload::save(*source, state));
    CHECK(reload::restore(*next, state));
    CHECK(next->render(port) == Error::ok);
    CHECK(next->model.page == Page::pack && next->model.filter == Group::supplies);
    CHECK(next->model.equipped == 1 && next->model.counts == model.counts);
    CHECK(next->model.hero == 100 && next->model.foe == 138 && next->model.focus == 44);
    CHECK(next->model.selected == model.selected && next->model.effect_ms == model.effect_ms);
    reload::State roundtrip{};
    CHECK(reload::save(*next, roundtrip));
    CHECK(state == roundtrip);
    // Schema one predates the skill field. Preserve the game, discard only
    // the effect that the new renderer could not identify.
    auto v1 = state;
    v1.schema = 1;
    --v1.count;
    CHECK(reload::restore(*next, v1));
    CHECK(next->model.effect_ms == 0 && next->model.hero == model.hero);
    CHECK(next->model.equipped == model.equipped && next->model.counts == model.counts);
    --v1.count;
    CHECK(!reload::restore(*next, v1));
    CHECK(next->model.hero == model.hero && next->model.counts == model.counts);
    // Returning from a restored modal should focus the button that opened it.
    CHECK(next->back());
    CHECK(next->render(port) == Error::ok);
    CHECK(next->model.page == Page::field && next->ui.focused().view() == "pack.open");
    for (uint32_t n = 0; n < state.count; ++n) {
        auto damaged = state;
        damaged.count = n;
        CHECK(!reload::restore(*next, damaged));
    }
    auto damaged = state;
    ++damaged.schema;
    CHECK(!reload::restore(*next, damaged));
    damaged.schema = 0;
    CHECK(!reload::restore(*next, damaged));
    damaged = state;
    damaged.count++;
    CHECK(!reload::restore(*next, damaged));
    damaged.count = UINT32_MAX;
    CHECK(!reload::restore(*next, damaged));
    for (size_t i = 0; i < state.count; ++i) {
        damaged = state;
        damaged.words[i] = UINT32_MAX;
        CHECK(!reload::restore(*next, damaged));
    }
    // Unknown older versions must not reach an exact-only decoder.
    struct Exact {
        enum : uint32_t { state_schema = 2 };
        bool restore(reload::Reader&) { std::abort(); }
    } exact;
    CHECK(!reload::restore(exact, v1));
    reload::Writer full(state);
    for (size_t i = 0; i < state.words.size(); ++i) {
        full.write(4);
    }
    CHECK(full.ok());
    full.write(4);
    CHECK(!full.ok());
    reload::Writer corrupted(state);
    state.count = UINT32_MAX;
    corrupted.write(42);
    CHECK(!corrupted.ok());
    std::puts("Reload state, schema, truncation, invalid fields and capacity passed");
}
