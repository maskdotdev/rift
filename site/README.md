# The Rift homepage

The homepage and the six [Performance Lab](../docs/performance-lab.md) scenes run in
one WebAssembly instance. Select the eclipse for a short acceleration, open any
experiment along the bottom, or follow a link such as `/#city`. Select the Rift
mark or press Escape to return. The browser remembers the scene in the URL.
Each experiment keeps its load and style for the life of the page.

The documentation under `/docs/` is drawn by Rift too. Each Markdown file in
the repository becomes a page with a sidebar, contents and copyable code.
Following a documentation link swaps the page in place, and Back returns to
the same scroll position.

## Run locally

Use the repo's [Emscripten setup](../docs/targets.md), CMake, Ninja, Python 3.12+
and libwebp's `cwebp`. Run these commands from the repository root.

```sh
python3 site/build.py
python3 -m http.server 8317 --bind 127.0.0.1 --directory out/site/public
```

Open [the local site](http://127.0.0.1:8317/). Reload after rebuilding.
This is a Release export without hot reload. The static root contains the page,
versioned assets, headers and license notices. The normal SDL exports and
`./rift lab` use the standard lab header.

To test the [Cloudflare asset rules](https://developers.cloudflare.com/workers/static-assets/headers/),
run Wrangler 4 from a scratch directory with the other server stopped.

```sh
mkdir -p .work/site
(cd .work/site && wrangler dev --local --ip 127.0.0.1 --port 8317 --config ../../site/wrangler.jsonc)
```

[wrangler.jsonc](wrangler.jsonc) targets a separate static Worker named `rift-lab`
and only the [custom domain](https://developers.cloudflare.com/workers/configuration/routing/custom-domains/)
`rift.unyth.com`. No account login, DNS changes or deployment are part of the build.
Only `out/site/public` belongs on a web server.

## How it works

- [home.cpp](home.cpp) draws the wordmark, orbit, controls and scene selector using
  Rift. [host.cpp](host.cpp) routes events through the same client and lab model
  used by the native example. The site build adds a home action to the lab header.
- [draw.mjs](draw.mjs) uploads a fixed interleaved vertex stream directly from
  Wasm memory. Each published batch uses one indexed WebGL 2 draw. The homepage
  fits in one batch. The three lossless WebP regions occupy the original atlas
  coordinates.
- After the first frame, a visible page preloads Vault's artwork at low priority
  during browser idle time. Browsers without `requestIdleCallback` use a 500 ms
  delay. Data saver defers the download until Vault opens. An early visit starts
  the load immediately or shares the one in progress. A failed background load
  retries on the next visit. The `rift-vault-ready` mark follows the texture upload.
- [site.mjs](site.mjs) handles URLs, browser input, context loss, reduced motion and
  a native button for each exposed control. Tab uses browser focus order. Arrows,
  Enter, the D-pad, left stick and south button use Rift navigation. Use **4** to
  pause and **5** to step in the lab. The animation loop stops when hidden or paused.
  A connected controller can still poll while focused. The renderer skips unchanged frames.
- [docs.py](docs.py) turns each Markdown file into two outputs: page data that
  [the reader](reader/view.hpp) validates and draws, and the same page as HTML.
  The HTML stays in the document, visually hidden, for assistive technology and
  the browser's Tab order. Focus on a link moves Rift's focus to the same link.
  Without WebGL 2 or JavaScript the HTML is the page. The reader validates every
  page before showing it and keeps the previous page if one is rejected. Layout
  runs only when the page, the column width or the phone breakpoint changes.
  [tests/reader.cpp](../tests/reader.cpp) covers layout, links, focus, scrolling,
  corrupt pages and allocation counts natively.
- Call `window.rift.inspect()` to inspect the submitted frame, including the lab
  controls, timing, page and Wasm memory. It returns `null` during a transition or
  while a changed model is waiting for a new frame. The loading and error states
  preserve ordinary links to the guide and source.

## Verify and measure

Use the [Playwright environment](../docs/verification.md). The first test serves
a fresh local port. The other commands use a running server and installed Chrome.
The local Worker adds cross-origin isolation for higher resolution timings.

```sh
python3 site/test.py
python3 site/test.py --chrome --url http://127.0.0.1:8317/
python3 site/measure.py http://127.0.0.1:8317/ --samples 600 > out/site/web.json
python3 site/measure.py http://127.0.0.1:8317/ --samples 600 --high > out/site/web-high.json
python3 site/measure.py http://127.0.0.1:8317/ --docs > out/site/docs.json
```

At 1280×720 the probe warms up each scene for 120 frames. It reports nearest-rank
p50, p95 and p99 for browser frame intervals and for the main-thread callback,
including Wasm layout, vertex expansion and WebGL submission. The on-screen CPU
p95 covers layout and display-list construction only. FPS counts submissions.
GPU completion, physical refresh, input latency and network transfer need separate
measurements. Initial bytes count decoded response bodies for the homepage. The
`vault_art` entry reports the deferred bytes, request count and timing separately.
Startup is one local navigation to the first submission.

Documentation pages draw only after input. With `--docs` the probe sends one
wheel step per display frame through the API reference at 1280×720 and samples
the same callback. A second instance of the release module, without WebGL, then
times opening the API reference, the tutorial and the project guide, building a
frame at evenly spaced scroll positions, and laying out again at alternating widths.
At 1280×720 the column is at its widest for both widths, so it reports no relayouts.

The fixed 6 MiB Wasm memory includes both UI banks, the lab model, scene, snapshot
buffer, the reader's two 192 KiB page buffers and layout storage, stack and vertex
staging. Separately, the renderer requests 4 MiB for the
RGBA atlas and 1,130,496 bytes for vertex and index buffers. Browser, decoded images,
framebuffers and driver overhead add to that. Drawing resolution is limited to
2× CSS dimensions and approximately 4.2 million pixels.
