"""Exercise the actual offline WebGL game with Playwright and ImageMagick."""

import argparse
import json
from pathlib import Path

from pixels import artwork, changed, rgb
from playwright.sync_api import sync_playwright


def startup(browser, path, output):
    # Attachment previews can show the markup but prevent all script execution.
    page = browser.new_page(java_script_enabled=False, offline=True)
    page.goto(path.as_uri())
    status = page.locator("#status")
    assert status.is_visible() and "browser" in status.inner_text(), status.inner_text()
    page.screenshot(path=output / "preview.png")
    page.close()

    for cause, simulation in (
        (
            "WebAssembly",
            "Object.defineProperty(window, 'WebAssembly', {value: undefined})",
        ),
        (
            "WebAssembly",
            "WebAssembly.instantiate = () => Promise.reject(new Error('blocked'))",
        ),
        (
            "WebGL 2",
            """
          const context = HTMLCanvasElement.prototype.getContext;
          HTMLCanvasElement.prototype.getContext = function(name, options) {
            return name.includes("webgl") ? null : context.call(this, name, options);
          };
        """,
        ),
    ):
        page = browser.new_page(offline=True)
        page.add_init_script(simulation)
        page.goto(path.as_uri())
        page.wait_for_function("rift.phase() === 'failed'", timeout=3000)
        status = page.locator("#status")
        assert status.is_visible() and cause in status.inner_text().split(".")[0]
        page.close()

    # Delaying startup must give useful guidance, then accept a late first frame.
    page = browser.new_page(offline=True)
    page.add_init_script("""
      const instantiate = WebAssembly.instantiate;
      const gate = new Promise(resolve => { window.resumeLoad = resolve; });
      WebAssembly.instantiate = (...args) => gate.then(() => instantiate(...args));
    """)
    page.goto(path.as_uri())
    page.wait_for_function(
        "document.getElementById('status').innerText.includes('browser')", timeout=12000
    )
    assert page.evaluate("rift.phase()") == "loading"
    page.evaluate("resumeLoad()")
    page.wait_for_function("rift.phase() === 'ready'", timeout=8000)
    assert page.locator("#status").is_hidden()
    page.close()
    print("Offline preview, blocked and delayed startup OK")


def exercise(browser, path, output, touch):
    width, height = (390, 844) if touch else (1280, 720)
    scale = 2 if touch else 1
    page = browser.new_page(
        viewport={"width": width, "height": height},
        device_scale_factor=scale,
        has_touch=touch,
        is_mobile=touch,
        offline=True,
    )
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on(
        "console", lambda msg: errors.append(msg.text) if msg.type == "error" else None
    )
    # A 16 ms JavaScript timer can drift between refreshes. Verify animated
    # draws run in the browser's frame callback without assuming a specific Hz.
    page.add_init_script("""
      (() => {
        let insideFrame = false;
        const frame = window.requestAnimationFrame.bind(window);
        window.requestAnimationFrame = callback => frame(time => {
          insideFrame = true;
          try { callback(time); } finally { insideFrame = false; }
        });
        const gl = WebGL2RenderingContext.prototype;
        const draw = gl.drawElements, upload = gl.bufferSubData;
        window.draws = window.uploads = window.wraps = 0;
        let previous = 0;
        gl.bufferSubData = function(...args) {
          if (insideFrame && args[0] === this.ARRAY_BUFFER) ++window.uploads;
          return upload.apply(this, args);
        };
        gl.drawElements = function(...args) {
          if (insideFrame) {
            ++window.draws;
            if (args[3] < previous) ++window.wraps;
            previous = args[3];
          }
          return draw.apply(this, args);
        };
      })();
    """)
    page.goto(path.as_uri())
    page.wait_for_function("window.rift && rift.phase() !== 'loading'", timeout=30000)
    assert page.evaluate("rift.phase()") == "ready", errors

    def state():
        return page.evaluate("rift.inspect()")

    def until(condition):
        page.wait_for_function(
            f"() => {{const s=rift.inspect();return {condition}}}", timeout=8000
        )

    def tap(control):
        ui = state()["ui"]
        item = next(c for c in ui["controls"] if c["id"] == control)
        assert item["actionable"]
        x, y, w, h = item["rect_px"]
        tap_at = page.touchscreen.tap if touch else page.mouse.click
        tap_at(
            (x + w / 2) * width / ui["bounds_px"][2],
            (y + h / 2) * height / ui["bounds_px"][3],
        )

    until("s.time > 0 && s.ui.materials === 6")
    revision = page.evaluate(
        "() => { draws = uploads = wraps = 0; return rift.inspect().ui.revision; }"
    )
    # Exercise stream reuse and verify the shaded draws share uploads. The
    # count also includes SDL's ordinary geometry uploads for the controls.
    until(f"s.ui.revision >= {revision + 3} && window.wraps > 0")
    draws, uploads = page.evaluate("[window.draws, window.uploads]")
    assert 0 < uploads < draws, (uploads, draws)
    tap("pause")
    until("s.paused")
    paused = state()
    assert len(paused["ui"]["controls"]) == 9
    assert all(c["actionable"] for c in paused["ui"]["controls"])
    if touch:
        page.touchscreen.tap(117, 464)
        until("s.casts === 1")
        assert abs(state()["aim"][0] - 3000) < 50
        tap("companion")
        until("s.companion === 'fox'")
        tap("aura")
        until("s.aura === 'ember'")
        page.screenshot(path=output / "touch.png")
        width, height = height, width
        page.set_viewport_size({"width": width, "height": height})
        until("s.ui.bounds_px[2] > s.ui.bounds_px[3]")
        assert all(c["actionable"] for c in state()["ui"]["controls"])
        page.screenshot(path=output / "rotated.png")
    else:
        page.screenshot(path=output / "web.png")
        shaded = rgb(output / "web.png")
        artwork(shaded)
        page.keyboard.press("c")
        until("s.compare && !s.ui.materials")
        page.screenshot(path=output / "web-bypass.png")
        original = rgb(output / "web-bypass.png")
        assert changed(shaded, original, (0, 104, 1280, 442)) > 150000
        page.keyboard.press("c")
        until("!s.compare && s.ui.materials === 6")
        page.mouse.move(400, 450)
        page.mouse.down()
        page.mouse.move(820, 490, steps=6)
        until("s.ui.capture === 'cast'")
        assert state()["casts"] == 0
        page.mouse.up()
        until("s.casts === 1")
        assert abs(state()["aim"][0] - 6406) <= 12
        tap("lighting")
        until("!s.lighting")
        tap("water")
        until("!s.water")
        page.keyboard.press("3")
        page.keyboard.press("4")
        until("s.companion === 'fox' && s.aura === 'ember'")
        page.keyboard.press("3")
        page.keyboard.press("4")
        until("s.companion === 'dragon' && s.aura === 'phase'")
        tap("compare")
        until("s.compare && !s.ui.materials")
        page.screenshot(path=output / "web-original.png")
        tap("compare")
        until("!s.compare && s.ui.materials === 6")
        tap("hud")
        until("s.hidden && s.ui.controls.length === 2")
        tap("hud")
        until("!s.hidden")
    assert paused["time"] == state()["time"]
    tap("reset")
    until(
        "s.companion === 'wolf' && s.casts === 0 && !s.paused && s.water && s.lighting"
    )
    assert not errors, errors
    print("Touch" if touch else "Mouse", "OK", state()["ui"]["bounds_px"])
    page.close()


