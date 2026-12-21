# Prism

Prism is an interactive example of [Rift's shader effects](../../docs/shader-fx.md).
Try a hit flash on a chest, an outline on a moving guardian, or a dissolve
on a sword. Drag the light across the mountains and tap the lake to
distort the water and the reflection together.

![Aster with a blue aura above a ripple in the moonlit lake](../../docs/evidence/prism/prism.webp)

From the Rift root, run the following commands on a
[supported GPU backend](../../docs/shaders.md#backends-and-verification).

```sh
./rift check --project examples/prism
./rift play --project examples/prism
```

All [artwork and credits](assets/credits.txt) are included. This project
uses the example sprite atlas from The Amber Gate and Moonwake's valley.
It can run without a Fractara checkout.

## Controls

| On screen | Keyboard | Action |
| --- | --- | --- |
| Sprite cards | 1 through 6 | Try Aura, Outline, Shine, Flash, Dissolve or Duotone. Select again to restart the effect. |
| Arrows around the subject | A / D | Cycle between the ranger, guardian, chest, blade, shard and spellbook. |
| Color swatches | T | Choose Glacier, Ember or Orchid. |
| Sky and lake | F | Drag to place a light, or use the key to visit preset positions. Release to cast a ripple. |
| Sun and wave | L / W | Toggle dynamic lights and water independently. A cast restores both if both were off. |
| Original | C | Compare with the source art. Select again to restore the effects. |
| Pause | P | Freeze motion. Change effects or colors while paused to compare the same pose. |

Directional focus and accept use the same controls. A cancelled drag leaves
the last committed light in place. The header switches to icons on compact
displays.

## How it works

- [project.hpp](project.hpp) chooses eight fragment programs. Only the
  selected sprite effect is drawn. All six cards use ordinary atlas art.
- [app.cpp](app.cpp) collects up to four slots in `Kit::Table<4>`.
  The lake and reflection share the Water program, clock and contact.
  Their source rectangles and distortion strengths differ. The reflection
  uses the flipped sprite image. No offscreen scene copy is needed.
- The dock hides the bottom of the scene, so the lake stops at its top edge.
  The moon keeps its aspect ratio on wide displays. The toolbar clears
  device insets. [hud.cpp](hud.cpp) draws the controls and the active state.
- [model.cpp](model.cpp) owns input, the injected clock and reload state.
  [inspect.cpp](inspect.cpp) exposes the active effect, subject, color,
  contact, clocks and controls for test tools.

## Capture and replay

```sh
./rift inspect --project examples/prism
./rift replay --project examples/prism examples/prism/traces/mobile.rift
./rift capture --gpu --project examples/prism out/Prism.png
./rift record --gpu --project examples/prism --size 1280x720 --fps 60 \
  examples/prism/traces/showcase.rift out/Prism.mp4
```

Recording uses FFmpeg. For a single offline file, install Emscripten,
capture the poster above and build to a fresh path.

```sh
./rift build --project examples/prism --html out/Prism.html --poster out/Prism.png
```

Open the HTML directly in a browser with WebGL 2. A file preview that
blocks scripts shows the poster and instructions. To exercise the file,
install Playwright with Chromium and ImageMagick, then run
`python3 tests/shaders/prism_browser.py out/Prism.html out/prism-browser`.
The test blocks networking, checks startup failures and verifies all six
sprite treatments change the actual pixels inside the subject.

See the [release measurements](../../docs/evidence/prism/README.md) for
the native benchmark, including an unshaded run with matching geometry.
