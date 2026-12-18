#include "allocations.hpp"
#include "project.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace {
using namespace rift;
using namespace ruins;

struct Result {
    uint64_t digest = 14695981039346656037ull;
    uint32_t actions = 0, rejected = 0, resizes = 0, restores = 0;
    uint32_t quads = 0, batches = 0, controls = 0;
    bool operator==(const Result&) const = default;
    void mix(uint32_t value) { digest = (digest ^ value) * 1099511628211ull; }
};

struct Run {
    uint32_t seed, random, step = 0;
    Client<App> client;
    App candidate;
    reload::State packet{};
    Viewport view = viewport(1280, 720);
    Result result{};
    explicit Run(uint32_t initial) : seed(initial), random(initial) {}
    uint32_t pick(uint32_t bound) {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        return random % bound;
    }
    [[noreturn]] void fail(const char* expr, int line) const {
        const auto& app = client.app;
        std::fprintf(stderr, "seed=%u step=%u line=%d page=%s viewport=%.1fx%.1f error=%s: %s\n", seed,
                     step, line, page_name(app.model.page), double(view.safe.w), double(view.safe.h),
                     describe(app.ui.error()), expr);
        std::abort();
    }
#define VERIFY(condition)                                                                              \
    do {                                                                                               \
        if (!(condition))                                                                              \
            fail(#condition, __LINE__);                                                                \
    } while (0)

    void check_view() {
        auto& app = client.app;
        const auto frame = app.ui.view();
        VERIFY(!app.ui.recording() && app.ui.error() == Error::ok);
        VERIFY(!frame.quads.empty() && frame.quads.size() <= quad_limit);
        VERIFY(!frame.controls.empty() && frame.controls.size() <= control_limit);
        VERIFY(frame.batches.size() <= batch_limit);
        size_t next = 0;
        for (const auto& batch : frame.batches) {
            VERIFY(batch.page <= project::pages.size() && batch.first == next && batch.count > 0);
            VERIFY(valid(batch.clip) && !batch.clip.empty());
            next += batch.count;
        }
        VERIFY(next == frame.quads.size());
        const auto* focus = frame.find(app.ui.focused().view());
        VERIFY(focus && focus->enabled);
        if (app.ui.captured()) {
            const auto* captured = frame.find(app.ui.captured().view());
            VERIFY(app.ui.pointer_active() && captured && captured->enabled);
        }
        for (const auto& c : frame.controls) {
            const auto b = c.bounds;
            VERIFY(valid(b) && !b.empty() && view.safe.contains(b.center()));
            VERIFY(b.x >= view.safe.x - .01f && b.y >= view.safe.y - .01f);
            VERIFY(b.right() <= view.safe.right() + .01f && b.bottom() <= view.safe.bottom() + .01f);
            VERIFY(frame.hit(b.center()) == (c.enabled ? &c : nullptr));
            result.mix(uint32_t(c.name.data.front()));
            result.mix(uint32_t(c.enabled) * 2 + uint32_t(c.selected));
            result.mix(std::bit_cast<uint32_t>(b.x));
            result.mix(std::bit_cast<uint32_t>(b.y));
        }
        const auto& q = frame.quads[step % frame.quads.size()];
        for (const auto& p : q.xy) {
            VERIFY(std::isfinite(p.x) && std::isfinite(p.y));
            result.mix(std::bit_cast<uint32_t>(p.x));
            result.mix(std::bit_cast<uint32_t>(p.y));
        }
        VERIFY(reload::save(app, packet));
        for (uint32_t i = 0; i < packet.count; ++i) {
            result.mix(packet.words[i]);
        }
        result.mix(uint32_t(frame.quads.size()));
        result.quads = std::max(result.quads, uint32_t(frame.quads.size()));
        result.batches = std::max(result.batches, uint32_t(frame.batches.size()));
        result.controls = std::max(result.controls, uint32_t(frame.controls.size()));
    }

    void resize() {
        const int w = 320 + int(pick(3200)), h = 320 + int(pick(2200));
        const Insets insets{float(pick(40)), float(pick(90)), float(pick(40)), float(pick(70))};
        view = viewport(w, h, insets, 1 + float(pick(4)));
        VERIFY(view.scale > 0);
        client.app.ui.cancel();
        ++result.resizes;
    }

    void reject() {
        auto& ui = client.app.ui;
        const auto prior = ui.view();
        VERIFY(ui.begin(view.screen, 1) == Error::ok);
        ui.fill(view.safe, {});
        switch (pick(4)) {
        case 0:
            ui.control("x", "X", view.safe);
            ui.control("x", "X", view.safe);
            break;
        case 1:
            ui.push_clip(view.safe);
            break;
        case 2:
            ui.image(view.safe, {2});
            break;
        default:
            ui.control("bad", "bad\nlabel", view.safe);
            break;
        }
        VERIFY(ui.finish() != Error::ok);
        VERIFY(ui.view().revision == prior.revision && ui.view().quads.data() == prior.quads.data());
        VERIFY(!ui.pointer_active() && !client.input({EventKind::accept}));
        ++result.rejected;
    }
    void restore() {
        VERIFY(reload::save(client.app, packet));
        VERIFY(reload::restore(candidate, packet));
        VERIFY(candidate.render(view) == Error::ok);
        reload::State restored{};
        VERIFY(reload::save(candidate, restored));
        VERIFY(packet.count == restored.count && packet.schema == restored.schema);
        VERIFY(std::equal(packet.words.begin(), packet.words.begin() + packet.count,
                          restored.words.begin()));
        ++result.restores;
    }
    void advance() {
        auto& app = client.app;
        const auto targets = app.ui.view().controls;
        const auto& c = targets[pick(uint32_t(targets.size()))];
        const auto at = c.bounds.center();
        const uint64_t contact = 1 + pick(3);
        const auto op = pick(20);
        switch (op) {
        case 0:
            resize();
            break;
        case 1:
            reject();
            break;
        case 2:
            restore();
            break;
        case 3:
            VERIFY(!client.input({EventKind::down, at, contact, 1}));
            break;
        case 4:
            result.actions += client.input({EventKind::up, at, contact, 1}) ? 1u : 0u;
            break;
        case 5:
            VERIFY(!client.input({EventKind::move, at, contact, 1}));
            break;
        case 6:
            VERIFY(!client.input({EventKind::cancel}));
            break;
        case 7:
            result.actions += client.shortcut(Shortcut::menu) ? 1u : 0u;
            break;
        case 8:
            result.actions += client.shortcut(Shortcut::back) ? 1u : 0u;
            break;
        case 9:
        case 10:
            result.actions += client.input({EventKind(uint8_t(EventKind::left) + pick(7))}) ? 1u : 0u;
            break;
        case 11:
            VERIFY(!client.input({EventKind::move, {float(pick(5000)), float(pick(5000))}}));
            break;
        case 12:
            result.actions += client.input({EventKind::accept}) ? 1u : 0u;
            break;
        default: {
            const bool busy = app.ui.pointer_active();
            const auto action = agent::tap(app.ui, c.name.view());
            if (busy) {
                VERIFY(action.status == agent::Status::busy);
            } else if (!c.enabled) {
                VERIFY(action.status == agent::Status::disabled);
            } else {
                VERIFY(action.status == agent::Status::activated && action.action.target == c.name);
                app.intent(action.action.target);
                ++result.actions;
            }
            break;
        }
        }
        client.advance(pick(801));
        VERIFY(app.render(view) == Error::ok);
        check_view();
    }
    Result simulate(uint32_t steps) {
        const auto before = allocations;
        VERIFY(client.app.render(view) == Error::ok);
        check_view();
        for (step = 1; step <= steps; ++step) {
            advance();
        }
        VERIFY(allocations == before);
        return result;
    }
};
bool parse(const char* arg, uint32_t& value) {
    std::string_view s(arg);
    const auto parsed = std::from_chars(s.data(), s.data() + s.size(), value);
    return parsed.ec == std::errc{} && parsed.ptr == s.data() + s.size();
}
} // namespace

int main(int argc, char** argv) {
    uint32_t seed = 180013, steps = 10000;
    if (argc > 3 || (argc > 1 && !parse(argv[1], seed)) || (argc > 2 && !parse(argv[2], steps)) ||
        !seed || !steps || steps > 1000000) {
        std::fputs("rift_soak [seed 1..4294967295] [steps 1..1000000]\n", stderr);
        return 2;
    }
    const auto one = std::make_unique<Run>(seed)->simulate(steps);
    const auto two = std::make_unique<Run>(seed)->simulate(steps);
    if (one != two) {
        std::fprintf(stderr, "different results on replay for seed %u\n", seed);
        return 1;
    }
    std::printf("{\"seed\":%u,\"steps\":%u,\"passes\":2,\"new_calls\":0,\"actions\":%u,"
                "\"rejected_frames\":%u,\"resizes\":%u,\"restores\":%u,\"max_quads\":%u,"
                "\"max_batches\":%u,\"max_controls\":%u,\"digest\":\"%016llx\"}\n",
                seed, steps, one.actions, one.rejected, one.resizes, one.restores, one.quads,
                one.batches, one.controls, static_cast<unsigned long long>(one.digest));
}
