// The documentation reader on rift.unyth.com, driven the way the browser host
// drives it but headless: pages from site/docs.py, the same Client routing and
// fixed viewports. Malformed pages must leave the shown page in place, every
// link must be reachable, and frames must stay inside Rift's limits without
// allocating.
#include "../examples/starfall/catalog.hpp"
#include "allocations.hpp"
#include "reader/atlas.hpp"
#include "reader/lesson.hpp"
#include "reader/view.hpp"
#include <rift/client.hpp>
#include <rift/fx/library.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace rift;
using reader::Fault;
using reader::Key;
using reader::Kind;
using reader::Target;

char where[160] = "setup";
#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "reader failure at %d (%s): %s\n", __LINE__, where, #__VA_ARGS__);    \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

struct DocsApp {
    Ui ui;
    reader::Reader docs;
    Name last{};
    uint32_t actions = 0;
    Error render(Viewport v) { return docs.render(ui, v); }
    void intent(Name n) {
        last = n;
        ++actions;
        docs.intent(n);
    }
    bool intercept(Event e) { return docs.intercept(ui, e); }
};
using App = Client<DocsApp>;

struct Peak {
    size_t quads = 0, controls = 0;
    reader::Usage usage{};
} peak;

// Control names without the heap.
struct Id {
    std::array<char, name_limit + 1> s{};
    size_t n = 0;
    Id(std::string_view prefix, uint32_t v) {
        for (char c : prefix) {
            s[n++] = c;
        }
        char d[10];
        size_t k = 0;
        do {
            d[k++] = char('0' + v % 10);
            v /= 10;
        } while (v);
        while (k) {
            s[n++] = d[--k];
        }
    }
    std::string_view view() const { return {s.data(), n}; }
};

Fault load(App& app, std::span<const std::byte> bytes, int heading = -1) {
    auto buffer = app.app.docs.buffer();
    if (bytes.size() > buffer.size()) {
        return Fault::size;
    }
    if (!bytes.empty()) {
        std::memcpy(buffer.data(), bytes.data(), bytes.size());
    }
    return app.app.docs.open(bytes.size(), heading);
}

View frame(App& app, Viewport v) {
    const Error e = app.app.render(v);
    if (e != Error::ok) {
        std::fprintf(stderr, "render: %s\n", describe(e));
    }
    CHECK(e == Error::ok);
    const View view = app.app.ui.view();
    CHECK(view.quads.size() < quad_limit);
    CHECK(view.controls.size() < control_limit);
    peak.quads = std::max(peak.quads, view.quads.size());
    peak.controls = std::max(peak.controls, view.controls.size());
    const auto u = app.app.docs.usage();
    peak.usage = {std::max(peak.usage.runs, u.runs), std::max(peak.usage.hits, u.hits),
                  std::max(peak.usage.boxes, u.boxes), std::max(peak.usage.bands, u.bands)};
    return view;
}

bool inside(Rect inner, Rect outer) {
    return !inner.empty() && inner.x >= outer.x - .01f && inner.y >= outer.y - .01f &&
           inner.right() <= outer.right() + .01f && inner.bottom() <= outer.bottom() + .01f;
}
bool any(const View& v, std::string_view prefix) {
    return std::any_of(v.controls.begin(), v.controls.end(),
                       [&](const Control& c) { return c.name.view().starts_with(prefix); });
}
Point middle(const View& v, std::string_view name) {
    const Control* c = v.find(name);
    CHECK(c != nullptr);
    return c->bounds.center();
}
void press(App& app, Point p) {
    (void)app.input({EventKind::move, p, 1});
    (void)app.input({EventKind::down, p, 1});
    (void)app.input({EventKind::up, p, 1});
}
void label(const char* page, const char* step, int width = 0) {
    std::snprintf(where, sizeof where, "%s, %s, width %d", page, step, width);
}

// Page encoder for contract cases, the same layout site/docs.py writes.
struct Encoder {
    struct B {
        uint8_t kind, a;
        uint16_t b, first, count;
    };
    struct S {
        uint32_t offset;
        uint16_t length, link;
        uint8_t style;
        uint8_t action = 0;
    };
    std::string text = "Contract";
    std::vector<B> blocks;
    std::vector<S> spans;
    uint16_t links = 0, codes = 0, headings = 0;
    uint16_t spans_used = 0;

    void span(std::string_view s, uint8_t style = 0, uint16_t link = reader::no_link) {
        spans.push_back({uint32_t(text.size()), uint16_t(s.size()), link, style});
        text += s;
    }
    // Spans added since the last block belong to the next one.
    void block(Kind kind, uint8_t a = 0, uint16_t b = 0) {
        const auto count = uint16_t(spans.size() - spans_used);
        blocks.push_back({uint8_t(kind), a, b, spans_used, count});
        spans_used = uint16_t(spans.size());
    }
    std::vector<std::byte> bytes() const {
        std::vector<std::byte> out;
        const auto put = [&](const void* p, size_t n) {
            const auto* b = static_cast<const std::byte*>(p);
            out.insert(out.end(), b, b + n);
        };
        const auto u8 = [&](uint8_t v) { put(&v, 1); };
        const auto u16 = [&](uint16_t v) { put(&v, 2); };
        const auto u32 = [&](uint32_t v) { put(&v, 4); };
        const auto total = uint32_t(reader::header_bytes + reader::nav_bytes +
                                    blocks.size() * reader::block_bytes +
                                    spans.size() * reader::span_record_bytes + text.size());
        put("RDOC", 4);
        for (const uint16_t v : {uint16_t(1), uint16_t(0), uint16_t(1), uint16_t(blocks.size()),
                                 uint16_t(spans.size()), links, codes, headings}) {
            u16(v);
        }
        u32(uint32_t(text.size()));
        u32(total);
        u32(0);
        u32(0); // One navigation entry, the page itself, titled "Contract".
        u16(8);
        u8(1);
        u8(0);
        for (const auto& b : blocks) {
            u8(b.kind);
            u8(b.a);
            u16(b.b);
            u16(b.first);
            u16(b.count);
        }
        for (const auto& s : spans) {
            u32(s.offset);
            u16(s.length);
            u16(s.link);
            u8(s.style);
            u8(s.action);
            u8(0);
            u8(0);
        }
        put(text.data(), text.size());
        return out;
    }
};

Encoder sample() {
    Encoder e;
    e.span("Contract page");
    e.block(Kind::heading, 1, 0);
    e.span("Read the ");
    e.span("frame contract", reader::style::link, 0);
    e.span(" first.");
    e.block(Kind::paragraph);
    e.span("int main() {", reader::style::code);
    e.span("}", reader::style::code);
    e.block(Kind::code, 2, 0);
    e.span("Limit");
    e.block(Kind::cell, reader::header_cell, 0);
    e.span("Value");
    e.block(Kind::cell, reader::header_cell, 1);
    e.span("quads");
    e.block(Kind::cell, 0, 0);
    e.span("12,288");
    e.block(Kind::cell, 2, 1);
    // Tables precede their cells and own no spans themselves.
    const Encoder::B table{uint8_t(Kind::table), 2, 2, e.blocks[e.blocks.size() - 4].first, 0};
    e.blocks.insert(e.blocks.end() - 4, table);
    e.links = 1;
    e.codes = 1;
    e.headings = 1;
    return e;
}

uint16_t get16(const std::vector<std::byte>& b, size_t at) {
    uint16_t v;
    std::memcpy(&v, b.data() + at, 2);
    return v;
}
void set16(std::vector<std::byte>& b, size_t at, uint16_t v) {
    std::memcpy(b.data() + at, &v, 2);
}
void set32(std::vector<std::byte>& b, size_t at, uint32_t v) {
    std::memcpy(b.data() + at, &v, 4);
}

