# Performance Lab

Run `./rift lab` from the repository root. The [lab project](../examples/lab)
uses the same C++ frame builder, input routing and SDL presenter as the game.
All six scenes share one texture page. The lower left shows **FPS** once the
host has presented frames for half a second. Try **7**, select **196**, then
switch from **Midnight** to **Sunrise** as the trains round the corners.

| Action | Keyboard | Pointer, touch or controller |
| --- | --- | --- |
| Change experiment | **1**, **2**, **3** | Select Orbit, Vault or Loom |
| Change experiment | **6**, **7**, **8** | Select Pond, City or Flare |
| Change workload | Arrows, then Enter | Select one of the three presets |
| Change style | Arrows, then Enter | Select either option below the workload in Pond, City or Flare |
| Freeze or resume | **4** | Pause or Resume |
| Advance by 16 ms | **5** while paused | Step |
| Explore Vault | Arrows, then Enter | Drag, use the wheel, select a slot or jump to First, Middle or Last |

Use the D-pad or left stick to move focus and the south face button to activate.
Each experiment remembers its load and style. Pause to see the exact scene time
and compare the same animation pose across loads. A jump, scroll or selection
in Vault pauses motion so you can inspect a particular row.

## Six experiments

**[Orbit](../examples/lab/orbit.cpp)** sorts 256, 1,024 or 4,096 sprites by
depth on each frame. A 128 KiB table stores initial conditions. Twenty shared
rotation speeds reduce the work per particle. The eclipsing body shares the
sort with the moving particles. The star field, guide rings and glows add
geometry outside that count. Watch the inner ring cross in front of the disk.

**[Vault](../examples/lab/vault.cpp)** has 1,000, 100,000 or 1,000,000 logical
slots. The catalogue is synthetic. Each item's art, quantity and accent derive
from its index. The grid computes the visible range before looking up any cells.
At 1280×720 it shows ten columns and six full rows, with up to one extra row
during a scroll. A clipped sliver cannot receive a tap. Try selecting slot
1,000,000 and resizing the window.

**[Loom](../examples/lab/loom.cpp)** draws 64 ribbons of 128 patches each.
Switch between 1, 64 and 512 groups at a fixed pose. Two alternating enclosing
clip rectangles force batch boundaries without cutting into the ribbons.
The [pixel test](../tests/lab_pixels.cpp) compares the scene byte for byte at
four time points and three sizes with SDL's software renderer. It excludes the
changing controls and counters. Each SDL geometry call carries up to 2,048
quads, so a single large batch can still require several draws.

**[Pond](../examples/lab/pond.cpp)** animates 8, 32 or 96 koi. Twelve linked
segments carry each fish's markings, fins and forked tail through a turn.
Select **Feed koi** to pull the school toward the ripples. Switch back to
**Free swim** to spread the fish out among the lilies.

**[City](../examples/lab/city.cpp)** projects 36, 100 or 196 towers onto an
isometric grid. Distant roofs draw first, then nearby towers occlude them.
Follow the two six-car trains along the elevated track. Select **Sunrise** to
watch the sky, windows and streets change color together.

**[Flare](../examples/lab/flare.cpp)** divides 256, 1,024 or 3,072 sparks
between five shells. Each streak connects two points on a falling spark's path.
Switch from **Cascade** to **Finale** to turn the bursts into concentric rings.
Look for the reflections breaking up on the lake.

Style changes animate over 1.2 seconds. Switch styles while paused to compare
the endpoints at the same instant. The pixel tests check each scene at three
sizes, verifying that the same pose reproduces exactly and that time and
style each change the picture independently.

## Phone layouts

| Orbit | Vault | Loom |
| --- | --- | --- |
| ![Orbit wraps around the eclipse above the load controls](evidence/lab-orbit.webp) | ![Vault with the millionth slot selected](evidence/lab-vault.webp) | ![Loom showing 512 clip groups and 515 batches](evidence/lab-loom.webp) |
| **Pond** | **City** | **Flare** |
| ![Koi gathering to feed](evidence/lab-pond.webp) | ![Sunrise over the city](evidence/lab-city.webp) | ![Finale reflecting off the lake](evidence/lab-flare.webp) |

The [browser test](../tools/web_smoke.py) captured these touch layouts in
Chromium at 390×844 with networking disabled. It also rotates the viewport
and checks that the millionth slot stays selected. The counters reflect that
browser session. Physical phones need their own performance measurements.

## Measure it

