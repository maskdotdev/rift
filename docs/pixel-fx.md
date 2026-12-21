# Procedural pixel effects

[Spellwell](../examples/pixel-fx) is a standalone Rift project. Run it from the
repository root with `./rift play --project examples/pixel-fx`. Press 1–3 to
cast, 4 to pause and 5 to step. Tap a timeline segment for a held pose.
The [example guide](../examples/pixel-fx/README.md) covers the other controls.

For melee hits, blocks, evasions and healing, see the optional
[Combat FX pack](combat-fx.md). Both samplers return the same layered marks.

![Three Spellwell casts at the same scale](evidence/pixel-fx/court.webp)

## Use it in another project

The sampler is opt-in C++20. A game can include `<rift/fx.hpp>` and consume the
integer rectangles with its own renderer. There are no host calls, assets,
hidden clocks or Rift UI dependencies in the sampler. Add `<rift/fx/draw.hpp>`
for the Rift adapter. A project built with `./rift` already sees the headers.
An installed SDK consumer can link `rift::rift` through `find_package(Rift CONFIG)`.

Keep a buffer in the owning application or render context. Pass elapsed **game
milliseconds** since the event and a stable event seed. Draw each result before
reusing the buffer. The sample and its layer spans borrow the buffer. A single
buffer can service multiple sequential draws in one frame.

```cpp
#include <rift/fx.hpp>
#include <rift/fx/draw.hpp>

namespace fx = rift::fx;
struct Spells {
    fx::Buffer<4096> scratch;

    void strike(rift::Ui& ui, rift::Point foot, float scale, rift::Image glow,
                uint32_t age_ms, uint32_t seed) {
        auto cue = fx::cast(fx::Kind::storm, age_ms, seed);
        cue.palette = fx::jade;
        cue.source_x = -46;
        cue.source_y = -91;
        auto hit = scratch.sample(cue, {.particles = 72, .marks = 3500});
        if (hit.omitted) {
            return;
        }
        const fx::Grid pixels{foot, 2, scale};
        fx::draw(ui, hit.ground(), pixels, glow);
        // Insert a target sprite here.
        fx::draw(ui, hit.body(), pixels, glow);
        fx::draw(ui, hit.front(), pixels, glow);
    }
};
```

Call this inside normal frame composition. Use the viewport's scale, a
logical anchor and an integer physical pixel size. The adapter snaps the
anchor once. Coordinates in each mark are art pixels relative to contact,
with positive Y down. A mark holds RGB, straight alpha, width, height and a
flag for radial light. Pass a white falloff image on the same atlas as the
UI white pixel to keep one batch. Omit it for hard pixels only. The spells
do not need the Spellwell atlas or any baked animation.

For a cooldown, level-up or damage cue, use the smaller pulse path. Its
32-mark array takes **384 bytes** on the measured ABI. This is also how
Spellwell accents the active spell icon. The [installed consumer](../tests/pixel-fx/consumer/hud.cpp)
builds an independent, actionable HUD control without SDL or project assets.

<!-- snippet: pulse -->
```cpp
#include <rift/fx/pulse.hpp>
#include <rift/fx/draw.hpp>

std::array<rift::fx::Mark, 32> marks;
auto accent = rift::fx::pulse(marks, {.age_ms = age_ms, .seed = event_id,
                                      .palette = rift::fx::jade, .radius = 18});
const rift::fx::Grid grid{icon.center(), 1, viewport.scale};
rift::fx::draw(ui, accent.ground(), grid, glow);
// Draw the ability icon here.
rift::fx::draw(ui, accent.front(), grid, glow);
```

Pass an age of 464 ms or more for an inactive pulse. No particle state needs
serialization. The app saves seven bounded words for spell, age, seed, palette,
load, pause and HUD visibility. It restores a validated model in one assignment.
A different project can derive age from its own replay or server event clock.

## Timing, shape and limits

