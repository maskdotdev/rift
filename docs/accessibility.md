# Accessibility

A player should be able to find an action, hear what it does, use it and
tell what changed. Start with the controls in the published Rift frame.
A host can expose those controls to the platform. The game still has to
describe the world, the goal and the result of each action.

## Try the controls

In the interactive reader, press **Shield** to raise or lower it. Press
**Disable** and try Shield again. The same control keeps its name and
selection while the host tells the player it is unavailable. **Enable**
restores the action.

Open [The Amber Gate](../examples/ruins/app.cpp) in a browser. From a checkout
you can start the web preview with `./rift dev --web`. Use Tab to reach
**Open inventory**, then Enter to open it. Focus moves to the selected
item. Choose **Close inventory** and press Space. Focus returns to the opener.
Shift+Tab moves back, and Tab at the last button can leave the game.

[Browser exports](../cmake/app/web.html) and the web preview expose a button
for each published control. The buttons follow the game's clipped bounds.
A toggle, tab or selectable item reports its pressed state. Disabled controls
and controls with a covered center cannot be activated. Pointer input still
goes directly to Rift, including drags and taps on exposed edges.

Use the **Text view** button in the documentation to read the article with
browser text selection, Find, zoom and printing. The reader also supports
**Skip to article** and a search dialog. Press Escape to dismiss the dialog.
With reduced motion enabled, interactive scenes start still.

In [Rewind a spell](tutorial.md#rewind-a-spell), Tab to **Fire**, **Frost**,
**Bolt** or **Void**. On other pages, open **Spells** in the header.
Press Enter to cast, or press Up to aim first. Move the reticle
with the arrow keys and use Enter to cast or Escape to cancel. **Rewind**
restores the letters. Press it again to finish immediately. The effects
leave links, copied code and the article read by assistive technology intact.

To inspect the spell without dragging, choose **318 ms** or **601 ms** in
the tutorial. With reduced motion enabled, each time shows a still frame.
Casting and rewinding apply their results immediately. Choose **Play spell**
to start the animation yourself.

Tab to **Spell time in milliseconds** and use the arrow keys
to move one millisecond at a time. Home and End jump to the start and end.
Use **Play spell** to resume. The reader announces each cast and the result
of Rewind. It keeps the changing time out of the live announcement.

## Platform support

| Host | What a player can reach |
| --- | --- |
| Web export and web preview | HTML buttons, keyboard focus and a live status region. |
| Standard macOS app | AppKit buttons and selection controls with screen coordinates, plus announcements. |
| Standard iOS app | UIKit accessibility elements, activation and announcements. Use the VoiceOver action **Read game status** to hear the last update again. |
| Standard Android app | Native buttons and selection controls, accessibility focus and activation, plus a live game status. |
| Native hot reload, Windows and Linux | Rift has the controls and keyboard or controller routing. These hosts still need a platform screen-reader bridge. |

The [Apple adapter](../hosts/sdl/apple_access.mm) attaches to the standard
SDL window. The [Android adapter](../hosts/android/src/main/java/dev/rift/host/RiftAccessibility.java)
keeps the Android views on the UI thread. Only an action addressed to a
current control can reach the game thread. A custom renderer needs its own connection. Text drawn as
glyphs and noninteractive scenery have no automatic spoken description.

## Describe an action

Give each control a stable ID and a short label. For a button that shows
only a bag icon, use **Open inventory**. Keep the ID when the button moves
or its label is translated. Give a different purpose a new ID. Use the
visible words in the accessible name so speech input can match them.

<!-- snippet: frame -->
```cpp
const rift::Rect slot{v.safe.x + 20, v.safe.y + 20, 160, 50};
const auto state = ui.control("pack.open", "Open inventory", slot);
ui.fill(slot, rift::rgb(0x18413b));
if (state.focused) {
    ui.stroke(slot, 3, rift::rgb(0xffda8c));
}
```

Add the icon or visible label inside the rectangle. Arrange controls in
reading order. Use a visible focus outline, a symbol as well as color for
selection, and generous hit areas. Offer a button or key for drag actions.
When opening a dialog, omit the background controls and request focus on
the first useful action. Restore focus to the opener when the dialog closes.
See [shortcuts and focus](project.md#shortcuts-and-focus).

## Tell the player what changed

The web, Apple and Android hosts look for an optional `accessible_status` method on
your app. Declare it on `App` and return the result of `std::snprintf`.
Here is a small example for a game with a `pack_open` flag.

<!-- snippet: app -->
```cpp
#include <cstdio>

int App::accessible_status(std::span<char> out) const {
    const char* message = pack_open ? "Inventory open. Choose an item."
                                    : "Defeat the Warden.";
    return std::snprintf(out.data(), out.size(), "%s", message);
}
```

Keep the method free of side effects. It can run after every presented
frame. Supply a single line of printable UTF-8, up to 255 bytes. The host
ignores empty, invalid, truncated and repeated messages. Include outcomes,
objectives and important changes in health or resources. Leave animation
ticks out of the message.

[The Amber Gate](../examples/ruins/app.cpp) reports the Warden's health,
Aster's health and focus, the selected item's effect and the result of
the fight. Try **Ward** and then **Ember**. The Warden loses health while
the ward protects Aster from the counterattack.

## Connect a host

1. After a successful presentation, read `ui.view().controls`. Copy the
   ID, label, role, selection, enabled state and clipped bounds before the
   next successful frame can reuse that storage. Keep platform objects in
   the host. Reuse them by ID to keep the reading cursor stable.
2. Convert logical coordinates to the platform's screen coordinates using
   the same viewport and safe area as the renderer. Expose unavailable
   actions as disabled. Check `View::actionable` for center occlusion.
3. On a platform request, check that the current control still has the
   expected ID and is actionable. Discard requests on input loss, an active
   pointer, a changed screen or a rejected frame. Call `Ui::focus`, then
   send `EventKind::accept` through `Client::input` for activation.
4. Publish the status once per change. The [host bridge](../hosts/accessible.hpp)
   handles status validation and control activation. Windows can use UI
   Automation and Linux can use AT-SPI.

## Verify a screen

```sh
./rift inspect --size 390x844
./rift replay examples/ruins/traces/pack.rift
```

Inspect IDs, labels, roles, selected states and `actionable` in the
[snapshot](agents.md#read-a-snapshot). Replay the transition, then check
keyboard navigation, focus visibility, text enlargement, contrast and
reduced motion in the real host. Test with a screen reader on each target.
A passing replay proves routing. Only a device test can tell you what
players hear and whether they can finish the task.
