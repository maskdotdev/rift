# Red Pass

A swordsman and a horned warden meet on a lantern bridge. Watch where the
blade hits, how the warden reacts and which leaves lift off the planks. The
same seven effects can be used without the bridge, actors or HUD. See the
[Combat FX guide and measurements](../../docs/combat-fx.md).

![A cyan slash on the bridge at sunset](../../docs/evidence/combat-fx/duel.png)

From the Rift repository root, run `./rift play --project examples/combat-fx`.
The tour starts automatically. **Contact** pauses on the first hit. Tap each
icon while paused to compare moves, or tap the colored diamonds to try a new
palette without changing the pose. **Step** reveals the follow-through.

| Action | Control |
| --- | --- |
| Select and loop a move | Slash, Impact, Critical, Block, Dodge, Heal or Miss, keys 1–7 |
| Replay the current move | Tap the scenery |
| Hold or resume | Pause or Play, key 8 |
| Hold on first contact | Contact |
| Advance 16 ms of game time | Step, key 9 |
| Play at quarter speed | 1/4 × |
| Cycle the seven moves | Auto |
| Swap the fighters' sides | Flip |
| Change colors | Tap the three diamonds at the top |
| Cycle one full duel, 16 full hits and 64 compact hits | Tap the FX count or press 0 |
| Hide the controls and zoom in | Corner icon at the top right, B or Escape |
| Show the controls again | Tap the scenery, B or Escape |

Arrows and Enter also work. Use the D-pad and the south button on a gamepad.
The counter shows recent successful host presentations per second. When
paused, warming up or replaying without a presentation clock, it shows the
number of marks generated for the effects. That count excludes actors, UI
and scenery.

## Run it locally

```sh
./rift check --project examples/combat-fx
./rift replay examples/combat-fx/traces/crowd.rift --project examples/combat-fx
./rift record --project examples/combat-fx --size 1280x720 --fps 60 \
  examples/combat-fx/traces/tour.rift examples/combat-fx/out/Red-Pass.mp4
python3 -m tools.combat-fx.offline
```

Recording uses FFmpeg. The last command needs Emscripten and builds
`examples/combat-fx/out/Red-Pass.html` with the host, WebAssembly, assets and
a still frame embedded. Open the downloaded HTML in a WebGL-enabled browser.
An attachment preview that disables scripts can only show the still.

The scene uses a single nearest-filtered texture page. [The atlas
baker](../../tools/combat-fx/bake.cpp) draws the sunset, architecture, actors,
icons and lettering offline. The checked-in PNG lets the demo run without
baking anything. The [credits](assets/credits.txt) stay with the example.