| Recipe | Impact (ms) | Decay (ms) | End (ms) | Motion |
|---|---:|---:|---:|---|
| Firebloom | 420 | 900 | 2,200 | Inward seal, flash, rising flame ribbons, drifting smoke and sparks |
| Skybreak | 480 | 960 | 1,820 | Descending leader, forked trunk, two restrikes, ground arcs |
| Starfall | 580 | 1,770 | 2,400 | Growing vortex, opposing orbits, closing star |
| Embers | | | Continuous | Closed 2,400 ms updrafts with independent phase and drift |

`fx::timing` and `fx::phase` expose the same thresholds the painter uses.
One-shot cues are empty at and after their end. To repeat a spell, wrap its
age in the caller. `fx::noise(seed, index)` addresses each trajectory directly.
The periodic `wave` and `cosine` helpers take 1,024 ticks per turn. The engine
samples age directly, including on a backward seek. Replay checks compare
geometry and pixels on the same build. Different GPU backends can blend or
sample textures differently.

- A 224 × 176 indexed tile holds overlapping silhouettes. Its touched rows
  are cleared on reuse. Equal horizontal runs merge vertically, including
  translucent smoke. Painting the same part of a flame multiple times cannot
  consume extra quads. The storm source is clamped to X in −95…95 and Y in
  −140…−14. Shapes are clipped to the tile.
- `Budget::marks` limits output to the lesser of the supplied count and
  buffer capacity. A central silhouette which cannot fit yields an empty
  sample with `omitted` set. After the body, each optional particle is admitted
  with all of its marks or refused. The first refusal ends admission, so a
  tighter budget yields a stable prefix. `dropped` counts refused particles.
- `Budget::particles` counts individual motes, orbiters and shower sparks.
  Stroke segments, painted flame ribbons, smoke shapes and light masks
  count toward marks. Set `Cue::count` for embers. The sampler caps any request
  at 8,192 particles, even if the input is UINT32_MAX.
- Each mark costs at most one Rift quad. Reserve the frame budget across
  all emitters before submitting. Spellwell gives ambient marks 4,864 and
  the active cast 5,376, with 2,048 left for scenery, controls and HUD FX
  out of 12,288. Ambient admission is capped at 4,096. Overcommitting Rift's
  own frame bank still rejects the whole transaction.

## Measured performance

The 2026-12-18 runs used an Apple M5 Pro with 48 GB of memory on macOS
26.7.2 arm64, AppleClang 21.0.0.21000401, Release, SDL 3.4.20 and Metal. The
court renders at 1,280 × 720 with seed 41, normal colors, the caster, terrain,
both braziers and the complete HUD. Each workload warms up for one loop of
150 frames, then advances 16 ms per frame. The CPU run measures 12,000
frames per workload in each of two passes. The renderer measures 1,500
frames per workload and repeats with 3,000.

The four timing columns give **p50 / p95 / p99 in microseconds**, nearest
rank. Requested counts refer to ambient embers. Peaks include the active
spell and HUD. Every measured scene used **one Rift batch**. SDL submits
large batches in bounded chunks.

