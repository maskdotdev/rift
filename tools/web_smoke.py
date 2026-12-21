#!/usr/bin/env python3
"""Exercise the compiled WebAssembly game in an isolated Chromium process."""

import argparse
import threading
from contextlib import contextmanager
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

from playwright.sync_api import sync_playwright


def check_high_density(browser, url):
    # CSS size, WebGL buffer and game coordinates must agree, including on
    # cold start before the first resize event.
    page = browser.new_page(
        viewport={"width": 390, "height": 844}, device_scale_factor=2, offline=url.startswith("file:")
    )
    page.set_default_timeout(12000)
    page.goto(url)
    page.wait_for_selector("#status", state="hidden")

    def expect_size(w, h):
        rect = page.locator("#canvas").bounding_box()
        if not rect or (rect["width"], rect["height"]) != (w, h):
            raise AssertionError(f"Expected a {w}x{h} canvas, got {rect}")
        page.wait_for_function(
            """() => {
                const c = document.querySelector('#canvas');
                const s = window.rift.inspect();
                return c.width === innerWidth * 2 && c.height === innerHeight * 2 &&
                    s?.ui.error === 'ok' && s.ui.bounds_px[2] === c.width &&
                    s.ui.bounds_px[3] === c.height;
            }"""
        )

    expect_size(390, 844)
    page.set_viewport_size({"width": 844, "height": 390})
    expect_size(844, 390)
    page.close()


