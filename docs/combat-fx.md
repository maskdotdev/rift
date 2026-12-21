# Rift Combat FX

Use the [C++20 sampler](../include/rift/fx/combat.hpp) on its own, feed its
output into Rift, or load the same recipes from JavaScript. The optional pack
adds no assets or runtime services to a game that does not use it.

[Red Pass](../examples/combat-fx/README.md) is a playable example. Run
`./rift play --project examples/combat-fx`. Choose **Contact** to compare the
seven moves at the instant of impact. The three diamonds switch colors.
**1 FX** cycles between one duel, 16 full-detail hits and 64 compact hits.

![A slash at sunset in Red Pass](evidence/combat-fx/duel.png)

## Choose the start of the clock

Use `cast` for a local animation and `contact` for a hit that has already
happened. The second form skips the wind-up so delayed results never add a
second anticipation. Both accept nonnegative game milliseconds and a stable
32-bit seed. Draw from the current age even when a frame was skipped.

| Move | Distinguishing shape | Contact (ms) | Decay starts (ms) | End (ms) | Life from contact (ms) |
| --- | --- | ---: | ---: | ---: | ---: |
| Slash | Curved blade with a bright moving tip | 124 | 254 | 558 | 434 |
| Impact | Seven short, separating rays | 76 | 173 | 465 | 389 |
| Critical | Two crossing cuts with a second stroke | 146 | 307 | 730 | 584 |
| Block | Faceted shield with a flash at its edge | 130 | 305 | 660 | 530 |
| Dodge | Swept feathers and a receding glint | 88 | 218 | 483 | 395 |
| Heal | A rising cross and turning arcs | 220 | 480 | 1060 | 840 |
| Miss | Broken air trails with an empty center | 67 | 156 | 394 | 327 |

`timing(kind)` returns the three boundaries measured from the beginning of
the cast. `phase(kind, cue.age_ms)` reports gather, impact, decay or done.
At or beyond the exclusive end, sampling returns an empty, successful result.
The sampler never decides damage, collision, blocking, targeting or visibility.

## Place the effect

```cpp
#include <rift/fx/combat.hpp>
#include <rift/fx/draw.hpp>

namespace fx = rift::fx;
namespace combat = fx::combat;

struct HitPainter {
    std::array<fx::Mark, combat::full_marks> scratch;

    void draw(rift::Ui& ui, fx::Grid feet, rift::Image glow, uint32_t elapsed,
              uint32_t seed, bool facing_left) {
        auto cue = combat::contact(combat::Kind::slash, elapsed, seed);
        cue.mirror = facing_left;
        cue.palette = fx::electric;
        const auto s = combat::sample(scratch, cue);
        fx::draw(ui, s.ground(), feet, glow);
        // Draw the target here.
        fx::draw(ui, s.body(), feet, glow);
        fx::draw(ui, s.front(), feet, glow);
    }
};
```

A grid holds the feet in logical coordinates, integer physical pixels per art
pixel, and the viewport scale. A mark is an integer rectangle with 0xRRGGBB
color, 0–255 alpha and a light flag. Y increases down. Most contacts center
22 art pixels above the feet. A radial mask on the same atlas as the white
pixel keeps all three layers in order within a single batch. Omit the mask
to skip soft lights. A custom renderer can read the three spans directly
with just the sampler header. Each span borrows the caller's scratch space
until the next write.

Red Pass applies the hit to the environment in [the scene](../examples/combat-fx/app.cpp).
Contact strength, distance and age control which fallen leaves lift, the
reflected light on the boards and lantern, the camera kick and each actor's
response. Dodge and Miss have no impact kick. Keep the world's own reactions,
occlusion and camera logic in the host. To match the demo, use the same game
time for the cue and the reaction, and place the event at the hit point.

## Keep combat readable under load

The effective mark limit is the smaller of the storage length and
`fx::Budget::marks`. A mark costs at most one Rift quad. Reserve for the rest
of the scene before choosing a tier. Rift rejects the entire candidate frame
if its overall quad capacity is exhausted.

| Available marks | Result | Scratch for one stream on this host |
| ---: | --- | ---: |
| 320 or more | Full silhouette and up to 28 sparks | 3,840 bytes |
| 56–319 | Simplified silhouette and up to 8 sparks | 672 bytes |
| 0–55 | Active cue omitted without writing | 0 bytes written |