// The failure cases come first. Each rejected page leaves the shown page, its
// layout and its focus exactly as they were.
void contract(App& app) {
    label("contract", "valid sample");
    const auto good = sample().bytes();
    CHECK(load(app, good) == Fault::none);
    const Viewport desk = reader::viewport(1280, 800, 1);
    frame(app, desk);
    CHECK(app.app.docs.page().link_count() == 1 && app.app.docs.page().code_count() == 1);
    CHECK(app.app.docs.link_rect(0).w > 0);
    app.app.docs.focus(Target::link, 0);
    frame(app, desk);
    CHECK(app.app.ui.focused().view() == "docs.link.0");
    CHECK(app.app.docs.open(reader::page_bytes + 1) == Fault::size);

    const auto shown = app.app.docs.page().span_count();
    const auto layouts = app.app.docs.layouts();
    const auto expect = [&](std::vector<std::byte> page, Fault fault, const char* what) {
        label("contract", what);
        const Fault got = load(app, page);
        if (got != fault) {
            std::fprintf(stderr, "%s: got %s, wanted %s\n", what, reader::describe(got),
                         reader::describe(fault));
        }
        CHECK(got == fault);
        CHECK(app.app.docs.page().span_count() == shown);
        frame(app, desk);
        CHECK(app.app.docs.layouts() == layouts);
        CHECK(app.app.ui.focused().view() == "docs.link.0");
    };
    auto bad = good;
    bad[0] = std::byte{'X'};
    expect(bad, Fault::magic, "magic");
    bad = good;
    set16(bad, 4, 2);
    expect(bad, Fault::version, "version");
    bad = good;
    set32(bad, 28, 1);
    expect(bad, Fault::size, "reserved");
    bad = good;
    bad.push_back(std::byte{0});
    expect(bad, Fault::size, "trailing byte");
    bad = good;
    bad.pop_back();
    expect(bad, Fault::size, "truncated");
    expect({}, Fault::size, "empty");
    expect(std::vector<std::byte>(reader::page_bytes + 1), Fault::size, "oversized");
    bad = good;
    set16(bad, 6, 1);
    expect(bad, Fault::counts, "current page out of range");
    bad = good;
    set16(bad, 8, 0);
    expect(bad, Fault::counts, "no navigation");
    bad = good;
    set16(bad, 18, uint16_t(get16(good, 18) + 1));
    expect(bad, Fault::ordinal, "heading count");
    bad = good;
    set16(bad, 14, 2);
    expect(bad, Fault::link, "link count");

    auto e = sample();
    e.spans[2].action = 255;
    expect(e.bytes(), Fault::span, "unknown inline action");
    e = sample();
    e.spans[2].action = uint8_t(reader::Action::fire);
    expect(e.bytes(), Fault::span, "action on a regular link");
    e.spans[2].style |= reader::style::strong;
    expect(e.bytes(), Fault::block, "action outside the playable tutorial");
    e = sample();
    e.spans[1].style = 0x10;
    expect(e.bytes(), Fault::span, "unknown style bit");
    e = sample();
    e.text[e.spans[1].offset] = '\x01';
    expect(e.bytes(), Fault::text, "control character");
    e = sample();
    e.text[e.spans[1].offset] = '\xc0';
    expect(e.bytes(), Fault::text, "invalid UTF-8");
    e = sample();
    e.spans[2].link = 1;
    expect(e.bytes(), Fault::link, "link out of order");
    e = sample();
    e.spans[1].link = 0;
    expect(e.bytes(), Fault::link, "link without link style");
    e = sample();
    e.spans[0].style = reader::style::picture;
    expect(e.bytes(), Fault::link, "picture without link");
    e = sample();
    e.spans[4].style = 0;
    expect(e.bytes(), Fault::block, "code span without code style");
    e = sample();
    e.blocks[0].a = 7;
    expect(e.bytes(), Fault::block, "heading level");
    e = sample();
    e.blocks[2].b = 3;
    expect(e.bytes(), Fault::ordinal, "code ordinal");
    e = sample();
    e.blocks[2].a = reader::lang_count;
    expect(e.bytes(), Fault::block, "language");
    e = sample();
    e.blocks[3].b = 3;
    expect(e.bytes(), Fault::table, "table rows past the end");
    e = sample();
    e.blocks[4].a = 0;
    expect(e.bytes(), Fault::table, "header cell without the header flag");
    e = sample();
    e.blocks[1].first = 0;
    expect(e.bytes(), Fault::block, "overlapping blocks");
    e = sample();
    e.block(Kind::demo, 255);
    expect(e.bytes(), Fault::block, "unknown interactive example");
    e = sample();
    e.block(Kind::demo, 1);
    expect(e.bytes(), Fault::block, "intro must immediately follow the first title");
    e = sample();
    e.block(Kind::demo, 2);
    e.block(Kind::demo, 3);
    expect(e.bytes(), Fault::block, "two examples would share control IDs");
    e = sample();
    e.block(Kind::lesson);
    e.block(Kind::lesson);
    expect(e.bytes(), Fault::block, "duplicate lesson controls");
    e = sample();
    e.block(Kind::trace);
    expect(e.bytes(), Fault::block, "travel check without Waystone");

    // Valid, but more lines than the fixed layout holds. Spans may share text.
    Encoder huge;
    huge.text += std::string(240, 'W');
    for (size_t i = 0; i < reader::span_limit - 1; ++i) {
        huge.spans.push_back({8, 240, reader::no_link, 0});
    }
    huge.block(Kind::paragraph);
    huge.spans.push_back({8, 1, reader::no_link, 0});
    huge.block(Kind::heading, 1, 0);
    huge.headings = 1;
    expect(huge.bytes(), Fault::layout, "layout overflow");
}

// Mutate every byte of a real page. Whatever parses must lay out and render;
// whatever does not must leave the previous page on screen.
void fuzz(App& app, const std::vector<std::byte>& page, std::vector<std::byte>& copy, const char* key) {
    label(key, "fuzz baseline");
    CHECK(load(app, page) == Fault::none);
    const Viewport phone = reader::viewport(390, 844, 3), desk = reader::viewport(1440, 900, 1);
    frame(app, desk);
    CHECK(copy == page);
    uint32_t accepted = 0, rejected = 0;
    for (size_t i = 0; i < page.size(); ++i) {
        const auto original = page[i];
        for (const uint8_t change : {uint8_t(0x00), uint8_t(0xff), uint8_t(uint8_t(original) ^ 1u),
                                     uint8_t(uint8_t(original) ^ 0x80u)}) {
            if (std::byte{change} == original) {
                continue;
            }
            copy[i] = std::byte{change};
            const auto before = app.app.docs.page().span_count();
            const Fault f = load(app, copy);
            if (f == Fault::none) {
                ++accepted;
                for (const Viewport v : {phone, desk}) {
                    frame(app, v);
                    app.app.docs.scroll_to(app.app.docs.max_offset());
                    frame(app, v);
                }
                CHECK(load(app, page) == Fault::none);
            } else {
                ++rejected;
                CHECK(app.app.docs.page().span_count() == before);
                frame(app, desk);
            }
        }
        copy[i] = page[i];
    }
    std::printf("fuzzed %s: %zu bytes, %u accepted, %u rejected\n", key, page.size(), accepted, rejected);
}

struct Size {
    int w, h;
    float density;
};
constexpr Size sizes[]{{320, 568, 2},  {390, 844, 3},   {768, 1024, 2},
                       {1280, 800, 1}, {1920, 1080, 1}, {3840, 2160, 1}};