| Spell | Requested | Peak particles | Peak quads | SDL draws | Sample | Frame build | Submit | Through readback |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Firebloom | 64 | 222 | 2,264 | 1–2 | 9.0 / 61.4 / 69.5 | 16.2 / 83.4 / 91.2 | 58.1 / 128.8 / 148.1 | 314.8 / 663.8 / 829.3 |
| Firebloom | 2,048 | 2,206 | 4,466 | 2–3 | 34.1 / 87.2 / 94.8 | 61.3 / 128.7 / 138.6 | 153.8 / 223.8 / 278.5 | 401.3 / 542.8 / 805.8 |
| Firebloom | 16,384 | 4,254 | 6,725 | 3–4 | 60.7 / 115.6 / 128.5 | 110.8 / 181.1 / 226.8 | 259.1 / 326.2 / 351.1 | 584.8 / 715.0 / 836.6 |
| Skybreak | 64 | 186 | 2,197 | 1–2 | 2.8 / 61.7 / 75.2 | 9.0 / 84.8 / 98.0 | 50.5 / 122.8 / 150.4 | 408.8 / 781.2 / 923.0 |
| Skybreak | 2,048 | 2,170 | 4,399 | 2–3 | 27.8 / 89.3 / 102.8 | 54.4 / 133.2 / 147.3 | 215.3 / 335.0 / 390.1 | 867.8 / 1180.5 / 1407.5 |
| Skybreak | 16,384 | 4,218 | 6,658 | 3–4 | 54.1 / 119.4 / 139.9 | 101.4 / 181.5 / 197.7 | 262.2 / 336.9 / 347.1 | 565.0 / 684.6 / 828.0 |
| Starfall | 64 | 178 | 3,397 | 1–2 | 101.7 / 121.0 / 145.8 | 129.6 / 153.5 / 195.2 | 141.8 / 174.0 / 191.5 | 380.2 / 468.4 / 581.2 |
| Starfall | 2,048 | 2,162 | 5,599 | 2–3 | 126.2 / 146.7 / 181.8 | 174.2 / 199.2 / 258.8 | 244.5 / 281.6 / 299.6 | 556.3 / 952.6 / 1042.6 |
| Starfall | 16,384 | 4,210 | 7,856 | 3–4 | 151.7 / 172.5 / 219.5 | 219.4 / 245.2 / 290.5 | 345.9 / 399.4 / 438.6 | 744.8 / 1096.6 / 1296.0 |

- **Sample** times the three samplers together in a separate CPU pass.
  **Frame build** includes game advancement, the same effects, HUD, scenery,
  layout and Rift composition. It ends before SDL. These columns overlap.
- **Submit** times a clear, the production SDL presenter and flush to a
  texture. **Through readback** measures from the same start through a
  blocking one-pixel read and release. The latter includes synchronization,
  a CPU copy and surface management. Neither measurement isolates GPU time.
  There is no swap, display pacing, input latency or physical phone timing.
  The MP4 is a deterministic trace rendered at a chosen cadence.
- The maximum workload p99 for the entire build through readback was
  **1.526 ms** in the first pass and **1.514 ms** in the repeat. Per-workload
  readback tails varied. For example, Skybreak at 2,048 requests measured
  1.407 ms renderer p99 on the first pass, higher than its overload case.
  The longest observed whole frame including readback was 2.544 ms.
- The ordinary C++ `new` and `new[]` counter read zero across sampling
  and frame builds. SDL's allocation hooks recorded zero malloc, calloc
  or realloc requests in 40,500 measured submit calls and ten requests
  per forced readback. Those counters do not cover arbitrary OS or driver
  allocations. Setup, texture upload, log output and PNG encoding are outside
  timing.
- On this ABI a mark takes 12 bytes. The app's fixed FX buffer is 105,344
  bytes and the complete App is 1,742,448 bytes including the 1,637,064-byte
  Rift UI. A presenter takes 311,308 bytes. The example's RGBA atlas is
  10 MiB and the offscreen RGBA target is 3,686,400 bytes before driver
  overhead. Peak process RSS was 8,503,296 bytes for CPU and 134,594,560
  bytes for the first Metal run, including the benchmark's own storage.

The raw [CPU](evidence/pixel-fx/cpu.json), [Metal](evidence/pixel-fx/renderer.json)
and [second Metal](evidence/pixel-fx/repeat.json) reports include maxima,
counts, ranges and per-phase build times. The full-resolution
[fire](evidence/pixel-fx/fire.webp), [lightning](evidence/pixel-fx/storm.webp),
[portal](evidence/pixel-fx/gate.webp) and [overload](evidence/pixel-fx/overload.webp)
frames are lossless captures from a separate Metal run. The three-panel
image at the top uses crops of actual HUD-hidden trace captures.

## Replay and limits

- The [full seed sweep](evidence/pixel-fx/seeds.json) sampled each of the
  1,000 selectable seeds every 16 ms through the 2,400 ms loop. All 450,000
  spell frames retained their bodies and optional spell particles, including
  with 16,384 ambient requests. Each frame refused exactly 12,288 ambient
  requests. The combined high was 7,489 effect marks. A separate 900-frame
  render test reached 7,877 complete scene quads with all 13 controls retained.
