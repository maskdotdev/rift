#include <cstdio>
#include <cstdlib>
#include <memory>
#include <rift/agent.hpp>

#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "failure at %d: %s\n", __LINE__, #__VA_ARGS__);                       \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

int main() {
    using namespace rift;
    using namespace rift::agent;
    auto storage = std::make_unique<Ui>();
    auto& ui = *storage;
    auto memory = std::make_unique<std::array<char, snapshot_bytes>>();
    CHECK(ui.begin({0, 0, 320, 240}) == Error::ok);
    ui.control("behind", "Hidden", {0, 0, 60, 60});
    ui.control("front", "A \"quote\" and \\ path", {0, 0, 60, 60});
    ui.control("disabled", "Not ready", {80, 0, 60, 60}, Role::toggle, false);
    CHECK(tap(ui, "front").status == Status::busy);
    CHECK(ui.finish() == Error::ok);
    CHECK(ui.focused().view() == "front");
    CHECK(ui.dispatch({EventKind::accept}).target.view() == "front");
    CHECK(!ui.focus("behind"));
    CHECK(tap(ui, "no-such-id").status == Status::missing);
    CHECK(tap(ui, "disabled").status == Status::disabled);
    CHECK(tap(ui, "behind").status == Status::occluded);
    const auto pressed = tap(ui, "front");
    CHECK(pressed.status == Status::activated && pressed.action.target.view() == "front");
    CHECK(!ui.dispatch({EventKind::down, {200, 150}, 77}));
    CHECK(tap(ui, "front").status == Status::busy);
    ui.cancel();

    auto text = inspect(ui, 2, *memory);
    CHECK(!text.empty() && text.data()[text.size()] == 0);
    CHECK(text.find("A \\\"quote\\\" and \\\\ path") != text.npos);
    CHECK(text.find("\"rect_px\":[0.00,0.00,120.00,120.00]") != text.npos);
    CHECK(text.find("\"focus\":\"front\"") != text.npos);
    CHECK(text.find("\"actionable\":false") != text.npos);
    CHECK(text.find("\"actionable\":true") != text.npos);
    CHECK(inspect(ui, 2, std::span<char>(*memory).first(text.size() + 1)).size() == text.size());
    CHECK(inspect(ui, 2, std::span<char>(*memory).first(text.size())).empty());
    CHECK((*memory)[0] == 0);
    CHECK(inspect(ui, 0, *memory).empty());
    CHECK(inspect(ui, 2, {}).empty());

    CHECK(ui.begin({0, 0, 3000, 3000}) == Error::ok);
    std::array<char, label_limit> label{};
    label.fill('"');
    for (size_t i = 0; i < control_limit; ++i) {
        char key[64];
        std::snprintf(key, sizeof key, "x%046u", unsigned(i));
        ui.control(key, {label.data(), label.size()}, {100, 100, 2000, 2000});
    }
    CHECK(ui.finish() == Error::ok);
    CHECK(!inspect(ui, 64, *memory).empty());
    CHECK(ui.begin({}) == Error::viewport);
    CHECK(ui.finish() == Error::viewport);
    CHECK(tap(ui, "front").status == Status::rejected);
    CHECK(inspect(ui, 2, *memory).find("\"error\":\"viewport\"") != text.npos);
    std::puts("agent snapshots and semantic taps passed");
}
