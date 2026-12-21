# Moonwake performance

## Dock coverage and texture bindings

With the controls visible, skipping hidden water and reflection work,
drawing only the visible borders of the dock, and grouping the icons
reduced median GPU time. Reading the bound texture's dimensions in the
shader also lets different pages share the same material state. At 1080p,
draws fell from 34 to 30 and uniform writes from 14 to 6 per frame. Both
builds used one render pass and zero forced uniform flushes.

| Layout on Mac | Prior GPU P50 / P95 / P99 ms | New GPU P50 / P95 / P99 ms | Paired P50 saving | Prior / new peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| 720p | 0.796 / 0.838 / 1.072 | 0.730 / 0.773 / 1.056 | 8.4% | 120.2 / 118.5 |
| 1080p | 0.712 / 1.640 / 1.796 | 0.648 / 1.477 / 1.557 | 8.9% | 118.4 / 119.7 |
| 1440p | 1.210 / 2.003 / 2.827 | 1.096 / 1.852 / 2.523 | 9.4% | 119.2 / 118.4 |
| Portrait | 0.909 / 2.034 / 2.236 | 0.792 / 1.856 / 1.958 | 13.0% | 118.7 / 119.4 |
| Landscape | 1.062 / 1.794 / 2.465 | 0.879 / 1.467 / 2.063 | 16.9% | 118.5 / 120.1 |

