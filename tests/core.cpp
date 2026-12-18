#include <rift/input.hpp>
#include <rift/scene.hpp>
#include <rift/text.hpp>

#include "allocations.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <new>

namespace {
uint64_t checks = 0;
[[noreturn]] void fail(const char* where, int line, const char* expression) {
    std::fprintf(stderr, "%s:%d failed: %s\n", where, line, expression);
    std::abort();
}
#define CHECK(...)                                                                                     \
    do {                                                                                               \
        ++checks;                                                                                      \
        if (!(__VA_ARGS__))                                                                            \
            fail(__FILE__, __LINE__, #__VA_ARGS__);                                                    \
    } while (0)
} // namespace

namespace {
using namespace rift;
constexpr Rect screen{0, 0, 1280, 720};
constexpr Rect tile{0, 0, 24, 24};
constexpr float nan_value = std::numeric_limits<float>::quiet_NaN();
constexpr float infinity = std::numeric_limits<float>::infinity();
constexpr Color red = rgb(0xff0000);

void transaction(Ui& ui) {
    CHECK(ui.finish() == Error::phase);
    CHECK(ui.begin(screen, 2) == Error::ok);
    ui.fill(tile, red);
    ui.control("first", "First", tile);
    CHECK(ui.finish() == Error::ok);
    const auto published = ui.view();
    const auto unchanged = [&](Error expected) {
        CHECK(ui.finish() == expected);
        CHECK(!ui.recording());
        CHECK(ui.view().revision == published.revision);
        CHECK(ui.view().quads.data() == published.quads.data());
        CHECK(ui.view().quads.size() == 1);
        CHECK(ui.view().quads[0].top == red);
        CHECK(ui.view().find("first") != nullptr);
    };
    CHECK(ui.begin({}) == Error::viewport);
    unchanged(Error::viewport);
    CHECK(ui.begin(screen) == Error::ok);
    CHECK(ui.begin(screen) == Error::phase);
    unchanged(Error::phase);
    CHECK(ui.begin(screen) == Error::ok);
    ui.push_clip(screen);
    unchanged(Error::unbalanced_clips);
    CHECK(ui.begin(screen) == Error::ok);
    ui.pop_clip();
    unchanged(Error::clip_underflow);
    CHECK(ui.begin(screen) == Error::ok);
    for (size_t i = 0; i <= clip_limit; ++i) {
        ui.push_clip(tile);
    }
    unchanged(Error::clip_overflow);
    CHECK(ui.begin(screen) == Error::ok);
    ui.image(screen, {1});
    unchanged(Error::texture);
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.image(screen, {1, {0, .5f, 1, .51f}});
    unchanged(Error::texture);
    for (float v : {infinity, -infinity, nan_value, -1.f, coordinate_limit * 5}) {
        CHECK(ui.begin(screen) == Error::ok);
        ui.fill({0, 0, v, 40}, red);
        ui.pop_clip();
        unchanged(Error::geometry);
    }
    CHECK(ui.begin(screen) == Error::ok);
    ui.control("same", "a", tile);
    ui.control("same", "b", tile.shifted(100, 0));
    unchanged(Error::duplicate_name);
    CHECK(ui.begin(screen) == Error::ok);
    ui.control("a b", "label", tile);
    unchanged(Error::invalid_name);
    CHECK(ui.begin(screen) == Error::ok);
    ui.control("action", "\xf0\x80\x80\x80", tile);
    unchanged(Error::invalid_label);
    CHECK(ui.begin(screen) == Error::ok);
    ui.control("invalid", "Button", tile, Role(255));
    unchanged(Error::invalid_role);
    CHECK(ui.begin(screen) == Error::ok);
    CHECK(!ui.dispatch({EventKind::accept}));
    unchanged(Error::phase);
    CHECK(ui.begin(screen) == Error::ok);
    for (size_t n = 0; n < quad_limit; ++n) {
        ui.fill(tile, red);
    }
    CHECK(ui.error() == Error::ok);
    ui.fill(tile, red);
    unchanged(Error::quad_overflow);
    CHECK(ui.begin(screen, 2) == Error::ok);
    for (size_t n = 0; n <= batch_limit; ++n) {
        ui.image(tile, {uint16_t(1 + n % 2)});
    }
    unchanged(Error::batch_overflow);
    CHECK(ui.begin(screen) == Error::ok);
    for (size_t n = 0; n <= control_limit; ++n) {
        char name[32];
        std::snprintf(name, sizeof name, "id.%u", unsigned(n));
        ui.control(name, "Action", tile);
        if (n < control_limit) {
            CHECK(ui.error() == Error::ok);
        }
    }
    unchanged(Error::control_overflow);
    CHECK(ui.begin(screen) == Error::ok);
    CHECK(ui.finish() == Error::ok);
    CHECK(ui.view().revision == published.revision + 1);
    CHECK(ui.view().quads.empty());
}
void painting(Ui& ui) {
    CHECK(ui.begin(screen, 2, {1, {0, 0, .1f, .1f}}) == Error::ok);
    ui.fill(tile, red);
    ui.gradient(screen, red, {});
    ui.image(tile, {1});
    ui.image(tile, {2});
    ui.image(tile, {1});
    {
        Clip outer(ui, {2, 2, 60, 60});
        Clip inner(ui, {0, 0, 15, 15});
        ui.fill(tile, red);
        ui.fill(tile.shifted(-24, 0), red);
        ui.fill(tile, rgb(0, 0));
        ui.control("child", "Clipped", tile);
    }
    ui.nine_slice(screen, {2}, {5, 5, 5, 5}, {.125f, .125f, .125f, .125f});
    CHECK(ui.finish() == Error::ok);
    const View v = ui.view();
    CHECK(v.quads.size() == 15 && v.culled == 2);
    CHECK(v.batches.size() == 5);
    CHECK(v.batches[0].count == 3 && v.batches[1].page == 2 && v.batches[2].page == 1);
    CHECK(v.batches[3].clip == Rect{2, 2, 13, 13});
    CHECK(v.batches[4].count == 9);
    CHECK(v.hit({2, 2}) && !v.hit({15, 15}));
    CHECK(v.find("child")->bounds == v.batches[3].clip);
}
void stick_navigation() {
    Stick stick;
    Event event{};
    CHECK(!stick.sample(30000, 0, 1, event)); // Require neutral once after attach.
    CHECK(!stick.sample(0, 0, 2, event));
    CHECK(!stick.sample(15000, 0, 3, event));
    CHECK(stick.sample(20000, 0, 4, event) && event.kind == EventKind::right);
    CHECK(stick.held());
    CHECK(!stick.sample(16000, 0, 333, event));
    CHECK(stick.sample(16000, 0, 334, event) && event.kind == EventKind::right);
    CHECK(!stick.sample(19000, 20000, 335, event)); // Small diagonal jitter.
    CHECK(stick.sample(19000, 27000, 336, event) && event.kind == EventKind::below);
    CHECK(stick.sample(0, -32768, 337, event) && event.kind == EventKind::above);
    CHECK(!stick.sample(0, -32768, 666, event));
    CHECK(stick.sample(0, -32768, 667, event));
    CHECK(!stick.sample(0, -32768, 761, event));
    CHECK(stick.sample(0, -32768, 762, event));
    CHECK(stick.sample(0, -32768, 9000, event));
    CHECK(!stick.sample(0, -32768, 9000, event)); // No replay of missed repeats.
    CHECK(!stick.sample(0, -500, 9001, event) && !stick.held());
    CHECK(stick.sample(-32768, 0, 9002, event) && event.kind == EventKind::left);
    stick.reset();
    CHECK(!stick.held() && !stick.sample(-32768, 0, 9999, event));
    CHECK(!stick.sample(0, 0, 10000, event));
    CHECK(stick.sample(-32768, 0, 10001, event));
    CHECK(!stick.sample(-32768, 0, 42, event) && !stick.held());
    CHECK(!stick.sample(0, 0, 43, event));
    CHECK(stick.sample(24000, 0, 44, event));
    CHECK(!stick.sample(10300, 11600, 45, event) && !stick.held());
}

void routing(Ui& ui) {
    const auto build = [&](bool first) {
        CHECK(ui.begin(screen) == Error::ok);
        if (first) {
            ui.control("a", "Primary", tile);
        }
        ui.control("disabled", "Locked", tile.shifted(32, 0), Role::button, false);
        ui.control("b", "Second", tile.shifted(64, 0));
        ui.control("c", "Third", tile.shifted(0, 32));
        CHECK(ui.finish() == Error::ok);
    };
    build(true);
    CHECK(ui.focus("a"));
    CHECK(!ui.focus("disabled"));
    CHECK(!ui.dispatch({EventKind::right}));
    CHECK(ui.dispatch({EventKind::accept}).target.view() == "b");
    CHECK(!ui.dispatch({EventKind::next}));
    CHECK(ui.focused().view() == "c");
    CHECK(!ui.dispatch({EventKind::above}));
    CHECK(ui.focused().view() == "a");
    const Event down{EventKind::down, {3, 4}, 11};
    const Event up{EventKind::up, {3, 4}, 11};
    CHECK(!ui.dispatch(down));
    CHECK(!ui.dispatch({EventKind::up, {3, 4}, 12}));
    CHECK(!ui.dispatch({EventKind::down, {65, 3}, 12}));
    CHECK(ui.captured().view() == "a");
    CHECK(ui.dispatch(up).target.view() == "a");
    CHECK(!ui.dispatch(up));
    CHECK(!ui.dispatch(down));
    CHECK(!ui.dispatch({EventKind::up, {66, 5}, 11}));
    CHECK(!ui.dispatch(down));
    build(false);
    build(true);
    CHECK(!ui.dispatch(up));
    CHECK(!ui.dispatch(down));
    CHECK(!ui.dispatch({EventKind::cancel}));
    CHECK(!ui.dispatch(up));
    CHECK(!ui.dispatch(down));
    CHECK(!ui.dispatch({EventKind::move, {nan_value, 0}, 11}));
    CHECK(!ui.dispatch(up));
    CHECK(!ui.dispatch(down));
    CHECK(ui.begin(screen) == Error::ok);
    ui.reject(Error::layout);
    CHECK(!ui.pointer_active());
    CHECK(ui.finish() == Error::layout);
    CHECK(!ui.dispatch(up));
    build(true);
    CHECK(!ui.dispatch(up));
    // A phase error outside begin/finish has no finish() to revoke capture.
    CHECK(!ui.dispatch(down));
    ui.fill(tile, red);
    CHECK(ui.error() == Error::phase);
    CHECK(!ui.pointer_active());
    build(true);
    CHECK(!ui.dispatch(up));
    CHECK(ui.begin(screen) == Error::ok);
    ui.control("first", "First", tile);
    ui.control("last", "Last", tile);
    CHECK(ui.finish() == Error::ok);
    CHECK(ui.view().hit({1, 1})->name.view() == "last");
    CHECK(!ui.dispatch(down));
    CHECK(ui.begin({0, 0, 480, 960}) == Error::ok);
    ui.control("last", "Last", tile);
    CHECK(ui.finish() == Error::ok);
    CHECK(!ui.dispatch(up));
    CHECK(!ui.pointer_active() && !ui.hovered());
    CHECK(!ui.dispatch({EventKind::down, {2, 4}, 5, 11}));
    CHECK(!ui.dispatch({EventKind::up, {2, 4}, 5, 12}));
    CHECK(ui.captured().view() == "last");
    CHECK(ui.dispatch({EventKind::up, {2, 4}, 5, 11}).target.view() == "last");
    CHECK(!ui.pointer_active() && !ui.hovered());
}
void overlays(Ui& ui) {
    const auto redraw = [&](bool covered, bool enabled) {
        CHECK(ui.begin(screen) == Error::ok);
        ui.control("left", "Left", tile);
        ui.control("under", "Background", tile.shifted(32, 0));
        ui.control("right", "Right", tile.shifted(64, 0));
        if (covered) {
            ui.control("overlay", "Front", tile.shifted(32, 0), Role::button, enabled);
        }
        CHECK(ui.finish() == Error::ok);
    };
    redraw(false, false);
    CHECK(!ui.dispatch({EventKind::down, {35, 4}, 2}));
    CHECK(ui.captured().view() == "under");
    redraw(true, false);
    CHECK(!ui.captured() && !ui.pointer_active());
    CHECK(!ui.focus("under"));
    CHECK(ui.focused().view() == "left");
    CHECK(!ui.dispatch({EventKind::next}));
    CHECK(ui.dispatch({EventKind::accept}).target.view() == "right");
    CHECK(!ui.dispatch({EventKind::left}));
    CHECK(ui.dispatch({EventKind::accept}).target.view() == "left");
    redraw(false, false);
    CHECK(!ui.dispatch({EventKind::up, {35, 4}, 2}));
    redraw(true, true);
    CHECK(!ui.dispatch({EventKind::right}));
    CHECK(ui.dispatch({EventKind::accept}).target.view() == "overlay");
    CHECK(!ui.focus("under"));

    // An exposed edge remains pointer-accessible even when the center is masked.
    const auto partial = [&] {
        CHECK(ui.begin(screen) == Error::ok);
        ui.control("back", "Back", tile);
        ui.control("mask", "Mask", {8, 8, 16, 16}, Role::button, false);
        CHECK(ui.finish() == Error::ok);
    };
    partial();
    CHECK(!ui.focused() && !ui.dispatch({EventKind::accept}));
    CHECK(!ui.dispatch({EventKind::down, {2, 2}, 5}));
    partial();
    CHECK(ui.dispatch({EventKind::up, {2, 2}, 5}).target.view() == "back");
    CHECK(!ui.dispatch({EventKind::accept}));
    CHECK(!ui.dispatch({EventKind::down, {2, 2}, 6}));
    CHECK(ui.begin(screen) == Error::ok);
    ui.control("back", "Back", tile);
    ui.control("mask", "Mask", {0, 0, 4, 4}, Role::button, false);
    CHECK(ui.finish() == Error::ok);
    CHECK(!ui.captured());
    partial();
    CHECK(!ui.dispatch({EventKind::up, {2, 2}, 6}));

    Name malformed;
    malformed.data.fill('x');
    CHECK(malformed.view().size() == malformed.data.size());
}
void scrolling(Ui& ui) {
    Grid grid{{0, 0, 100, 105}, 1'000'000, 1, 50, 5};
    const auto redraw = [&]() {
        CHECK(ui.begin(screen) == Error::ok);
        const auto visible = grid.visible();
        for (auto i = visible.first; i < visible.end; ++i) {
            char name[40];
            std::snprintf(name, sizeof name, "loot.%u", i);
            ui.control(name, "Loot", intersect(grid.cell(i), grid.viewport));
        }
        CHECK(ui.finish() == Error::ok);
    };
    redraw();
    const Event down{EventKind::down, {19, 89}, 42, 19};
    CHECK(!ui.dispatch(down));
    CHECK(ui.captured().view() == "loot.1");
    CHECK(!ui.scroll(grid, {EventKind::move, {19, 15}, 41, 19}));
    CHECK(!ui.scroll(grid, {EventKind::move, {19, 87}, 42, 19}));
    CHECK(ui.dispatch({EventKind::up, {19, 87}, 42, 19}).target.view() == "loot.1");
    CHECK(!ui.dispatch(down));
    CHECK(ui.scroll(grid, {EventKind::move, {19, 34}, 42, 19}));
    CHECK(grid.offset == 55 && ui.pointer_active() && !ui.captured());
    redraw();
    CHECK(!ui.view().find("loot.0") && ui.view().find("loot.2"));
    CHECK(ui.scroll(grid, {EventKind::up, {19, 34}, 42, 19}));
    CHECK(!ui.pointer_active());
    CHECK(!ui.dispatch({EventKind::up, {19, 34}, 42, 19}));
    CHECK(!ui.dispatch(down));
    // Motion events can be coalesced out. An up that crossed the threshold is still a drag.
    CHECK(ui.scroll(grid, {EventKind::up, {19, 79}, 42, 19}));
    CHECK(grid.offset == 65 && !ui.pointer_active());
    CHECK(!ui.scroll(grid, {EventKind::wheel, {119, 30}, 0, 0, 1}));
    CHECK(!ui.scroll(grid, {EventKind::wheel, {19, 30}, 0, 0, nan_value}));
    CHECK(ui.scroll(grid, {EventKind::wheel, {19, 30}, 0, 0, .5f}));
    CHECK(grid.offset == 92.5);
    CHECK(ui.scroll(grid, {EventKind::wheel, {19, 30}, 0, 0, -20}));
    CHECK(grid.offset == 0);
    CHECK(!ui.scroll(grid, {EventKind::wheel, {19, 30}, 0, 0, -1}));
    CHECK(grid.reveal(999999) && grid.offset == grid.max_offset());
    CHECK(grid.reveal(999998) && grid.offset == grid.max_offset());
    CHECK(!grid.reveal(1000000) && grid.offset == grid.max_offset());
    CHECK(grid.reveal(0) && grid.offset == 0);
    redraw();
    CHECK(!ui.dispatch(down));
    CHECK(ui.scroll(grid, {EventKind::move, {19, 34}, 42, 19}));
    ui.cancel();
    CHECK(!ui.scroll(grid, {EventKind::up, {19, 68}, 42, 19}));
    CHECK(grid.offset == 55);
}
void layout() {
    CHECK(Viewport::fit(0, 720, {}, 2).scale == 0);
    CHECK(Viewport::fit(480, 360, {300, 0, 200, 0}, 1).scale == 0);
    CHECK(Viewport::fit(480, 360, {}, nan_value).scale == 0);
    auto v = Viewport::fit(1200, 800, {40, 32, 80, 16}, 2);
    CHECK(v.safe == Rect{20, 16, 540, 376});
    CHECK(v.logical(v.pixels({4, 8})) == Point{4, 8});
    std::array<Rect, 3> cells{};
    std::array<Track, 3> tracks{Track::fixed(80), Track::grow(2), Track::grow(1)};
    CHECK(split(screen, Axis::horizontal, 6, tracks, cells));
    CHECK(cells[1] == Rect{86, 0, 792, 720});
    CHECK(cells[2].right() == screen.right());
    const auto before = cells;
    CHECK(!split(tile, Axis::horizontal, 6, tracks, cells));
    CHECK(!split(screen, Axis(9), 6, tracks, cells));
    CHECK(cells == before);
    Grid grid{{0, 0, 200, 105}, 1000000, 4, 50, 5, 0};
    CHECK(grid.visible().first == 0 && grid.visible().end == 8);
    grid.offset = 50;
    CHECK(grid.visible().first == 4 && grid.visible().end == 12);
    grid.offset = grid.max_offset();
    CHECK(grid.visible().end == grid.count);
    CHECK(grid.cell(grid.count - 1).bottom() == 105);
    // A float offset loses the trailing row at deep scroll positions.
    Grid deep{{0, 0, 640, 561}, 1'000'000, 1, 105.5f, 1.25f};
    deep.offset = deep.max_offset();
    CHECK(deep.visible().end == deep.count);
    CHECK(deep.cell(deep.count - 1).bottom() == deep.viewport.bottom());
    grid.columns = 0;
    CHECK(!grid.usable() && grid.visible().end == 0);
    Isometric projection{{63, 45}, 64, 32};
    for (int i = -128; i <= 128; ++i) {
        const Point a{float(i), float(21 - i)};
        CHECK(projection.ground(projection.project(a)) == a);
    }
}
void text(Ui& ui) {
    const Glyph glyphs[]{{32, 0, 0, 0, 0, 0, 0, 5},
                         {63, 0, 0, 4, 5, 0, 5, 6},
                         {65, 0, 0, 5, 6, 0, 6, 7},
                         {0x2026, 0, 0, 6, 1, 0, 1, 6}};
    const Font f{glyphs, 1, 16, 16, 10, 6};
    CHECK(f);
    CHECK(!Font{glyphs, 1, 4, 16, 10, 6});
    CHECK(!Font{{glyphs, 1}, 1, 16, 16, 10, 6});
    CHECK(measure(f, "A A", {10, red}).width == 19);
    CHECK(measure(f, "\xf0\x9f\x8c\x96", {10, red}).scalars == 1);
    CHECK(measure(f, "A", {nan_value, red}).error == Error::text);
    CHECK(measure(f, "A", {10, red, Align(-1)}).error == Error::text);
    for (const char* invalid :
         {"\xc0\xaf", "\xe0\x80\x80", "\xc3", "\xf4\x90\x80\x80", "\xed\xa0\x80", "\x80", "\n"}) {
        CHECK(measure(f, invalid, {10, red}).error == Error::text);
    }
    CHECK(ui.begin(screen, 1) == Error::ok);
    label(ui, f, "AAAAAA", {10, 10, 13, 16}, {10, red});
    CHECK(ui.finish() == Error::ok);
    CHECK(ui.view().quads.size() == 2);
    CHECK(ui.view().quads[1].xy[0].x == 17);

    const Rect copy{24, 16, 19, 36};
    const Type body{10, red};
    const auto a = measure_paragraph(f, "A A A", copy, body, 12);
    CHECK(a.error == Error::ok && a.lines == 2 && a.width == 19 && a.height == 24 && !a.truncated);
    CHECK(ui.begin(screen, 1) == Error::ok);
    const auto b = paragraph(ui, f, "A A A", copy, body, 12);
    CHECK(a == b);
    CHECK(ui.finish() == Error::ok);
    CHECK(ui.view().quads.size() == 3);
    CHECK(ui.view().quads[2].xy[0] == Point{24, 31});
    CHECK(ui.view().batches[0].clip == copy);

    CHECK(measure_paragraph(f, "A\r\n\nA", copy, body, 12).lines == 3);
    CHECK(measure_paragraph(f, "A\n", copy, body, 12).lines == 2);
    CHECK(measure_paragraph(f, "", copy, body, 12).lines == 0);
    CHECK(measure_paragraph(f, "  A  ", copy, body, 12).width == 7);
    CHECK(measure_paragraph(f, "AAAAA", copy, body, 12).lines == 3);
    CHECK(measure_paragraph(f, "A A", copy, {10, red, Align::start, 1}, 12).lines == 2);
    CHECK(measure_paragraph(f, "\xc3\xa9\xc3\xa9", {0, 0, 6, 24}, body, 12).lines == 2);
    CHECK(measure_paragraph(f, "A", copy, body, 37).truncated);
    CHECK(measure_paragraph(f, "A", copy, body, nan_value).error == Error::layout);
    CHECK(measure_paragraph(f, "A", copy, body, 0).error == Error::layout);
    CHECK(measure_paragraph(f, "A", {0, 0, 1, 24}, body, 12).truncated);
    CHECK(measure_paragraph(f, "A\rA", copy, body, 12).error == Error::text);
    CHECK(ui.begin(screen, 1) == Error::ok);
    const auto cut = paragraph(ui, f, "AAA\nAAAA", {10, 10, 13, 12}, body, 12);
    CHECK(cut.lines == 1 && cut.truncated && cut.width == 13);
    CHECK(ui.finish() == Error::ok);
    CHECK(ui.view().quads.size() == 2);
    CHECK(ui.view().quads[1].xy[0].x == 17);
    const auto revision = ui.view().revision;
    CHECK(ui.begin(screen, 1) == Error::ok);
    const auto invalid = paragraph(ui, f, "A\nA\nA\n\xed\xa0\x80", copy, body, 12);
    CHECK(invalid.error == Error::text);
    CHECK(ui.finish() == Error::text && ui.view().revision == revision);
}
uint32_t random32(uint32_t& seed) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}
void poses(Ui& ui, Scene& scene) {
    constexpr float turn = 1.57079632679f;
    constexpr Rect area{100, 100, 30, 10};
    constexpr Image sample{1, {.25f, .25f, .5f, .5f}};
    scene.reset();
    scene.add({area, sample, 14, 0, red}, {.flip_x = true});
    scene.add({area, sample, 12}, {turn, {0, 0}});
    CHECK(ui.begin(screen, 1) == Error::ok);
    scene.paint(ui);
    ui.sprite({-22, 5, 20, 10}, sample, {turn, {1, 1}});
    ui.sprite({-99, 5, 20, 10}, sample, {turn});
    CHECK(ui.finish() == Error::ok);
    const auto frame = ui.view();
    CHECK(frame.quads.size() == 3 && frame.batches.size() == 1 && frame.culled == 1);
    CHECK(frame.quads[0].uv == sample.uv && frame.quads[0].top == Color{});
    CHECK(frame.quads[0].xy[0] == Point{100, 100});
    CHECK(std::abs(frame.quads[0].xy[2].x - 90) < .001f);
    CHECK(std::abs(frame.quads[0].xy[2].y - 130) < .001f);
    CHECK(frame.quads[1].xy[0] == Point{130, 100} && frame.quads[1].top == red);
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.sprite(area, sample, {.pivot = {1.01f, 0}});
    CHECK(ui.finish() == Error::geometry && ui.view().revision == frame.revision);
    scene.reset();
    scene.add({area, sample, 0}, {nan_value});
    CHECK(scene.error() == Error::geometry);
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.sprite(area, {2}, {turn});
    CHECK(ui.finish() == Error::texture && ui.view().revision == frame.revision);
}

void sorting(Ui& ui, Scene& scene) {
    uint32_t seed = 9987;
    for (const size_t n : {1u, 31u, 32u, 33u, 4096u}) {
        scene.reset();
        struct Record {
            int layer, y, order;
        };
        std::array<Record, sprite_limit> records{};
        for (size_t i = 0; i < n; ++i) {
            const int y = int(random32(seed) % 80) - 40;
            const int layer = int(random32(seed) % 3) - 1;
            records[i] = {layer, y, int(i)};
            scene.add({tile, {1}, float(y), int8_t(layer), rgb(uint32_t(i))});
        }
        CHECK(ui.begin(screen, 1) == Error::ok);
        scene.paint(ui);
        CHECK(ui.finish() == Error::ok);
        CHECK(ui.view().quads.size() == n);
        auto less = [](Record a, Record b) {
            if (a.layer != b.layer) {
                return a.layer < b.layer;
            }
            if (a.y != b.y) {
                return a.y < b.y;
            }
            return a.order < b.order;
        };
        std::sort(records.begin(), records.begin() + std::ptrdiff_t(n), less);
        for (size_t i = 0; i < n; ++i) {
            CHECK(ui.view().quads[i].top == rgb(uint32_t(records[i].order)));
        }
    }
    scene.add({screen, {}, 1});
    CHECK(scene.error() == Error::sprite_overflow);
    scene.reset();
    scene.add({screen, {}, nan_value});
    CHECK(scene.error() == Error::geometry);
}
} // namespace
int main() {
    auto ui = std::make_unique<rift::Ui>();
    auto scene = std::make_unique<rift::Scene>();
    const size_t before = allocations;
    transaction(*ui);
    painting(*ui);
    stick_navigation();
    routing(*ui);
    overlays(*ui);
    scrolling(*ui);
    layout();
    text(*ui);
    poses(*ui, *scene);
    sorting(*ui, *scene);
    CHECK(allocations == before);
    std::printf("{\"checks\":%llu,\"new_calls\":%zu,\"ui_bytes\":%zu,\"scene_bytes\":%zu}\n",
                static_cast<unsigned long long>(checks), allocations - before, sizeof(*ui),
                sizeof(*scene));
}
