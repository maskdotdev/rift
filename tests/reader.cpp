// The documentation reader on rift.unyth.com, driven the way the browser host
// drives it but headless: pages from site/docs.py, the same Client routing and
// fixed viewports. Malformed pages must leave the shown page in place, every
// link must be reachable, and frames must stay inside Rift's limits without
// allocating.
#include "allocations.hpp"
#include "reader/view.hpp"
#include <rift/client.hpp>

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
    std::memcpy(buffer.data(), bytes.data(), bytes.size());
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
            u8(0);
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
    const auto start = allocations;
    fuzz(*app, smallest.second, scratch, smallest.first.c_str());
    pages(*app, all);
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
