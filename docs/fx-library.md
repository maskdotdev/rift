# Rift FX

Use a spell, an impact or a weather field without owning another simulation. A cue describes one pose at an explicit age. The sampler writes integer rectangles and soft lights into caller-owned storage. A game supplies the clock, ground material, artwork, target positions and rendering order.

![Starfall at the peak of Inferno](evidence/fx-library/starfall.png)

[Play Starfall](../examples/starfall/README.md) to browse all 50 effects. The example uses the same headers and one texture page. Its actors and scenery stay in the example.

## Choose a pack

Include `<rift/fx/library.hpp>` to dispatch every effect through `rift::fx::library::sample`. For one pack, use only its header and the corresponding sampler. The identifiers are also the browser strings. Each pack handles the same cue and budget types.

| Pack | Header under `rift/fx/` | Effects |
|---|---|---|
| Combat | `library/combat.hpp` | slash, impact, critical, block, dodge, heal, miss |
| Elemental | `elemental.hpp` | inferno, thunder, glacier, venom, radiance, eclipse, tide, rupture, cyclone |
| Projectiles | `projectiles.hpp` | arrow, fireball, missile, lance, chain, disc, volley, meteor, blink |
| Environment | `environment.hpp` | rain, storm, snow, fog, wind, waterfall, fireflies, petals, aurora |
| Status | `status.hpp` | ward, burning, frozen, stun, bleed, regen, haste, bind, suspend |
| Rewards | `rewards.hpp` | level, beacon, rarity, forge, coins, xp, revive |

The [catalog](../include/rift/fx/library/catalog.hpp) contains the labels, colors, timing and loop flags. The original [seven-effect API](combat-fx.md) remains available with smaller buffers and shared silhouettes for simultaneous hits. Use [Spellwell](pixel-fx.md) for its continuous ember emitter, gate and longer spell sequences.

## Sample a spell

```cpp
#include <rift/fx/elemental.hpp>

namespace fx = rift::fx;
namespace lib = fx::library;

fx::Sample freeze(std::span<fx::Mark> storage, uint32_t elapsed, uint32_t target_seed) {
    auto cue = lib::contact(lib::Kind::glacier, elapsed, target_seed);
    cue.surface = lib::Surface::water;
    cue.intensity = 220;
    return lib::elemental::sample(storage, cue);
}
```

Use `lib::cast(kind, age_ms, seed)` when timing begins with windup or launch. Use `lib::contact(kind, elapsed_ms, seed)` when the event arrives at impact. For example, fireball lands 615 ms after launch, so `contact(fireball, 35)` selects the same frame as `cast(fireball, 650)`. The game still decides whether a hit happened. Use a stable seed per target.

