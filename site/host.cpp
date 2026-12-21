#include "home.hpp"
#include "reader/view.hpp"
#include <emscripten/emscripten.h>
#include <rift/agent.hpp>
#include <rift/input.hpp>

#include <algorithm>
#include <cmath>

namespace {
using namespace rift;
using namespace project;

// Share the lab's two frame banks, texture and scene. There is no second UI behind the cover.
// A documentation page uses the same Ui with the reader instead of the lab.
struct Site {
    App lab;
    Ui& ui = lab.ui;
    bool cover = true;
    site::Flight flight;
    Model settings{};
    Name link{};
    reader::Reader docs;
    bool reading = false;

    void enter_lab() {
        if (cover) {
            cover = false;
            lab.model.loads = settings.loads;
            lab.model.styles = settings.styles;
            lab.history.clear();
        }
    }

    void route(int page) {
        if (page < 0 || page > int(std::size(experiments))) {
            return;
        }
        ui.cancel();
        if (page == 0) {
            if (!cover) {
                settings = lab.model;
            }
            cover = true;
            const bool paused = lab.model.paused;
            lab.model = Model{};
            lab.model.paused = paused;
            flight = {};
        } else {
            enter_lab();
            Name scene{};
            std::snprintf(scene.data.data(), scene.data.size(), "%s", experiments[page - 1].id);
            lab.intent(scene);
        }
        lab.history.clear();
    }
    void intent(Name name) {
        if (reading) {
            (void)docs.intent(name);
            return;
        }
        const auto key = name.view();
        if (key == "site.home") {
            route(0);
        } else if (key == "site.enter") {
            route(1);
        } else if (key == "site.boost") {
            if (!lab.model.paused && !flight.remaining) {
                flight.remaining = site::Flight::duration;
            }
        } else if (key == "site.github" || key == "site.guide" || key == "site.start") {
            link = name;
        } else {
            if (cover && key.starts_with("scene.")) {
                enter_lab();
            }
            lab.intent(name);
        }
    }
    bool intercept(Event e) {
        if (reading) {
            return docs.intercept(ui, e);
        }
        if (!cover) {
            return lab.intercept(e);
        }
        if (e.kind == EventKind::move && !e.touch_device && !lab.model.paused) {
            const Rect bounds = ui.view().bounds;
            flight.target = {std::clamp(e.position.x / bounds.w, 0.f, 1.f) - .5f,
                             std::clamp(e.position.y / bounds.h, 0.f, 1.f) - .5f};
        }
        return false;
    }
    void advance(uint32_t ms) { lab.advance(cover ? flight.advance(ms) : ms); }
};
Client<Site> client;
auto& app = client.app;
Stick stick;
Viewport view{};
bool interrupted = true;
bool dirty = true;

// One indexed stream avoids per-sprite emulation of instancing in software WebGL.
// Check every byte offset read by draw.mjs against the Wasm32 layout.
struct Vertex {
    Point position, uv;
    Color tint{0, 0, 0, 0};
};
std::array<Vertex, 4 * quad_limit> vertices;
static_assert(vertices.size() <= 65536);
static_assert(sizeof(Vertex) == 20 && offsetof(Vertex, uv) == 8 && offsetof(Vertex, tint) == 16);
static_assert(sizeof(Batch) == 28 && offsetof(Batch, clip) == 0 && offsetof(Batch, first) == 16 &&
              offsetof(Batch, count) == 20);
struct Frame {
    const Vertex* data;
    size_t quad_count;
    const Batch* batches;
    size_t batch_count;
    float scale;
};
static_assert(sizeof(Frame) == 20);
Frame frame{};

bool activate(std::string_view id) {
    if (app.ui.pointer_active() || !app.ui.focus(id)) {
        return false;
    }
    return client.input({EventKind::accept});
}
} // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE void cancel_input() {
    stick.reset();
    app.ui.cancel();
    app.flight.target = {};
    interrupted = dirty = true;
}

EMSCRIPTEN_KEEPALIVE void route(int page, bool pause) {
    cancel_input();
    app.route(page);
    if (pause) {
        app.lab.model.paused = true;
    }
}

EMSCRIPTEN_KEEPALIVE int current_page() {
    return app.reading ? -1 : app.cover ? 0 : int(app.lab.model.mode) + 1;
}