// Every page at every width: each scroll step renders, every link and copy
// button can be focused into view, and every section anchor lands.
void pages(App& app, const std::vector<std::pair<std::string, std::vector<std::byte>>>& all) {
    auto& d = app.app.docs;
    auto& ui = app.app.ui;
    for (const auto& [key, bytes] : all) {
        label(key.c_str(), "open");
        CHECK(load(app, bytes) == Fault::none);
        for (const Size s : sizes) {
            label(key.c_str(), "scroll", s.w);
            const Viewport v = reader::viewport(s.w, s.h, s.density);
            frame(app, v);
            const Rect content = d.geometry().content;
            const double step = std::max(40., double(content.h) * .8);
            for (double at = 0;; at += step) {
                d.scroll_to(std::min(at, d.max_offset()));
                frame(app, v);
                if (at >= d.max_offset()) {
                    break;
                }
            }
            CHECK(d.offset() == d.max_offset());

            label(key.c_str(), "links", s.w);
            const auto& page = d.page();
            for (uint16_t i = 0; i < page.link_count(); ++i) {
                if (d.link_rect(i).empty()) {
                    continue; // A link with no visible text has no control.
                }
                d.focus(Target::link, i);
                const View view = frame(app, v);
                const Id id("docs.link.", i);
                CHECK(ui.focused().view() == id.view());
                const Control* c = view.find(id.view());
                const Rect whole = d.link_rect(i);
                CHECK(c != nullptr && inside(c->bounds, content));
                CHECK(std::abs(c->bounds.w - whole.w) < .01f && std::abs(c->bounds.h - whole.h) < .01f);
            }
            label(key.c_str(), "copy", s.w);
            for (uint16_t k = 0; k < page.code_count(); ++k) {
                d.focus(Target::copy, k);
                const View view = frame(app, v);
                const Id id("docs.copy.", k);
                CHECK(ui.focused().view() == id.view());
                CHECK(inside(view.find(id.view())->bounds, content));
            }
            label(key.c_str(), "anchors", s.w);
            for (uint16_t k = 0; k < page.heading_count(); ++k) {
                d.anchor(k);
                frame(app, v);
                const double want = std::clamp(double(d.heading_y(k)) - 16, 0., d.max_offset());
                CHECK(std::abs(d.offset() - want) < .01);
            }
            d.close_menu();
            d.anchor(-1);
        }
    }
}

