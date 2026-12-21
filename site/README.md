# The Rift showcase and documentation

The homepage and the six [Performance Lab](../docs/performance-lab.md) scenes run in
one WebAssembly instance. Select the eclipse for a short acceleration, open any
experiment along the bottom, or follow a link such as `/#city`. Select the Rift
mark or press Escape to return. The browser remembers the scene in the URL.
Each experiment keeps its load and style for the life of the page.

The documentation under `/docs/` is drawn by Rift too. Each Markdown file in
the repository becomes a page with a sidebar, contents and copyable code.
Following a documentation link swaps the page in place, and Back returns to
the same scroll position.

## Play with a page

Open [Rewind a spell](../docs/tutorial.md#rewind-a-spell) and click **Fire**
in the first sentence. The word launches the spell at the heading. Tap another
word to set it on fire. Frost coats the strokes in ice, Bolt connects letters
with forks of lightning and Void pulls pieces into an eclipse. The marks left
on the text stay until you rewind. Turn the clock face, drag the timeline or
choose **318 ms** and **601 ms** to compare two moments. **Copy** pauses the
spell and copies a C++ function with the current age as its default argument.

The overview, tutorial and FX guide have **Fire**, **Frost**, **Bolt** and
**Void** in the article. Elsewhere, open **Spells** in the header. With a
spell focused, press Up to aim, move with the arrow keys or D-pad, then press
Enter or the south button to cast. Escape cancels aiming. The header's
**Rewind** runs up to eight casts backward. Press it again to finish immediately.
The longest sequences speed up in the middle to finish within 4.6 seconds.
Changing articles clears the history.

- The overview's mage casts at the page title. The [FX library](../docs/fx-library.md) runs all 50 Starfall
  effects. The arrows step between effects and the name jumps to the next
  pack. [Combat FX](../docs/combat-fx.md) focuses on the seven combat effects.
  Use **Peak** to freeze the effect or **Pause** to catch a different pose.
  **Code** shows the cue that produced that frame. **Copy C++** includes
  the header and a function that accepts the caller's mark buffer.
- [Build your first game](../docs/tutorial.md) has a three-stop version of
  Waystone. Choose Reef, Travel, halfway and Rewind in the first paragraph.
  The [beacon](reader/beacon.hpp) runs on the same clock as the marker.
  [Light the destination](../docs/tutorial.md#light-the-destination) adds
  the same effect to the starter.
  In [Change a rule while it runs](../docs/tutorial.md#change-a-rule-while-it-runs),
  switch from 750 to 400 ms and run the timing check. Change the wait to 399 ms
  and try again. The check runs on a fresh island and leaves your own trip intact.
- [Accessibility](../docs/accessibility.md) lets you raise a shield, disable
  the button and check that it keeps its selection.

Use **Search documentation** or Command/Ctrl+K to find sections, code or API
names. The browser loads the section index on first use and searches locally.
Use **Text view** for selectable text, browser Find and text resizing. The
current section travels with you when you switch views. A reduced-motion
preference starts scenes paused and applies the result of a spell or trip
immediately. The timestamps and slider still show individual frames, and
**Play spell** starts playback. The article text, links, copy results and
printed page stay intact.

## Run locally

Use the repo's [Emscripten setup](../docs/targets.md), CMake, Ninja, Python 3.12+
and libwebp's `cwebp` and `webpmux`. Run these commands from the repository root.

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
  during browser idle time, with a 2.5 second deadline. Browsers without `requestIdleCallback` use a 500 ms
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
  [reader.mjs](reader.mjs) connects the keyboard, search dialog and native HTML
  controls to the published view. [spells.cpp](reader/spells.cpp) stores a
  source byte and a time per impact. Rift samples the full Starfall projectile
  and elemental recipes. The struck glyphs sit between the burst and its
  foreground sparks. The [ink material](ink.mjs) samples each original font
  mask with the cue's palette and clock. Its vertex alpha carries the strength
  of the reaction. The original text and link bounds stay in the layout.
  Reflow moves the impact with the text and rewind retraces its path.
  [tests/reader.cpp](../tests/reader.cpp) covers every page, the examples, spell
  timing, keyboard targeting, corrupt pages and allocation counts natively.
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
python3 site/test.py --axe /path/to/axe.min.js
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

The tests also compile a copied C++20 effect with `CXX` (default `c++`).
The optional `--axe` takes a local axe-core bundle for automated accessibility
checks. Test the keyboard and a screen reader separately.

The reader sleeps between inputs when no visible example or spell is moving.
With `--docs` the probe scrolls the API reference and runs the FX library scene.
It casts four spells and Rewind on the overview and again in the tutorial with
the clock and timeline visible. It measures the same submission callback at
1280×720. The input driver runs outside the callback timing.
A second instance of the release module, without WebGL,
times opening the API reference, the tutorial and the project guide, building a
frame at evenly spaced scroll positions, and laying out again at alternating widths.
At 1280×720 the column is at its widest for both widths, so it reports no relayouts.

The fixed 6 MiB Wasm memory includes both UI banks, the lab model, scene, snapshot
buffer, the reader's two 192 KiB page buffers and layout storage, stack and vertex
staging. Separately, the renderer requests 1,130,496 bytes for vertex and index
buffers. The lab uses a 4 MiB RGBA atlas. The reader uses a 2048×1536
single-channel text mask (3 MiB of texels before driver overhead), a
1.5 MiB Starfall atlas and up to eight 960-pixel-wide RGBA previews for
the current article. Following a figure link opens the full original.
Switching articles releases the previous preview textures. Browser, decoded images,
framebuffers and driver overhead add to that. The reader draws at display
resolution up to 3× CSS dimensions and 16,777,216 pixels, subject to WebGL
limits. It filters text separately from nearest-sampled pixel art. The lab
keeps its 2× and 4,194,304-pixel limits.
