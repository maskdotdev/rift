# Hot reload

Rift runs trusted local project code. The desktop host, iOS Simulator and
Android emulator keep the running native process. The browser stages a new
WebAssembly instance inside the same page. Game state crosses the boundary
through an explicit schema.

| iOS Simulator | Android emulator |
| --- | --- |
| <img alt="Portrait inventory after a live name change" src="evidence/reloaded-phone.jpg" width="225"> | <img alt="Landscape inventory showing the same new name" src="evidence/reloaded-wide.jpg" width="540"> |

These images came from one simultaneous reload. The name changed from
Oathkeeper to Riftkeeper. The two games kept different health and energy
values because the test played different actions before the edit.

The native host and development module must use the same SDK. Restart the
development process after a host protocol change, such as adding the letter
accelerator callback. Application state has its own schema version.

## Launch

Run each command in its own terminal from the Rift checkout. Use the same
`--project /path/to/game` on every command for an external project. No project
flag selects The Amber Gate. [Tools by target](targets.md).

```sh
./rift dev
./rift dev --web --port 8080
xcrun simctl list devices booted
./rift dev --ios-sim "$SIMULATOR_UDID"
adb devices
./rift dev --android emulator-5554
```

* The browser prints a loopback URL. Open that exact URL. Without `--port`
  it chooses a free port. `window.rift.status()` reports the build status,
  attempted version, active version and any failed handoff.
* Select an already booted iOS Simulator by UUID. For Android, select a
  running local arm64 or x86-64 emulator by serial. Both install a separate
  development app with `.riftlive` appended to the project ID. Keep apps in
  the foreground for interactive requests. Use unique IDs across projects.
* Run at most one session per native target per project. Each has its own
  compiler output, generation counter, model and local request queue. Use
  `./rift live sessions` to list them. End a session with Ctrl+C in its
  terminal or `./rift live quit --target desktop` for a native game.
* `--hidden` runs a real desktop renderer in a hidden window. `--headless`
  runs a separate [software preview with manual time](agents.md#hold-an-exact-animation-frame)
  without a display server. For one-shot model inspection use `./rift inspect`.

Run `./rift live sync --target desktop` after an edit to wait for the
corresponding revision to be presented or rejected. Use `await rift.sync()`
inside a browser preview. Both return an `ok` flag.
[Use this in an agent check](agents.md#wait-for-a-save).

## What a save does

1. Watch project C++ sources and headers, plus the contents of `assets/`.
   The watcher compares paths, sizes, modification times and file identities
   and coalesces rapid saves. It waits for a stable input set before publishing.
2. For a code edit, rebuild the development module. Native builds first run
   a separate boot probe. Asset-only native changes reuse the compiled module.
   On the web, rebuild the preloaded resources and WebAssembly package.
3. Prepare a new instance next to the running game. Save the live model and
   validate it in the candidate. Rebuild the layout for the current viewport.
   Save a stable focus ID and `ui.navigation()` if the UI should restore focus.
   Pass the ID and the corresponding `FocusMode` to `compose`. Use `quiet` for
   touch or pointer input. Pointer capture and stale input never cross the handoff.
4. The native host loads fresh textures and submits candidate geometry to the
   back buffer before switching. The browser waits for a hidden frame to draw,
   transfers state synchronously, then reveals it and removes the old instance.
   Stop using the old module before removing its files.
5. Native JSON lines identify the process, attempt and active generation. A
   `started` or `reloaded` event follows a successful presentation. A
   `build_failed` event leaves the generation unchanged. A `rejected` event
   identifies the failed stage with `reason`. Keep editing to recover.

If a native transfer is interrupted, Rift checks the published revision
before removing staged files. Uncertain copies keep their own revision
numbers until a later swap is acknowledged. `transfer_failed` reports
whether a retry is pending. The watcher retries a failed transfer at most
twice per edit. A new edit resets that limit. A disconnected emulator or a
terminated game can require restarting the preview.

The first build has no prior game to fall back to. Correct native startup
errors and relaunch. The web server keeps watching after a failed build.
A bug that crashes, hangs or corrupts memory in arbitrary C++ can still
take down its process. This is a development tool for code you trust.

## State contract

Implement the three hooks in the project app. Use a temporary value during
restore. Validate it before assignment. See the [real model](../examples/ruins/state.cpp).

<!-- snippet: reload -->
```cpp
static constexpr uint32_t state_schema = 1;
void save(rift::reload::Writer& out) const {
    out.write(selected);
    out.write(remaining_ms);
}
bool restore(rift::reload::Reader& in) {
    const auto next = in.read(2);
    const auto time = in.read(750);
    if (!in.done()) {
        return false;
    }
    selected = next;
    remaining_ms = time;
    return true;
}
```

The packet holds up to 4,096 unsigned 32-bit words. Each read can specify an
inclusive maximum. Truncation, overflows, unread words or mismatched schemas
reject the candidate unless an explicit migration handles an earlier schema.
Validate relationships too, such as the membership of a
selected item in a filter. Store durable IDs when an index can change meaning.
Never transfer pointers, vtables, open files, GPU resources or raw object bytes.
Application-owned data that isn't saved starts from its default on reload.

### Evolve state while playing

Increment the schema when the word layout or its meaning changes. Optionally
provide `bool migrate(uint32_t old_schema, rift::reload::Reader& in)` to read
a specific older packet. The host calls `restore` only for an exact match.
It rejects schema zero and newer packets. Older versions without a migration
leave the current game running. A migration must validate and consume the
entire packet. Decode into a fresh model before assigning it.

The [combat example](../examples/ruins/state.cpp) added a skill ID in schema
two. It accepts schema one by restoring all game state and ending the effect
whose skill was unknown. An incompatible change with no conversion requires
a deliberate restart. This short-lived handoff has no durable save-file guarantee.

### Change a rule during combat

In the [browser test](../tests/browser_reload.py), the player equips
Oathkeeper, strikes for 25 damage and reopens the pack. One C++ edit changes
the name to Riftkeeper and the attack bonus from 9 to 14. The pack stays
open with the ring equipped. The next strike deals 30. The
[recorded session](evidence/gear-edit.json) shows the health, energy,
turn count and active revision at each step in a separate run.

The example treats the item table order as part of its state schema.
Changing names and power values is safe. Reordering, removing or inserting
entries needs a new schema and an inventory migration. For a changing
catalog, save stable item IDs and quantities and resolve them on restore.

## Boundaries

* CMake compiles top-level `.cpp` files. Watched includes are `.h`, `.hpp`,
  `.inc` and `.inl`. Put executable project code in that source set. Changes to
  the host, core, toolchain, manifest or SDK require restarting development.
* Put runtime PNGs in `assets/`. Editing a master illustration or a font
  requires baking it first. `./rift bake` rebuilds the bundled game only.
* Mobile live code is for local simulators and emulators. There is no remote
  control listener in the native game. Android uses `adb run-as` against the
  debug app. Simulator files stay in the development app's private cache.
  The web preview serves a fixed file list on IPv4 loopback.
* Normal exports link game code into the program. The mobile and browser
  state-transfer bridges are excluded. See [updates and stores](targets.md#updates-and-stores)
  for the difference between a local reload and a player-facing update.