def timings(browser, path, output):
    # Observe distinct display lists at browser refresh boundaries. This
    # includes frame pacing and the inspection call, not physical scanout.
    results = []
    for width, height in ((1280, 720), (1920, 1080), (2560, 1440)):
        page = browser.new_page(
            viewport={"width": width, "height": height}, offline=True
        )
        page.goto(path.as_uri())
        page.wait_for_function("rift.phase() === 'ready'", timeout=15000)
        renderer = page.evaluate("""() => {
          const gl = document.querySelector('canvas').getContext('webgl2');
          const ext = gl.getExtension('WEBGL_debug_renderer_info');
          return ext ? gl.getParameter(ext.UNMASKED_RENDERER_WEBGL) : 'unavailable';
        }""")
        for mode in ("full", "original"):
            page.keyboard.press("f" if mode == "full" else "c")
            page.wait_for_function(
                "rift.inspect().casts === 1 && rift.inspect().compare === "
                + json.dumps(mode == "original")
            )
            timing = page.evaluate("""() => new Promise((resolve, reject) => {
              let last = -1, prev = 0, n = 0, elapsed = 0;
              const intervals = [];
              const timeout = setTimeout(() => reject(new Error('No frame progress')), 60000);
              function tick(now) {
                const state = rift.inspect();
                if (!state) return reject(new Error('Lost game'));
                if (last !== state.ui.revision) {
                  last = state.ui.revision;
                  if (n++ > 60) {
                    intervals.push(now - prev);
                    elapsed += now - prev;
                  }
                  prev = now;
                }
                if (intervals.length < 300) return requestAnimationFrame(tick);
                clearTimeout(timeout);
                intervals.sort((a,b) => a-b);
                resolve({bounds:state.ui.bounds_px, warmup:60, samples:300,
                         observed_hz:300000 / elapsed, p50_ms:intervals[149],
                         p95_ms:intervals[284], p99_ms:intervals[296], max_ms:intervals[299],
                         over_25ms:intervals.filter(t => t > 25).length});
              }
              requestAnimationFrame(tick);
            })""")
            assert timing["bounds"] == [0, 0, width, height]
            results.append(
                dict(mode=mode, renderer=renderer, browser=browser.version, **timing)
            )
            print(
                width, height, mode, round(timing["observed_hz"], 2), "Hz", flush=True
            )
        page.close()
    (output / "timings.json").write_text(
        json.dumps(results, indent=2) + "\n", encoding="utf-8"
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("html", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument(
        "--channel", help="Use an installed Chromium channel, e.g. chrome"
    )
    parser.add_argument(
        "--timings", action="store_true", help="measure 300 refresh intervals per mode"
    )
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with sync_playwright() as p:
        browser = p.chromium.launch(channel=args.channel)
        startup(browser, args.html.resolve(), args.output)
        for touch in (False, True):
            exercise(browser, args.html.resolve(), args.output, touch)
        if args.timings:
            timings(browser, args.html.resolve(), args.output)
        browser.close()


if __name__ == "__main__":
    main()
