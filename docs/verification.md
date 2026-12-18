# Verification

Rift is an early framework. These are local development results. No game was
submitted to a store or run on a console kit or physical phone.

## Reproduce the checks

```sh
./rift check --core
./rift check
./rift check --sanitize
./rift check --project examples/starter --sanitize
./rift check --live
./rift bench --samples 5000 --budget-us 1000
./rift bench --renderer
./rift soak --steps 1000000 --seed 104729
```

The core check builds two independent consumers, one against an installed
SDK and one linking a complete game with its own host. It also checks project
creation, simulated interrupted transfers, lost replies and bounded retries.
The native suite
adds SDL translation and lifecycle tests, a virtual controller including
axis motion, button events and disconnection, combat and inventory traces,
state serialization, a fault simulation and allocation-checked workloads.
Sanitizers use a separate debug configuration with ASan and UBSan.

The live check deliberately compiles a broken file and damages a PNG
in a disposable copy. Expected compiler diagnostics appear on stderr.
Success requires the original process to keep responding through failed
revisions and play the repaired game. It also tests focus, state, an invalid
restored layout and a failed first boot. Use a real video driver.

```sh
python3 tests/hot_reload.py --headless
python3 tests/hot_reload.py --ios-sim "$SIMULATOR_UDID"
python3 tests/hot_reload.py --android emulator-5554
./rift export android
python3 tests/android.py
```

The headless test stops a combat effect at 250 ms, compares its semantic
state and PNG bytes with an independent replay and checks that only an
explicit clock step advances the image.

Run `python3 tests/record.py` with FFmpeg, libx264 and ffprobe available to
exercise the offline recorder. It checks frame count and animation and
forces invalid traces to verify that the last good MP4 survives.

The web checks require Emscripten and Chromium via Python Playwright. The
five-preview test also requires both named local mobile runtimes. The tests
install separate development apps. Run them with no other watcher targeting
the same game ID on that simulator.

```sh
python3 -m venv .work/browser
.work/browser/bin/python -m pip install playwright
.work/browser/bin/python -m playwright install chromium
./rift export web
.work/browser/bin/python tools/web_smoke.py
.work/browser/bin/python tests/browser_reload.py
.work/browser/bin/python tests/browser_starter.py
.work/browser/bin/python tests/multi_reload.py --ios-sim "$SIMULATOR_UDID" \
    --android emulator-5554 --evidence out/shots/all-live
```

## Performance baseline

Measured locally on 18 December 2026 with source `e939ae9`, an Apple M5 Pro,
macOS 26.7.2 arm64, Apple Clang 21.0.0, the Release profile and SDL 3.4.20.
Times below are microseconds. Other hardware, power modes, thermal conditions,
drivers and background work can change the results.

| CPU workload, 5,000 samples | p50 | p95 | p99 | Last frame batches |
| --- | ---: | ---: | ---: | ---: |
| Combat with changing effect time | 5.92 | 6.25 | 7.38 | 2 |
| Phone inventory with changing selection | 10.71 | 11.42 | 12.96 | 4 |
| One million records, at most 160 visible cells | 22.33 | 24.08 | 25.75 | 1 |
| Sort and emit 4,096 sprites | 97.13 | 101.96 | 104.67 | 1 |

[CPU output](evidence/bench.json) measures frame construction only. The
tests count ordinary global C++ `new` and `new[]` calls after setup. Each
workload recorded zero. This does not account for every allocator or driver.
One `Ui` occupies 1,637,048 bytes including both banks. A `Scene` occupies
262,160 bytes. Textures, host staging, application state, optional inspection
and temporary hot-reload candidates are additional.

[Metal output](evidence/render-bench.json) covers 500 serialized inventory
frames at 1280×720 after 50 warmup frames. The last used 839 quads and four
draws. Total p99 was 526.17 µs including UI construction, submission, flush
and a one-pixel readback. The offscreen test excludes swapchain presentation,
vsync, display scanout and input latency. Use target hardware to set budgets.

The [million-step run](evidence/million-soak.json) repeats the same sequence
twice and compares results. Each pass included 400,873 actions, 49,898
deliberate frame rejections, 50,367 resizes and 50,014 state transfers.
The digest is a replay aid for this build. Different math libraries or a
deliberate rendering change can change it. A matching run does not prove
all possible event sequences safe.

## Target evidence and remaining work

| Surface | Checked locally | Still requires qualification |
| --- | --- | --- |
| macOS | Universal app, local signature, arm64 and Rosetta launches, Metal captures, real hot reload | Distribution signing, notarization and sustained physical controller sessions |
| Web | WebAssembly in Chromium with software WebGL 2, keyboard, touch, resize, victory flow and same-page reload recovery | Safari, Firefox, low-memory phones and physical mobile GPUs |
| iOS | Device and Simulator packages, iPhone 17 Pro Simulator portrait play, inventory, combat and live module replacement | Provisioning, device launch, device performance and store review |
| Android | Debug APK and unsigned release AAB, both CPU architectures and ELF alignment. Arm64 emulator play, equipment, resume, rotation and live module replacement | Real devices, x86-64 execution, distribution signing and store review |
| Linux | x86-64 ELF in a networkless Linux guest with QEMU user emulation and software rendering | Native desktop window, X11 input, graphics drivers and broader distribution coverage |
| Windows | x86-64 build run through Wine in the emulated guest with software rendering | Native Windows, hardware graphics, input and installer |
| Consoles | Portable host contract tested without SDL | Licensed SDK builds, platform integrations, devkits and certification |

The Linux and Windows checks run the packaged executable with `--snapshot`
using SDL's dummy video and software render drivers. Their 1280×720 opening
PNGs matched the desktop software capture byte for byte. That comparison
covers the opening frame, not a complete platform playtest.

The [five-preview test](../tests/multi_reload.py) makes a single C++ label
change with distinct active game states. The desktop, headless software host,
iOS Simulator and Android emulator retained their processes. The browser
retained its document. The headless host stayed 125 ms into its Frost effect.
The [phone](evidence/reloaded-phone.jpg) and [landscape](evidence/reloaded-wide.jpg)
screenshots show the changed name with different retained combat state.