void playground(App& app, const std::vector<std::byte>& overview,
                const std::vector<std::byte>& tutorial, const std::vector<std::byte>& accessibility,
                const std::vector<std::byte>& library) {
    auto& d = app.app.docs;
    auto& ui = app.app.ui;
    const Viewport desk = reader::viewport(1280, 800, 1);
    label("overview", "controlled motion");
    CHECK(load(app, overview) == Fault::none);
    auto v = frame(app, desk);
    CHECK(v.find("docs.search") && v.find("docs.text") && v.find("spell.frost"));
    CHECK(v.find("lesson.time") && v.find("lesson.play") && v.find("lesson.copy"));
    CHECK(v.find("spell.rewind")->bounds.bottom() <= d.geometry().content.y);
    CHECK(v.find("spell.fire")->bounds.y > d.geometry().content.y);
    CHECK(d.geometry().content.bottom() == desk.safe.bottom());
    CHECK(!d.animating());
    d.reduce_motion(true);
    v = frame(app, desk);
    CHECK(!d.animating());
    const Point glacier = middle(v, "spell.frost");
    (void)app.input({EventKind::down, glacier, 1});
    (void)app.input({EventKind::cancel});
    (void)app.input({EventKind::up, glacier, 1});
    CHECK(!d.spells().count());
    press(app, glacier);
    v = frame(app, desk);
    CHECK(v.find("spell.frost")->selected && !d.animating() && !d.take_link());
    CHECK(d.spells().count() == 1);
    CHECK(d.spells().strikes().front().source == reader::Spells::Source::wand);
    press(app, middle(v, "spell.rewind"));
    CHECK(!d.spells().count());
    label("FX library", "controlled motion");
    CHECK(load(app, library) == Fault::none);
    d.focus(Target::demo, 2);
    v = frame(app, desk);
    CHECK(ui.focus("demo.pause"));
    CHECK(app.input({EventKind::accept}));
    v = frame(app, desk);
    CHECK(d.animating());
    CHECK(ui.focus("demo.pack") && app.input({EventKind::accept}));
    v = frame(app, desk);
    CHECK(d.demo().effect_id() == "arrow");
    CHECK(ui.focus("demo.code") && app.input({EventKind::accept}));
    v = frame(app, desk);
    CHECK(v.find("demo.copy") && !d.animating());
    press(app, middle(v, "demo.copy"));
    CHECK(d.take_link().view() == "demo.copy");
    press(app, middle(v, "demo.pause"));
    v = frame(app, desk);
    CHECK(!v.find("demo.copy") && d.animating());
    const auto layouts = d.layouts();
    d.advance(40);
    frame(app, desk);
    CHECK(d.layouts() == layouts);
    CHECK(d.key(Key::end));
    frame(app, desk);
    CHECK(!d.animating());
    d.focus(Target::demo, 0);
    frame(app, desk);
    CHECK(ui.focused().view().starts_with("demo."));
    const auto phone = reader::viewport(320, 568, 2);
    v = frame(app, phone);
    press(app, middle(v, "docs.menu"));
    v = frame(app, phone);
    CHECK(!d.animating() && !any(v, "demo."));
    CHECK(d.key(Key::escape));
    d.reduce_motion(false);
    label("tutorial", "travel trace");
    CHECK(load(app, tutorial) == Fault::none);
    v = frame(app, desk);
    const auto phrase = [&](std::string_view words) {
        for (const auto& c : v.controls) {
            if (c.name.view().starts_with("docs.link.") && std::string_view(c.label.data()) == words) {
                return c.bounds.center();
            }
        }
        CHECK(false);
        return Point{};
    };
    // A player can follow the tutorial by activating the words themselves.
    press(app, phrase("Choose Reef"));
    v = frame(app, desk);
    CHECK(v.find("demo.reef")->selected && !d.take_link());
    press(app, phrase("Travel"));
    d.advance(750);
    v = frame(app, desk);
    CHECK(d.demo().status() == "Reef");
    press(app, phrase("Rewind trip"));
    d.advance(750);
    CHECK(d.demo().status() == "Grove");
    // The beacon and the marker share the trip clock. The in-sentence
    // shortcut holds both halfway, and Rewind passes through the same frame.
    v = frame(app, desk);
    press(app, phrase("Pause halfway"));
    d.advance(900);
    v = frame(app, desk);
    CHECK(!d.animating() && d.demo().trip() == .5f && d.demo().traveling());
    CHECK(v.find("demo.travel")->enabled && !v.find("demo.harbor")->enabled);
    press(app, middle(v, "demo.travel"));
    d.advance(375);
    v = frame(app, desk);
    CHECK(d.demo().status() == "Reef");
    press(app, phrase("Rewind trip"));
    d.advance(375);
    v = frame(app, desk);
    CHECK(d.demo().trip() == .5f && d.demo().returning());
    d.advance(375);
    CHECK(d.demo().status() == "Grove" && !d.animating());
    d.anchor(1);
    v = frame(app, desk);
    CHECK(v.find("lesson.dial") && v.find("lesson.dial")->enabled);
    press(app, phrase("Cast Fire"));
    CHECK(d.spells().strikes()[0].at.y - d.offset() > 115);
    d.advance(400);
    CHECK(d.spells().time() == 400 && !d.take_link());
    press(app, phrase("Show flames at 601 ms"));
    CHECK(d.spells().time() == 601 && !d.animating());
    press(app, phrase("Show impact at 318 ms"));
    CHECK(d.spells().time() == 318 && !d.animating());
    // Fire in the sentence always means this heading, including on repeat
    // casts. Turning back through it must not target some other paragraph.
    const auto center = d.spells().strikes()[0].byte;
    press(app, phrase("Cast Fire"));
    CHECK(d.spells().count() == 2 && d.spells().strikes()[1].byte == center);
    press(app, phrase("Rewind spell"));
    d.advance(318);
    CHECK(!d.spells().count());
    v = frame(app, desk);
    press(app, middle(v, "lesson.dial"));
    d.advance(600);
    CHECK(d.spells().time() == 600);
    v = frame(app, desk);
    const auto clock = middle(v, "lesson.dial");
    const Point twelve{clock.x, clock.y - 57}, three{clock.x + 57, clock.y};
    const auto offset = d.offset();
    (void)app.input({EventKind::down, three, 99, true});
    (void)app.input({EventKind::move, twelve, 99, true});
    CHECK(!d.animating() && d.spells().time() == 150 && d.offset() == offset);
    (void)app.input({EventKind::up, three, 99, true});
    CHECK(!ui.pointer_active() && !d.animating() && d.spells().time() == 600);
    (void)app.input({EventKind::down, three, 71, false});
    (void)app.input({EventKind::cancel});
    (void)app.input({EventKind::up, twelve, 71, false});
    CHECK(d.spells().time() == 600 && !d.animating());
    press(app, middle(v, "lesson.dial"));
    d.advance(300);
    CHECK(d.spells().rewinding() && d.spells().time() == 300);
    d.advance(300);
    CHECK(!d.spells().count());
    d.anchor(-1);
    d.focus(Target::spell, 0);
    v = frame(app, desk);
    CHECK(v.find("lesson.time") && v.find("spell.fire")->bounds.y >= d.geometry().content.y);
    press(app, middle(v, "spell.fire"));
    d.advance(720);
    v = frame(app, desk);
    CHECK(d.spells().count() == 1);
    press(app, middle(v, "lesson.play"));
    CHECK(!d.spells().animating());
    CHECK(d.spells().time() == 720);
    v = frame(app, desk);
    const auto slider = v.find("lesson.time")->bounds;
    const auto half = slider.center();
    const Point start{slider.x, half.y};
    (void)app.input({EventKind::down, half, 42});
    CHECK(d.spells().time() == 690 && !d.animating());
    (void)app.input({EventKind::move, start, 42});
    CHECK(!d.spells().time());
    (void)app.input({EventKind::cancel});
    (void)app.input({EventKind::up, half, 42});
    CHECK(!d.spells().time());
    (void)app.input({EventKind::down, start, 45});
    (void)app.input({EventKind::up, half, 45});
    CHECK(d.spells().time() == 690 && !ui.pointer_active());
    CHECK(ui.focus("lesson.time") && app.input({EventKind::left}));
    CHECK(d.spells().time() == 665);
    CHECK(app.input({EventKind::right}) && d.spells().time() == 690);
    press(app, middle(v, "lesson.play"));
    d.advance(10);
    CHECK(d.animating() && d.spells().time() == 700);
    press(app, middle(v, "lesson.copy"));
    CHECK(d.take_link().view() == "lesson.copy" && !d.animating());
    press(app, middle(v, "spell.rewind"));
    d.advance(1800);
    CHECK(!d.spells().count());
    const auto short_page = reader::viewport(700, 290, 1);
    for (uint32_t i = 0; i < 4; ++i) {
        d.focus(Target::demo, i);
        v = frame(app, short_page);
        const auto id = d.demo().target(i);
        CHECK(ui.focused().view() == id && v.find(id) && v.find(id)->bounds.h >= 40);
    }
    d.anchor(-1);
    v = frame(app, desk);
    CHECK(middle(v, "demo.harbor").x < middle(v, "demo.grove").x);
    CHECK(middle(v, "demo.reef").y < middle(v, "demo.grove").y);
    press(app, middle(v, "demo.reef"));
    v = frame(app, desk);
    CHECK(v.find("demo.reef")->selected);
    press(app, middle(v, "demo.harbor"));
    v = frame(app, desk);
    press(app, middle(v, "demo.travel"));
    CHECK(!frame(app, desk).find("demo.travel")->enabled);
    d.advance(749);
    CHECK(!frame(app, desk).find("demo.travel")->enabled);
    d.advance(1);
    v = frame(app, desk);
    CHECK(!v.find("demo.travel")->enabled && v.find("demo.reef")->enabled);
    press(app, middle(v, "spell.rewind"));
    d.advance(375);
    CHECK(d.demo().traveling());
    d.advance(375);
    v = frame(app, desk);
    CHECK(d.demo().status() == "Grove" && v.find("demo.travel")->enabled);
    press(app, middle(v, "demo.reef"));
    CHECK(frame(app, desk).find("demo.travel")->enabled);
    d.focus(Target::trace, 0);
    v = frame(app, desk);
    CHECK(ui.focused().view() == "trace.duration");
    press(app, middle(v, "trace.duration"));
    press(app, middle(v, "trace.run"));
    CHECK(std::string_view(d.demo().check_result()).starts_with("Failed at 749 ms"));
    CHECK(d.demo().status() == "Grove" && !d.demo().traveling());
    press(app, middle(v, "trace.wait"));
    press(app, middle(v, "trace.run"));
    CHECK(std::string_view(d.demo().check_result()).starts_with("Passed"));
    press(app, middle(v, "trace.duration"));
    press(app, middle(v, "trace.run"));
    CHECK(std::string_view(d.demo().check_result()).starts_with("Failed at 400 ms"));
    press(app, middle(v, "trace.duration"));
    d.focus(Target::demo, 3);
    v = frame(app, desk);
    press(app, middle(v, "demo.travel"));
    d.advance(200);
    CHECK(d.demo().trip() == .5f);
    press(app, middle(v, "spell.rewind"));
    d.advance(199);
    CHECK(d.demo().returning());
    d.advance(1);
    CHECK(!d.demo().returning() && d.demo().status() == "Grove");
    press(app, middle(frame(app, desk), "demo.travel"));
    d.advance(150);
    d.anchor(1);
    v = frame(app, desk);
    CHECK(!v.find("demo.travel"));
    press(app, middle(v, "spell.rewind"));
    CHECK(d.animating());
    d.advance(150);
    CHECK(!d.demo().returning() && d.demo().status() == "Grove");
    label("tutorial", "narrow inline controls");
    const auto narrow = reader::viewport(640, 1136, 2);
    d.anchor(1);
    v = frame(app, narrow);
    for (uint32_t i = 0; i < d.layout().hit_count; ++i) {
        const auto& hit = d.layout().hits[i];
        if (hit.kind == reader::HitKind::link &&
            d.page().span(d.page().link_span(hit.id)).action != reader::Action::none) {
            CHECK(hit.piece == 0);
        }
    }
    press(app, phrase("Show flames at 601 ms"));
    v = frame(app, narrow);
    CHECK(!d.animating() && d.spells().time() == 601);
    CHECK(v.find("lesson.dial") && d.layout().dial.contains(d.spells().strikes()[0].at));
    press(app, phrase("Rewind spell"));
    d.advance(601);
    CHECK(!d.spells().count());
    // Starting from the inline controls on a short screen should still
    // hit the heading described by the lesson, even if it scrolled away.
    d.scroll_to(d.layout().lesson.y - 35);
    v = frame(app, narrow);
    CHECK(!v.find("lesson.dial"));
    press(app, middle(v, "spell.frost"));
    v = frame(app, narrow);
    CHECK(v.find("lesson.dial") && d.layout().dial.contains(d.spells().strikes()[0].at));
    press(app, middle(v, "spell.rewind"));
    CHECK(!d.spells().count());
    label("tutorial", "inspect one of two overlapping casts");
    d.anchor(1);
    v = frame(app, desk);
    press(app, phrase("Cast Fire"));
    d.advance(200);
    v = frame(app, desk);
    press(app, middle(v, "spell.bolt"));
    d.advance(600);
    v = frame(app, desk);
    press(app, phrase("Show flames at 601 ms"));
    const auto sample = d.spells().sample();
    CHECK(d.spells().count() == 2 && sample.kind == fx::library::Kind::inferno && sample.age_ms == 601);
    CHECK(d.spells().selected() == reader::Spell::fire);
    d.seek(801);
    CHECK(d.spells().sample().kind == fx::library::Kind::thunder && d.spells().sample().age_ms == 601);
    CHECK(d.spells().selected() == reader::Spell::bolt);
    label("tutorial", "inspect a route from the current stop");
    CHECK(load(app, tutorial) == Fault::none);
    v = frame(app, desk);
    press(app, middle(v, "demo.grove"));
    v = frame(app, desk);
    press(app, phrase("Pause halfway"));
    v = frame(app, desk);
    CHECK(d.demo().trip() == .5f && d.demo().paused() && v.find("demo.reef")->selected);
    label("accessibility", "disabled action");
    CHECK(load(app, accessibility) == Fault::none);
    v = frame(app, desk);
    press(app, middle(v, "demo.disable"));
    v = frame(app, desk);
    CHECK(!v.find("demo.cast")->enabled && !ui.focus("demo.cast"));
}

