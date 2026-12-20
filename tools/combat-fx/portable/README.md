# Rift Combat FX

Seven procedural pixel effects for a C++20 or JavaScript renderer. Supply the
outcome, age, direction and anchor. The sampler produces colored pixel spans and
optional soft lights. No SDL, Rift UI, texture, filesystem, network or clock is
required to sample a move. This kit contains the effects only.

## C++20

Put `include` on your include path or call `add_subdirectory(Rift-Combat-FX)`
and link the interface target `rift::combat`. See [example.cpp](example.cpp)
for a complete two-target example.

```cpp
#include <rift/fx/combat.hpp>

namespace fx = rift::fx;
namespace combat = fx::combat;
std::array<fx::Mark, combat::full_marks> scratch;

void hit(uint32_t elapsed_ms, uint32_t event_seed) {
    auto cue = combat::contact(combat::Kind::block, elapsed_ms, event_seed);
    cue.mirror = true;
    auto marks = combat::sample(scratch, cue);
    // Draw marks.ground(), the target, marks.body(), then marks.front().
}
```

The origin is the target's feet. Positive Y goes down. Center most contacts
about 22 art pixels above the feet. A mark is a rectangle in integer pixels,
with a packed 0xRRGGBB color and independent 0–255 alpha. Tint a white radial
mask for a light mark, or skip it on a solid-only renderer. One layer span
borrows storage until the next write. Use independent storage for simultaneous
readers. Select the compact silhouette with 56 slots (672 bytes on the tested
ABI), or full detail with 320 (3,840 bytes). Smaller active buffers return
`omitted` without changing the destination. Particle limits remove whole
sparks first. Reuse a `combat::Group` for hits with the same age, facing,
color and detail setting. Pass a stable target seed to each call.

## Web

Serve `web/` with your app. For Node, pass bytes read from the adjacent
WebAssembly file instead of a URL. The two runtime files work without a
bundler. Type declarations and an optional painter adapter are included.

```js
import { loadCombatFX } from './web/rift-combat.mjs';

const fx = await loadCombatFX();
fx.contact('slash', 42, 79, { marks: 56, palette: 'jade' });
fx.each('all', (x, y, width, height, rgb, alpha, light) => {
  // Offset from the feet and draw with your renderer.
});
```

Use `fx.variant(seed)` to keep the pose and change the sparks. Reuse a visitor
for the hot path. Finish each layer before sampling again. Available layers
are `ground`, `body`, `front` and `all`. Runtime memory is fixed at one 64 KiB
WebAssembly page per instance, excluding module, JS and renderer overhead.

## Time and color

Use C++ `cast` or JS `sample` for a wind-up. Use `contact` when the outcome
has arrived. Contact age zero is the impact frame. Use nonnegative game
milliseconds and a 32-bit unsigned seed. Expired samples are empty. The timing
API supplies the impact time, decay start and exclusive end for each move.

| Move | Impact (ms) | Decay (ms) | End (ms) | Remaining after contact (ms) |
| --- | ---: | ---: | ---: | ---: |
| slash | 124 | 254 | 558 | 434 |
| impact | 76 | 173 | 465 | 389 |
| critical | 146 | 307 | 730 | 584 |
| block | 130 | 305 | 660 | 530 |
| dodge | 88 | 218 | 483 | 395 |
| heal | 220 | 480 | 1060 | 840 |
| miss | 67 | 156 | 394 | 327 |

Choose `native`, `jade`, `rose`, `solar`, `electric` or `violet`.
C++ also accepts your own six-stop RGB palette. Use strict floating point and
disable fused multiply-add contraction for matching native and WebAssembly runs.

## Verify locally

```sh
cmake -S . -B out -DCMAKE_BUILD_TYPE=Release
cmake --build out --config Release
ctest --test-dir out -C Release --output-on-failure
```

CMake runs the C++ example, boundary checks and a seed sweep. With Node on
PATH it also compares every millisecond of both detail levels to the bundled
WebAssembly. To rebuild the module, activate Emscripten and run
`python3 web/build.py` from this folder. To time the optional JS interface run
`node tests/combat-fx/web-bench.mjs web`. That test excludes drawing.

This package is provided under the [Rift MIT license](LICENSE).