class Quiet(SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def check_accessibility(page, expect):
    # Navigate the exported game entirely through the browser's control tree.
    # Stale controls, double activation and a keyboard trap are all failures.
    inventory = page.get_by_role("button", name="Open inventory", exact=True)
    assert inventory.count() == 1, "web export exposes only a canvas"
    status = page.locator("#game-status")
    assert "Warden" in status.text_content() and "86" in status.text_content()
    page.evaluate("window.firstInventory = document.querySelector('[data-rift-id=\"pack.open\"]')")
    page.keyboard.press("Tab")
    expect("s.ui.navigation && document.activeElement.dataset.riftId === s.ui.focus")
    inventory.focus()
    expect("s.ui.focus === 'pack.open' && s.ui.navigation")
    page.keyboard.press("Enter")
    expect("s.page === 'pack' && s.ui.focus === 'gear.ring'")
    assert inventory.count() == 0
    ring = page.get_by_role("button", name="Oathkeeper", exact=True)
    assert ring.get_attribute("aria-pressed") == "true"
    assert ring.evaluate("button => button === document.activeElement")
    assert "Oathkeeper" in status.text_content() and "+9 strike damage" in status.text_content()
    assert page.evaluate("!firstInventory.isConnected")
    page.evaluate("firstInventory.click()")
    expect("s.page === 'pack' && s.ui.focus === 'gear.ring'")
    close = page.get_by_role("button", name="Close inventory", exact=True)
    close.focus()
    expect("s.ui.focus === 'pack.close'")
    page.keyboard.press("Space")
    expect("s.page === 'field' && s.ui.focus === 'pack.open'")
    assert inventory.evaluate("button => button === document.activeElement && firstInventory !== button")
    # Native clicks from assistive technology do not need a key or pointer event.
    inventory.evaluate("button => button.click()")
    expect("s.page === 'pack'")
    close.evaluate("button => button.click()")
    expect("s.page === 'field'")
    page.locator("#canvas").focus()


def check_lab(page, expect, capture, tap, center):
    expect("s.scene === 'Orbit' && s.workload === 4096 && s.samples >= 10 && s.fps > 0")
    capture("lab-orbit")
    page.set_viewport_size({"width": 390, "height": 844})
    expect("s.ui.bounds_px[2] === 390 && s.fps > 0")
    capture("lab-orbit-phone")
    page.set_viewport_size({"width": 1280, "height": 720})
    expect("s.ui.bounds_px[2] === 1280")
    page.keyboard.press("3")
    expect("s.scene === 'Loom' && s.ui.batches === 4")
    tap("load.high")
    expect("s.workload === 512 && s.ui.batches === 515 && s.fps > 0")
    capture("lab-loom")
    page.set_viewport_size({"width": 390, "height": 844})
    expect("s.ui.bounds_px[2] === 390 && s.fps > 0")
    capture("lab-loom-phone")
    tap("motion.pause")
    expect("s.paused && s.fps === null")
    frozen = page.evaluate("window.rift.inspect().time_ms")
    tap("motion.step")
    expect(f"s.paused && s.time_ms === {(frozen + 16) % 120000}")
    expect("s.fps === null")
    tap("scene.vault")
    expect("s.scene === 'Vault' && s.workload === 1000000")
    tap("vault.first")
    expect("s.paused && s.first_slot === 1")
    page.mouse.move(*center("slot.14"))
    page.mouse.down()
    page.mouse.move(*center("slot.6"), steps=4)
    page.mouse.up()
    expect("s.first_slot > 1 && s.selected_slot === 0 && !s.ui.capture")
    page.mouse.wheel(0, -1200)
    expect("s.first_slot === 1")
    tap("slot.1")
    expect("s.ui.focus === 'slot.1' && s.selected_slot === 1")
    for slot in range(5, 34, 4):
        page.keyboard.press("ArrowDown")
        expect(f"s.ui.focus === 'slot.{slot}'")
    page.keyboard.press("Enter")
    expect("s.selected_slot === 33 && s.first_slot > 1")
    tap("vault.last")
    expect("s.ui.controls.some(c => c.id === 'slot.1000000' && c.actionable)")
    tap("slot.1000000")
    expect("s.selected_slot === 1000000 && s.paused")
    capture("lab-vault-phone")
    page.set_viewport_size({"width": 844, "height": 390})
    expect(
        "s.ui.bounds_px[2] === 844 && s.ui.controls.some(c => c.id === 'slot.1000000' && c.selected)"
    )
    capture("lab-vault-wide")
    tap("motion.pause")
    expect("!s.paused && s.samples > 2 && s.selected_slot === 0")
    for digit, scene, style, load in (
        ("6", "Pond", "pond.feed", 96),
        ("7", "City", "city.dawn", 196),
        ("8", "Flare", "flare.finale", 3072),
    ):
        page.set_viewport_size({"width": 1280, "height": 720})
        expect("s.ui.bounds_px[2] === 1280")
        page.keyboard.press(digit)
        expect(f"s.scene === '{scene}' && s.fps > 0")
        capture("lab-" + scene.lower())
        page.set_viewport_size({"width": 390, "height": 844})
        expect("s.ui.bounds_px[2] === 390")
        tap("load.high")
        tap(style)
        expect(
            f"s.workload === {load} && s.ui.controls.some(c => c.id === '{style}' && c.selected)"
            " && s.fps > 0 && s.time_ms > 2100"
        )
        capture("lab-" + scene.lower() + "-phone")
        tap("motion.pause")
        expect("s.paused && s.fps === null")
        tap("motion.pause")
        expect("!s.paused && s.fps > 0")


@contextmanager
def source(root: Path):
    if root.is_file():
        yield root.resolve().as_uri(), True
        return
    handler = partial(Quiet, directory=root)
    with ThreadingHTTPServer(("127.0.0.1", 0), handler) as server:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            yield "http://127.0.0.1:" + str(server.server_port), False
        finally:
            server.shutdown()
            thread.join()


def check_hidpi(browser, url, offline):
    # A 1280x720 viewport hides SDL falling back to its default window size.
    page = browser.new_page(
        viewport={"width": 800, "height": 450}, device_scale_factor=2, offline=offline
    )
    try:
        page.set_default_timeout(12000)
        page.goto(url, wait_until="load")
        page.wait_for_selector("#status", state="hidden")
        fits_window = """() => {
            const canvas = document.querySelector('canvas');
            const bounds = window.rift.inspect()?.ui.bounds_px;
            return canvas.clientWidth === innerWidth && canvas.clientHeight === innerHeight
                && canvas.width === innerWidth * devicePixelRatio
                && canvas.height === innerHeight * devicePixelRatio
                && bounds?.[2] === canvas.width && bounds[3] === canvas.height;
        }"""
        page.wait_for_function(fits_window)
        page.set_viewport_size({"width": 390, "height": 844})
        page.wait_for_function(fits_window)
    finally:
        page.close()


def smoke(root: Path, evidence: Path, lab: bool = False):
    evidence.mkdir(parents=True, exist_ok=True)
    with source(root) as (url, offline), sync_playwright() as runtime:
        browser = runtime.chromium.launch(args=["--enable-unsafe-swiftshader"])
        errors = []
        try:
            check_hidpi(browser, url, offline)
            page = browser.new_page(
                viewport={"width": 1280, "height": 720}, has_touch=True, offline=offline
            )
            if offline:
                page.on(
                    "request", lambda req: errors.append(req.url[:120]) if req.url != url else None
                )
            page.on("pageerror", lambda e: errors.append(str(e)))
            page.on("console", lambda msg: print(msg.type, msg.text[:400]))
            page.set_default_timeout(12000)
            page.goto(url, wait_until="load")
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

            def center(key):
                rect = page.evaluate(
                    """key => window.rift.inspect().ui.controls
                    .find(c => c.id === key && c.enabled)?.rect_px""",
                    key,
                )
                if not rect:
                    raise AssertionError("control missing or disabled: " + key)
                x, y, w, h = rect
                return x + w / 2, y + h / 2

            def tap(key):
                page.touchscreen.tap(*center(key))

            if lab:
                check_lab(page, expect, capture, tap, center)
                if errors:
                    raise RuntimeError(errors)
                print("WebAssembly lab controls, step, resize and touch passed")
                return

            expect("s.page === 'field' && s.ui.batches === 2")
            capture("web-field")
            check_accessibility(page, expect)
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
            assert "Ward will block" in page.locator("#game-status").text_content()
            tap("act.ember")
            expect("s.hero === 86 && s.foe === 132 && s.turns === 1")
            for i in range(5):
                tap("act.strike")
                expect(f"s.turns === {i + 2}")
            expect("s.foe === 0")
            assert "Open the chest" in page.locator("#game-status").text_content()
            assert page.get_by_role("button", name="Open chest", exact=True).count() == 1
            tap("chest")
            expect("s.page === 'reward'")
            assert "sunstone" in page.locator("#game-status").text_content()
            capture("web-reward")
            tap("run.again")
            expect("s.page === 'field' && s.turns === 0")
            check_high_density(browser, page.url)
            if errors:
                raise RuntimeError(errors)
            print("WebAssembly keyboard, resize and touch smoke passed")
        finally:
            if errors:
                print(errors)
            browser.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, help="web package directory or offline HTML file")
    parser.add_argument("--lab", action="store_true", help="test a Performance Lab web export")
    parser.add_argument("--evidence", type=Path, default=Path("out/shots"))
    options = parser.parse_args()
    base = Path("examples/lab" if options.lab else ".")
    smoke(options.root or base / "out/packages/web", options.evidence, options.lab)