void catalogue(App& app, const std::vector<std::byte>& library, const std::vector<std::byte>& combat) {
    namespace lib = fx::library;
    auto& d = app.app.docs;
    auto& ui = app.app.ui;
    d.reduce_motion(true);
    for (const bool melee : {false, true}) {
        label("playground", "every peak, step and wrap");
        CHECK(load(app, melee ? combat : library) == Fault::none);
        const size_t count = melee ? size_t(lib::Kind::inferno) : lib::catalog.size();
        const size_t first = melee ? 0 : size_t(lib::Kind::inferno);
        const auto desk = reader::viewport(1280, 800, 1);
        frame(app, desk);
        for (const auto port : {desk, reader::viewport(640, 1136, 2)}) {
            d.focus(Target::demo, 1);
            auto v = frame(app, port);
            CHECK(ui.focused().view() == "demo.next");
            for (size_t k = 0; k < count; ++k) {
                const size_t i = (first + k) % count;
                CHECK(d.demo().effect_id() == starfall::moves[i].id + 3);
                CHECK(d.demo().status() == lib::catalog[i].name);
                CHECK(d.demo().time() == starfall::moves[i].peak && !d.animating());
                CHECK((v.find("demo.pack") == nullptr) == melee);
                CHECK(!v.find("demo.copy") && d.demo().target(6).empty());
                std::array<fx::Mark, lib::full_marks> marks;
                auto cue = lib::cast(lib::Kind(i), d.demo().time(), 42);
                cue.surface = lib::Surface::water;
                cue.source_x = int16_t(d.demo().source_x(d.geometry().column, port.scale));
                cue.source_y = -32;
                const auto sample = lib::sample(marks, cue);
                CHECK(!sample.omitted && !sample.marks.empty());
                CHECK(app.input({EventKind::accept}));
                v = frame(app, port);
            }
            CHECK(d.demo().effect_id() == starfall::moves[first].id + 3);
            CHECK(ui.focus("demo.prev") && app.input({EventKind::accept}));
            CHECK(d.demo().effect_id() == starfall::moves[(first + count - 1) % count].id + 3);
            CHECK(ui.focus("demo.next") && app.input({EventKind::accept}));
        }
    }
    d.reduce_motion(false);
}

void spells(App& app, const std::vector<std::byte>& article) {
    auto& d = app.app.docs;
    auto& ui = app.app.ui;
    const auto desk = reader::viewport(1280, 800, 1);
    label("spells", "damage is paint only");
    CHECK(load(app, article) == Fault::none);
    for (int width : {320, 350, 379, 380, 385, 390, 405, 499, 500, 505,
                      510, 519, 540, 560, 625, 812, 899, 900, 975, 1200}) {
        label("spells", "header target spacing", width);
        auto header = frame(app, reader::viewport(width, 710, 1));
        const auto clock = header.find("spell.rewind");
        const auto* home = header.find("site.home");
        const auto* search = header.find("docs.search");
        CHECK(clock && clock->bounds.w >= 86 && home && search);
        for (const auto& c : header.controls) {
            if (!inside(c.bounds, d.geometry().header)) {
                continue;
            }
            for (const auto& b : header.controls) {
                if (c.name != b.name) {
                    CHECK(intersect(c.bounds, b.bounds).empty());
                }
            }
        }
    }
    const auto initial = frame(app, desk);
    const auto column = d.geometry().column_x;
    const auto content = d.geometry().content;
    const auto origin = d.link_rect(0);
    const auto layouts = d.layouts();
    CHECK(initial.find("spell.rewind"));
    for (const auto* name : {"spell.fire", "spell.frost", "spell.bolt", "spell.void"}) {
        CHECK(ui.focus("docs.spells") && app.input({EventKind::accept}));
        frame(app, desk);
        CHECK(d.book() && ui.focus(name) && app.input({EventKind::accept}));
        CHECK(!d.book());
        d.advance(350);
        const auto view = frame(app, desk);
        CHECK(d.spells().count() && d.animating());
        CHECK(d.layouts() == layouts && d.link_rect(0) == origin);
        CHECK(view.find("spell.rewind") && view.find("spell.rewind")->enabled);
    }
    CHECK(d.spells().count() == 4);
    const Point target{column + 21, content.y + 99};
    (void)app.input({EventKind::down, target, 1});
    (void)app.input({EventKind::move, {target.x, target.y - 70}, 1});
    (void)app.input({EventKind::up, {target.x, target.y - 70}, 1});
    CHECK(d.spells().count() == 4);
    d.advance(3000);
    CHECK(!d.animating());
    auto v = frame(app, reader::viewport(320, 568, 2));
    press(app, middle(v, "spell.rewind"));
    CHECK(d.spells().rewinding());
    d.advance(120);
    CHECK(d.animating());
    d.advance(4600);
    v = frame(app, desk);
    CHECK(!d.spells().count() && !d.animating());
    CHECK(v.find("spell.rewind") && d.link_rect(0) == origin);
}

void elemental_text(App& app, const std::vector<std::byte>& tutorial) {
    using namespace reader;
    label("tutorial", "the spell changes the glyphs, even after the last mark fades");
    auto& d = app.app.docs;
    const auto port = reader::viewport(1280, 800, 1);
    d.reduce_motion(false);
    CHECK(load(app, tutorial, 1) == Fault::none);
    const auto shaded = [](View v, size_t slot) {
        size_t count = 0;
        for (const auto& b : v.batches) {
            if (b.material != slot) {
                continue;
            }
            CHECK(b.page == 2 && slot <= v.materials.size());
            for (const auto& q : v.quads.subspan(b.first, b.count)) {
                CHECK(q.uv != atlas::white.uv);
                ++count;
            }
        }
        return count;
    };
    auto v = frame(app, port);
    CHECK(v.materials.empty());
    for (size_t i = 0; i < size_t(Spell::rewind); ++i) {
        press(app, middle(v, runes[i].id));
        const auto& hit = d.spells().strikes().back();
        CHECK(d.layout().dial.contains(hit.at));
        const auto peak_ms = starfall::moves[size_t(runes[i].effect)].peak;
        d.seek(hit.birth + peak_ms);
        v = frame(app, port);
        CHECK(shaded(v, i + 1) >= 6);
        CHECK(v.materials[i].params[0][0] == float(i));
        d.seek(d.spells().end());
        v = frame(app, port);
        CHECK(!d.animating() && shaded(v, i + 1) >= 8);
        CHECK(v.find("lesson.copy") && v.find("spell.rewind")->enabled);
    }
    // A direct strike also shades the smaller body font. Reading or
    // scrubbing back before it must leave the earlier heading intact.
    const auto before = d.spells().end();
    press(app, {751, 323});
    CHECK(d.spells().count() == 5 && d.spells().targeted());
    d.advance(2000);
    v = frame(app, port);
    CHECK(shaded(v, 5) >= 5 && shaded(v, 4) >= 8);
    d.seek(before);
    v = frame(app, port);
    CHECK(shaded(v, 5) == 0 && shaded(v, 4) >= 8);
    press(app, middle(v, "spell.rewind"));
    d.advance(4600);
    CHECK(frame(app, port).materials.empty());

    // Repeated key presses can put all eight cues on the same millisecond.
    // Include a tall article and the peak mark counts as well as the
    // catalogue's artistic peaks. The transaction must still fit.
    label("tutorial", "eight concurrent full-detail casts");
    for (const auto viewport : {port, reader::viewport(390, 844, 1), reader::viewport(1440, 2000, 1)}) {
        for (size_t i = 0; i < size_t(Spell::rewind); ++i) {
            CHECK(load(app, tutorial, 1) == Fault::none);
            for (size_t n = 0; n < Spells::limit; ++n) {
                press(app, middle(frame(app, viewport), runes[i].id));
            }
            CHECK(d.spells().full());
            for (const uint32_t ms : {90u, 198u, 285u, 365u, 407u, 565u, 601u, 621u, 663u, 672u, 703u,
                                      782u, 920u, 1130u, 1710u}) {
                d.seek(ms);
                v = frame(app, viewport);
                CHECK(v.materials.size() == Spells::limit && v.batches.size() < batch_limit);
                CHECK(v.find("spell.rewind")->enabled);
            }
        }
    }
}