- One-shots gather, hit, decay and finish. `phase(cue)` reports that state. An expired or zero-intensity cue has an ordinary empty sample, even with no storage.
- Weather and status effects repeat at the catalog's `end_ms`. Pass the actual age, including any delay. Stop sampling on expiry, removal or a scene change.
- Supply six 24-bit RGB stops from rim to highlight with `cue.palette`. Intensity runs from 0 to 255. Apply scale and translation when drawing. Mirroring reflects the entire effect around the target, including the source.
- Place a projectile's source in art pixels relative to the target's feet. Each coordinate is in −192…192. The aim point is (0, −22). `lib::projectiles::position(cue)` reports the leading point during flight and the disc's return.
- Match the material under the target with `none`, `water`, `stone`, `meadow` or `snow`. A water impact ripples, stone chips fly, grass sheds leaves and snow scatters powder. Misses and dodges skip contact debris. Rain can splash on water and snowfall can settle on snow. Weather covers a nominal 320 × 144 art-pixel cell with spill at the edges.
- After accepting a pose, apply `lib::response(cue)` to a local light, vegetation and actor lift. The light is a weight from 0 to 255. Gust and lift are in art pixels. [Starfall's scene](../examples/starfall/app.cpp) shows water reflections, grass bending and two storm flashes.

## Render within a fixed budget

Use a reusable `std::array<fx::Mark, lib::full_marks>` per independent sample. Each mark holds a signed position, dimensions, alpha, a light flag and RGB. The origin is the target's feet with positive y down. Draw `ground()` behind the actor, then `body()` and `front()` above it. Preserve order within each span. Consume these borrowed views before the next write to the buffer.

| Available marks | Result for an active cue | Scratch on the tested ABI |
|---|---|---|
| 1,024 or more | Full pose | 12,288 B |
| 144 through 1,023 | Compact pose with simplified contours and fewer particles | 1,728 B used |
| Fewer than 144 | Entire cue omitted | No marks published |

The smaller of the destination size and `fx::Budget::marks` selects detail. Use `{.marks = 144}` when many actors share the screen. A separate particle allowance reduces decorative emitters, leaving the primary shapes in place. An unknown effect, wrong pack, invalid surface, out-of-range source or non-RGB palette returns `omitted`. Check that flag before publishing. A rejected frame must never leak geometry or input targets. Starfall bounds its 64-instance scene at 9,216 effect quads plus 2,048 for actors and controls, within Rift's 12,288-quad limit.

For Rift, pass each span to `fx::draw(ui, marks, grid, glow)` from `<rift/fx/draw.hpp>`. Supply a white radial mask on the same page as the solid pixel. The grid takes the target in UI coordinates, an integer art-pixel size and the viewport scale. Standalone renderers can tint their own falloff texture or ignore light marks.

## Use it outside Rift

The sampler is header-only C++20. It has no SDL, host, time or filesystem dependency. Installed Rift headers include all six packs. The standalone archive includes a CMake `rift::fx` target, an [example](../tools/starfall/portable/example.cpp), tests, the MIT license, TypeScript declarations and prebuilt modules. The archive contains no example artwork. Build it with an activated Emscripten SDK or the checkout's configured toolchain.

```sh
python3 -m tools.starfall.pack
unzip .work/starfall/Rift-FX-Library.zip -d out/kit
cmake -S out/kit/Rift-FX-Library -B out/kit-check -DCMAKE_BUILD_TYPE=Release
cmake --build out/kit-check
ctest --test-dir out/kit-check --output-on-failure
```

For just the web files use `python3 -m tools.starfall.web.build`. Pass one or more pack names to build a subset. The results go to `out/starfall/web/`. Serve the desired module beside `rift-fx.mjs` or load its bytes. A module uses one fixed 64 KiB WebAssembly memory and has no imports. See the [standalone guide](../tools/starfall/portable/README.md) for byte layout, ownership and error handling.

```js
import { loadFX } from './web/rift-fx.mjs';
import { createBatch } from './web/batch.mjs';

const fx = await loadFX('./web/rift-fx-elemental.wasm');
const batch = createBatch(gl, 6144); // A dedicated WebGL 2 context
const options = { surface: 'water' };

function render(elapsedMs) {
  batch.begin();
  for (let i = 0; i < 6; ++i) {
    fx.contact('glacier', elapsedMs, i + 1, options);
    batch.add(fx, 80 + 144 * i, 220, 1);
  }
  batch.draw();
}
```

Begin a pass after binding and clearing the chosen target. The batch copies the marked layer immediately. It preserves painter order and draws once with premultiplied blending. A rejected transform, omitted pose or overflow invalidates the pass. Restore host state when sharing a context. Dispose of the batch on teardown and recreate it after context loss. For a custom renderer, consume `fx.each`, `fx.words` or `fx.bytes` directly.

For repeated poses with fixed options, [record a clip](../tools/starfall/portable/README.md#optional-recorded-playback) during loading or incrementally at idle. It saves a bounded sequence of mark arrays. Playback allocates no new packets. The optional module can be left out for moving targets and occasional cues. The host controls cache lifetime and the total retained byte budget.

## Verification

```sh
./rift check --project examples/starfall
./rift check --project examples/starfall --sanitize
cmake -S tests/fx-library -B out/fx-checks -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build out/fx-checks
ctest --test-dir out/fx-checks --output-on-failure
out/fx-checks/fx_soak 128
out/fx-checks/fx_cpu 1600
out/fx-checks/fx_renderer 400
python3 -m tools.starfall.web.build
cmake --build out/fx-checks --target fx_reference
out/fx-checks/fx_reference out/fx-checks/poses.bin
node tests/fx-library/web.mjs out/starfall/web out/fx-checks/poses.bin
node tests/fx-library/cache.mjs out/starfall/web
node tests/fx-library/web-bench.mjs out/starfall/web 10000
node tests/fx-library/cache-bench.mjs out/starfall/web
cp tests/fx-library/browser.html tests/fx-library/clips.html out/starfall/
python3 -m http.server 8000 --bind 127.0.0.1 --directory out/starfall
```

Open [the renderer check](http://127.0.0.1:8000/browser.html) and [the clip comparison](http://127.0.0.1:8000/clips.html) in a foreground tab. The native checks also support `-DRIFT_SDL=OFF` for CPU-only use and a separate Debug build with `-DRIFT_SANITIZE=ON`. Use the same floating-point settings as Rift, including disabled contraction, for byte comparisons.

[Release measurements and raw reports](evidence/fx-library/README.md) cover storage, native CPU work, SDL submission, Metal synchronization, JavaScript, WebGL 2 and cached playback.