`Budget::particles` further caps sparks, including a limit of zero. `dropped`
counts decorations skipped and `omitted` means the cue could not be drawn.
The sampler drops complete sparks, preserving the trajectory of each retained
spark. A completed cue needs no storage. An invalid move is rejected.

For a hit shared by many targets, generate the common shape once. Each call
below changes only the foreground. Draw each result before requesting the
next one. Keep separate buffers for concurrent readers.

<!-- snippet: combat -->
```cpp
std::array<fx::Mark, combat::compact_marks> scratch;
auto cue = combat::contact(combat::Kind::block, 32, 41);
combat::Group hit{scratch, cue};
for (uint32_t target : visible_target_ids) {
    const auto pose = hit.sample(fx::noise(cue.seed, target));
    draw_at_target(target, pose);
}
```

Group only matching age, kind, palette, budget and facing. Use independent
samples when they differ. Red Pass reuses a single 320-mark buffer in every
mode. Neither the sampler nor the demo stores one buffer per target.

## Browser or external project

```sh
python3 -m tools.combat-fx.web.build
python3 -m tools.combat-fx.pack
```

The first command builds `out/combat-fx/web` with Emscripten. The second
also produces `.work/combat-fx/Rift-Combat-FX.zip`. The standalone kit
contains a CMake interface target, headers, a working example, the web module,
TypeScript support, the MIT license and isolated tests. Its build has no
engine or SDL link. The full Rift SDK installs the sampler headers too.

```js
import { loadCombatFX } from './web/rift-combat.mjs';

const fx = await loadCombatFX();
const style = { marks: 56, palette: 'jade', mirror: true };
fx.contact('block', 32, 41, style);
fx.each('all', drawRectangleOrLight);
fx.variant(78);
fx.each('all', drawRectangleOrLight);
```

Load once. Use the same visitor for each frame. It receives
`(x, y, width, height, rgb, alpha, light)`. Finish reading a layer before
resampling. The JS API calls a cast `sample`. `timing(move)` returns the
same boundaries as C++. Pass a URL or bytes to `loadCombatFX` to choose
a different source. [The optional painter adapter](../tools/combat-fx/web/painter.mts)
can prepare reusable sprites on a CPU painter that supplies blend and bloom.

The release module is **26,610 bytes** and the JS interface is **4,117 bytes**.
Gzipped separately at level 9 in Node they total **13,576 bytes**. WebAssembly
imports nothing and uses one fixed 64 KiB linear memory per instance. These
numbers exclude the engine, JS runtime, type declarations, optional painter,
scene art, graphics memory and browser demo.

## Release measurements

Apple M5 Pro, arm64 macOS 26.7.2, 48 GiB RAM, AppleClang 21.0.0.21000401,
CMake Release with contraction disabled. SDL 3.4.20 used an offscreen
Metal target at 1280 × 720. Each of seven moves ran at each load in two
separate processes per measurement path. Each workload warmed up for 160
iterations. Ages visit all 160 milliseconds starting at contact in 17 ms
steps modulo 160, reversing every cycle. This excludes idle time.

Each table cell is the **largest per-move percentile across both runs**.
Values are nearest-rank, with independent maxima in each column. The CPU run
used 11,200 measured iterations per move and load. Sampling times include a
small checksum. Frame build includes the effects, scenery, characters, HUD,
input targets and frame validation. At 16 and 64 the demo draws a grid of
targets instead of the single duel.

| Load | CPU stage | p50 µs | p95 µs | p99 µs |
| --- | --- | ---: | ---: | ---: |
| 1 full | Sample | 1.291 | 1.375 | 1.542 |
| 1 full | Build frame | 6.500 | 6.958 | 19.750 |
| 16 full | Sample independently | 19.458 | 24.083 | 44.500 |
| 16 full | Sample as a group | 4.834 | 5.958 | 16.000 |
| 16 full | Build frame | 33.292 | 48.000 | 72.458 |
| 64 compact | Sample independently | 18.792 | 21.584 | 37.000 |
| 64 compact | Sample as a group | 4.083 | 5.375 | 6.416 |
| 64 compact | Build frame | 27.042 | 31.917 | 57.750 |

