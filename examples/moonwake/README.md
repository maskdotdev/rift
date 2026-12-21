# Moonwake

A Fractara lighting and water study built with [Rift fragment shaders](../../docs/shaders.md).
From the Rift root, import the 13 private PNGs from your local Fractara
checkout once. The importer verifies every file against the [credits](assets/credits.txt)
before copying missing images. It leaves existing files in place. The imported
art stays out of Git. Keep builds containing this artwork private.

```sh
python3 examples/moonwake/import_art.py /path/to/fractara
./rift play --project examples/moonwake
./rift build --project examples/moonwake --html out/Moonwake.html
```

The desktop game uses Metal on macOS.
On a Vulkan desktop, use the [shaderc build option](../../docs/shaders.md#backends-and-verification).

## Mobile

After importing the art, build the desired target with its local toolchain.
These commands create local packages under `examples/moonwake/out/packages/`.

```sh
./rift export android --project examples/moonwake
./rift verify android --project examples/moonwake
./rift export ios-sim --project examples/moonwake
./rift verify ios-sim --project examples/moonwake
```

Drag `android/Rift-debug.apk` onto a running Android emulator with OpenGL ES 3.
On a Mac, drag `ios-sim/Rift.app` onto a running iPhone simulator. Tap the
lake, change companions and rotate the screen. Pause the scene and toggle
the split rectangle twice to compare the original artwork. The iOS device
export uses SDL GPU with Metal and needs device signing to run on a phone.
See the [measurements](../../docs/evidence/moonwake/README.md) for test
conditions and limits.

## Open offline

The HTML build requires Emscripten and a new output path. Open the resulting
file directly in Safari or Chrome with JavaScript, WebAssembly and WebGL 2
enabled. No server or network is needed. Attachment previews may block game
code. On a Mac, use `open out/Moonwake.html` in Terminal or open it in Finder.

To show a real game frame when a preview blocks scripts, include a PNG poster.

```sh
printf 'key h\nkey f\nwait 640\n' | ./rift capture --gpu --project examples/moonwake \
  --size 560x315 --trace - out/cover.png
./rift build --project examples/moonwake --html out/Moonwake-Offline.html --poster out/cover.png
```

## Controls

Tap the lake to send out a ripple. Hold and drag to carry a warm light across
the rocks, cottage and companion. Let go to leave the light in place for a few
seconds. Pause a frame and use **Original** to compare it with the source art.

| Key | Action |
| --- | --- |
| 1 | Switch the moving lights on or off |
| 2 | Toggle ripples and foreground reflections |
| 3 | Cycle Frost, Ember, Phase and Off |
| 4 | Switch between Moonfrost, Veilfox and Elder dragon |
| F | Cast at the next point in the scene |
| C | Compare the original art and the shaded scene |
| P | Pause or resume |
| H | Hide or show controls |
| R | Reset the scene |

Use the arrow keys or a gamepad to move focus and activate the selected
control with Enter or the south face button. With controls hidden, use H or
the top-right icon to bring them back.

## How it works

[app.cpp](app.cpp) lays out the scene and supplies six materials to the
[three programs](shaders.cpp). The cottage, lantern, wandering light and
companion contribute to one lighting calculation. The water and flipped
foreground sprites share a displacement field, so the reflected colors
follow the same ripples. The sprite shader samples neighboring alpha values
to outline the animal, then uses the clock to animate frost, fire or a
partial dissolve. The controls are drawn with ordinary Rift geometry.

The [credits](assets/credits.txt) identify the 13 original Fractara PNGs,
source paths and hashes. The Fractara artwork remains separate from Rift's
MIT-licensed code. See [art.md](art.md) for the two new scenery textures
and their prompts. The font atlas uses Alegreya and Source Sans 3 from
`examples/ruins/fonts`. Rebuild it from this example directory with
`rift_bake --fonts ../ruins/fonts/SourceSans3.ttf ../ruins/fonts/Alegreya.ttf`
using the CMake `RIFT_TOOLS` build.

## Verification

See the [measurements](../../docs/evidence/moonwake/README.md) for the
cost of custom shading with identical geometry and the offline browser timings.

```sh
./rift check --project examples/moonwake
./rift replay --project examples/moonwake examples/moonwake/traces/showcase.rift
./rift capture --project examples/moonwake --gpu --trace - out/moonwake.png <<'TRACE'
key f
wait 640
TRACE
./rift record --project examples/moonwake --gpu examples/moonwake/traces/tour.rift out/tour.mp4 --size 1920x1080 --fps 60
```

The optional graphics checks below use a desktop GPU. The pixel tests
require ImageMagick. The browser test also requires Playwright and a
Chromium browser. Use the standalone HTML built above.

```sh
examples/moonwake/out/native/rift_shader_presenter --gpu
python3 tests/shaders/pixels.py examples/moonwake/out/native/app/rift_probe out/moonwake-pixels
python3 tests/shaders/live.py
python3 tests/shaders/browser.py out/Moonwake.html out/moonwake-web --channel chrome
```

The presenter and live tests intentionally compile one invalid shader to
check that the prior working program survives.

On macOS, exercise the simulator Metal path with the same readback checks.

```sh
cmake --build examples/moonwake/out/native --target rift_shader_simulator
MTL_DEBUG_LAYER=1 examples/moonwake/out/native/rift_shader_simulator --gpu
```

Append `--timings` to the browser check to write `timings.json`. This
samples 300 intervals between refreshed display lists after 60 warmup
frames with effects on and off. It includes browser scheduling and
inspection. It cannot measure individual GPU execution times or scanout.

For the optional release benchmark, build the probe above and run the
following on a desktop with an SDL GPU driver.

```sh
cmake --build examples/moonwake/out/native --target rift_moonwake_bench
bench=examples/moonwake/out/native/app/rift_moonwake_bench
"$bench" full 1080p
"$bench" ambient 1080p
"$bench" full portrait
"$bench" full landscape
"$bench" unshaded 1080p
"$bench" original 1080p
```

The benchmark advances a deterministic clock, changes companions and
effects, and casts across the lake. It discards 60 warmup frames and reports
600 samples at `720p` (default), `1080p` or `1440p`. The `portrait` and
`landscape` profiles use 1206 × 2622 and 2622 × 1206 pixels, respectively,
with a display density of 3 and zero safe insets. They exercise the mobile
layouts on the desktop GPU. The default mode is
`full`. Use `unshaded` to preserve every quad and batch and disable only
the fragment programs. Use `ambient` to watch the animated scene without
casts or companion changes. Use `original` to also remove reflections, glows
and particles, as the C key does. The `still` and `unlit` modes disable
water motion and dynamic lights respectively.

Total time includes a synchronized one-pixel readback. It excludes the
diagnostic batch copy, setup, shader compilation, presentation and
display refresh. Submission and flush time may include driver waits.
The texture byte estimate assumes four channels and no mipmaps. Measure
process memory separately on the target OS.
