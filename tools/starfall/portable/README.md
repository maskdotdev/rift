# Rift FX

50 procedural pixel effects in six packs. The C++20 headers and the prebuilt WebAssembly modules run independently of a game, UI toolkit, clock and renderer. The optional WebGL 2 path draws an ordered batch in one instanced call. Use the MIT license in this directory when redistributing the kit.

## C++20

Copy `include/` or call `add_subdirectory(Rift-FX-Library)` and link your target to `rift::fx`. See [example.cpp](example.cpp) for a single pack. To choose across packs, use the following pattern.

```cpp
#include <rift/fx/library.hpp>

namespace fx = rift::fx;
namespace lib = fx::library;
std::array<fx::Mark, lib::full_marks> storage;

void render(uint32_t ms) {
    auto cue = lib::cast(lib::Kind::fireball, ms, 27);
    cue.surface = lib::Surface::water;
    cue.source_x = -112;
    cue.source_y = -32;
    const auto pose = lib::sample(storage, cue);
    if (pose.omitted) return;
    // Draw pose.ground(), then the actor, then pose.body() and pose.front().
}
```

Each mark is a rectangle relative to the target's feet, with x to the right and y down. Multiply coordinates and size by the same integer scale, then translate by the target's position. Use straight RGB and alpha for solids, a tinted radial falloff for lights, and preserve painter order. Read the returned spans before reusing their storage. Each independent in-flight sample needs its own buffer.

Use `lib::contact(kind, elapsed_ms, seed)` for an event received after contact. The catalog has impact, decay and end times in milliseconds. Continuously sample loops while they're wanted and stop on removal. One-shots finish with an empty pose. Use a stable seed per target. Source coordinates lie in −192…192 art pixels, the aim point is (0, −22), and mirroring reflects the input and output together. Override `cue.palette` with six RGB colors from the rim through the highlight. Intensity runs from 0 to 255. Choose none, water, stone, meadow or snow for the surface. A host can apply `lib::response(cue)` to its own lights, foliage and actors. The leading projectile's location is available from `lib::projectiles::position(cue)`.

A 1,024-mark span holds a full effect. A span of 144…1,023 or a budget of `{.marks = 144}` selects a compact pose. Too little room for an active effect or invalid inputs give an omitted sample with no visible geometry. Use the particle allowance to trim decorative particles. No sampler retains state or allocates storage. Compile without fast math and with floating-point contraction off for exact cross-host comparisons.

| Pack | Include under rift/fx/ | Browser IDs |
|---|---|---|
| Combat | library/combat.hpp | slash, impact, critical, block, dodge, heal, miss |
| Elemental | elemental.hpp | inferno, thunder, glacier, venom, radiance, eclipse, tide, rupture, cyclone |
| Projectiles | projectiles.hpp | arrow, fireball, missile, lance, chain, disc, volley, meteor, blink |
| Environment | environment.hpp | rain, storm, snow, fog, wind, waterfall, fireflies, petals, aurora |
| Status | status.hpp | ward, burning, frozen, stun, bleed, regen, haste, bind, suspend |
| Rewards | rewards.hpp | level, beacon, rarity, forge, coins, xp, revive |

Each pack supplies `lib::<pack>::sample` with the same arguments. For a weather field, place a 320 × 144 art-pixel cell at its bottom center and leave room for splashes and light spill.

## Browser and TypeScript

Serve `web/rift-fx.mjs` with `web/rift-fx.wasm` or pass the URL of just one pack. Declarations are provided. A loaded module uses one fixed 64 KiB Wasm memory. Keep one instance per independent stream.

```js
import { loadFX } from './web/rift-fx.mjs';
import { createBatch } from './web/batch.mjs';

const fx = await loadFX(); // Or loadFX('./web/rift-fx-elemental.wasm')
const gl = document.querySelector('canvas').getContext('webgl2', {
  alpha: true, premultipliedAlpha: true, antialias: false
});
const batch = createBatch(gl);
const options = { surface: 'water' };
function frame(ageMs) {
  gl.clear(gl.COLOR_BUFFER_BIT);
  batch.begin();
  fx.sample('glacier', ageMs, 17, options);
  batch.add(fx, 320, 230, 2);
  batch.draw();
}
frame(620);
// Call batch.dispose() when the pass is no longer needed.
```

Use integer ages and seeds (0…4,294,967,295). `fx.contact` accepts time since impact. `fx.info(id)` gives timing and `fx.effects` lists available entries. Input errors throw and invalidate the previous sample. Check `fx.omitted` before consuming a sample manually. Read `fx.light`, `fx.gust`, `fx.lift` and the nullable projectile coordinates before resampling. To use your own renderer, call `fx.each('all', callback)`, select a layer, or consume the first `fx.count * 12` bytes in `fx.bytes`. The borrowed buffer is little-endian, with two signed 16-bit coordinates, four bytes for width, height, opacity and light flag, then one 32-bit RGB color. Treat the buffer as read-only.

Add as many effects as fit between begin and draw. Each add copies the current pose, so the sampler can be reused immediately. An invalid transform, omitted sample or overflow invalidates the whole batch. The default 12,288 slots reserve 192 KiB each in JS and a vertex buffer. Supply a smaller capacity for smaller workloads. Transforms take an integer origin in −8192…8191 and scale from 1 to 16. Use a dedicated context or rebind engine state around the pass. It draws over the bound framebuffer using premultiplied blending. Recreate the pass after context loss.

## Optional recorded playback

Use this for a repeated visual with a known palette, surface, trajectory and seed. Each clip stores the marks for a single pass. It does not retain a Wasm instance, actor or texture. The same packet can be placed on many actors and scaled at draw time.

```js
import { bakeClip } from './web/clip.mjs';

// During loading or in a worker responsible for drawing
const ward = bakeClip(fx, 'ward', { fps: 30, seed: 29, maxBytes: 500000 });
batch.begin();
batch.add(ward.at(550), 320, 230, 2);
batch.draw();
```

`clip.at(ms)` reuses a pose. It wraps for loops and returns null after a one-shot ends. Treat `pose.words` as read-only. A different input or detail tier needs a different clip. For adjustable source positions and effects used once, call the sampler directly.

For incremental preparation, use `prepareClip` with the same arguments. Each `next()` prepares one frame and yields the number completed. The final call returns the complete clip with `done` true. Run these steps on your own loading schedule. Keep live drawing on the sampler until the clip is ready. A rejected pose or byte limit throws before publication. The default mark budget is 4 MiB per clip. It excludes JavaScript objects and typed array headers. Use `clip.bytes` to account for the payload, release references when leaving the scene, and set a total budget in the host.

## Local checks

```sh
cmake -S . -B out -DCMAKE_BUILD_TYPE=Release
cmake --build out
ctest --test-dir out --output-on-failure
python3 -m http.server 8000 --bind 127.0.0.1
```

Open [the browser checks](http://127.0.0.1:8000/browser.html) with the tab visible. The [clip checks](http://127.0.0.1:8000/clips.html) compare direct and recorded pixels. The first test reads pixels and reports timings for 1, 6 and 64 instances. With Node installed, CTest on little-endian systems also compares the seven modules against the native reference. To time sampling alone, run `node tests/fx-library/web-bench.mjs web`. To compare sampling with cached pose lookup at the same ticks, run `node tests/fx-library/cache-bench.mjs web`. To rebuild the modules with an activated Emscripten SDK, run `python3 web/build.py` or pass selected pack names. The prebuilt modules need no SDK.
