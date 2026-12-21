#include "apple_access.hpp"
#include <SDL3/SDL_events.h>
#import <TargetConditionals.h>
#if TARGET_OS_IOS
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif

// A transparent sibling of the renderer. It vends virtual buttons to the
// accessibility service without taking pointer events or keyboard focus.
#if TARGET_OS_IOS
@interface RiftControlView : UIView
#else
@interface RiftControlView : NSView
#endif
@property(nonatomic, assign) rift::host::AccessibleControls* controls;
@property(nonatomic, assign) const rift::Ui* ui;
@property(nonatomic, copy) NSDictionary* items;
@property(nonatomic, copy) NSString* lastFocus;
#if TARGET_OS_IOS
@property(nonatomic, copy) NSArray<UIAccessibilityCustomAction*>* statusActions;
#endif
@end

#if TARGET_OS_IOS
@interface RiftControlElement : UIAccessibilityElement
#else
@interface RiftControlElement : NSAccessibilityElement
#endif
@property(nonatomic, weak) RiftControlView* owner;
@property(nonatomic) uint32_t generation;
@property(nonatomic) size_t index;
@end

@implementation RiftControlView
#if TARGET_OS_IOS
- (UIView*)hitTest:(CGPoint)point withEvent:(UIEvent*)event {
    return nil;
}
#else
- (BOOL)isFlipped {
    return YES;
}
- (NSView*)hitTest:(NSPoint)point {
    return nil;
}
- (id)accessibilityHitTest:(NSPoint)point {
    for (NSAccessibilityElement* item in self.accessibilityChildren.reverseObjectEnumerator) {
        if (NSPointInRect(point, item.accessibilityFrame)) {
            return item;
        }
    }
    return self;
}
#endif
@end

@implementation RiftControlElement
- (BOOL)request:(BOOL)press {
    if (![NSThread isMainThread]) {
        return NO;
    }
    RiftControlView* owner = self.owner;
    auto* controls = owner.controls;
    if (!controls || !owner.ui || !controls->request(*owner.ui, self.generation, self.index, press)) {
        return NO;
    }
    // Wake a desktop host parked in SDL_WaitEvent. The event carries no
    // references or action. The bounded bridge owns the only pending request.
    SDL_Event wake{};
    wake.type = SDL_EVENT_USER;
    if (!SDL_PushEvent(&wake)) {
        controls->cancel();
        return NO;
    }
    return YES;
}
#if TARGET_OS_IOS
- (BOOL)accessibilityActivate {
    return [self request:YES];
}
- (void)accessibilityElementDidBecomeFocused {
    [self request:NO];
}
- (NSArray<UIAccessibilityCustomAction*>*)accessibilityCustomActions {
    return self.owner.statusActions;
}
#else
- (BOOL)accessibilityPerformPress {
    return [self request:YES];
}
- (void)setAccessibilityFocused:(BOOL)focused {
    [super setAccessibilityFocused:focused];
    if (focused) {
        [self request:NO];
    }
}
- (NSRect)accessibilityFrame {
    RiftControlView* view = self.owner;
    const auto local = [view convertRect:self.accessibilityFrameInParentSpace toView:nil];
    return [view.window convertRectToScreen:local];
}
#endif
@end

namespace rift::sdl {
bool AppleAccess::attach(SDL_Window* window, host::AccessibleControls& access, const Ui& ui) {
    detach();
    const auto properties = SDL_GetWindowProperties(window);
#if TARGET_OS_IOS
    auto* handle = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr);
    UIView* root = ((__bridge UIWindow*)handle).rootViewController.view;
#else
    auto* handle = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    NSView* root = ((__bridge NSWindow*)handle).contentView;
#endif
    if (!root) {
        return false;
    }
    RiftControlView* view = [[RiftControlView alloc] initWithFrame:root.bounds];
    view.controls = &access;
    view.ui = &ui;
#if TARGET_OS_IOS
    view.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    view.isAccessibilityElement = NO;
    view.opaque = NO;
    view.backgroundColor = UIColor.clearColor;
#else
    view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    view.accessibilityElement = YES;
    view.accessibilityRole = NSAccessibilityGroupRole;
#endif
    [root addSubview:view];
    overlay_ = (__bridge_retained void*)view;
    return true;
}

void AppleAccess::detach() {
    if (overlay_) {
        RiftControlView* view = (__bridge_transfer RiftControlView*)overlay_;
        overlay_ = nullptr;
        view.controls->cancel();
        view.controls = nullptr;
        view.ui = nullptr;
        [view removeFromSuperview];
    }
}