For the same move and run, dividing independent p95 by grouped p95 gave
3.33–5.77× at 16 and 3.29–5.99× at 64. Only the sampler benefits from sharing.
The number of marks sent to the renderer stays the same.

The rendering runs used 1,600 measured iterations per move and load.
Submission includes clear, presenter and SDL flush. The total starts before
building the frame and ends after a synchronous one-pixel readback and
surface release. This deliberately stalls for completion. It excludes the
window compositor, display refresh, asset decoding, game logic and networking.

| Load | Offscreen stage | p50 ms | p95 ms | p99 ms |
| --- | --- | ---: | ---: | ---: |
| 1 full | Submit | 0.105 | 0.174 | 0.234 |
| 1 full | Build through readback | 0.454 | 0.854 | 1.823 |
| 16 full | Submit | 0.325 | 0.494 | 0.563 |
| 16 full | Build through readback | 0.747 | 1.088 | 1.280 |
| 64 compact | Submit | 0.338 | 0.521 | 0.661 |
| 64 compact | Build through readback | 0.758 | 1.152 | 1.641 |

Peak frame sizes across the measured windows were 675, 5,296 and 3,907
quads. Every frame used one Rift batch. SDL split it into at most 1, 3 and
2 draws, respectively. No ordinary C++ `new` or `new[]` requests were
observed during the CPU loops. SDL allocator hooks saw zero requests during
measured submissions and ten per forced readback. Neither counter covers
private driver allocations.

The App occupies 1,642,048 bytes including its UI and scratch. The scene
atlas is 95,896 bytes on disk, 1.5 MiB as RGBA8, plus a 3,686,400-byte
offscreen target for the renderer test. Peak process RSS was 8,503,296 bytes
in the CPU test and at most 94,879,744 bytes in the renderer test. RSS
includes the harness, sample arrays and library overhead. These figures
are local development measurements. They do not predict displayed FPS,
production client cost or phone performance.

[CPU run 1](evidence/combat-fx/cpu-1.json) · [CPU run 2](evidence/combat-fx/cpu-2.json) ·
[Metal run 1](evidence/combat-fx/metal-1.json) · [Metal run 2](evidence/combat-fx/metal-2.json)

A separate [Node 26.15.1 run](evidence/combat-fx/node.json) visited every
mark through a JS checksum callback. The largest per-move p99 was 7.542 µs
at one target, 36.250 µs at 16 and 26.792 µs at 64. It uses 960 warmups
and 3,200 measured iterations per case on the same Mac, with peak process
RSS of 71,565,312 bytes. It excludes painting, texture uploads and rendering.

## Verify and rebuild

```sh
./rift check --project examples/combat-fx
./rift check --project examples/combat-fx --sanitize
cmake -S tests/combat-fx -B out/combat-checks -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build out/combat-checks
ctest --test-dir out/combat-checks --output-on-failure
out/combat-checks/combat_soak 128
out/combat-checks/combat_cpu 11200
out/combat-checks/combat_renderer 1600
out/combat-checks/combat_bake out/combat-checks/pass.png

python3 -m tools.combat-fx.web.build
cmake --build out/combat-checks --target combat_reference
out/combat-checks/combat_reference out/combat-checks/poses.bin
node tests/combat-fx/web.mjs out/combat-fx/web out/combat-checks/poses.bin
node tests/combat-fx/web-bench.mjs out/combat-fx/web
```

Pass `-DRIFT_SDL=OFF` for the headless subset. The [seed sweep](evidence/combat-fx/soak.json)
checks 1,113,600 sample pairs over 128 seeds and every millisecond of both
tiers. The parity test compares 1,154,718 marks across 8,714 frames, including
expiry. The software-rendered gate checks pause, replay, mirror and palette
changes across 63 poses. An additional [live reload test](evidence/combat-fx/live.json)
retained focus, canceled held input, rejected an incompatible state and
restored the original pixels.

Red Pass opts into `TextureFilter::nearest` on its single page to keep pixel
edges sharp. Existing pages default to linear filtering. The extra field
changes `TexturePage` layout, so rebuild existing consumers and restart older
live hosts once. The live module protocol is now 5.
