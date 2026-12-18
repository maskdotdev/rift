#!/usr/bin/env python3
"""Exercise the compiled WebAssembly game in an isolated Chromium process."""

import argparse
import threading
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

from playwright.sync_api import sync_playwright


class Quiet(SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def smoke(root: Path, evidence: Path):
    evidence.mkdir(parents=True, exist_ok=True)
    handler = partial(Quiet, directory=root)
    with ThreadingHTTPServer(("127.0.0.1", 0), handler) as server, sync_playwright() as runtime:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        browser = runtime.chromium.launch(args=["--enable-unsafe-swiftshader"])
        errors = []
        try:
            page = browser.new_page(viewport={"width": 1280, "height": 720}, has_touch=True)
            page.on("pageerror", lambda e: errors.append(str(e)))
            page.on("console", lambda msg: print(msg.type, msg.text[:400]))
            page.set_default_timeout(12000)
            page.goto("http://127.0.0.1:" + str(server.server_port), wait_until="load")
            page.wait_for_selector("#status", state="hidden")
            page.wait_for_function("document.querySelector('canvas').width === 1280")

            def capture(name):
                # Copy the composed page only after the game's frame reaches the compositor.
                page.evaluate(
                    "() => new Promise(r => requestAnimationFrame(() => requestAnimationFrame(() => requestAnimationFrame(r))))"
                )
                data = page.screenshot(path=evidence / (name + ".png"))
                if len(data) < 30000:
                    raise RuntimeError("blank or incomplete frame " + name)
                return data

            def expect(condition):
                page.wait_for_function(
                    "() => { const s = window.rift.inspect(); return s && "
                    "s.ui.error === 'ok' && (" + condition + "); }"
                )

            def tap(key):
                rect = page.evaluate(
                    """key => window.rift.inspect().ui.controls
                    .find(c => c.id === key && c.enabled)?.rect_px""",
                    key,
                )
                if not rect:
                    raise AssertionError("control missing or disabled: " + key)
                x, y, w, h = rect
                page.touchscreen.tap(x + w / 2, y + h / 2)

            expect("s.page === 'field' && s.ui.batches === 2")
            capture("web-field")
            page.keyboard.press("b")
            expect("s.page === 'pack' && s.ui.focus === 'gear.ring'")
            capture("web-pack")
            page.keyboard.press("Escape")
            expect("s.page === 'field'")
            page.set_viewport_size({"width": 390, "height": 844})
            expect("s.ui.bounds_px[2] === 390")
            capture("web-phone")
            tap("pack.open")
            expect("s.page === 'pack'")
            tap("gear.staff")
            expect("s.selected === 'gear.staff'")
            tap("pack.use")
            expect("s.equipped === 'gear.staff'")
            capture("web-phone-pack")
            page.set_viewport_size({"width": 844, "height": 390})
            expect("s.ui.bounds_px[2] === 844 && s.page === 'pack'")
            capture("web-landscape-pack")
            tap("pack.close")
            expect("s.page === 'field'")
            capture("web-landscape")
            tap("act.ward")
            expect("s.ward")
            tap("act.ember")
            expect("s.hero === 86 && s.foe === 132 && s.turns === 1")
            for i in range(5):
                tap("act.strike")
                expect(f"s.turns === {i + 2}")
            expect("s.foe === 0")
            tap("chest")
            expect("s.page === 'reward'")
            capture("web-reward")
            tap("run.again")
            expect("s.page === 'field' && s.turns === 0")
            if errors:
                raise RuntimeError(errors)
            print("WebAssembly keyboard, resize and touch smoke passed")
        finally:
            if errors:
                print(errors)
            browser.close()
            server.shutdown()
            thread.join()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path("out/packages/web"))
    parser.add_argument("--evidence", type=Path, default=Path("out/shots"))
    options = parser.parse_args()
    smoke(options.root, options.evidence)
