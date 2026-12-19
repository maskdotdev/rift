# Build a Rift project

Use `./rift new ../waystone --id dev.example.waystone`. Start with the
[starter source](../examples/starter/app.cpp), then compare the separate
[combat model](../examples/ruins/app.cpp), [inventory](../examples/ruins/pack.cpp)
and [reload code](../examples/ruins/state.cpp).

| File | Contract |
| --- | --- |
| `rift.json` | A reverse-domain `id` and a display `title`. Use lowercase letters and digits for ID segments, beginning with a letter. Titles start with a letter or digit and support spaces, periods, underscores, apostrophes and hyphens. |
| `project.hpp` | Expose `project::App`, `project::Snapshot`, `project::viewport` and `project::pages`. An alias is fine. |
| Top-level `*.cpp` | Compiled into one project library and reused by each host. Keep reusable headers next to the source or in subdirectories. |
| `assets/` | Runtime data including PNGs and any required attribution. Keep texture names flat and case-exact for portability. |
| `traces/*.rift` | Scenarios discovered by `./rift check --project PATH`. |
| `out/` | Generated build trees, development session files and exports. |

Use `version` for the player-facing version and `build` for its positive
iteration number. They default to `"0.1.0"` and `1`. For example,

```json
{
  "id": "dev.example.waystone",
  "title": "Waystone",
  "version": "1.2.3",
  "build": 42
}
```