The prior build is `1d39258`. Both ran on an Apple M5 Pro with 48 GiB,
macOS 26.7.2, arm64 Release, Apple Clang 21 and SDL 3.4.20. The same
renderer and textures served two separate app and presenter instances.
Each frame reversed which version drew first. Each side ran 60 warmup
frames, then the [600-frame scene](../../../tests/shaders/bench.cpp)
with five casts, three companion and aura changes, and a 60 Hz clock.
The [Metal interval](#metal-command-buffers) includes a one-pixel copy
and excludes CPU work, queue wait before GPU execution, compilation,
presentation, VSync and scanout. Phone layouts run on the Mac.

Times are medians of 12 trial percentiles. Savings are the median of
the percentage differences within pairs. Compare only within a row.
Host load varied enough for 720p to take longer than 1080p in this set.
RSS is the highest peak from six separate single-build processes per
layout. Each presenter uses 48 KiB less storage and shares a 24 KiB
read-only index table. Process RSS did not consistently decrease.

The [paired trials](coverage.csv) report GPU times in microseconds and
counts summed across 600 measured frames. The full scene was faster
in all 60 pairs and 30 repeat pairs. The control compares the prior
build to itself. Ambient runs omit casts and switches. Unshaded runs
retain geometry but bypass shader programs. With the dock hidden,
the coverage check cost 0.8–1.0% at the median. All 1,440 test frames
across 15 layouts matched pixel for pixel on Metal.

## Original shader batching study

In paired 1080p trials on an Apple M5 Pro, the median time for a fully
shaded frame fell from **2.269 ms to 0.928 ms**. That is a 59%
reduction including a synchronized readback. The same geometry with
shading bypassed took 0.469 ms. A separate Metal measurement put the
optimized GPU command buffer at **0.376 ms** at the median.

[Phone frame pacing](#phone-frame-pacing) covers Android, iOS Simulator
and simulator Safari, including a slow Android startup. All phone tests
used virtual devices on this Mac.

## Renderer comparison

The baseline is `f36bb49` with the same benchmark and the GLSL helper
rename required for GLES. The optimized build is `2cea37f`. Each entry
shows the median of 12 trial percentiles. The last column is the largest
process RSS across the 12 trials. See [all 180 trials](comparison.csv).

| Layout | Build | P50 ms | P95 ms | P99 ms | Submission P50 µs | Peak RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 720p | Before | 1.068 | 2.205 | 3.515 | 264.3 | 118.9 |
| 720p | Optimized | 0.619 | 1.162 | 1.751 | 81.4 | 118.2 |
| 720p | Unshaded | 0.378 | 0.629 | 1.064 | 59.7 | 119.4 |
| 1080p | Before | 2.269 | 4.570 | 5.362 | 386.0 | 120.8 |
| 1080p | Optimized | 0.928 | 1.462 | 2.038 | 72.6 | 118.6 |
| 1080p | Unshaded | 0.469 | 0.852 | 1.206 | 69.0 | 118.0 |
| 1440p | Before | 2.902 | 4.947 | 5.539 | 410.9 | 118.8 |
| 1440p | Optimized | 1.665 | 2.423 | 2.972 | 118.6 | 118.1 |
| 1440p | Unshaded | 0.586 | 1.137 | 1.526 | 66.8 | 118.2 |
| portrait | Before | 2.590 | 4.645 | 5.249 | 407.2 | 119.7 |
| portrait | Optimized | 1.318 | 1.984 | 2.964 | 118.8 | 119.2 |
| portrait | Unshaded | 0.553 | 0.891 | 1.268 | 70.5 | 118.6 |
| landscape | Before | 2.807 | 4.879 | 5.351 | 419.9 | 118.9 |
| landscape | Optimized | 1.499 | 2.243 | 2.914 | 145.2 | 118.2 |
| landscape | Unshaded | 0.635 | 1.092 | 1.734 | 85.8 | 118.0 |

All three runs in a group drew the same geometry. The 1080p scene averaged
583 quads and 34 draws per frame. Runs rotated through all six possible
orders twice. The optimized build had a lower median than the baseline in
59 of 60 groups, including all 12 at 1080p. Optimized 1080p trial medians
ranged from 0.587 to 1.316 ms. The host ran other workloads during testing.
Compare builds within the same series. The earlier results below used
a different testing session.

- Apple M5 Pro, 48 GiB, macOS 26.7.2, arm64 Release, Apple Clang 21.0.0,
  SDL 3.4.20. Every trial started a new process. Peak RSS came from
  `/usr/bin/time -l`. The 16 RGBA8 texture pages total 17.9 MiB.
- The [benchmark](../../../tests/shaders/bench.cpp) discards 60 warmup
  frames, then draws 600 frames with a deterministic 60 Hz clock,
  companion and effect changes and five casts. The phone profiles use
  1206 × 2622 or 2622 × 1206 pixels, density 3 and zero safe insets on
  the desktop GPU. The CSV records the actual fitted scale and the sums
  of draws, quads and missed budgets across the 600 frames.
- Total time covers scene construction, submission, flush and a one-pixel
  readback that serializes CPU and GPU work. It excludes setup, shader
  compilation, the diagnostic copy, presentation, VSync and scanout.
  Submission may include driver waits. In the 36,000 optimized full
  frames across five sizes, zero exceeded 16.67 ms and nine exceeded
  8.33 ms. These are offscreen workload measurements.

## Metal command buffers

A second release build recorded the elapsed time from Metal's
`GPUStartTime` to `GPUEndTime` on the completed command buffer. The
[54 diagnostic trials](gpu.csv) used six trials per cell and the same
600-frame workload. Each measured frame had a single completed command
buffer containing uploads, draws and the one-pixel copy. The probe checked
for positive timestamps and counted render passes, flushes caused by
uniform changes and uniform writes in a private SDL build. No profiling
hooks ship in Rift. Counts in the CSV are totals per trial.

| Layout | Build | GPU P50 ms | GPU P95 ms | GPU P99 ms | Peak RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| 1080p | Before | 1.672 | 3.814 | 4.757 | 118.7 |
| 1080p | Optimized | 0.376 | 0.558 | 0.706 | 117.9 |
| 1080p | Unshaded | 0.169 | 0.440 | 0.812 | 117.6 |
| portrait | Before | 1.581 | 4.075 | 4.593 | 118.5 |
| portrait | Optimized | 0.474 | 0.621 | 0.751 | 117.7 |
| portrait | Unshaded | 0.174 | 0.463 | 0.753 | 117.5 |
| landscape | Before | 1.868 | 4.387 | 4.781 | 118.7 |
| landscape | Optimized | 0.600 | 0.878 | 1.101 | 117.7 |
| landscape | Unshaded | 0.230 | 0.598 | 1.016 | 117.7 |

The shaded scene went from **20 render passes to one**, 19 forced
flushes to zero, and 24 uniform writes to 14 per frame. That version of the cache reused
a binding only when the entire uniform block matched, including scale and
texel size. The 1080p median GPU interval fell by 77%. The command-buffer
measurement excludes CPU submission, driver queueing before GPU start,
presentation and scanout. Separate trials can have different clock speeds
and background load. Do not subtract these times from the table above.

## Browser submission

Chrome 159 on macOS ran the offline WebGL 2 demo at 390 × 844 CSS pixels
and device pixel ratio 2. After ten warmups, 180 instrumented animated
callbacks per build gave the following median counts.

| Operation per frame | Before | Optimized |
| --- | ---: | ---: |
| Shaded draw calls | 24 | 24 |
| Shaded vertex uploads | 24 | 2 |
| All vertex uploads, including SDL controls | 26 | 4 |
| Parameter vector uploads | 24 | 6 |
| Program bindings, including SDL | 50 | 9 |

A bounded stream keeps paint order and appends contiguous shaded draws
to shared storage. The test includes wraparound. Transparency checks skip
lighting on empty pixels, and the lake reuses an existing sample from the
opaque scenery. All 14 Metal reference images matched byte for byte.
Vulkan readbacks and material, texture, clip and scale checks also passed.
API call counts measure submission work. They cannot quantify energy use.

## Phone frame pacing

The warm builds were close to 60 updates per second on the M5 Pro. Both
simulators depend on the Mac. These numbers establish that the effects,
interaction and layouts work in those environments. Real phone frame times,
battery use, heat and sustained clock speeds are still unknown.

| Target | Output | Intervals | Rate (Hz) | P50 ms | P95 ms | P99 ms | Over 25 ms | Sampled RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| iOS Simulator, Metal | 1206 × 2622 | 1,800 | 59.96 | 16.69 | 17.92 | 18.28 | 1 | 181.2 |
| iOS Simulator, Metal | 2622 × 1206 | 1,800 | 60.00 | 16.67 | 16.97 | 17.13 | 0 | 182.4 |
| Android emulator, GLES 3 | 1080 × 2400 | 1,800 | 59.99 | 16.73 | 18.34 | 22.04 | 11 | 142.3 |
| Android emulator, GLES 3 | 2400 × 1080 | 1,800 | 60.00 | 16.71 | 17.54 | 18.00 | 0 | 142.2 |
| Simulator Safari, WebGL 2 | 1206 × 2142 | 600 | 59.41 | 17 | 17 | 20 | 4 | — |
| Simulator Safari, WebGL 2 | 2622 × 1014 | 600 | 60.00 | 17 | 17 | 17 | 0 | — |

[All mobile samples](mobile.csv) include the slower runs. The first
Android test began just after a fresh emulator boot, with another emulator
and builds active on the Mac. It averaged **41.06 Hz** in portrait and
**48.15 Hz** in landscape. After restarting the emulator, 600 intervals
averaged 55.77 Hz. Four 1,200-interval portrait runs then alternated
the final and earlier optimized APKs in the order final, earlier, earlier,
final. They averaged 59.32, 59.31, 59.90 and 60.00 Hz. The longer, warm
Android readings above followed those checks. This comparison cannot
isolate a cause for the slow start.

- **iPhone 17 Simulator, iOS 26.5.** The old simulator path reported Apple
  Software Renderer and took seconds per frame. The new path uses SDL's
  Metal encoder. A release build logged elapsed time between returns from
  `SDL_RenderPresent` while all six materials were active. The timing includes
  scheduling and logging. It measures host loop cadence. Physical iPhones
  use SDL GPU with Metal. The arm64 device package was built and verified
  unsigned. No physical phone was used.
- **Android 16, API 36.** An arm64 Pixel 7 emulator used four cores, 4 GiB
  RAM, 420 dpi and the host GLES 3 translator. The optimized APK used
  `-O2 -DNDEBUG` with a local debug signature. Intervals use unique actual
  presentation timestamps from the app surface in SurfaceFlinger. Each
  polling window overlapped the previous one. Rotation, background and
  restore, touch input and four forced activity replacements passed.
- **Safari 26.5.** A loopback-only copy of the web build counted consecutive
  display list revisions with `requestAnimationFrame` after 60 warmups.
  The portrait scene used the wolf. The landscape scene used the fox,
  Ember and a cast. These millisecond timestamps describe browser updates.
- **Memory.** The table uses maximum sampled process RSS on the simulator
  and guest RSS on Android. Android's warm proportional set size peaked at
  23.2 MiB in each orientation. The figures exclude separate GPU allocations
  and the emulator process itself. Memory accounting differs across platforms.
  Percentiles use nearest rank. The rates use the full observation period.

## Original release measurements

This section preserves the original `f36bb49` study and its raw trials.

On an Apple M5 Pro at 1920 × 1080, the shaded scene took **0.94 ms**
at the median. Drawing the same geometry without custom shaders took
**0.36 ms**. The **0.58 ms** difference includes material validation,
program changes, GPU work and driver waits. It amounts to about 3.5% of
a 16.67 ms frame budget.

### Native Metal

Times are in milliseconds. Each percentile is the median of five trials.
Maximum time and peak resident memory are the highest values across all
five. Each trial ran in a fresh process. See [all 75 trials](metal.csv).

| Size | Mode | P50 | P95 | P99 | Max | Peak RSS (MiB) |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 720p | full | 0.94 | 1.70 | 1.98 | 2.57 | 118.5 |
| 720p | unshaded | 0.32 | 0.54 | 0.59 | 1.14 | 117.7 |
| 720p | original | 0.28 | 0.47 | 0.54 | 1.24 | 117.8 |
| 720p | still | 0.97 | 1.04 | 1.32 | 1.51 | 119.2 |
| 720p | unlit | 1.18 | 1.29 | 1.58 | 1.92 | 118.2 |
| 1080p | full | 0.94 | 1.41 | 1.68 | 2.77 | 118.6 |
| 1080p | unshaded | 0.36 | 0.77 | 0.80 | 1.26 | 117.4 |
| 1080p | original | 0.32 | 0.55 | 0.66 | 1.03 | 117.5 |
| 1080p | still | 0.85 | 1.56 | 1.71 | 2.16 | 118.2 |
| 1080p | unlit | 0.94 | 1.13 | 1.82 | 2.29 | 118.2 |
| 1440p | full | 1.23 | 1.94 | 2.36 | 4.77 | 118.5 |
| 1440p | unshaded | 0.43 | 0.64 | 0.70 | 1.28 | 117.7 |
| 1440p | original | 0.43 | 0.92 | 0.99 | 1.37 | 117.5 |
| 1440p | still | 1.19 | 1.66 | 2.32 | 2.78 | 118.3 |
| 1440p | unlit | 1.36 | 2.23 | 2.86 | 3.46 | 118.1 |

The full scene averaged 583 quads and 34 draw calls per frame. The
`unshaded` diagnostic uses identical geometry, order, textures and batches,
with all materials bypassed. The `original` control also removes reflected
sprites, particles and glows, leaving 354 quads and 22 draws. The `still`
and `unlit` modes turn off water motion and lighting respectively. Small
differences between individual switches vary across runs. For example,
full 720p trial medians ranged from 0.93 to 1.90 ms.

At 1080p, model updates and display list construction took 6.54 µs at
P50, 8.71 µs at P95 and 11.04 µs at P99. A separate 5,000-step
[model test](../../../tests/shaders/moonwake.cpp) counted zero calls to
ordinary C++ `new` and `new[]`. The application object occupied 1,646,672
bytes and the SDL presenter 311,308 bytes. The 16 source pages total
17.9 MiB as RGBA8 before any driver overhead. RSS includes startup and
other process memory. GPU allocations were not measured separately.

### Offline browser

Headless Chrome 159.0.8154.108 used WebGL 2 via ANGLE Metal on the same
M5 Pro. The page loaded from disk with networking disabled. Each run
observed 300 intervals between distinct display list revisions after 60
warmup frames. At 1080p an explicit SDL callback rate used a timer and
produced 43.9 updates/s. Letting SDL use `requestAnimationFrame` raised
that to 60.0 updates/s. The P99 interval fell from 33.4 to 16.8 ms.
The final full and original modes both reached 60.0 updates/s at all
three sizes. The [browser runs](web.csv) include the original timer,
the scheduling change by itself and the final build.

This measures browser scheduling and inspection at a 60 Hz refresh
cadence. It cannot establish GPU execution time or physical display rate.

### Method and limits

- Apple M5 Pro, 48 GiB unified memory, macOS 26.7.2, arm64 Release,
  Apple Clang 21.0.0 and SDL 3.4.20. Peak process RSS came from macOS
  `/usr/bin/time -l`.
- The [native benchmark](../../../tests/shaders/bench.cpp) advances an
  injected 60 Hz clock, changes companions and effects and casts five
  times in the measured sequence. It discards 60 warmup frames and
  measures 600 frames per trial. Mode and resolution order rotate.
- Native timing includes model and display list construction, offscreen
  submission, a flush and a synchronous one-pixel readback. It excludes
  initial loading, shader compilation, the diagnostic batch copy,
  presentation, VSync and display scanout. Flush time can include driver
  waits. The synchronized readback limits pipelining.
- These results describe this demo and host. They do not measure the
  production Fractara client, sustained battery use or phone performance.

See [Moonwake verification](../../../examples/moonwake/README.md#verification)
for native and browser commands.
