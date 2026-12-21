# Rift

Build 2D and 2.5D game interfaces in C++20. Run one project on a desktop,
in a browser and in mobile previews. Change the game while playing it. Inspect
controls, replay input and capture frames from the command line.

[Build your first game](docs/tutorial.md) · [Rewind a spell](docs/tutorial.md#rewind-a-spell) ·
[All 50 effects](docs/fx-library.md) · [Quick start](#start-here) · [Performance Lab](#performance-lab) ·
[Project guide](docs/project.md) · [Agent commands](docs/agents.md) ·
[Build targets](docs/targets.md) · [Accessibility](docs/accessibility.md)

![The Amber Gate rendered by Rift on Metal](docs/evidence/encounter.jpg)

**The Amber Gate** is a playable example. Defeat the Warden, open the chest
and claim the sunstone. Open your pack during the fight, equip the ring, then
watch your strike damage change. The same code lays out a phone, a landscape
handheld and a desktop.

## Start here

Use Python 3.12+, CMake 3.22+, Ninja and a C++20 compiler. The desktop host
uses SDL3 3.4. A system install is fastest. Otherwise the CLI downloads and
checks the pinned SDL source with `curl` on first use. Art and fonts are baked.
The portable library builds offline with just CMake and a compiler.

```sh
./rift doctor
./rift dev
```

Tap, click or use arrows and Enter. The number keys 1–5 activate skills.
Press B for the pack and Escape to go back. On a controller use the D-pad
or left stick to move focus. Press the south face button to activate, north
for the pack and east to go back. Use the shoulders to cycle. Raise Ward
before using Ember to block a counterattack.

Open the pack, edit `Oathkeeper` in [app.hpp](examples/ruins/app.hpp) and save.
The item name should change immediately after compilation. Your equipment,
selection and combat state stay put. Restore the original text to change it back.

To make your own game, follow [Build your first game](docs/tutorial.md).

## Performance Lab

```sh
./rift lab
```

![Rift Performance Lab cycling through six interactive scenes with live FPS and CPU timing](docs/evidence/lab.webp)

Watch **FPS** in the lower left while you change the workload. The adjacent
chart tracks the last 120 CPU frame builds. Press **4** to pause and **5** to
step 16 ms at a time.

| Experiment | Try it |
| --- | --- |
| **1 · Orbit** | Switch from 256 to 4,096 sprites. Watch particles disappear behind the eclipse as their depth changes. |
| **2 · Vault** | Jump to the last of a million slots, pick an item and resize the window. Only visible rows become controls. |
| **3 · Loom** | Split the same 8,192-quad wave into 1, 64 or 512 clip groups. Watch the batch count change while the image stays the same. |
| **6 · Pond** | Feed a school of up to 96 koi. Watch their spines bend as they turn toward the food. |
| **7 · City** | Follow two trains around 196 isometric towers. Switch from midnight to sunrise. |
| **8 · Flare** | Launch up to 3,072 sparks over the lake. Switch to Finale for double rings and rippling reflections. |

FPS counts successful SDL presentations over at least half a second. It
shows a dash during warmup, pause and deterministic replay. The
[Release results](docs/performance-lab.md#local-results) cover all 18 presets
with 5,000 CPU samples each and a separate offscreen Metal run.

```sh
./rift bench --lab
./rift bench --lab --renderer
```

Build a [single offline page](docs/performance-lab.md#open-it-offline) with
`./rift lab --html out/lab.html` and Emscripten. With FFmpeg installed,
[record a 36-second tour](docs/performance-lab.md#record-a-tour) using
`./rift lab --record out/lab.mp4`.

## Fragment shaders

In [Moonwake](examples/moonwake/README.md), drag a light across the lake,
cast a ripple or switch the companion between frost, fire and a phase effect.
Press C to compare the original artwork. The [shader guide](docs/shaders.md)
covers Metal, WebGL 2, OpenGL ES 3 and optional Vulkan support.

The demo requires a local checkout of Fractara for the
[original artwork](examples/moonwake/assets/credits.txt).

```sh
python3 examples/moonwake/import_art.py /path/to/fractara
./rift play --project examples/moonwake
./rift build --project examples/moonwake --html out/Moonwake.html  # Emscripten
```

## Pixel effects

Run `./rift play --project examples/starfall` to try **[Starfall](examples/starfall/README.md)**.
The [Rift FX library](docs/fx-library.md) includes 50 effects in six optional
packs. Freeze a pose, change the ground or test 64 simultaneous effects.
Use C++20 headers, a standalone WebAssembly module or an optional WebGL 2 pass.

For the smaller [Combat FX pack](docs/combat-fx.md), run
`./rift play --project examples/combat-fx`. For fire, lightning and portals,
see [Spellwell](docs/pixel-fx.md).

## Make a game

```sh
./rift new ../waystone --id dev.example.waystone
./rift dev --project ../waystone
```

This creates a small isometric travel scene in a fresh folder. Scroll or drag
through twelve destinations, choose one and travel to it. Edit `app.cpp`
and save, then run `./rift check --project ../waystone`. Keep game source,
assets and tests together. Only outputs go in `out/`. [Project guide](docs/project.md).

## Work with running previews

Start the targets you need in separate terminals. See the [target setup](docs/targets.md)
for toolchains and the [reload guide](docs/hot-reload.md) for the state contract.

```sh
./rift dev --web
./rift dev --ios-sim "$SIMULATOR_UDID"
./rift dev --android emulator-5554
```

```sh
./rift live sessions
./rift live sync --target desktop
./rift live inspect --target desktop
./rift live tap pack.open --target desktop
./rift live capture out/pack.png --target desktop
```

After editing, run `./rift live sync` or use `await rift.sync()` in the web
preview. Both wait for the current edit and report whether it took effect.

The native shells keep their windows. The browser keeps its top-level
document. A failed compile, bad texture, incompatible state or rejected
first layout leaves the last good revision playable. Development builds run
trusted local game code. Ordinary exports have no Rift module loader.

## Test without a window

Use `./rift dev --headless` for live edits with a [manually stepped clock](docs/agents.md#hold-an-exact-animation-frame).
The commands below each run once.

```sh
./rift check --core
./rift check --sanitize
./rift replay examples/ruins/traces/victory.rift
printf 'tap pack.open\ntap gear.ring\ntap pack.use\nexpect equipped gear.ring\n' |
  ./rift capture out/ring.png --size 390x844 --trace -
./rift bench --samples 5000
./rift soak --seed 104729 --steps 1000000
```

With FFmpeg installed, turn a passing trace into a reviewable clip.

```sh
./rift record examples/ruins/traces/encounter.rift out/encounter.mp4 --fps 60
```

[Agent commands and trace syntax](docs/agents.md) · [Verification and measurements](docs/verification.md)

## Ship the same project

```sh
./rift export macos
./rift verify macos
./rift export web --project ../waystone
```

Exports cover the native SDK, macOS, Windows, Linux, WebAssembly, iOS,
iOS Simulator and Android. Local builds and test packages still require
target-specific release work. Xbox, PlayStation and Nintendo integrations
require licensed private hosts through `--host`. Try a working host with
`./rift export external --host tests/external_host/export.py`.
[Build matrix and console integration](docs/targets.md).

## What lives where

| Path | Responsibility |
| --- | --- |
| [include/rift](include/rift) and [src](src) | Bounded geometry, layout, text, controls, depth ordering and optional semantic inspection |
| [hosts/sdl](hosts/sdl) | Window, safe areas, device events, textures, presentation and lifecycle |
| [tools/live](tools/live) | Opt-in local module loading, state and browser handoff |
| [examples/starter](examples/starter) | A standalone project template with a trace and prebuilt font |
| [examples/ruins](examples/ruins) | Combat, inventory, touch layouts, original art and replay scenarios |
| [examples/lab](examples/lab) | Interactive performance experiments with deterministic replays and live timing |
| [examples/shore](examples/shore) | Walk through a river by day or night and compare [lighting, reflections and water](docs/shore.md) |
| [tests](tests) | Invariants, separate SDK consumers, real reloads, simulation and benchmarks |

The core takes explicit inputs and produces a read-only view. It does no
file I/O, window management, time sampling or heap allocation on the frame
path. Capacities and rejection are part of the [frame contract](docs/design.md).
Keep the application model, networking and authoritative game rules outside it.

See [Contributing](CONTRIBUTING.md) for local builds, checks and review evidence.

## License

Rift is available under the [MIT License](LICENSE). The SDK includes a copy
in `share/licenses/Rift/LICENSE`. Third-party components retain their own licenses.

The Amber Gate uses [original generated art](examples/ruins/art/prompts.md),
[Alegreya and Source Sans 3](examples/ruins/fonts) under their included
OFL terms, and [SDL3](examples/ruins/assets/SDL3-license.txt).