The same values populate the [Apple release](https://developer.apple.com/help/glossary/version-number/)
and [build](https://developer.apple.com/documentation/BundleResources/Information-Property-List/CFBundleVersion)
fields and [Android versionName and versionCode](https://developer.android.com/studio/publish/versioning).
Use exactly three numeric components and an integer build from 1 through
2,100,000,000. The local package inventory records these fields for every
game target. Restart development hosts after changing the manifest.

## One frame

1. The host maps pixel bounds, safe area insets and density through
   `project::viewport`. Use `rift::Viewport::fit` with a positive design scale.
   Let scenery extend to `v.screen` and keep critical controls inside `v.safe`.
2. Allocate a `rift::Client<project::App>` once in persistent memory. The app
   owns a `rift::Ui ui`. Call `app.render(viewport)` before sending input.
3. Route an event to `client.input(event)`. It dispatches against the published
   view and calls `app.intent(name)` on activation. Resolve shortcuts through
   the same visible controls. Rebuild after a transition before processing
   input meant for the next screen.
4. In `App::render` call `rift::compose`. Supply your page count, white image
   and a paint function. Paint can run twice when focus changes. Keep model
   updates, randomness, audio and other effects outside this function.
5. On success consume `ui.view()` in order, then present. Read the
   [transaction rules](design.md) before caching or sharing a view. A custom
   host must choose how to report a rejected frame and suppress new actions.
   The default SDL host stops on a fatal active frame error.

A button can be a stock widget or use all your own art. Stable ID, accessible
name, bounds and enabled state drive physical input and semantic inspection.

```cpp
const rift::Rect slot{v.safe.x + 20, v.safe.y + 20, 160, 50};
const auto state = ui.control("pack.open", "Open inventory", slot);
const auto color = state.pressed ? rift::rgb(0x18413b) : rift::rgb(0x26675c);
ui.fill(slot, color);
if (state.focused || state.hot) {
    ui.stroke(slot, 2, rift::rgb(0xf4c575));
}
rift::label(ui, atlas::body, "Inventory", slot, {18, {}, rift::Align::center});
```

Use `rift::widgets::button` or `rift::widgets::meter` for a default treatment.
See [widgets.hpp](../include/rift/widgets.hpp). Use `rift::split` for fixed and
weighted tracks and `rift::Clip` for a scoped intersection. Emit just
`grid.visible().first` through `grid.visible().end - 1` for a virtual grid.
Use the record ID in control names so scrolling never changes an item's identity.

## Scroll a virtual inventory

Store the grid in the app. Keep the viewport and count in sync with the current
screen, carry the offset between frames and draw only the visible range in a
`rift::Clip`. Offer input only to active scroll regions, front to back.

```cpp
bool App::intercept(rift::Event event) {
    return pack_open && ui.scroll(items_grid, event);
}
```

The optional hook runs before ordinary control dispatch. Returning true consumes
the event and requests a new frame. The first six logical units distinguish a
tap from a vertical drag. Once a drag owns the contact, releasing over a button
cannot activate it. A positive `wheel_lines` value scrolls toward later rows.
For controller navigation to a row that is outside the current display list,
call `items_grid.reveal(index)` before painting and request its stable focus ID
from `compose`. Save the logical scroll position if it should survive a reload.

## World and UI

`rift::Isometric` maps tile coordinates to screen space and ground picks back
to tiles. Keep a sprite's ground contact independent of its artwork bounds.
`rift::Scene::paint` emits stable layer and ground-depth order before the HUD.
It preserves insertion order at ties. Reset the scene before building it.
Use `Ui::image`, `nine_slice`, `stroke`, `line`, `gradient` and `polygon` to
paint UI over the world. Adjacent quads sharing a page and clip batch together.

For a mirrored or rotated sprite, pass a `rift::Pose`. Its pivot is normalized
within the destination rectangle. A bottom-center pivot keeps an actor's
feet fixed as it leans. Positive angles are clockwise in screen coordinates.
The sprite's layer and ground depth remain independent of its pose.

```cpp
rift::Sprite actor{bounds, texture, ground_y};
scene.add(actor, {.radians = lean, .pivot = {0.5f, 1.f}, .flip_x = facing_left});
ui.sprite(icon_rect, icon, {.radians = angle});
```

Ordinary `scene.add(actor)` skips transform storage and trigonometry during
submission. Controls use explicit axis-aligned hit areas. Keep these stable
when nearby artwork moves. A custom renderer must accept both winding orders
and match vertices to the source UV corners in TL, TR, BR, BL order.

Page zero draws untextured geometry. Page one names the first declared
`TexturePage`. A white texel from your atlas lets solid fills share a batch
with icons. The host validates every PNG's dimensions on load. Supply
normalized UV rectangles and leave gutters for filtered atlas samples.

## Text

`measure` and `label` take one UTF-8 line. `measure_paragraph` and `paragraph`
share the same wrapping policy. Supply line height in logical units. Both
return the line count, drawn width, height and truncation flag. Paragraphs
clip their ink and can ellipsize the final line. The library validates even
hidden text. ASCII spaces are word boundaries. LF and CRLF force a break.
Overlong words can break between Unicode scalars.

`./rift font /path/to/face.ttf ../font-output` writes a fresh `atlas.hpp` and
`assets/atlas.png` for the starter. Replace those files together. Include the
terms for the font you distribute. The bundled baker covers ASCII, Latin-1
and selected punctuation. Unknown scalars fall back to `?`. Complex-script
shaping, bidirectional layout, grapheme-aware breaks and IME editing need
additional text infrastructure.

## Host hooks

* `intent(Name)` applies a semantic action. Optional `shortcut(Shortcut)`
  handles menu, back and the number row (`slot1` through `slot9`, then `slot0`).
  Check the game's bindings before indexing a slot. Return false for any
  unbound or unavailable shortcut.
* `advance(uint32_t ms)` and `animating() const` are optional. The default
  host caps one elapsed step at 100 ms and avoids repainting idle frames.
  Keep server-authoritative timing separate from presentation animation.
* `record_build(uint64_t elapsed_ns)` opts into host timing. The SDL host and
  live module call it after a successful `render`. It measures only that call.
  Update presentation telemetry here and keep it out of gameplay and saved
  state. Manual-clock sessions, snapshots and replay skip this hook.
* `record_present(uint64_t timestamp_ns, bool interrupted)` receives a monotonic
  timestamp after each successful `SDL_RenderPresent` in a real-time session.
  Several layouts can precede one presentation. Start a new measurement window
  on `interrupted`, which covers startup, input cancellation and module changes.
  [Performance Lab](performance-lab.md) also resets its FPS window when the
  workload, layout or pause state changes. This measures the host's presentation
  cadence. It cannot establish the physical display's refresh or scanout timing.
* `expect(key, value) const` can expose additional trace assertions.
  `rift::agent::Snapshot` covers UI metadata. A custom snapshot can combine
  that data with relevant app fields as in [inspect.hpp](../examples/ruins/inspect.hpp).
* `state_schema`, `save` and `restore` support [live changes](hot-reload.md).
  Register state you expect to survive. Rebuild all derived resources.
