#include "allocations.hpp"
#include <rift/collection.hpp>
#include <rift/shortcuts.hpp>

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>

namespace {
using namespace rift;
#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "navigation failure at %d: %s\n", __LINE__, #__VA_ARGS__);            \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

struct Screen {
    Ui ui;
    Name last{};
    unsigned actions = 0;
    void intent(Name target) {
        last = target;
        ++actions;
    }
};
constexpr Shortcuts layer{
    .back = "gone", .menu = "open", .digits = {"go", "unready", "behind", "outside", "absent"}};
constexpr Rect viewport{0, 0, 200, 140};
constexpr Point first_cell{22, 22};

void paint(Screen& s, bool menu = false) {
    CHECK(s.ui.begin(viewport) == Error::ok);
    if (menu) {
        s.ui.control("close", "Return", {0, 0, 44, 44});
    } else {
        s.ui.control("go", "Next", {0, 0, 44, 44});
        s.ui.control("open", "Open", {44, 0, 44, 44});
        s.ui.control("unready", "Unavailable", {88, 0, 44, 44}, Role::button, false);
        s.ui.control("behind", "Behind", {0, 48, 44, 44});
        s.ui.control("cover", "Covers centre", {18, 65, 10, 10}, Role::button, false);
        s.ui.control("outside", "Clipped", {0, 155, 44, 44});
    }
    CHECK(s.ui.finish() == Error::ok);
}

void shortcuts() {
    auto screen = std::make_unique<Screen>();
    auto& s = *screen;
    auto& ui = s.ui;
    const auto start = allocations;
    CHECK(!route_shortcut(s, Shortcut::menu, layer));
    paint(s);
    CHECK(!ui.dispatch({EventKind::down, first_cell, 15, 3}));
    const auto current = ui.focused();
    CHECK(current.view() == "go");
    for (auto key : {Shortcut::slot2, Shortcut::slot3, Shortcut::slot4, Shortcut::slot5, Shortcut::back,
                     Shortcut(255)}) {
        CHECK(!route_shortcut(s, key, layer, ContactPolicy::cancel));
        CHECK(ui.captured() == current && ui.pointer_active() && !ui.navigation());
        CHECK(ui.focused() == current && !s.actions);
    }
    CHECK(!route_shortcut(s, Shortcut::menu, layer));
    CHECK(ui.captured() == current && ui.pointer_active());
    CHECK(route_shortcut(s, Shortcut::menu, layer, ContactPolicy::cancel));
    CHECK(s.actions == 1 && s.last.view() == "open" && ui.focused() == s.last);
    CHECK(!ui.pointer_active() && ui.navigation());
    CHECK(!ui.dispatch({EventKind::up, first_cell, 15, 3}));
    paint(s, true);
    CHECK(!route_shortcut(s, Shortcut::slot1, layer, ContactPolicy::cancel));
    CHECK(!route_shortcut(s, Shortcut::menu, layer, ContactPolicy::cancel));
    CHECK(route_shortcut(s, Shortcut::back, {.back = "close"}));
    CHECK(s.actions == 2 && s.last.view() == "close");
    paint(s);
    auto rev = ui.view().revision;
    CHECK(ui.begin(viewport) == Error::ok);
    CHECK(!route_shortcut(s, Shortcut::slot1, layer));
    CHECK(ui.error() == Error::ok);
    ui.reject(Error::layout);
    CHECK(ui.finish() == Error::layout && ui.view().revision == rev);
    CHECK(!route_shortcut(s, Shortcut::slot1, layer));
    CHECK(s.actions == 2);
    paint(s);
    CHECK(ui.focus("open", FocusMode::quiet));
    CHECK(ui.focused().view() == "open" && !ui.navigation());
    CHECK(!ui.focus("behind") && !ui.navigation());
    CHECK(route_shortcut(s, Shortcut::slot1, layer));
    CHECK(ui.focused().view() == "go" && s.last == ui.focused() && ui.navigation());
    CHECK(s.actions == 3);
    for (int i = 0; i < 100'000; ++i) {
        CHECK(route_shortcut(s, Shortcut::menu, layer));
        CHECK(!route_shortcut(s, Shortcut::slot2, layer));
        CHECK(route_shortcut(s, Shortcut::slot1, layer));
    }
    CHECK(allocations == start && s.actions == 200'003);
}

void modality() {
    auto client = std::make_unique<Client<Screen>>();
    auto& app = client->app;
    auto& ui = app.ui;
    bool focused = true;
    const auto paint_controls = [&] {
        ui.control("first", "First", {0, 0, 44, 44});
        focused = ui.control("second", "Second", {44, 0, 44, 44}).focused;
    };
    const Viewport v{viewport, viewport, 1};
    CHECK(compose(ui, v, 0, {}, paint_controls, "second", FocusMode::quiet) == Error::ok);
    CHECK(ui.focused().view() == "second" && !ui.navigation() && !focused);
    CHECK(!client->input({EventKind::left}));
    CHECK(ui.navigation() && ui.focused().view() == "first");
    CHECK(compose(ui, v, 0, {}, paint_controls, "second") == Error::ok && focused);
    CHECK(!ui.focus("missing", FocusMode::quiet) && ui.navigation());
    CHECK(ui.focus("second", FocusMode::quiet) && !ui.navigation());
    CHECK(!app.actions);
    CHECK(client->input({EventKind::accept}) && app.actions == 1 && app.last.view() == "second");
}

// Independent reference in (column, row) space. Tab traverses the flattened set.
int expected(int i, int n, int width, EventKind dir) {
    if (i < 0 || i >= n) {
        return -1;
    }
    int x = i % width, y = i / width;
    switch (dir) {
    case EventKind::above:
        --y;
        break;
    case EventKind::below:
        ++y;
        break;
    case EventKind::left:
        --x;
        break;
    case EventKind::right:
        ++x;
        break;
    case EventKind::previous:
        return i - 1;
    case EventKind::next:
        return i == n - 1 ? -1 : i + 1;
    default:
        return -1;
    }
    const auto next = y * width + x;
    return y < 0 || x < 0 || x >= width || next >= n ? -1 : next;
}

void collections() {
    auto ui = std::make_unique<Ui>();
    const auto initial = allocations;
    constexpr Rect screen{0, 0, 390, 844}, clip{12, 83, 358, 223};
    constexpr auto directions =
        std::array{EventKind::above, EventKind::below,    EventKind::left,   EventKind::right,
                   EventKind::next,  EventKind::previous, EventKind::accept, EventKind::wheel};
    uint32_t cases = 0;
    for (int width = 1; width <= 24; ++width) {
        for (int n = 0; n <= 96; ++n) {
            const Grid grid{clip, uint32_t(n), uint32_t(width), 52, 3, 0.5};
            for (int i = -1; i <= n; ++i) {
                for (const auto direction : directions) {
                    const auto aim = grid_neighbor(grid, uint32_t(i), direction);
                    const auto want = expected(i, n, width, direction);
                    CHECK((aim ? int(*aim) : -1) == want);
                    if (aim) {
                        auto changed = grid;
                        CHECK(changed.reveal(*aim));
                        const auto range = changed.visible();
                        CHECK(range.first <= *aim && *aim < range.end);
                    }
                    ++cases;
                }
            }
        }
    }
    Grid grid{clip, 1'000'000, 5, 48, 6, 0};
    constexpr Rect rail{373, 7, 4, 137};
    CHECK(!grid_neighbor({}, 0, EventKind::left));
    CHECK(!grid_neighbor(grid, UINT32_MAX, EventKind::previous));
    CHECK(!grid_neighbor(grid, 999'999, EventKind::right));
    CHECK(grid_neighbor(grid, 999'994, EventKind::below) == 999'999u);
    CHECK(scroll_thumb(grid, rail, 22).y == rail.y);
    CHECK(grid.reveal(999'999));
    const auto thumb = scroll_thumb(grid, rail, 22);
    CHECK(thumb.bottom() == rail.bottom() && thumb.h == 22);
    CHECK(scroll_thumb(grid, rail, 200) == rail);
    CHECK(scroll_thumb({}, rail, 20).empty());
    CHECK(scroll_thumb(grid, rail, std::numeric_limits<float>::quiet_NaN()).empty());
    CHECK(scroll_thumb(grid, rail, -1).empty());
    CHECK(scroll_thumb(Grid{clip, 2, 2, 42, 4}, rail) == rail);
    CHECK(ui->begin(screen) == Error::ok);
    uint32_t painted = 0;
    visible_cells(*ui, grid, [&](GridCell cell) {
        CHECK(ui->clip() == clip);
        CHECK(cell.index == grid.visible().first + painted);
        CHECK(cell.visible_row == painted / 5 && cell.box == grid.cell(cell.index));
        CHECK(!intersect(clip, cell.box).empty());
        ++painted;
    });
    CHECK(ui->clip() == screen && ui->finish() == Error::ok);
    CHECK(painted == grid.visible().end - grid.visible().first && painted <= 30);
    // An enclosing scroll panel can crop a grid to one column or to the gap
    // between two cells. No hidden item should need a record lookup or paint.
    CHECK(ui->begin(screen) == Error::ok);
    Grid nested{{0, 0, 200, 300}, 9, 2, 48, 8};
    unsigned visited = 0;
    {
        const Clip outer(*ui, {109, 58, 42, 36});
        visible_cells(*ui, nested, [&](GridCell c) {
            CHECK(c.index == 3 && c.visible_row == 1);
            ++visited;
        });
        CHECK(ui->clip() == Rect{109, 58, 42, 36});
    }
    CHECK(visited == 1);
    {
        const Clip gap(*ui, {96, 0, 8, 300});
        visible_cells(*ui, nested, [](GridCell) { std::abort(); });
    }
    CHECK(ui->clip() == screen && ui->finish() == Error::ok);
    const auto revision = ui->view().revision;
    CHECK(ui->begin(screen) == Error::ok);
    visible_cells(*ui, {}, [](GridCell) { std::abort(); });
    CHECK(ui->finish() == Error::layout && ui->view().revision == revision);
    CHECK(ui->begin(screen) == Error::ok);
    unsigned n = 0;
    visible_cells(*ui, grid, [&](GridCell) {
        ++n;
        ui->reject(Error::invalid_name);
    });
    CHECK(n == 1 && ui->finish() == Error::invalid_name && ui->view().revision == revision);
    CHECK(allocations == initial);

    CHECK(cases == 931200);
}
} // namespace
int main() {
    shortcuts();
    modality();
    collections();
    std::puts("Shortcut routing, focus modes and virtual collections passed");
}