```sh
./rift bench --lab --samples 5000 > cpu.json
./rift bench --lab --renderer --samples 500 > renderer.json
```

Build output goes to stderr. Each JSON document reports one pass through all
18 presets. Sample counts are per preset, in the range 100–100,000. Add
`--budget-us 1000` to fail if any CPU build p99 exceeds 1 ms. Choose the
threshold for your own machine. A missed budget still emits the report and
exits with status 1. The default has no wall-time threshold.

### Local results

Measured on 19 December 2026 with an Apple M5 Pro, macOS 26.7.2 arm64,
Apple Clang 21.0.0.21000401, SDL 3.4.20 and Metal in Release mode. Times are in
**microseconds**. Each CPU column uses 5,000 samples per preset.
The final two use a separate 500-sample offscreen run.

| Workload | CPU p50 | CPU p95 | CPU p99 | Build through readback p99 | SDL draws |
| --- | ---: | ---: | ---: | ---: | ---: |
| Orbit · 256 sprites | 33.71 | 43.75 | 76.17 | 3815.38 | 3 |
| Orbit · 1,024 sprites | 59.50 | 95.58 | 123.00 | 4000.58 | 3 |
| Orbit · 4,096 sprites | 215.04 | 289.83 | 351.67 | 4179.12 | 5 |
| Vault · 1,000 slots | 35.12 | 48.54 | 72.92 | 3916.58 | 4 |
| Vault · 100,000 slots | 35.96 | 42.92 | 107.88 | 1588.83 | 4 |
| Vault · 1,000,000 slots | 32.88 | 43.75 | 69.79 | 1614.58 | 4 |
| Loom · 1 clip | 137.92 | 191.96 | 231.00 | 1971.50 | 7 |
| Loom · 64 clips | 132.79 | 162.38 | 194.29 | 1833.21 | 67 |
| Loom · 512 clips | 158.04 | 219.79 | 332.04 | 4205.42 | 515 |
| Pond · 8 koi | 33.50 | 51.46 | 78.96 | 1665.62 | 3 |
| Pond · 32 koi | 59.42 | 86.12 | 113.00 | 1751.67 | 4 |
| Pond · 96 koi | 97.04 | 133.50 | 167.92 | 2293.96 | 5 |
| City · 36 towers | 30.21 | 46.04 | 70.83 | 1764.42 | 3 |
| City · 100 towers | 58.83 | 108.50 | 143.17 | 2024.96 | 4 |
| City · 196 towers | 98.00 | 153.75 | 205.12 | 4534.12 | 5 |
| Flare · 256 sparks | 44.38 | 66.54 | 91.21 | 3781.62 | 3 |
| Flare · 1,024 sparks | 93.75 | 134.62 | 163.42 | 4164.75 | 4 |
| Flare · 3,072 sparks | 230.62 | 312.12 | 368.25 | 2232.50 | 7 |

All 18 CPU presets recorded zero ordinary C++ allocations during the test.
The app occupied 2,065,144 bytes (1.97 MiB) across all presets.
Vault kept the same 64–74 controls as the catalogue grew by a factor of
1,000. Loom's mesh stayed at 8,192 patches while the full frame went from
7 to 515 SDL draws. Compare runs on the same hardware under similar load.

[CPU JSON](evidence/lab-cpu.json) · [Renderer JSON](evidence/lab-renderer.json) ·
[Benchmark source](../tests/lab_bench.cpp)

A separate [1,800,000-frame CPU run](evidence/lab-stress.json) at the maximum
sample count completed every preset without a rejected frame or a counted
allocation. Reproduce it with `./rift bench --lab --samples 100000`.

### What the numbers include

* **FPS** counts intervals between successful SDL presentations, divided by
  elapsed wall time. The window closes on the first presentation at least
  500 ms after the baseline. Stalls count in full even when the game limits
  its simulation step. Extra layouts between presentations do not add frames.
  A dash means the window is warming up, motion is paused or the session has
  no real-time presentation clock. A new load, style, scene, viewport, pause,
  input cancellation or reload starts a fresh measurement. Display scanout
  and input latency require separate measurements.
* The **CPU build** graph shows up to 120 successful `App::render` durations.
  The rolling p95 sets the scale. Gold bars hit the top of the graph. Quads and
  batches describe the last published frame. Changing scenes, load, style, display scale
  or viewport resets the window on the next valid layout. A paused scene keeps
  its last samples. When there are no samples the footer shows storage and
  capacity limits.
