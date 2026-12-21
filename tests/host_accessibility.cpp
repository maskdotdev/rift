// A platform action must refer to the control the player actually saw. In
// particular an old button index must not activate a new screen's first item.
#include "../hosts/accessible.hpp"
#include "../hosts/sdl/access_inbox.hpp"
#include "allocations.hpp"
#include <cstdio>
#include <cstdlib>
#include <rift/client.hpp>

namespace {
using namespace rift;
#define CHECK(expr)                                                                                    \
    do {                                                                                               \
        if (!(expr)) {                                                                                 \
            std::fprintf(stderr, "accessibility failure at %d: %s\n", __LINE__, #expr);                \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

struct App {
    Ui ui;
    Name last{};
    unsigned actions = 0;
    const char* status = "Health 86";
    int accessible_status(std::span<char> text) const {
        return std::snprintf(text.data(), text.size(), "%s", status);
    }
    void intent(Name n) {
        ++actions;
        last = n;
    }
};
Client<App> client;
host::AccessibleControls bridge;
auto& ui = client.app.ui;
void draw(std::string_view id, bool cover = false, bool reject = false) {
    CHECK(ui.begin({0, 0, 480, 240}) == Error::ok);
    (void)ui.control(id, "Inventory", {50, 50, 80, 40});
    (void)ui.control("locked", "Locked", {150, 50, 80, 40}, Role::toggle, false, true);
    if (cover) {
        (void)ui.control("cover", "Busy", {80, 50, 40, 40}, Role::button, false);
    }
    if (reject) {
        ui.reject(Error::layout);
    }
    CHECK(ui.finish() == (reject ? Error::layout : Error::ok));
}
} // namespace

int main() {
    const auto start = allocations;
    // Android's action callback runs on a different thread. It must never
    // read the game, accumulate touch exploration or replay an old tap.
    sdl::AccessInbox inbox;
    CHECK(!inbox.post(0, 0, true));
    const auto first_screen = inbox.publish();
    CHECK(!inbox.post(first_screen, control_limit, true));
    CHECK(inbox.post(first_screen, 3, false));
    CHECK(inbox.post(first_screen, 4, false));
    CHECK(inbox.post(first_screen, 5, true));
    CHECK(!inbox.post(first_screen, 6, true));
    CHECK(!inbox.post(first_screen, 7, false));
    const auto action = inbox.take();
    CHECK(action.index == 5 && action.press);
    CHECK(!inbox.take());
    CHECK(inbox.post(first_screen, 7, true));
    inbox.cancel();
    CHECK(!inbox.take() && !inbox.post(first_screen, 0, true));
    const auto next_screen = inbox.publish();
    CHECK(next_screen != first_screen);
    CHECK(!inbox.post(first_screen, 0, true));
    CHECK(inbox.post(next_screen, 0, false));
    CHECK(inbox.take().index == 0);
    CHECK(inbox.post(next_screen, 0, true));
    (void)inbox.publish();
    CHECK(!inbox.take());
    CHECK(!bridge.request(ui, 0, 0, true));
    draw("open");
    CHECK(bridge.publish(ui));
    CHECK(bridge.update_status(client.app));
    CHECK(std::string_view(bridge.status()) == "Health 86");
    CHECK(!bridge.update_status(client.app)); // animation without a change
    client.app.status = "Health 71";
    CHECK(bridge.update_status(client.app));
    client.app.status = "Health\n71";
    CHECK(!bridge.update_status(client.app));
    client.app.status = "Health \xc0\x80";
    CHECK(!bridge.update_status(client.app));
    std::array<char, 320> long_text{};
    std::fill_n(long_text.data(), long_text.size() - 1, 'X');
    client.app.status = long_text.data();
    CHECK(!bridge.update_status(client.app));
    CHECK(std::string_view(bridge.status()) == "Health 71");
    const auto first = bridge.generation();
    CHECK(!bridge.request(ui, first, 2, true));
    CHECK(!bridge.request(ui, first, 1, true)); // disabled
    CHECK(bridge.request(ui, first, 0, true));
    bridge.cancel();
    CHECK(!bridge.dispatch(client));
    CHECK(bridge.request(ui, first, 0, true));
    draw("close");
    CHECK(!bridge.dispatch(client)); // painted again before the platform callback
    CHECK(bridge.publish(ui));
    CHECK(!bridge.request(ui, first, 0, true)); // stale index
    draw("close", true);
    CHECK(bridge.publish(ui));
    CHECK(!bridge.request(ui, bridge.generation(), 0, true)); // center covered
    draw("close");
    CHECK(bridge.publish(ui));
    const auto current = bridge.generation();
    (void)client.input({EventKind::down, {60, 60}, 1});
    CHECK(!bridge.request(ui, current, 0, true));
    CHECK(ui.pointer_active());
    ui.cancel();
    CHECK(bridge.request(ui, current, 0, true));
    draw("close", false, true);
    client.app.status = "New message on a rejected frame";
    CHECK(!bridge.update_status(client.app));
    CHECK(!bridge.dispatch(client));
    CHECK(!bridge.request(ui, current, 0, true));
    CHECK(!client.app.actions);
    draw("close");
    CHECK(!bridge.publish(ui)); // unchanged controls still refresh the accepted revision
    CHECK(bridge.request(ui, current, 0, false));
    CHECK(bridge.dispatch(client));
    CHECK(ui.navigation() && !client.app.actions);
    CHECK(bridge.request(ui, current, 0, false));
    CHECK(bridge.request(ui, current, 0, true));
    CHECK(!bridge.request(ui, current, 0, true)); // one outstanding activation
    CHECK(bridge.dispatch(client));
    CHECK(!bridge.dispatch(client));
    CHECK(client.app.actions == 1 && client.app.last.view() == "close");
    CHECK(start == allocations);
    std::puts("accessible controls passed");
}