void AppleAccess::announce(const char* text) {
    if (!overlay_) {
        return;
    }
    RiftControlView* view = (__bridge RiftControlView*)overlay_;
    NSString* message = [NSString stringWithUTF8String:text];
    view.accessibilityLabel = message;
#if TARGET_OS_IOS
    // The player can ask for the last update again without moving focus.
    if (!view.statusActions) {
        __weak RiftControlView* weakView = view;
        auto* read = [[UIAccessibilityCustomAction alloc]
             initWithName:@"Read game status"
            actionHandler:^BOOL(UIAccessibilityCustomAction*) {
              RiftControlView* owner = weakView;
              if (!owner.controls) {
                  return NO;
              }
              UIAccessibilityPostNotification(UIAccessibilityAnnouncementNotification,
                                              owner.accessibilityLabel);
              return YES;
            }];
        view.statusActions = @[ read ];
    }
    if (UIAccessibilityIsVoiceOverRunning()) {
        UIAccessibilityPostNotification(UIAccessibilityAnnouncementNotification, message);
    }
#else
    NSAccessibilityPostNotificationWithUserInfo(
        view, NSAccessibilityAnnouncementRequestedNotification, @{
            NSAccessibilityAnnouncementKey : message,
            NSAccessibilityPriorityKey : @(NSAccessibilityPriorityMedium)
        });
#endif
}

void AppleAccess::publish() {
    if (!overlay_) {
        return;
    }
    RiftControlView* view = (__bridge RiftControlView*)overlay_;
    const Ui& ui = *view.ui;
    auto& bridge = *view.controls;
    if (ui.recording() || ui.error() != Error::ok || ui.pointer_active()) {
        return;
    }
    const bool changed = bridge.publish(ui);
    const auto frame = ui.view();
    if (changed || !view.items) {
        const auto scaleX = view.bounds.size.width / frame.bounds.w;
        const auto scaleY = view.bounds.size.height / frame.bounds.h;
        auto* entries = [NSMutableDictionary<NSString*, RiftControlElement*>
            dictionaryWithCapacity:frame.controls.size()];
        auto* ordered = [NSMutableArray<RiftControlElement*> arrayWithCapacity:frame.controls.size()];
        for (size_t i = 0; i < frame.controls.size(); ++i) {
            const auto& c = frame.controls[i];
            NSString* key = [NSString stringWithUTF8String:c.name.data.data()];
            RiftControlElement* item = view.items[key];
            if (!item) {
#if TARGET_OS_IOS
                item = [[RiftControlElement alloc] initWithAccessibilityContainer:view];
#else
                item = [[RiftControlElement alloc] init];
                item.accessibilityParent = view;
                item.accessibilityElement = YES;
#endif
                item.owner = view;
                item.accessibilityIdentifier = key;
            }
            item.index = i;
            item.generation = bridge.generation();
            item.accessibilityLabel = [NSString stringWithUTF8String:c.label.data()];
            const bool enabled = frame.actionable(c);
            const auto box = CGRectMake((c.bounds.x - frame.bounds.x) * scaleX,
                                        (c.bounds.y - frame.bounds.y) * scaleY, c.bounds.w * scaleX,
                                        c.bounds.h * scaleY);
#if TARGET_OS_IOS
            item.accessibilityFrameInContainerSpace = box;
            item.accessibilityTraits = UIAccessibilityTraitButton |
                                       (enabled ? 0 : UIAccessibilityTraitNotEnabled) |
                                       (c.selected ? UIAccessibilityTraitSelected : 0);
#else
            item.accessibilityFrameInParentSpace = box;
            item.accessibilityEnabled = enabled;
            const bool option = c.role == Role::item || c.role == Role::tab;
            item.accessibilityRole = option                   ? NSAccessibilityRadioButtonRole
                                     : c.role == Role::toggle ? NSAccessibilityCheckBoxRole
                                                              : NSAccessibilityButtonRole;
            item.accessibilityValue = option || c.role == Role::toggle ? @(c.selected) : nil;
#endif
            entries[key] = item;
            [ordered addObject:item];
        }
        view.items = entries;
#if TARGET_OS_IOS
        view.accessibilityElements = ordered;
#else
        view.accessibilityChildren = ordered;
#endif
    }
    // Do not announce animation frames. Follow an explicit focus request
    // when a different control takes over, for example on opening a panel.
    const Name focus = ui.navigation() ? ui.focused() : Name{};
    if (!focus) {
        view.lastFocus = nil;
        return;
    }
    if (view.lastFocus && std::string_view(view.lastFocus.UTF8String) == focus.view()) {
        return;
    }
    NSString* name = [NSString stringWithUTF8String:focus.data.data()];
    view.lastFocus = name;
    RiftControlElement* item = view.items[name];
    if (item) {
#if TARGET_OS_IOS
        UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, item);
#else
        NSAccessibilityPostNotification(item, NSAccessibilityFocusedUIElementChangedNotification);
#endif
    }
}
} // namespace rift::sdl