* The **benchmark** starts each preset from a fresh model at 1280×720. Vault
  starts halfway through its catalogue. Pond, City and Flare start in Free swim,
  Midnight and Cascade. One initial layout and 120 warmup
  frames precede sampling. Each measured build advances the model by 16 ms
  and builds the whole frame, including the deterministic footer. Live timing
  and graph updates are disabled. Percentiles use nearest rank. Quads and
  controls are measured ranges. Batches and draws describe the final frame.
* The **CPU pass** checks ordinary global C++ `new` and `new[]` calls across
  warmup and measurement. It fails on any such call. The counter does not
  cover every allocator, SDL, drivers or inspection.
* The **renderer pass** also clears an offscreen target, submits the geometry,
  flushes SDL and reads one pixel back to force completion. `submit` measures
  the clear through the flush. `total_including_readback` starts before the
  build and ends after readback. It includes synchronization and CPU costs.
  Presentation, vsync, scanout and input latency are outside this test.
  Use a real target device to measure delivered frame rate.
* **App storage** is `sizeof(project::App)`. It includes both UI banks, the
  sprite scene, the Orbit table, the timing window and the model. The 2048×512
  RGBA page adds 4 MiB before driver overhead. Host staging, code and static data,
  inspection, benchmark buffers and live reload candidates cost extra.

## Open it offline

With [Emscripten installed](targets.md), make a self-contained HTML file.

```sh
./rift lab --html out/lab.html
```

Open the file in a browser with WebGL enabled. The compiled game, texture
page and fonts travel together. It runs without a server or network connection.
Choose a new file name for each export. To test a copy with networking disabled,
use the [Playwright setup](verification.md) and run the same interactive checks.

```sh
.work/browser/bin/python tools/web_smoke.py --lab --root out/lab.html
```

## Record a tour

```sh
./rift lab --record out/lab.mp4
```

With FFmpeg and its libx264 encoder on PATH, this writes a new 36-second,
1920×1080 H.264 movie. The [cue list](../tools/lab/reel.cpp) activates the
lab's actual controls and sends rendered pixels straight to the encoder.
The animation uses 60 equally spaced poses per second. The CPU chart samples
actual builds while recording. The FPS field shows a dash because this
offscreen render has no live presentations. Use the interactive lab to see live FPS.

## Change, replay and verify

```sh
./rift dev --project examples/lab
```

From another terminal, select the last slot and inspect the running instance.

```sh
./rift live tap scene.vault --project examples/lab --target desktop
./rift live tap vault.last --project examples/lab --target desktop
./rift live tap slot.1000000 --project examples/lab --target desktop
./rift live inspect --project examples/lab --target desktop
```

After saving a change in [vault.cpp](../examples/lab/vault.cpp), wait for
the preview to [show the edit](agents.md#wait-for-a-save) before capturing it.

```sh
./rift live sync --project examples/lab --target desktop &&
  ./rift live capture out/edited-vault.png --project examples/lab --target desktop
```

The [saved state](../examples/lab/model.cpp) carries scene, per-scene loads
and styles, transition progress, time, pause, scroll anchor and selection across
a live code replacement. The timing history starts fresh. Deterministic probes
and `dev --headless` sessions omit clock sampling and report both `fps` and
`build_p95_ns` as `null`. The live test below compares a manually stepped frame to an independent replay, then
reloads the project with controller focus on the last slot.

```sh
./rift check --project examples/lab --sanitize
python3 tests/hot_reload.py --lab
python3 tests/hot_reload.py --lab --headless
python3 tests/lab_report.py
./rift replay examples/lab/traces/scroll.rift --project examples/lab
printf 'tap scene.vault\ntap vault.last\ntap slot.1000000\n' |
  ./rift capture out/vault.png --project examples/lab --size 390x844 --trace -
```

For a browser build, follow the [toolchain setup](targets.md) and
[Playwright setup](verification.md), then run the touch, scroll, keyboard
and rotation checks.

```sh
./rift export web --project examples/lab
./rift verify web --project examples/lab
.work/browser/bin/python tools/web_smoke.py --lab
```

The prebuilt page is ready to use. `./rift bake --lab` regenerates it and
its matching metrics with SDL3 and FreeType. Inputs are the
[original item sheet](../examples/ruins/art/items.png), procedural masks and
[Alegreya and Source Sans 3](../examples/ruins/fonts). Font and SDL terms
travel with the [assets](../examples/lab/assets).