- The software renderer compares 36 poses across 390 × 720, 760 × 560 and
  1,280 × 720. It checks exact pixels after pausing, a visible difference after
  changing seed and exact restoration through partitioned time steps. Unit
  checks cover fractional scale, cutouts, invalid reload state, empty budgets,
  ordered degradation, extreme inputs and a rejected UI frame.
- A [live host test](evidence/pixel-fx/reload.json) holds a stressed jade
  strike at 652 ms, verifies a fresh trace capture against it, changes the
  palette implementation in a disposable project and swaps the module. A
  mismatched schema is rejected and the edited pixels survive. Restoring the
  original source recovers the exact PNG. Focus survives the reload and a
  press held over a swap is cancelled. The PID stays constant.
- The [offline browser run](evidence/pixel-fx/web.json) drives the exported
  WebAssembly client using keyboard and touch with networking disabled.
  It verifies moving time, a frozen single step, palette and seed, pressure,
  both phone orientations and restoring the HUD. See the [portrait frame](evidence/pixel-fx/portrait.webp).

## Reproduce from the Rift root

Use a C++20 compiler, Ninja, CMake and SDL3. Only the reel needs FFmpeg.
These checks are isolated from the Performance Lab. They add no targets to
the default build.

```sh
p=examples/pixel-fx
out=$p/out
b=$out/profile
./rift check --project "$p"
./rift check --sanitize --project "$p"
./rift inspect --project "$p"
./rift replay "$p/traces/budget.rift" --project "$p"
./rift capture "$out/fire.png" --project "$p" --size 1280x720
./rift record "$p/traces/tour.rift" "$out/Spellwell.mp4" --project "$p" --size 1920x1080 --fps 60
python3 tests/pixel-fx/reload.py

cmake -S tests/pixel-fx -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$b"
ctest --test-dir "$b" --output-on-failure
"$b/fx_soak" 1000 > "$out/seeds.json"
"$b/fx_cpu" 12000 1000 > "$out/cpu.json"
"$b/fx_renderer" 1500 > "$out/renderer.json"
"$b/fx_renderer" 3000 > "$out/repeat.json"
python3 tests/pixel-fx/report.py "$out/cpu.json" "$out/renderer.json"
mkdir -p "$out/frames"
"$b/fx_renderer" --capture "$out/frames"
"$b/fx_bake" "$out/rebaked.png"
```

The second CPU argument is an optional whole-scene p99 ceiling in µs for a
known machine. Omit it when profiling another host. The renderer requires
a working video driver and reports which backend ran. Set `-DRIFT_SDL=OFF`
in a separate build directory for only the CPU checks. For ASan and UBSan,
configure with `-DCMAKE_BUILD_TYPE=Debug -DRIFT_SANITIZE=ON` and run CTest.
The seed test in CTest samples three seeds for speed. The explicit command
above checks all 1,000.

Build the installed consumer and the optional offline file separately.
The file uses the existing offline bundler on this project's normal web
export. The browser check requires Playwright with Chromium and the web
export requires a configured Emscripten toolchain.

```sh
cmake -S . -B "$out/sdk" -G Ninja -DCMAKE_BUILD_TYPE=Release -DRIFT_TESTS=OFF
cmake --build "$out/sdk"
cmake --install "$out/sdk" --prefix "$PWD/$out/prefix"
cmake -S tests/pixel-fx/consumer -B "$out/consumer" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$PWD/$out/prefix"
cmake --build "$out/consumer"
ctest --test-dir "$out/consumer" --output-on-failure

./rift export web --project "$p"
./rift verify web --project "$p"
python3 - <<'PY'
from pathlib import Path
from tools.lab.standalone import bundle
out = Path("examples/pixel-fx/out")
(out / "Spellwell.html").write_text(bundle(out / "packages/web"), encoding="utf-8")
PY
python3 tests/pixel-fx/web.py "$out/Spellwell.html" "$out/browser"
```