void spell_timeline() {
    using reader::Spell;
    reader::Spells history;
    const Point p{211, 413};
    const auto base = rgb(0xabcde0);
    const Point test{198, 416};
    history.cast(Spell::fire, p, 34, false);
    history.advance(520);
    const auto posed = history.pose(test, 31, base);
    CHECK(posed.delta != Point{} && posed.angle != 0 && posed.ink != base);
    history.cast(Spell::frost, p, 36, false);
    history.advance(550);
    CHECK(history.pose(test, 31, base).delta != posed.delta);
    history.rewind(false);
    history.advance(550);
    const auto earlier = history.pose(test, 31, base);
    CHECK(earlier.delta == posed.delta && earlier.angle == posed.angle && earlier.ink == posed.ink);
    history.advance(UINT32_MAX);
    CHECK(!history.count() && history.pose(test, 31, base).ink == base);
    history.cast(Spell::bolt, p, 51, true);
    const auto reduced = history.pose(test, 31, base);
    CHECK(!history.animating() && reduced.ink != base);
    history.cast(Spell::abyss, {460, 500}, 73, false);
    CHECK(history.pose(test, 31, base).delta == reduced.delta);
    history.rewind(true);
    CHECK(!history.count() && !history.animating());

    // Reduced motion skips autoplay. A timestamp still inspects the same
    // frozen frame that a reader who paused the moving example would see.
    history.cast(Spell::fire, p, 34, true);
    history.seek(520);
    history.advance(500);
    const auto frozen = history.pose(test, 31, base);
    CHECK(!history.animating() && history.time() == 520);
    CHECK(frozen.delta == posed.delta && frozen.angle == posed.angle && frozen.ink == posed.ink);
    history.rewind(true);
    CHECK(!history.count() && !history.animating());

    // A second impact on charred ink must start at its current pose.
    // Scrub across the handoff in both directions, one millisecond at a time.
    history.cast(Spell::fire, p, 34, false);
    history.advance(1380);
    const auto charred = history.pose(test, 31, base);
    CHECK(charred.material == 1 && charred.strength > .99f && std::abs(charred.delta.y) < 12);
    history.cast(Spell::frost, p, 34, false);
    auto last = charred;
    for (int pass = 0; pass < 2; ++pass) {
        for (int ms = 0; ms < 500; ++ms) {
            history.advance(1);
            const auto now = history.pose(test, 31, base);
            CHECK(std::abs(now.delta.x - last.delta.x) < 2);
            CHECK(std::abs(now.delta.y - last.delta.y) < 2);
            CHECK(std::abs(now.angle - last.angle) < .05f);
            last = now;
        }
        if (pass == 0) {
            CHECK(last.delta != charred.delta);
            history.rewind(false);
        }
    }
    CHECK(last.delta == charred.delta && last.angle == charred.angle);
}

// Compare the draw lists of the actual caster, clock and effect, including
// colors and texture coordinates. A replacement animation with the same
// endpoint would still fail at all of the intervening frames.
void reversible_frames(Ui& forward_ui, Ui& reverse_ui) {
    using reader::Spell;
    using reader::Spells;
    label("spells", "draw lists in both directions");
    const auto port = reader::viewport(1280, 800, 1);
    const auto render = [&](Ui& ui, const Spells& spells) {
        const Rect sky{0, 0, 760, 265};
        const auto error = compose(ui, port, 3, reader::atlas::white, [&] {
            reader::Playground::cover(ui, sky, 1, spells);
            reader::Lesson::dial(ui, {0, 350, 760, 218}, spells);
            spells.effects(ui, {}, port.screen, 1, reader::Playground::wand(sky, 1), {}, {}, {});
        });
        CHECK(error == Error::ok);
        return ui.view();
    };
    forward_ui.cancel();
    for (const auto kind : {Spell::fire, Spell::frost, Spell::bolt, Spell::abyss}) {
        // Cover the unoccluded full recipe, with the target well inside
        // the clip. A compact sampler could pass reversibility on its own.
        const auto effect = reader::runes[size_t(kind)].effect;
        const auto cue = reader::lib::cast(effect, starfall::moves[size_t(effect)].peak, 42);
        std::array<fx::Mark, reader::lib::full_marks> marks;
        const auto recipe = reader::lib::elemental::sample(marks, cue);
        CHECK(recipe.marks.size() > reader::lib::compact_marks && !recipe.omitted);
        Spells burst;
        burst.cast(kind, {620, 420}, 41, false);
        burst.advance(cue.age_ms);
        CHECK(compose(forward_ui, port, 3, reader::atlas::white, [&] {
                  burst.effects(forward_ui, {}, port.screen, 1, {}, {}, {}, {});
              }) == Error::ok);
        CHECK(forward_ui.view().quads.size() >= recipe.marks.size());
        Spells run;
        run.cast(kind, {151, 132}, 41, false, Spells::Source::wand);
        for (uint32_t t : {47u, 132u, 231u, reader::timing(kind).impact_ms, 508u, 702u, 1100u}) {
            auto forward = run;
            forward.advance(t);
            auto reverse = run;
            reverse.advance(reverse.end());
            reverse.rewind(false);
            reverse.advance(reverse.end() - t);
            CHECK(reverse.rewinding() && forward.time() == reverse.time());
            const auto a = render(forward_ui, forward);
            const auto b = render(reverse_ui, reverse);
            CHECK(!a.quads.empty() && a.quads.size() == b.quads.size() &&
                  a.batches.size() == b.batches.size());
            CHECK(a.materials.size() == 1 && b.materials.size() == 1 &&
                  a.materials[0].params == b.materials[0].params);
            for (size_t i = 0; i < a.quads.size(); ++i) {
                const auto& x = a.quads[i];
                const auto& y = b.quads[i];
                CHECK(x.xy == y.xy && x.uv == y.uv && x.top == y.top && x.bottom == y.bottom);
            }
            for (size_t i = 0; i < a.batches.size(); ++i) {
                const auto& x = a.batches[i];
                const auto& y = b.batches[i];
                CHECK(x.clip == y.clip && x.first == y.first && x.count == y.count &&
                      x.page == y.page && x.material == y.material);
            }
        }
    }
    // A trip and its return share a map, including all the beacon marks.
    // Only the controls outside the map describe the direction of travel.
    reader::Playground trip;
    trip.open(reader::Demo::waystone, false);
    CHECK(trip.intent("demo.reef", false) && trip.intent("demo.travel", false));
    const auto island = [&](Ui& ui, const reader::Playground& model) {
        const Rect box{0, 0, 760, 276};
        CHECK(compose(ui, port, 3, reader::atlas::white, [&] { model.paint(ui, box, 1, false); }) ==
              Error::ok);
        const auto view = ui.view();
        size_t first = view.quads.size(), end = 0;
        for (const auto& batch : view.batches) {
            if (batch.clip.w < box.w && batch.clip.h == box.h) {
                first = std::min(first, size_t(batch.first));
                end = batch.first + batch.count;
            }
        }
        CHECK(first < end);
        return view.quads.subspan(first, end - first);
    };
    const auto empty = island(forward_ui, trip).size();
    for (uint32_t t : {1u, 175u, 375u, 501u, 740u}) {
        auto forward = trip, reverse = trip;
        forward.advance(t);
        reverse.advance(750);
        reverse.rewind_trip(false);
        reverse.advance(750 - t);
        const auto a = island(forward_ui, forward);
        const auto b = island(reverse_ui, reverse);
        CHECK(a.size() == b.size());
        if (t == 375) {
            CHECK(a.size() > empty);
        }
        for (size_t i = 0; i < a.size(); ++i) {
            CHECK(a[i].xy == b[i].xy && a[i].uv == b[i].uv && a[i].top == b[i].top &&
                  a[i].bottom == b[i].bottom);
        }
    }
    // Long takes accelerate through the middle with bounded total time.
    Spells run;
    for (size_t i = 0; i < Spells::limit; ++i) {
        run.cast(Spell::abyss, {100, 125}, uint32_t(i), false);
        run.advance(2000);
    }
    CHECK(run.full() && run.time() > 13000);
    run.rewind(false);
    for (int i = 0; i < 4600; ++i) {
        const auto t = run.time();
        run.advance(1);
        CHECK(run.time() < t && t - run.time() <= 5);
    }
    CHECK(!run.count() && !run.animating());
}

