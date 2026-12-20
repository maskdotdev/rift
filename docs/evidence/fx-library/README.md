# Rift FX measurements

All runs used an Apple M5 Pro, 48 GiB of unified memory, macOS 26.7.2 and arm64 release builds. Native tests used Apple Clang 21.0.0.21000401 and SDL 3.4.20. The web sampler used Emscripten 7.0.5 with `-Oz -flto`, disabled floating-point contraction, no imports and one fixed WebAssembly memory. See [commands and scope](../../fx-library.md#verification).

## Starfall at 1280 × 720

Two [CPU runs](cpu-1.json) ([repeat](cpu-2.json)) and two [Metal runs](metal-1.json) ([repeat](metal-2.json)) each visit 150 workloads. Each workload plays one of the 50 effects on water with 1 or 6 full instances, or 64 compact instances with independent seeds. The test advances 17 ms at a time around a 160 ms window at the chosen pose, changes facing, and warms up for 80 iterations. Each CPU workload measures 1,600 sampler calls per group and 1,600 whole scene builds. Each Metal workload measures 400 frames and reads one pixel after submission to force synchronization.

Each cell below is the **largest** value of that statistic across 50 effects and both runs at that load. Different cells can come from different effects. These are conservative per-workload comparisons. The raw reports retain each workload's own distribution.

| Operation | Instances | p50 µs | p95 µs | p99 µs | Max µs |
|---|---:|---:|---:|---:|---:|
| Sample all poses | 1 | 7.00 | 9.96 | 20.38 | 791.71 |
| Sample all poses | 6 | 38.00 | 39.96 | 57.29 | 312.58 |
| Sample all poses | 64 | 60.13 | 72.54 | 95.33 | 242.04 |
| CPU scene build | 1 | 15.58 | 18.17 | 31.79 | 663.46 |
| CPU scene build | 6 | 72.00 | 91.38 | 162.63 | 1,457.21 |
| CPU scene build | 64 | 117.79 | 144.42 | 196.17 | 427.17 |
| SDL submission | 1 | 148.04 | 259.33 | 639.50 | 2,531.38 |
| SDL submission | 6 | 430.58 | 670.50 | 1,161.33 | 9,957.71 |
| SDL submission | 64 | 619.63 | 741.25 | 1,349.71 | 9,922.33 |
| Build, submit and read | 1 | 514.75 | 1,142.38 | 2,107.46 | 5,929.79 |
| Build, submit and read | 6 | 1,027.96 | 1,612.79 | 4,783.79 | 26,191.42 |
| Build, submit and read | 64 | 1,225.21 | 1,877.29 | 6,663.42 | 15,084.79 |

A scene build includes the sampler, characters, ground, backdrop, controls, validation and display list. Every measured build fit one Rift batch. The SDL presenter splits it into chunks of up to 2,048 quads, giving 1, 1–4 and 1–5 SDL draws respectively. The biggest measured CPU frame had 9,044 quads. The renderer numbers include operating-system and driver stalls. Readback is intentionally synchronous, and the 26.19 ms outlier exceeds a 60 Hz interval.

The CPU counters observed zero C++ `new` requests during the timed paths and warm-up. The renderer's SDL hooks saw zero allocation requests during measured submission and ten per forced readback. These counters do not instrument the GPU driver. Peak process RSS was 8.11 MiB for the CPU runs and 92.47–95.05 MiB for the renderer runs, including the harness and timing arrays. The application object occupied 1,650,504 bytes including a 12,288-byte sampler buffer. Its RGBA atlas occupies 1.5 MiB before any renderer overhead.

The [stress test](soak.json) visited every millisecond of each timeline in both tiers over 128 sweeps. It varied seeds, source coordinates, direction, material, intensity and particle allowance. The 27,829,760 samples produced 5,853,012,403 marks, no omitted cues and zero C++ `new` requests. The largest poses occupied 1,010 and 138 marks. These are observed high points, not proofs over all possible seeds.

## Standalone browser files

Sizes are bytes for the JS sampler plus exactly one Wasm module, each compressed separately at gzip level 9 in Node 26.15.1. The optional pass, cache, declarations and Starfall's host and artwork are excluded.

| Import | Raw B | Gzip B |
|---|---:|---:|
| All 50 | 64,622 | 27,949 |
| Combat | 27,743 | 14,148 |
| Elemental | 29,131 | 14,298 |
| Projectiles | 26,916 | 13,541 |
| Environment | 24,773 | 12,415 |
| Status | 25,142 | 12,355 |
| Rewards | 26,669 | 13,030 |

The WebGL 2 pass adds 6,077 B raw or 2,288 B gzipped. The optional recorded clip module adds 2,151 B raw or 972 B gzipped. The full set with both options totals 31,209 B gzipped. Each Wasm instance reserves 65,536 bytes including scratch. A default WebGL batch reserves 196,608 bytes for staging and the same amount for its vertex buffer. Browser, driver, shader and framebuffer overhead are separate. The self-contained Starfall demo is much larger because it includes the entire example, renderer, atlas and startup image.

## WebGL 2

[Three foreground runs](webgl.json) in Chrome 159.0.8154.108 used ANGLE on Metal at 960 × 540. Before timing, the browser checked a known rectangle, radial alpha, painter order, failed passes and all 50 full versus layer-by-layer images. The workload rotates through the catalog with one effect type per iteration, elapsed time stepping by 17 ms, tips and ground contacts on water, 100 warm-up and 600 measured iterations per load per run. Scale decreases from 3 to 2 to 1 as the number of instances rises. The 64-instance case uses compact poses. All effects share one instanced draw.

The following are medians of the three runs' percentiles in **milliseconds**. The last column shows the largest individual observation. Submission covers clear, Wasm sampling, assembly, upload and queuing the draw. The second set includes a one-pixel readback. The browser clock is coarse enough to report zero for short calls.

| Operation | Instances | p50 ms | p95 ms | p99 ms | Max ms |
|---|---:|---:|---:|---:|---:|
| Submit | 1 | 0.0 | 0.1 | 0.1 | 2.1 |
| Submit | 6 | 0.1 | 0.2 | 0.3 | 4.7 |
| Submit | 64 | 0.1 | 0.3 | 0.5 | 4.4 |
| Submit and read | 1 | 0.4 | 0.6 | 0.8 | 3.2 |
| Submit and read | 6 | 0.6 | 0.9 | 1.3 | 5.5 |
| Submit and read | 64 | 0.7 | 1.2 | 1.6 | 5.5 |

An earlier development run had a 9.1 ms p99 with readback at six instances. The table and linked reports use the final module. This variability is another reason to measure the actual game on target hardware.

## Isolated JS sampling and reuse

[Node 26.15.1](node.json) used 1,000 warm-up and 10,000 measured groups. Sampler-only p50 / p95 / p99 in microseconds were 4.13 / 8.88 / 11.92 at one instance, 23.58 / 56.17 / 75.29 at six and 64.46 / 117.79 / 157.13 at 64. The report also includes traversing every mark via a JS callback. End-of-run process RSS was 85,491,712 bytes including Node. The native reference test compared 11,600 cues and 2,414,118 marks byte for byte with both the all-packs module and the corresponding individual module.

[Clip lookup](cache-bench.json) and sampling were tested on the same 30 Hz ticks for Ward, Burning, Frozen and Suspend. The four loops contain 264 poses at each tier. They require 1,110,324 B full or 208,536 B compact for mark data, excluding object headers. The [WebGL clip test](clips.json) compared all 528 images against fresh samples, with identical RGBA values at every pixel. The Node test compared packet data for 6,550 poses across all 50 effects and both tiers.

| Path | Instances | p50 µs | p95 µs | p99 µs |
|---|---:|---:|---:|---:|
| Sample / lookup | 1 | 3.71 / 0.13 | 4.88 / 0.21 | 5.21 / 0.29 |
| Sample / lookup | 6 | 17.21 / 0.21 | 20.75 / 0.25 | 23.38 / 0.42 |
| Sample / lookup | 64 | 52.42 / 1.58 | 53.13 / 1.67 | 54.92 / 1.75 |

Clip lookup excludes preparation, transfer, upload and rendering. These tests exclude loading, display presentation, frame pacing, unrelated game logic and mobile devices. Neither CPU time nor synchronous readback predicts a game's presented FPS.
