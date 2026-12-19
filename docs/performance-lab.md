# Performance Lab

Run `./rift lab` from the repository root. The [lab project](../examples/lab)
uses the same C++ frame builder, input routing and SDL presenter as the game.
All three scenes use one texture page.

| Action | Keyboard | Pointer, touch or controller |
| --- | --- | --- |
| Change experiment | **1**, **2**, **3** | Select Orbit, Vault or Loom |
| Change workload | Arrows, then Enter | Select one of the three presets |
| Freeze or resume | **4** | Pause or Resume |
| Advance by 16 ms | **5** while paused | Step |
| Explore Vault | Arrows, then Enter | Drag, use the wheel, select a slot or jump to First, Middle or Last |

Use the D-pad or left stick to move focus and the south face button to activate.
Each experiment remembers its own load. Pause to see the exact scene time
and compare the same animation pose across loads. A jump, scroll or selection
in Vault pauses motion so you can inspect a particular row.

## Three experiments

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

## Phone layouts

| Orbit · iOS Simulator | Vault · Android emulator | Loom · iOS Simulator |
| --- | --- | --- |
| ![Orbit wraps around the eclipse above the load controls](evidence/lab-orbit.webp) | ![The millionth slot selected with 24 slots in view](evidence/lab-vault.webp) | ![Loom showing 512 clip groups and 515 batches](evidence/lab-loom.webp) |

These local touch previews show an iPhone 17 Pro Simulator and an emulated
Pixel 8. In the Android run, selecting the final slot in landscape and rotating
back to portrait kept it selected as the grid changed from seven to four
columns. Use the counters to inspect a run. Physical phones need their own
performance measurements.

## Measure it

```sh
./rift bench --lab --samples 5000 > cpu.json
./rift bench --lab --renderer --samples 500 > renderer.json
```

Build output goes to stderr. Each JSON document reports one pass through all
nine presets. Sample counts are per preset, in the range 100–100,000. Add
`--budget-us 1000` to fail if any CPU build p99 exceeds 1 ms. Choose the
threshold for your own machine. A missed budget still emits the report and
exits with status 1. The default has no wall-time threshold.

### Local results

Measured on 18 December 2026 with an Apple M5 Pro, macOS 26.7.2 arm64,
Apple Clang 21.0.0.21000401, SDL 3.4.20 and Metal in Release mode. Times are in
**microseconds**. Each CPU column uses 5,000 samples per preset.
The final two use a separate 500-sample offscreen run.

| Workload | CPU p50 | CPU p95 | CPU p99 | Build through readback p99 | SDL draws |
| --- | ---: | ---: | ---: | ---: | ---: |
| Orbit · 256 sprites | 29.04 | 29.58 | 34.62 | 463.21 | 3 |
| Orbit · 1,024 sprites | 51.67 | 54.75 | 66.71 | 434.38 | 3 |
| Orbit · 4,096 sprites | 156.92 | 175.62 | 191.25 | 845.33 | 5 |
| Vault · 1,000 slots | 25.08 | 31.38 | 45.33 | 323.58 | 4 |
| Vault · 100,000 slots | 26.04 | 31.50 | 33.46 | 329.38 | 4 |
| Vault · 1,000,000 slots | 26.00 | 31.62 | 33.46 | 332.75 | 4 |
| Loom · 1 clip | 104.88 | 111.08 | 122.33 | 818.96 | 7 |
| Loom · 64 clips | 107.50 | 114.08 | 125.08 | 964.58 | 67 |
| Loom · 512 clips | 109.83 | 116.75 | 131.88 | 1007.38 | 515 |

All nine CPU presets recorded zero ordinary C++ allocations during the test.
The app occupied 2,065,088 bytes (1.97 MiB) across all presets.
Vault kept the same 61–71 controls as the catalogue grew by a factor of
1,000. Loom's mesh stayed at 8,192 patches while the full frame went from
7 to 515 SDL draws. Compare runs on the same hardware under similar load.

[CPU JSON](evidence/lab-cpu.json) · [Renderer JSON](evidence/lab-renderer.json) ·
[Benchmark source](../tests/lab_bench.cpp)

A separate [900,000-frame CPU run](evidence/lab-stress.json) at the maximum
sample count completed every preset without a rejected frame or a counted
allocation. Reproduce it with `./rift bench --lab --samples 100000`.

### What the numbers include

* The **interactive** graph shows up to 120 successful `App::render` durations.
  The rolling p95 sets the scale. Gold bars hit the top of the graph. Quads and
  batches describe the last published frame. Changing scenes, load, display scale
  or viewport resets the window on the next valid layout. A paused scene keeps
  its last samples. When there are no samples the footer shows storage and
  capacity limits.
* The **benchmark** starts each preset from a fresh model at 1280×720. Vault
  starts halfway through its catalogue. One initial layout and 120 warmup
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

With FFmpeg and its libx264 encoder on PATH, this writes a new 18-second,
1920×1080 H.264 movie. The [cue list](../tools/lab/reel.cpp) activates the
lab's actual controls and sends rendered pixels straight to the encoder.
The animation uses 60 equally spaced poses per second. The CPU chart samples
actual builds while recording. Use the benchmark for performance comparisons.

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

The [saved state](../examples/lab/model.cpp) carries scene, per-scene loads,
time, pause, scroll anchor and selection across a live code replacement.
The timing history starts fresh. Deterministic probes and `dev --headless`
sessions omit clock sampling and report `build_p95_ns` as `null`. The live
test below compares a manually stepped frame to an independent replay, then
reloads the project with controller focus on the last slot.

```sh
./rift check --project examples/lab --sanitize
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