void spell_limits(App& app, const std::vector<std::byte>& article) {
    auto& d = app.app.docs;
    auto& ui = app.app.ui;
    const auto desk = reader::viewport(1280, 800, 1);
    const auto phone = reader::viewport(390, 844, 1);
    label("spells", "reflow, cancellation and capacity");
    CHECK(load(app, article) == Fault::none);
    auto v = frame(app, desk);
    press(app, middle(v, "docs.spells"));
    v = frame(app, desk);
    press(app, middle(v, "spell.fire"));
    d.advance(280);
    v = frame(app, desk);
    const auto first = d.spells().strikes().front();
    frame(app, phone);
    CHECK(d.offset() == 0);
    const auto moved = d.spells().strikes().front();
    CHECK(first.byte == moved.byte && first.at != moved.at);
    frame(app, desk);
    CHECK(d.spells().strikes().front().at == first.at);
    const auto pos = d.geometry().content.center();
    (void)app.input({EventKind::down, pos, 11});
    (void)app.input({EventKind::cancel});
    (void)app.input({EventKind::up, pos, 11});
    CHECK(d.spells().count() == 1);
    press(app, pos);
    CHECK(d.spells().count() == 2);
    for (size_t i = 2; i < reader::Spells::limit; ++i) {
        v = frame(app, desk);
        press(app, middle(v, "docs.spells"));
        v = frame(app, desk);
        press(app, middle(v, i % 2 ? "spell.void" : "spell.frost"));
    }
    d.advance(210);
    v = frame(app, desk);
    press(app, middle(v, "docs.spells"));
    v = frame(app, desk);
    CHECK(d.spells().full() && !v.find("spell.fire")->enabled && !ui.focus("spell.fire"));
    CHECK(!v.find("spell.aim") && v.find("spell.rewind")->enabled);
    press(app, middle(v, "spell.rewind"));
    d.advance(91);
    frame(app, desk);
    CHECK(d.spells().rewinding());
    d.reduce_motion(true);
    frame(app, desk);
    CHECK(!d.spells().count() && !d.animating());
    d.reduce_motion(false);
}

void aiming(App& app, const std::vector<std::byte>& overview) {
    auto& d = app.app.docs;
    auto& ui = app.app.ui;
    label("spells", "keyboard targeting and escape");
    CHECK(load(app, overview) == Fault::none);
    const auto desk = reader::viewport(1280, 800, 1);
    auto v = frame(app, desk);
    CHECK(ui.focus("spell.bolt"));
    CHECK(app.input({EventKind::above}));
    CHECK(app.input({EventKind::right}));
    CHECK(app.input({EventKind::below}));
    v = frame(app, desk);
    CHECK(ui.focused().view() == "spell.bolt");
    CHECK(d.key(Key::escape) && !d.spells().count());
    CHECK(app.input({EventKind::above}));
    (void)app.input({EventKind::move, {600, 438}, 1});
    CHECK(!d.key(Key::escape));
    CHECK(ui.focus("spell.bolt") && app.input({EventKind::above}));
    (void)app.input({EventKind::cancel});
    CHECK(!d.key(Key::escape));
    CHECK(ui.focus("spell.bolt"));
    CHECK(app.input({EventKind::above}));
    for (int i = 0; i < 4; ++i) {
        CHECK(app.input({EventKind::below}));
    }
    CHECK(app.input({EventKind::accept}));
    const auto& hits = d.spells().strikes();
    CHECK(hits.size() == 1 && hits[0].at.y > 360);
    v = frame(app, desk);
    CHECK(!d.key(Key::escape));
    CHECK(!ui.focus("spell.aim")); // The demo controls cover the center.
    v = frame(app, reader::viewport(1280, 1200, 1));
    CHECK(ui.focus("spell.aim"));
    CHECK(app.input({EventKind::accept}) && d.spells().count() == 2);
    (void)app.input({EventKind::cancel});
    // Neither a horizontal swipe nor dragging a scrollable area can cast.
    Point start{520, 625};
    press(app, start);
    CHECK(d.spells().count() == 3);
    (void)app.input({EventKind::down, start, 1});
    (void)app.input({EventKind::up, {start.x + 50, start.y}, 1});
    CHECK(d.spells().count() == 3);
    // The hero fills the viewport on some landscape phones. Even with no
    // text visible, the player should get a burst and a way to rewind it.
    d.scroll_to(116);
    v = frame(app, reader::viewport(812, 320, 1));
    if (!v.find("spell.fire")) {
        press(app, middle(v, "docs.spells"));
        v = frame(app, reader::viewport(812, 320, 1));
    }
    press(app, middle(v, "spell.fire"));
    CHECK(d.spells().count() == 4);
    CHECK(d.offset() == 116);
}