EMSCRIPTEN_KEEPALIVE const char* take_link() {
    static Name selected;
    selected = app.reading ? app.docs.take_link() : app.link;
    app.link = {};
    return selected ? selected.data.data() : nullptr;
}

// Documentation pages. The host writes a page into docs_buffer(), which may
// move after every successful open, and docs_open() validates it. A rejected
// page returns its fault and leaves the shown page in place.
EMSCRIPTEN_KEEPALIVE std::byte* docs_buffer() {
    return app.docs.buffer().data();
}
EMSCRIPTEN_KEEPALIVE size_t docs_capacity() {
    return app.docs.buffer().size();
}
EMSCRIPTEN_KEEPALIVE int docs_open(size_t size, int heading) {
    const auto fault = app.docs.open(size, heading);
    if (fault == reader::Fault::none) {
        cancel_input();
        app.reading = true;
    }
    return int(fault);
}
// Mirror focus from an element in the accessible page: link, nav, toc, copy,
// home, lab, github or menu, in reader::Target order.
EMSCRIPTEN_KEEPALIVE void docs_focus(unsigned target, uint32_t index) {
    if (app.reading && target <= unsigned(reader::Target::menu) && !app.ui.pointer_active()) {
        app.docs.focus(reader::Target(target), index);
        dirty = true;
    }
}
EMSCRIPTEN_KEEPALIVE void docs_anchor(int heading) {
    app.docs.anchor(heading);
    dirty = true;
}
EMSCRIPTEN_KEEPALIVE void docs_copied(int code) {
    app.docs.copied(code);
    dirty = true;
}
EMSCRIPTEN_KEEPALIVE double docs_offset() {
    return app.docs.offset();
}
EMSCRIPTEN_KEEPALIVE void docs_scroll(double offset) {
    app.docs.scroll_to(offset);
    dirty = true;
}

EMSCRIPTEN_KEEPALIVE void pointer_input(unsigned kind, float x, float y, uint32_t pointer, bool touch,
                                        float wheel) {
    constexpr EventKind kinds[]{EventKind::move, EventKind::down, EventKind::up, EventKind::wheel};
    if (kind >= std::size(kinds) || !valid(Point{x, y})) {
        cancel_input();
        return;
    }
    stick.reset();
    const auto before = app.ui.hovered();
    const bool nav = app.ui.navigation();
    const bool acted = client.input({kinds[kind], view.logical({x, y}), pointer, touch, wheel});
    dirty |= acted || kind != 0 || nav || app.ui.hovered() != before;
}

EMSCRIPTEN_KEEPALIVE void key_input(int key) {
    stick.reset();
    dirty = true;
    constexpr EventKind keys[]{EventKind::left, EventKind::right,    EventKind::above, EventKind::below,
                               EventKind::next, EventKind::previous, EventKind::accept};
    if (key >= 0 && key < int(std::size(keys))) {
        (void)client.input({keys[key]});
    } else if (app.reading) {
        // 7 Escape closes the phone menu, then 8-11 are Page Up, Page Down, Home and End.
        constexpr reader::Key paging[]{reader::Key::escape, reader::Key::page_up, reader::Key::page_down,
                                      reader::Key::home, reader::Key::end};
        if (key == 7 && app.ui.pointer_active()) {
            cancel_input();
        } else if (key >= 7 && key < 7 + int(std::size(paging))) {
            (void)app.docs.key(paging[key - 7]);
        }
    } else if (key == 7) {
        if (app.ui.pointer_active()) {
            cancel_input();
        } else {
            (void)activate("site.home");
        }
    } else if (key >= '0' && key <= '9') {
        Shortcut k{};
        if (digit_shortcut(uint32_t(key), k)) {
            if (!app.cover) {
                (void)app.lab.shortcut(k);
            } else if (k == Shortcut::slot4) {
                (void)activate("motion.pause");
            } else {
                for (const auto& ex : experiments) {
                    if (ex.key == k) {
                        (void)activate(ex.id);
                    }
                }
            }
        }
    }
}

EMSCRIPTEN_KEEPALIVE void axes(int16_t x, int16_t y, double ms) {
    Event e{};
    if (stick.sample(x, y, uint64_t(ms), e)) {
        (void)client.input(e);
        dirty = true;
    }
}

EMSCRIPTEN_KEEPALIVE void semantic(unsigned index, bool press) {
    const auto controls = app.ui.view().controls;
    if (index < controls.size() && !app.ui.pointer_active()) {
        const auto id = controls[index].name.view();
        if (press) {
            (void)activate(id);
        } else {
            (void)app.ui.focus(id);
        }
        dirty = true;
    }
}

