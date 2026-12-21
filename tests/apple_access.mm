// The Cocoa adapter must expose the clipped frame in screen coordinates. An
// assistive client may retain a button after a dialog has replaced its screen.
#include "../hosts/sdl/apple_access.hpp"
#include <SDL3/SDL_init.h>

#import <AppKit/AppKit.h>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace rift;
#define CHECK(expr)                                                                                    \
    do {                                                                                               \
        if (!(expr)) {                                                                                 \
            std::fprintf(stderr, "Apple accessibility failure at %d: %s\n", __LINE__, #expr);          \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)
struct App {
    Ui ui;
    Name last{};
    void intent(Name name) { last = name; }
};
Client<App> client;
host::AccessibleControls bridge;
void frame(sdl::AppleAccess& adapter, const char* name, bool cover = false) {
    auto& ui = client.app.ui;
    CHECK(ui.begin({0, 0, 320, 180}) == Error::ok);
    (void)ui.control(name, "Open inventory", {-5, 10, 45, 30});
    (void)ui.control("shield", "Shield", {60, 10, 40, 30}, Role::toggle, false, true);
    if (cover) {
        (void)ui.control("cover", "Please wait", {18, 15, 10, 20}, Role::button, false);
    }
    CHECK(ui.finish() == Error::ok);
    adapter.publish();
}
} // namespace

int main() {
    @autoreleasepool {
        CHECK(SDL_Init(SDL_INIT_VIDEO));
        auto* window = SDL_CreateWindow("Rift accessibility test", 640, 360, SDL_WINDOW_HIDDEN);
        CHECK(window);
        auto* handle = SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                              SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
        if (!handle) {
            SDL_DestroyWindow(window);
            SDL_Quit();
            return 77; // A headless SDL video driver has no Cocoa window.
        }
        NSView* root = ((__bridge NSWindow*)handle).contentView;
        const auto before = root.subviews.count;
        sdl::AppleAccess adapter;
        CHECK(adapter.attach(window, bridge, client.app.ui));
        frame(adapter, "pack");
        NSView* overlay = root.subviews.lastObject;
        CHECK(root.subviews.count == before + 1 && ![overlay hitTest:NSMakePoint(10, 20)]);
        CHECK(overlay.accessibilityChildren.count == 2);
        adapter.announce("Warden defeated");
        CHECK([overlay.accessibilityLabel isEqualToString:@"Warden defeated"]);
        NSAccessibilityElement* first = overlay.accessibilityChildren[0];
        NSAccessibilityElement* disabled = overlay.accessibilityChildren[1];
        CHECK([first.accessibilityIdentifier isEqualToString:@"pack"]);
        CHECK([first.accessibilityLabel isEqualToString:@"Open inventory"]);
        CHECK(first.accessibilityEnabled && !disabled.accessibilityEnabled);
        CHECK([disabled.accessibilityValue isEqual:@YES]);
        const auto local = [overlay convertRect:NSMakeRect(0, 20, 80, 60) toView:nil];
        const auto screen = [overlay.window convertRectToScreen:local];
        CHECK(NSEqualRects(first.accessibilityFrame, screen));
        CHECK(![disabled accessibilityPerformPress]);
        CHECK([first accessibilityPerformPress]);
        CHECK(bridge.dispatch(client) && client.app.last.view() == "pack");
        frame(adapter, "pack", true);
        CHECK(overlay.accessibilityChildren[0] == first && ![first accessibilityPerformPress]);
        frame(adapter, "opener");
        CHECK(![first accessibilityPerformPress]);
        NSAccessibilityElement* replacement = overlay.accessibilityChildren[0];
        CHECK([replacement accessibilityPerformPress]);
        adapter.detach();
        CHECK(!bridge.dispatch(client) && ![replacement accessibilityPerformPress]);
        CHECK(root.subviews.count == before);
        SDL_DestroyWindow(window);
        SDL_Quit();
    }
    std::puts("Cocoa accessibility passed");
}