// Keyboard, wheel, drag, click, Tab order, the phone menu and relayout, all
// through Client::input like the browser host.
void input(App& app, const std::vector<std::byte>& bytes) {
    auto& d = app.app.docs;
    auto& ui = app.app.ui;
    label("input", "open");
    CHECK(load(app, bytes) == Fault::none);
    const Viewport v = reader::viewport(1440, 900, 1);
    View view = frame(app, v);
    const Rect content = d.geometry().content;
    CHECK(!d.geometry().phone && d.max_offset() > content.h * 2);
    CHECK(any(view, "docs.link.") && any(view, "docs.nav.") && view.find("site.home") &&
          view.find("site.lab") && view.find("site.github") && !view.find("docs.menu"));

    label("input", "keys");
    CHECK(d.key(Key::page_down));
    CHECK(std::abs(d.offset() - (double(content.h) - 64)) < .01);
    CHECK(d.key(Key::end) && d.offset() == d.max_offset());
    CHECK(!d.key(Key::end));
    CHECK(d.key(Key::page_up) && d.key(Key::home) && d.offset() == 0);
    CHECK(!d.key(Key::home) && !d.key(Key::escape));

    label("input", "wheel");
    const Point centre = content.center();
    CHECK(app.input({EventKind::wheel, centre, 1, 0, 3}));
    CHECK(std::abs(d.offset() - 300) < .01);
    CHECK(app.input({EventKind::wheel, centre, 1, 0, -3}) && d.offset() == 0);
    CHECK(!app.input({EventKind::wheel, centre, 1, 0, -3}));
    const Rect side = d.geometry().side;
    const double content_before = d.offset();
    (void)app.input({EventKind::wheel, side.center(), 1, 0, 3});
    CHECK(d.offset() == content_before);
    view = frame(app, v);

    label("input", "click");
    d.focus(Target::link, 0);
    view = frame(app, v);
    const Point link = middle(view, "docs.link.0");
    const double base = d.offset();
    CHECK(base + 50 <= d.max_offset());
    const auto actions = app.app.actions;
    press(app, link);
    CHECK(app.app.actions == actions + 1 && app.app.last.view() == "docs.link.0");
    CHECK(d.take_link().view() == "docs.link.0" && !d.take_link());
    view = frame(app, v);

    label("input", "drag");
    (void)app.input({EventKind::down, link, 1});
    view = frame(app, v);
    CHECK(app.input({EventKind::move, {link.x, link.y - 30}, 1}));
    CHECK(std::abs(d.offset() - base - 30) < .01);
    CHECK(app.input({EventKind::up, {link.x, link.y - 50}, 1}));
    CHECK(std::abs(d.offset() - base - 50) < .01);
    CHECK(app.app.actions == actions + 1 && !d.take_link());
    d.scroll_to(base);
    view = frame(app, v);

    label("input", "cancel");
    (void)app.input({EventKind::down, link, 1});
    (void)app.input({EventKind::cancel, link, 1});
    (void)app.input({EventKind::up, link, 1});
    CHECK(app.app.actions == actions + 1 && !d.take_link());

    label("input", "relayout");
    const auto layouts = d.layouts();
    for (int i = 0; i < 4; ++i) {
        frame(app, v);
    }
    d.scroll_to(400);
    frame(app, v);
    CHECK(d.key(Key::page_down));
    frame(app, reader::viewport(1440, 700, 1));
    CHECK(d.layouts() == layouts);
    frame(app, reader::viewport(1100, 900, 1));
    CHECK(d.layouts() == layouts + 1);

    label("input", "place kept across widths");
    // The first section heading (h2) more than two screens down.
    uint16_t section = 0;
    for (uint16_t i = 0, k = 0; i < d.page().block_count(); ++i) {
        const auto b = d.page().block(i);
        if (b.kind != Kind::heading) {
            continue;
        }
        if (b.a == 2 && d.heading_y(k) > content.h * 2) {
            section = k;
            break;
        }
        ++k;
    }
    CHECK(section > 0);
    d.anchor(section);
    frame(app, v);
    for (const Size s : {Size{390, 844, 3}, Size{1920, 1080, 1}, Size{1440, 900, 1}}) {
        frame(app, reader::viewport(s.w, s.h, s.density));
        const double from_top = double(d.heading_y(section)) - d.offset();
        CHECK(from_top > -1 && from_top < 64);
    }

    label("input", "keyboard focus walks the page in order");
    d.scroll_to(0);
    view = frame(app, v);
    d.focus(Target::link, 0);
    view = frame(app, v);
    uint32_t steps = 0, previous = 0;
    for (;; ++steps) {
        CHECK(steps < reader::hit_limit);
        const Name focused = ui.focused();
        const auto name = focused.view();
        if (!name.starts_with("docs.link.") && !name.starts_with("docs.copy.")) {
            break;
        }
        // Hits are stored in reading order. Find this one and check it advanced.
        const auto& layout = d.layout();
        uint32_t index = UINT32_MAX;
        for (uint32_t h = 0; h < layout.hit_count; ++h) {
            const auto& hit = layout.hits[h];
            const Id id(hit.kind == reader::HitKind::copy ? "docs.copy." : "docs.link.", hit.id);
            if (hit.piece == 0 && id.view() == name) {
                index = h;
            }
        }
        CHECK(index != UINT32_MAX && (steps == 0 || index > previous));
        previous = index;
        CHECK(inside(view.find(name)->bounds, content));
        // The last stop hands focus to Rift's own order, which reports no intent.
        (void)app.input({EventKind::next});
        view = frame(app, v);
    }
    uint32_t stops = 0;
    for (uint32_t h = d.layout().link_hit[0]; h < d.layout().hit_count; ++h) {
        stops += d.layout().hits[h].kind == reader::HitKind::copy || d.layout().hits[h].piece == 0;
    }
    CHECK(steps == stops);
    CHECK(ui.focused().view().starts_with("docs.nav.") || ui.focused().view().starts_with("site."));

    label("input", "accept activates the focused link");
    d.focus(Target::link, 0);
    frame(app, v);
    CHECK(app.input({EventKind::accept}) && d.take_link().view() == "docs.link.0");

    label("input", "arrows scroll the page, not the focus");
    d.focus(Target::link, 0);
    frame(app, v);
    const double at = d.offset();
    CHECK(app.input({EventKind::below}) && std::abs(d.offset() - at - reader::line_step) < .01);
    CHECK(app.input({EventKind::above}) && std::abs(d.offset() - at) < .01);
    CHECK(app.app.ui.focused().view() == "docs.link.0");

    label("input", "table of contents");
    d.anchor(-1);
    d.focus(Target::toc, section);
    view = frame(app, v);
    const Id toc("docs.toc.", section);
    CHECK(app.app.ui.focused().view() == toc.view() && d.offset() == 0);
    press(app, middle(view, toc.view()));
    CHECK(d.take_link().view() == toc.view());
    frame(app, v);
    CHECK(std::abs(d.offset() - std::clamp(double(d.heading_y(section)) - 16, 0., d.max_offset())) < .01);

    label("input", "phone menu");
    const Viewport phone = reader::viewport(390, 844, 3);
    d.anchor(-1);
    view = frame(app, phone);
    CHECK(d.geometry().phone && view.find("docs.menu") && !any(view, "docs.nav.") &&
          !view.find("site.lab"));
    press(app, middle(view, "docs.menu"));
    CHECK(d.menu() && !d.take_link());
    view = frame(app, phone);
    CHECK(any(view, "docs.nav.") && !any(view, "docs.link.") && !any(view, "docs.copy."));
    CHECK(d.key(Key::escape) && !d.menu());
    view = frame(app, phone);
    CHECK(any(view, "docs.link.") && !any(view, "docs.nav."));
    const uint16_t current = d.page().current();
    d.focus(Target::nav, current);
    view = frame(app, phone);
    const Id nav("docs.nav.", current);
    CHECK(d.menu() && ui.focused().view() == nav.view());
    CHECK(view.find(nav.view())->selected);
    d.focus(Target::link, 0);
    frame(app, phone);
    CHECK(!d.menu() && ui.focused().view() == "docs.link.0");
    // A desktop width never shows the phone menu.
    press(app, middle(app.app.ui.view(), "docs.menu"));
    CHECK(d.menu());
    frame(app, v);
    CHECK(!d.menu());
}

std::vector<std::byte> read(const std::filesystem::path& path) {
    std::vector<std::byte> out;
    if (FILE* f = std::fopen(path.string().c_str(), "rb")) {
        std::byte chunk[4096];
        for (size_t n; (n = std::fread(chunk, 1, sizeof chunk, f)) > 0;) {
            out.insert(out.end(), chunk, chunk + n);
        }
        std::fclose(f);
    }
    return out;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: rift_reader_tests <docs-pages directory>\n");
        return 2;
    }
    std::vector<std::pair<std::string, std::vector<std::byte>>> all;
    for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(argv[1]) / "docs")) {
        if (entry.path().extension() == ".bin") {
            all.emplace_back(entry.path().stem().string(), read(entry.path()));
        }
    }
    std::sort(all.begin(), all.end());
    CHECK(all.size() >= 10);
    const auto find = [&](std::string_view key) -> const std::vector<std::byte>& {
        for (const auto& [k, b] : all) {
            if (k == key) {
                return b;
            }
        }
        std::fprintf(stderr, "missing page %.*s\n", int(key.size()), key.data());
        std::abort();
    };
    // Load each page before counting, so a page that breaks the contract fails
    // with its own name.
    auto app = std::make_unique<App>();
    for (const auto& [key, bytes] : all) {
        label(key.c_str(), "first open");
        const Fault f = load(*app, bytes);
        if (f != Fault::none) {
            std::fprintf(stderr, "%s: %s\n", key.c_str(), reader::describe(f));
        }
        CHECK(f == Fault::none);
    }
    const auto& smallest = *std::min_element(all.begin(), all.end(), [](const auto& a, const auto& b) {
        return a.second.size() < b.second.size();
    });
    std::vector<std::byte> scratch = smallest.second;

    // contract() builds its malformed pages on the heap. Nothing after it may allocate.
    contract(*app);
    auto reverse_ui = std::make_unique<Ui>();
    const auto start = allocations;
    fuzz(*app, smallest.second, scratch, smallest.first.c_str());
    pages(*app, all);
    playground(*app, find("index"), find("tutorial"), find("accessibility"), find("fx-library"));
    catalogue(*app, find("fx-library"), find("combat-fx"));
    spells(*app, find("project"));
    elemental_text(*app, find("tutorial"));
    spell_timeline();
    reversible_frames(app->app.ui, *reverse_ui);
    spell_limits(*app, find("project"));
    aiming(*app, find("index"));
    input(*app, find("project"));
    CHECK(allocations == start);

    const auto& u = peak.usage;
    std::printf("reader: %zu pages; peak %zu quads of %zu, %zu controls of %zu\n", all.size(), peak.quads,
                quad_limit, peak.controls, control_limit);
    std::printf("layout peak: %u runs of %zu, %u hits of %zu, %u boxes of %zu, %u bands of %zu\n", u.runs,
                reader::run_limit, u.hits, reader::hit_limit, u.boxes, reader::box_limit, u.bands,
                reader::band_limit);
    std::printf("reader tests passed\n");
    return 0;
}