EMSCRIPTEN_KEEPALIVE bool pending_frame() {
    return dirty;
}
EMSCRIPTEN_KEEPALIVE bool redraw() {
    return dirty || (!app.reading && app.lab.animating());
}
EMSCRIPTEN_KEEPALIVE bool hovering() {
    return bool(app.ui.hovered());
}
EMSCRIPTEN_KEEPALIVE bool boosting() {
    return !app.reading && app.cover && app.flight.remaining > 0;
}
EMSCRIPTEN_KEEPALIVE bool running() {
    return !app.reading && app.lab.animating();
}
EMSCRIPTEN_KEEPALIVE size_t capacity() {
    return quad_limit;
}

EMSCRIPTEN_KEEPALIVE const Frame* build_frame(int w, int h, float density, uint32_t elapsed) {
    const auto port = app.reading ? reader::viewport(w, h, density) : project::viewport(w, h, {}, density);
    if (port.scale == 0) {
        cancel_input();
        return nullptr;
    }
    if (port.screen != view.screen || port.scale != view.scale) {
        cancel_input();
    }
    if (!app.reading && app.lab.animating()) {
        client.advance(interrupted ? 0 : std::min(elapsed, 100u));
    }
    const double start = emscripten_get_now();
    const auto error = app.reading ? app.docs.render(app.ui, port)
                       : app.cover ? site::home(app.lab, port, app.flight)
                                   : app.lab.render(port);
    const double duration = emscripten_get_now() - start;
    if (error != Error::ok) {
        cancel_input();
        return nullptr;
    }
    const auto v = app.ui.view();
    // One texture per document: the lab atlas on the home page, the reader's on docs pages.
    const uint16_t page = app.reading ? 2 : 1;
    size_t next = 0;
    for (const auto& batch : v.batches) {
        if (batch.first != next || !batch.count || batch.count > v.quads.size() - next ||
            batch.page != page || (app.reading && batch.material) || !valid(batch.clip) || batch.clip.empty()) {
            cancel_input();
            return nullptr;
        }
        next += batch.count;
    }
    if (next != v.quads.size() || !next) {
        cancel_input();
        return nullptr;
    }
    if (!app.reading) {
        app.lab.record_build(uint64_t(duration * 1e6));
    }
    view = port;
    auto* dst = vertices.data();
    for (const auto& q : v.quads) {
        const auto r = q.uv;
        *dst++ = {q.xy[0], {r.x, r.y}, q.top};
        *dst++ = {q.xy[1], {r.right(), r.y}, q.top};
        *dst++ = {q.xy[2], {r.right(), r.bottom()}, q.bottom};
        *dst++ = {q.xy[3], {r.x, r.bottom()}, q.bottom};
    }
    frame = {vertices.data(), next, v.batches.data(), v.batches.size(), port.scale};
    return &frame;
}

EMSCRIPTEN_KEEPALIVE void submitted() {
    if (!app.reading) {
        app.lab.record_present(uint64_t(emscripten_get_now() * 1e6), interrupted);
    }
    interrupted = dirty = false;
}

EMSCRIPTEN_KEEPALIVE const char* inspect() {
    if (app.reading) {
        static std::array<char, agent::snapshot_bytes + 256> bytes{};
        const auto& d = app.docs;
        const int prefix = std::snprintf(
            bytes.data(), 254,
            "{\"schema\":1,\"page\":\"docs\",\"current\":%u,\"offset\":%.2f,\"max\":%.2f,"
            "\"layouts\":%u,\"menu\":%s,\"phone\":%s,\"ui\":",
            unsigned(d.page().current()), d.offset(), d.max_offset(), d.layouts(),
            d.menu() ? "true" : "false", d.geometry().phone ? "true" : "false");
        if (prefix < 0 || prefix >= 254) {
            return nullptr;
        }
        const auto result =
            agent::inspect(app.ui, view.scale, std::span<char>(bytes).subspan(size_t(prefix), agent::snapshot_bytes));
        if (result.empty()) {
            return nullptr;
        }
        const auto end = size_t(prefix) + result.size();
        bytes[end] = '}';
        bytes[end + 1] = 0;
        return bytes.data();
    }
    static Snapshot snapshot;
    return snapshot.read(app.lab, view.scale);
}
}
